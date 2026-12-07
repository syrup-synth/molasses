// Butter on the 3DS / 2DS: the shared engine streams into one stereo DSP channel at the DSP's own rate; the UI is
// drawn into plain buffers and copied to the (rotated) framebuffers. The song saves to sdmc:/3ds/butter/song.bin.
#include <3ds.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "../../src/engine.h"
#include "../../src/ui.h"
#include "link.h"
#include "midi.h"
#include <malloc.h>

#define DSPRATE 32728.f
#define NBUF 4
#define BUFN 256                 // frames per wave buffer (~7.8 ms): ~31 ms of audio in flight
#define SAVE_PATH "sdmc:/3ds/butter/song.bin"

static ndspWaveBuf gWb[NBUF];
static s16* gPcm;
static LightEvent gAudEv;
static volatile int gAudRun = 1;
static Thread gAudThr;
static LightLock gEngLock;   // the audio thread renders while the UI thread edits the same song: one at a time
static int gAudioOK;
static int gUiHasLock;
static volatile int gExporting;   // 1 while offline WAV export runs on UI thread: audThread outputs silence without touching engine state
static inline void engLockUi(void) { if (gAudioOK && !gUiHasLock) { LightLock_Lock(&gEngLock); gUiHasLock = 1; } }
static inline void engUnlockUi(void) { if (gUiHasLock) { LightLock_Unlock(&gEngLock); gUiHasLock = 0; } }

static void audCb(void* d) { (void)d; LightEvent_Signal(&gAudEv); }
// VFP "RunFast": flush denormals to zero and use the default NaN. The ARM11's VFP doesn't do denormals in hardware;
// without this, every one (a reverb or filter tail dying away) traps to slow support code and the audio falls behind.
static inline void vfpRunFast(void) { u32 f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f |= (1u << 24) | (1u << 25); __asm__ volatile("vmsr fpscr, %0" : : "r"(f)); }
static void audThread(void* a) {
	(void)a;
	vfpRunFast();
	while (gAudRun) {
		for (int i = 0; i < NBUF; i++) if (gWb[i].status == NDSP_WBUF_DONE) {
			if (gExporting) {
				memset(gWb[i].data_pcm16, 0, BUFN * 4);
			} else {
				u64 t0 = svcGetSystemTick();
				LightLock_Lock(&gEngLock); engRender(gWb[i].data_pcm16, BUFN); LightLock_Unlock(&gEngLock);
				{ float load = (float)(svcGetSystemTick() - t0) / ((float)BUFN / DSPRATE * (float)SYSCLOCK_ARM11); gCpuLoad = load > gCpuLoad ? load : gCpuLoad + (load - gCpuLoad) * 0.01f; }   // the header's CPU meter: peaks show, then ease off
			}
			DSP_FlushDataCache(gWb[i].data_pcm16, BUFN * 4);
			ndspChnWaveBufAdd(0, &gWb[i]);
		}
		LightEvent_Wait(&gAudEv);
	}
}

static int audioInit(void) {
	if (R_FAILED(ndspInit())) return 0;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	ndspChnReset(0);
	ndspChnSetInterp(0, NDSP_INTERP_NONE);
	ndspChnSetRate(0, DSPRATE);
	ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
	float mix[12] = {1, 1}; ndspChnSetMix(0, mix);
	gPcm = (s16*)linearAlloc(NBUF * BUFN * 4);
	memset(gPcm, 0, NBUF * BUFN * 4);
	memset(gWb, 0, sizeof(gWb));
	for (int i = 0; i < NBUF; i++) { gWb[i].data_vaddr = gPcm + i * BUFN * 2; gWb[i].nsamples = BUFN; gWb[i].status = NDSP_WBUF_DONE; }
	LightEvent_Init(&gAudEv, RESET_ONESHOT); LightLock_Init(&gEngLock);
	ndspSetCallback(audCb, 0);
	s32 prio = 0x30; svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	gAudThr = threadCreate(audThread, 0, 32 * 1024, prio - 1, -2, false);
	return 1;
}
static void audioExit(void) {
	gAudRun = 0; LightEvent_Signal(&gAudEv);
	if (gAudThr) { threadJoin(gAudThr, U64_MAX); threadFree(gAudThr); }
	ndspChnReset(0); ndspExit();
	if (gPcm) linearFree(gPcm);
}

static int songLoad(void) {
	FILE* f = fopen(SAVE_PATH, "rb"); if (!f) return 0;
	static Song s; memset(&s, 0, sizeof(s));
	int got = (int)fread(&s, 1, sizeof(s), f); fclose(f);
	int ok = engSongValid(&s, got);   // older saves are shorter: engInit converts them
	if (ok) gSong = s;
	return ok;
}
// SESSIONS (the START menu): sdmc:/3ds/butter/sessions/01.bin .. 16.bin
static void sessPath(int slot, char* p) { snprintf(p, 64, "sdmc:/3ds/butter/sessions/%02d.bin", slot); }
int platSessRead(int slot, void* buf, int max) {
	int had = gUiHasLock; if (had) engUnlockUi();
	char p[64]; sessPath(slot, p); FILE* f = fopen(p, "rb"); int n = 0;
	if (f) { n = (int)fread(buf, 1, (size_t)max, f); fclose(f); }
	if (had) engLockUi();
	return n;
}
int platSessWrite(int slot, const void* buf, int len) {
	int had = gUiHasLock; if (had) engUnlockUi();
	mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/butter", 0777); mkdir("sdmc:/3ds/butter/sessions", 0777);
	char p[64], q[70]; sessPath(slot, p); snprintf(q, sizeof q, "%s.part", p);
	FILE* f = fopen(q, "wb"); int ok = 0;
	if (f) {
		ok = fwrite(buf, 1, (size_t)len, f) == (size_t)len; ok &= fclose(f) == 0;
		if (ok) { remove(p); ok = rename(q, p) == 0; } else remove(q);
	}
	if (had) engLockUi();
	return ok;
}
int platSessTitle(int slot, char* t) {
	int had = gUiHasLock; if (had) engUnlockUi();
	char p[64]; sessPath(slot, p); t[0] = 0; FILE* f = fopen(p, "rb"); int ok = 0;
	if (f) {
		u32 m = 0; ok = fread(&m, 4, 1, f) == 1;
		long at = (m == SONG_MAGIC || m == SONG_MAGIC_MOLC || m == SONG_MAGIC_MOLB || m == SONG_MAGIC_MOLA) ? (long)offsetof(Song, title) : m == SONG_MAGIC_MOL9 ? (long)offsetof(Song9, title) : -1;
		if (ok && at >= 0 && fseek(f, at, SEEK_SET) == 0 && fread(t, 1, 16, f) == 16) t[15] = 0; else t[0] = 0;
		fclose(f);
	}
	if (had) engLockUi();
	return ok;
}
int platSessDelete(int slot) {
	int had = gUiHasLock; if (had) engUnlockUi();
	char p[64]; sessPath(slot, p); int ok = remove(p) == 0;
	if (had) engLockUi();
	return ok;
}
int platTextInput(const char* hint, char* buf, int max) {   // the system keyboard (never hold gEngLock while waiting on user)
	int had = gUiHasLock; if (had) engUnlockUi();
	SwkbdState kb; char out[40];
	swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, max < 39 ? max : 39);
	swkbdSetHintText(&kb, hint); swkbdSetInitialText(&kb, buf);
	int ok = swkbdInputText(&kb, out, sizeof(out)) == SWKBD_BUTTON_CONFIRM;
	if (ok) snprintf(buf, (size_t)max + 1, "%s", out);
	if (had) engLockUi();
	return ok;
}
// SD WAVETABLES (sdmc:/3ds/butter/wavetables/*.wav) & WAV EXPORT (sdmc:/3ds/butter/exports/*.wav)
#define SD_WT_DIR  "sdmc:/3ds/butter/wavetables"
#define SD_EXP_DIR "sdmc:/3ds/butter/exports"
static char gSdWavs[64][32];
static int gSdWavN;
static int hasWavExt(const char* s) {
	size_t n = strlen(s);
	if (n < 5 || (s[0] == '.' && s[1] == '_')) return 0;
	const char* e = s + n - 4;
	return e[0] == '.' && (e[1] == 'w' || e[1] == 'W') && (e[2] == 'a' || e[2] == 'A') && (e[3] == 'v' || e[3] == 'V');
}
int platWavList(int idx, char* name32) {
	if (idx == 0) {
		int had = gUiHasLock; if (had) engUnlockUi();
		mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/butter", 0777); mkdir(SD_WT_DIR, 0777);
		gSdWavN = 0;
		DIR* d = opendir(SD_WT_DIR);
		if (d) {
			struct dirent* e;
			while ((e = readdir(d)) != NULL && gSdWavN < 64) {
				if (!hasWavExt(e->d_name)) continue;
				snprintf(gSdWavs[gSdWavN], 32, "%.31s", e->d_name);
				gSdWavN++;
			}
			closedir(d);
		}
		if (had) engLockUi();
	}
	if (idx < 0 || idx >= gSdWavN) { name32[0] = 0; return 0; }
	snprintf(name32, 32, "%s", gSdWavs[idx]);
	return 1;
}
int platWavRead(int idx, void* buf, int max) {
	if (idx < 0 || idx >= gSdWavN || !buf || max <= 0) return 0;
	int had = gUiHasLock; if (had) engUnlockUi();
	char p[128];
	snprintf(p, sizeof(p), "%s/%s", SD_WT_DIR, gSdWavs[idx]);
	FILE* f = fopen(p, "rb"); int n = 0;
	if (f) { n = (int)fread(buf, 1, (size_t)max, f); fclose(f); }
	if (had) engLockUi();
	return n;
}
static FILE* gExpFile;
static u8 gExpBuf[16384];
static int gExpPos;
static int expFlush(void) {
	if (!gExpFile || gExpPos <= 0) return 1;
	int ok = fwrite(gExpBuf, 1, (size_t)gExpPos, gExpFile) == (size_t)gExpPos;
	gExpPos = 0;
	return ok;
}
int platExportOpen(const char* name) {
	gExporting = 1;
	__sync_synchronize();
	int had = gUiHasLock; if (had) engUnlockUi();
	if (gExpFile) { fclose(gExpFile); gExpFile = NULL; }
	gExpPos = 0;
	mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/butter", 0777); mkdir(SD_EXP_DIR, 0777);
	char p[128];
	snprintf(p, sizeof(p), "%s/%.31s", SD_EXP_DIR, name);
	gExpFile = fopen(p, "wb");
	int ok = gExpFile != NULL;
	if (had) engLockUi();
	if (!ok) { gExporting = 0; __sync_synchronize(); }
	return ok;
}
int platExportWrite(const void* buf, int len) {
	if (!gExpFile || len <= 0) return 0;
	const u8* s = (const u8*)buf;
	while (len > 0) {
		int room = (int)sizeof(gExpBuf) - gExpPos;
		int take = len < room ? len : room;
		memcpy(gExpBuf + gExpPos, s, (size_t)take);
		gExpPos += take; s += take; len -= take;
		if (gExpPos >= (int)sizeof(gExpBuf)) {   // SD write: let the audio thread run meanwhile (as Open / Close do)
			int had = gUiHasLock; if (had) engUnlockUi();
			int ok = expFlush();
			if (had) engLockUi();
			if (!ok) return 0;
		}
	}
	return 1;
}
int platExportClose(void) {
	int had = gUiHasLock; if (had) engUnlockUi();
	int ok = 0;
	if (gExpFile) {
		ok = expFlush();
		ok &= fclose(gExpFile) == 0;
		gExpFile = NULL;
	}
	if (had) engLockUi();
	gExporting = 0;
	__sync_synchronize();
	return ok;
}
// SD LIBRARY: individual Sound Patches (.btp), Kits (.btk), Patterns (.btr), and EFX Chains (.bte)
static const char* const SD_LIB_DIRS[NLIB] = {
	"sdmc:/3ds/butter/patches",
	"sdmc:/3ds/butter/kits",
	"sdmc:/3ds/butter/patterns",
	"sdmc:/3ds/butter/efx"
};
static const char* const SD_LIB_EXTS[NLIB] = {".btp", ".btk", ".btr", ".bte"};
static char gSdLibFiles[64][32];
static char gSdLibNames[64][20];
static int  gSdLibTags[64];
static int  gSdLibN, gSdLibKind = -1;
static int hasExtCI(const char* s, const char* ext) {
	size_t n = strlen(s);
	if (n < 5 || (s[0] == '.' && s[1] == '_')) return 0;
	const char* e = s + n - 4;
	for (int i = 0; i < 4; i++) {
		char a = e[i], b = ext[i];
		if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
		if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
		if (a != b) return 0;
	}
	return 1;
}
int platLibList(int kind, int idx, char* name32, int* tagOut) {
	if (kind < 0 || kind >= NLIB) {
		if (name32) name32[0] = 0;
		return 0;
	}
	if (idx == 0) {
		int had = gUiHasLock; if (had) engUnlockUi();
		mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/butter", 0777); mkdir(SD_LIB_DIRS[kind], 0777);
		gSdLibN = 0; gSdLibKind = kind;
		DIR* d = opendir(SD_LIB_DIRS[kind]);
		if (d) {
			struct dirent* e;
			while ((e = readdir(d)) != NULL && gSdLibN < 64) {
				if (!hasExtCI(e->d_name, SD_LIB_EXTS[kind])) continue;
				char p[128];
				snprintf(p, sizeof(p), "%s/%.31s", SD_LIB_DIRS[kind], e->d_name);
				FILE* f = fopen(p, "rb");
				if (!f) continue;
				unsigned char hdr[24];
				int nr = (int)fread(hdr, 1, sizeof(hdr), f);
				fclose(f);
				char nm[16]; int tg = 0;
				if (!engLibPeek(kind, hdr, nr, nm, &tg)) continue;
				snprintf(gSdLibFiles[gSdLibN], 32, "%.31s", e->d_name);
				snprintf(gSdLibNames[gSdLibN], 20, "%.15s", nm[0] ? nm : e->d_name);
				gSdLibTags[gSdLibN] = tg;
				gSdLibN++;
			}
			closedir(d);
		}
		if (had) engLockUi();
	}
	if (kind != gSdLibKind || idx < 0 || idx >= gSdLibN) {
		if (name32) name32[0] = 0;
		return 0;
	}
	if (name32) snprintf(name32, 32, "%s", gSdLibNames[idx]);
	if (tagOut) *tagOut = gSdLibTags[idx];
	return 1;
}
int platLibRead(int kind, int idx, void* buf, int max) {
	if (kind < 0 || kind >= NLIB || kind != gSdLibKind || idx < 0 || idx >= gSdLibN || !buf || max <= 0) return 0;
	int had = gUiHasLock; if (had) engUnlockUi();
	char p[128];
	snprintf(p, sizeof(p), "%s/%s", SD_LIB_DIRS[kind], gSdLibFiles[idx]);
	FILE* f = fopen(p, "rb"); int n = 0;
	if (f) { n = (int)fread(buf, 1, (size_t)max, f); fclose(f); }
	if (had) engLockUi();
	return n;
}
int platLibWrite(int kind, const char* filename, const void* buf, int len) {
	if (kind < 0 || kind >= NLIB || !filename || !filename[0] || !buf || len <= 0) return 0;
	int had = gUiHasLock; if (had) engUnlockUi();
	mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/butter", 0777); mkdir(SD_LIB_DIRS[kind], 0777);
	char p[128], tmp[136];
	snprintf(p, sizeof(p), "%s/%.24s%s", SD_LIB_DIRS[kind], filename, SD_LIB_EXTS[kind]);
	snprintf(tmp, sizeof(tmp), "%s.part", p);
	FILE* f = fopen(tmp, "wb"); int ok = 0;
	if (f) {
		ok = fwrite(buf, 1, (size_t)len, f) == (size_t)len;
		fclose(f);
		if (ok) { remove(p); rename(tmp, p); }
		else remove(tmp);
	}
	if (had) engLockUi();
	return ok;
}
int platLibDelete(int kind, int idx) {
	if (kind < 0 || kind >= NLIB || kind != gSdLibKind || idx < 0 || idx >= gSdLibN) return 0;
	int had = gUiHasLock; if (had) engUnlockUi();
	char p[128];
	snprintf(p, sizeof(p), "%s/%s", SD_LIB_DIRS[kind], gSdLibFiles[idx]);
	int ok = remove(p) == 0;
	if (had) engLockUi();
	return ok;
}
static void songSave(void) {
	static Song snap;
	int had = gUiHasLock;
	if (!had) engLockUi();
	snap = gSong;
	if (!had) engUnlockUi();
	mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/butter", 0777);
	FILE* f = fopen(SAVE_PATH ".part", "wb"); if (!f) return;
	int ok = fwrite(&snap, 1, sizeof(snap), f) == sizeof(snap);
	ok &= fclose(f) == 0;
	if (ok) { remove(SAVE_PATH); rename(SAVE_PATH ".part", SAVE_PATH); } else remove(SAVE_PATH ".part");
}

// the 3DS framebuffers are 240 tall and stored column by column, bottom row first, BGR;
// 16x16 cache-tiled rotation keeps both row-major src and column-major fb inside Old 2DS's 16 KB L1 D-cache.
static void blit(gfxScreen_t scr, const u32* src, int w) {
	u8* fb = gfxGetFramebuffer(scr, GFX_LEFT, NULL, NULL);
	for (int by = 0; by < 240; by += 16) {
		for (int bx = 0; bx < w; bx += 16) {
			for (int y = by; y < by + 16; y++) {
				const u32* row = src + y * w + bx;
				u8* p = fb + bx * (240 * 3) + (239 - y) * 3;
				for (int x = 0; x < 16; x++) {
					u32 c = row[x];
					p[0] = (u8)c; p[1] = (u8)(c >> 8); p[2] = (u8)(c >> 16);
					p += 240 * 3;
				}
			}
		}
	}
}

static u32 gTop[TOPW * SCRH], gBot[BOTW * SCRH];

// ---- TAP: hit the console (shake sensor) or tap the mic; the hit's strength is the velocity
static int gTapCur = -1; static float gShakeE, gShakeT, gShakeCool; static u8* gMicBuf; static u32 gMicSize, gMicPos; static float gTapEnv, gTapHold; static accelVector gAccPrev;
static void tapSwitch(int want) {
	if (want == gTapCur) return;
	if (gTapCur == 1) HIDUSER_DisableAccelerometer();
	if (gTapCur == 2) { MICU_StopSampling(); micExit(); free(gMicBuf); gMicBuf = NULL; }
	gTapCur = want; gTapEnv = 0;
	if (want == 1) { HIDUSER_EnableAccelerometer(); hidAccelRead(&gAccPrev); }
	if (want == 2) {
		gMicBuf = (u8*)memalign(0x1000, 0x30000);
		if (!gMicBuf || R_FAILED(micInit(gMicBuf, 0x30000))) { free(gMicBuf); gMicBuf = NULL; gTapCur = 0; gTapSrc = 0; return; }
		gMicSize = micGetSampleDataSize(); gMicPos = 0;
		MICU_StartSampling(MICU_ENCODING_PCM16_SIGNED, MICU_SAMPLE_RATE_16360, 0, gMicSize, true);
	}
}
// ---- INPUT: the microphone (or a headset's mic on the jack) at the engine's rate, into engInput (INPUT, SAMPLE, EXT GATE)
static u8* gInBufM; static u32 gInSize, gInPos; static int gInOn;
static void inSwitch(int want) {
	if (want == gInOn) return;
	if (gInOn) { MICU_StopSampling(); micExit(); free(gInBufM); gInBufM = NULL; }
	gInOn = 0;
	if (!want) return;
	gInBufM = (u8*)memalign(0x1000, 0x30000);
	if (!gInBufM || R_FAILED(micInit(gInBufM, 0x30000))) { free(gInBufM); gInBufM = NULL; return; }
	gInSize = micGetSampleDataSize(); gInPos = 0; gInOn = 1;
	MICU_SetGain(0x40);
	MICU_StartSampling(MICU_ENCODING_PCM16_SIGNED, MICU_SAMPLE_RATE_32730, 0, gInSize, true);
}
static void inPoll(void) {
	if (!gInOn) return;
	u32 end = micGetLastSampleOffset(); static s16 tmp[2048]; int n = 0;
	while (gInPos != end) { tmp[n++] = *(s16*)(gInBufM + gInPos); gInPos = (gInPos + 2) % gInSize; if (n == 2048) { engInput(tmp, n); n = 0; } }
	if (n) engInput(tmp, n);
}
static void tapPoll(float dt) {
	int inWant = engInputOn(); if (inWant && gTapCur == 2) tapSwitch(0);   // the input has the mic: TAP by mic waits
	if (!inWant) inSwitch(0);
	tapSwitch(inWant && gTapSrc == 2 ? 0 : gTapSrc ? gTapSrc : (gMutate || gTiltMode) ? 1 : 0);   // MUTATE / TILT need the accel sensor
	if (inWant) { inSwitch(1); inPoll(); }
	if (gTapHold > 0) { gTapHold -= dt; }
	float sens = gTapSens;   // 0.25 .. 1
	if (gTapCur == 1) {   // the change in acceleration between frames: a knock spikes it
		accelVector a; hidAccelRead(&a);
		if (gTiltMode) { engLockUi(); uiTilt((float)a.x / 512.f, (float)a.y / 512.f); engUnlockUi(); }
		float d = (float)(abs(a.x - gAccPrev.x) + abs(a.y - gAccPrev.y) + abs(a.z - gAccPrev.z)); gAccPrev = a;
		float thr = 18.f + (1.f - sens) * 220.f;   // the more sensitive, the smaller the knock that counts
		// a knock is one spike; a shake keeps going: past ~0.3 s of it, MUTATE (and no hits while it lasts)
		gShakeE = gShakeE * 0.85f + d * 0.15f; if (gShakeCool > 0) gShakeCool -= dt;
		if (gMutate && gShakeE > thr * 0.8f) { gShakeT += dt; if (gShakeT > 0.3f && gShakeCool <= 0) { engLockUi(); uiShake(gShakeE / (thr * 4.f)); engUnlockUi(); gShakeCool = 1.2f; gTapHold = 0.4f; } }
		else gShakeT = 0;
		gTapEnv = gTapEnv * 0.9f + d * 0.1f;
		if (gTapSrc == 1 && gShakeT < 0.12f && d > thr && d > gTapEnv * 2.5f && gTapHold <= 0) { engLockUi(); uiTapHit(0.35f + (d - thr) / (thr * 3.f + 120.f)); engUnlockUi(); gTapHold = 0.09f; }
	} else if (gTapCur == 2 && gMicBuf) {   // the loudest sample since last frame, against a slow average
		u32 end = micGetLastSampleOffset(), pk = 0;
		while (gMicPos != end) { s16 v = *(s16*)(gMicBuf + gMicPos); u32 av = (u32)(v < 0 ? -v : v); if (av > pk) pk = av; gMicPos = (gMicPos + 2) % gMicSize; }
		float p = (float)pk, thr = 1500.f + (1.f - sens) * 14000.f;
		if (p > thr && p > gTapEnv * 3.f && gTapHold <= 0) { engLockUi(); uiTapHit(0.3f + p / 32767.f); engUnlockUi(); gTapHold = 0.09f; }
		gTapEnv = gTapEnv * 0.95f + p * 0.05f;
	}
}

int main(void) {
	vfpRunFast();   // the UI thread runs the engine too (auditions, exports): the same float mode
	gfxInitDefault();
	gfxSetDoubleBuffering(GFX_TOP, true); gfxSetDoubleBuffering(GFX_BOTTOM, true);
	osSetSpeedupEnable(true);   // New 3DS / New 2DS: the faster clock (the Old 2DS just runs as is)
	{   // renamed from Molasses: move the old SD folder (song, sessions, wavetables) over once
		struct stat st;
		if (stat("sdmc:/3ds/butter", &st) != 0 && stat("sdmc:/3ds/molasses", &st) == 0) rename("sdmc:/3ds/molasses", "sdmc:/3ds/butter");
	}
	songLoad();
	engInit(DSPRATE);
	uiInit();
	linkInit(); midiInit();
	gCanQuit = 1;   // START opens the menu (QUIT lives there)
	gTapAvail = 1; gUiLatency = (float)(NBUF * BUFN) / DSPRATE + 0.008f;
	gAudioOK = audioInit();
	if (!gAudioOK) uiNotice("NO SOUND: NEEDS /3DS/DSPFIRM.CDC", "OPEN SYRUP ONCE, OR RUN DSP1");
	bool isNew = false; APT_CheckNew3DS(&isNew);
	int frameN = 0;   // Old 2DS / 3DS: the screens redraw at 30 fps so the audio keeps its headroom
	u64 last = osGetTime(), lastChange = 0; int dirty = 0;
	while (aptMainLoop()) {
		hidScanInput();
		u32 kd = hidKeysDown(), kh = hidKeysHeld(), ku = hidKeysUp();
		if (((kh & KEY_SELECT) && (kd & KEY_START)) || gQuit) break;   // SELECT + START, or QUIT in the menu (HOME works too)
		UiIn in; memset(&in, 0, sizeof(in));
		in.down = kd; in.held = kh; in.up = ku;
		if (kh & KEY_TOUCH) { touchPosition tp; hidTouchRead(&tp); in.touch = 1; in.tx = tp.px; in.ty = tp.py; }
		circlePosition cp; hidCircleRead(&cp); in.cx = cp.dx / 156.f; in.cy = cp.dy / 156.f;
		circlePosition cs; hidCstickRead(&cs); in.sx = cs.dx / 156.f; in.sy = cs.dy / 156.f;
		in.cx = in.cx > 1 ? 1 : in.cx < -1 ? -1 : in.cx;
		in.cy = in.cy > 1 ? 1 : in.cy < -1 ? -1 : in.cy;
		in.sx = in.sx > 1 ? 1 : in.sx < -1 ? -1 : in.sx;
		in.sy = in.sy > 1 ? 1 : in.sy < -1 ? -1 : in.sy;
		u64 now = osGetTime(); in.dt = (float)(now - last) / 1000.f; if (in.dt > 0.1f) in.dt = 0.1f; last = now;
		engLockUi();   // UI song edits only; blocking SD/keyboard/Link/Mic I/O runs unlocked so audThread never stalls
		if (uiUpdate(&in)) { dirty = 1; lastChange = now; }
		engUnlockUi();
		linkTick(in.dt); midiTick();
		tapPoll(in.dt);
		if (dirty && now - lastChange > 2500 && !(kh & KEY_TOUCH)) { songSave(); dirty = 0; }   // saves a moment after you stop editing
		if (isNew || (frameN++ & 1) == 0) {
			uiDraw(gTop, gBot);
			blit(GFX_TOP, gTop, TOPW); blit(GFX_BOTTOM, gBot, BOTW);
			gfxFlushBuffers(); gfxSwapBuffers();
		}
		gspWaitForVBlank();
	}
	tapSwitch(0); inSwitch(0);
	linkExit(); midiExit();
	if (dirty) songSave();
	if (gAudioOK) audioExit();
	gfxExit();
	return 0;
}
