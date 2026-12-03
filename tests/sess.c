// SESSIONS and the session menu: SELECT > PROJECT opens it, SAVE AS a slot, change things, LOAD it back, RENAME, NEW, DELETE.
// The platform's storage is faked here (in memory).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/ui.h"
static unsigned char store[NSESS + 1][sizeof(Song)]; static int storeLen[NSESS + 1];
int platSessRead(int slot, void* buf, int max) { int n = storeLen[slot] < max ? storeLen[slot] : max; memcpy(buf, store[slot], (size_t)n); return n; }
int platSessWrite(int slot, const void* buf, int len) { memcpy(store[slot], buf, (size_t)len); storeLen[slot] = len; return 1; }
int platSessTitle(int slot, char* t) { if (!storeLen[slot]) return 0; memcpy(t, ((Song*)store[slot])->title, 16); return 1; }
int platSessDelete(int slot) { storeLen[slot] = 0; return 1; }
static char gNextInput[24] = "acid jam";
int platTextInput(const char* hint, char* buf, int max) { (void)hint; snprintf(buf, (size_t)max + 1, "%s", gNextInput); return 1; }
// Mock SD Library store (patches, kits, patterns, efx chains)
typedef struct { char file[32]; unsigned char data[20480]; int len; } FakeLib;
static FakeLib gFakeLib[NLIB][16];
static int gFakeLibN[NLIB];
int platLibList(int kind, int idx, char* name32, int* tagOut) {
	if (kind < 0 || kind >= NLIB || idx < 0 || idx >= gFakeLibN[kind]) {
		if (name32) name32[0] = 0;
		return 0;
	}
	char nm[16]; int tg = 0;
	if (!engLibPeek(kind, gFakeLib[kind][idx].data, gFakeLib[kind][idx].len, nm, &tg)) return 0;
	if (name32) snprintf(name32, 32, "%s", nm);
	if (tagOut) *tagOut = tg;
	return 1;
}
int platLibRead(int kind, int idx, void* buf, int max) {
	if (kind < 0 || kind >= NLIB || idx < 0 || idx >= gFakeLibN[kind]) return 0;
	int n = gFakeLib[kind][idx].len;
	if (n > max) n = max;
	memcpy(buf, gFakeLib[kind][idx].data, (size_t)n);
	return n;
}
int platLibWrite(int kind, const char* filename, const void* buf, int len) {
	if (kind < 0 || kind >= NLIB || len <= 0 || len > 20480) return 0;
	int slot = -1;
	for (int i = 0; i < gFakeLibN[kind]; i++) if (!strcmp(gFakeLib[kind][i].file, filename)) { slot = i; break; }
	if (slot < 0) {
		if (gFakeLibN[kind] >= 16) return 0;
		slot = gFakeLibN[kind]++;
	}
	snprintf(gFakeLib[kind][slot].file, 32, "%s", filename);
	memcpy(gFakeLib[kind][slot].data, buf, (size_t)len);
	gFakeLib[kind][slot].len = len;
	return 1;
}
int platLibDelete(int kind, int idx) {
	if (kind < 0 || kind >= NLIB || idx < 0 || idx >= gFakeLibN[kind]) return 0;
	for (int i = idx; i + 1 < gFakeLibN[kind]; i++) gFakeLib[kind][i] = gFakeLib[kind][i + 1];
	gFakeLibN[kind]--;
	return 1;
}
static unsigned char fakeWav0[44 + 16 + 2048 * 8 * 2]; static int fakeWav0Len;
static unsigned char fakeWav1[44 + 256 * 4 * 2 * 4]; static int fakeWav1Len;
static unsigned char expBuf[1 << 20]; static int expLen, expOpen, expClosed; static char expName[64];
static void put16(unsigned char* p, unsigned v) { p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)((v >> 8) & 255); }
static void put32(unsigned char* p, u32 v) { p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)((v >> 8) & 255); p[2] = (unsigned char)((v >> 16) & 255); p[3] = (unsigned char)((v >> 24) & 255); }
static void buildFakeWavs(void) {
	// File 0: JUNK chunk + 16-bit mono PCM (8 cycles x 2048 samples, harmonics 1..8)
	unsigned char* p = fakeWav0;
	u32 dsz = 2048u * 8u * 2u;
	memcpy(p, "RIFF", 4); put32(p + 4, 4u + 16u + 24u + 8u + dsz); memcpy(p + 8, "WAVE", 4);
	memcpy(p + 12, "JUNK", 4); put32(p + 16, 8u); memset(p + 20, 0, 8);
	memcpy(p + 28, "fmt ", 4); put32(p + 32, 16u); put16(p + 36, 1u); put16(p + 38, 1u); put32(p + 40, 44100u); put32(p + 44, 88200u); put16(p + 48, 2u); put16(p + 50, 16u);
	memcpy(p + 52, "data", 4); put32(p + 56, dsz);
	for (int c = 0; c < 8; c++) for (int i = 0; i < 2048; i++) {
		short s = (short)(24000.f * sinf(6.2831853f * (float)(c + 1) * (float)i / 2048.f));
		put16(p + 60 + (c * 2048 + i) * 2, (unsigned)(unsigned short)s);
	}
	fakeWav0Len = 60 + (int)dsz;
	// File 1: 32-bit IEEE float stereo (4 cycles x 256 samples)
	p = fakeWav1; dsz = 256u * 4u * 2u * 4u;
	memcpy(p, "RIFF", 4); put32(p + 4, 36u + dsz); memcpy(p + 8, "WAVE", 4);
	memcpy(p + 12, "fmt ", 4); put32(p + 16, 16u); put16(p + 20, 3u); put16(p + 22, 2u); put32(p + 24, 48000u); put32(p + 28, 384000u); put16(p + 32, 8u); put16(p + 34, 32u);
	memcpy(p + 36, "data", 4); put32(p + 40, dsz);
	for (int c = 0; c < 4; c++) for (int i = 0; i < 256; i++) {
		union { float f; u32 u; } v;
		v.f = 0.8f * sinf(6.2831853f * (float)(c + 1) * (float)i / 256.f);
		int off = 44 + (c * 256 + i) * 8;
		put32(p + off, v.u); put32(p + off + 4, v.u);
	}
	fakeWav1Len = 44 + (int)dsz;
}
int platWavList(int idx, char* name32) {
	if (idx == 0) { snprintf(name32, 32, "SERUM_16.WAV"); return 1; }
	if (idx == 1) { snprintf(name32, 32, "FLOAT_32.WAV"); return 1; }
	name32[0] = 0; return 0;
}
int platWavRead(int idx, void* buf, int max) {
	const unsigned char* s = idx == 0 ? fakeWav0 : idx == 1 ? fakeWav1 : 0;
	int n = idx == 0 ? fakeWav0Len : idx == 1 ? fakeWav1Len : 0;
	if (!s || n <= 0) return 0;
	if (n > max) n = max;
	memcpy(buf, s, (size_t)n); return n;
}
int platExportOpen(const char* name) { snprintf(expName, sizeof(expName), "%s", name); expLen = 0; expOpen = 1; expClosed = 0; return 1; }
int platExportWrite(const void* buf, int len) {
	if (!expOpen || expLen + len > (int)sizeof(expBuf)) return 0;
	memcpy(expBuf + expLen, buf, (size_t)len); expLen += len; return 1;
}
int platExportClose(void) { expOpen = 0; expClosed = 1; return 1; }
static UiIn in; static float L[4096], R[4096];
static void step(int n) { for (int i = 0; i < n; i++) { in.dt = 1.f / 60; if (in.down) in.held |= in.down; uiUpdate(&in); engRenderF(L, R, 545); in.held &= ~in.down; in.down = 0; } }
static void tap(int x, int y) { in.touch = 1; in.tx = x; in.ty = y; step(2); in.touch = 0; step(1); }
static void press(u32 k) { in.down = k; step(1); in.up = k; step(1); in.up = 0; }
static void openMenu(void) { press(K_SELECT); tap(160, 68 + 5 * 21); }   // SELECT > PROJECT
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
#define ITEM(i) 140, 34 + (i) * 24 + 10   // a main-menu button
#define UPB 296, 60
#define OKB 296, 120
#define DNB 296, 180
static void slotPick(int k) {   // on a slot list: the side arrows to slot k, then OK (the list opens on the session's slot)
	int at = gSong.slot ? gSong.slot - 1 : 0, d = (k - 1) - at;
	for (int i = 0; i < (d < 0 ? -d : d); i++) tap(296, d < 0 ? 60 : 180);   // the side UP / DOWN arrows
	tap(OKB);
}
#define SLOT(k) k
int main(void) {
	gSong.magic = 0; engInit(32728); uiInit();
	openMenu();   // SELECT opens the browser; PROJECT is the session menu
	tap(ITEM(5)); check(!strcmp(gSong.title, "ACID JAM"), "RENAME (keyboard, upper case)");
	tap(ITEM(3)); slotPick(3); check(storeLen[3] == (int)sizeof(Song) && gSong.slot == 3, "SAVE AS slot 3");
	float bpm = engBpm(); gSong.pat[0].s[0][5].on ^= 1; gSong.m[M_BPM] = 0.9f; Song keep = gSong;
	openMenu(); tap(ITEM(2)); check(!memcmp(store[3], &gSong, sizeof(Song)), "SAVE (to its slot again)");
	openMenu(); tap(ITEM(1)); check(gSong.slot == 3, "NEW asks first"); tap(ITEM(1));
	check(gSong.slot == 0 && !gSong.title[0] && gSong.magic == SONG_MAGIC, "NEW SESSION (on the second tap)");
	openMenu(); tap(ITEM(4)); slotPick(3);
	check(!memcmp(&gSong, &keep, sizeof(Song)) && gSong.slot == 3, "LOAD it back, exactly");
	(void)bpm;
	openMenu(); tap(ITEM(3)); slotPick(9); openMenu(); tap(ITEM(4)); slotPick(12); check(gSong.slot == 9 && storeLen[9], "SAVE AS slot 9; LOAD an empty slot: nothing");
	press(K_B);   // back to the main menu
	tap(ITEM(6)); slotPick(9); check(storeLen[9] != 0, "DELETE asks first"); slotPick(9); check(storeLen[9] == 0, "DELETE");
	press(K_B); press(K_B); press(K_X); check(gPlaying, "closed: X plays");
	// the side arrows on the main menu: DOWN twice and OK = SAVE (to its slot); holding DOWN repeats
	openMenu(); tap(DNB); tap(DNB); storeLen[3] = 0; int sl = gSong.slot; tap(OKB); check(storeLen[sl] != 0 || sl == 0, "side DOWN DOWN OK = SAVE");
	press(K_B); press(K_B); openMenu(); in.touch = 1; in.tx = 296; in.ty = 180; step(60); in.touch = 0; step(1); press(K_B);
	// an older song in a slot loads converted
	static Song8 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL8; for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP8; k++) o.p[t][k] = 0.4f; o.p[t][P_LEN] = 15.f / 127; }
	memcpy(store[5], &o, sizeof o); storeLen[5] = (int)sizeof o;
	openMenu(); tap(ITEM(4)); slotPick(5); check(gSong.magic == SONG_MAGIC && gSong.slot == 5 && engTrackLen(0) == 16, "an older session loads (converted)");
	// SD .wav wavetable picker (16-bit PCM with JUNK chunk + 32-bit float stereo)
	buildFakeWavs();
	press(K_SELECT); tap(160, 68 + 7 * 21);   // SELECT > WAV EXPORT & SD TABLES
	tap(ITEM(4));                              // SD .WAV > USER 1
	tap(OKB);                                  // pick SERUM_16.WAV (item 0)
	int z0 = 0, z15 = 0;
	for (int i = 1; i < TLEN; i++) {
		if (gTables[NTAB9][0][i - 1] < 0 && gTables[NTAB9][0][i] >= 0) z0++;
		if (gTables[NTAB9][15][i - 1] < 0 && gTables[NTAB9][15][i] >= 0) z15++;
	}
	int fltOk = engUserTableFromWav(1, fakeWav1, fakeWav1Len);
	int zf15 = 0;
	for (int i = 1; i < TLEN; i++) if (gTables[NTAB9 + 1][15][i - 1] < 0 && gTables[NTAB9 + 1][15][i] >= 0) zf15++;
	printf("  SD .wav: PCM16 z0=%d z15=%d, FLT32 ok=%d z15=%d\n", z0, z15, fltOk, zf15);
	check(z0 <= 1 && z15 >= 7 && fltOk && zf15 >= 3, "SD .wav picker (PCM16 + JUNK & IEEE float32 stereo)");
	// Internal resample of live output into USER 3
	engSongDefault(&gSong); engSongFix(); snprintf(gSong.title, 16, "ACID JAM");
	engTransport(0); engAudition(0, 1.f);
	for (int k = 0; k < 10; k++) engRenderF(L, R, 4096);
	int rsmOk = engResampleUserTable(2);
	int rsmNz = 0;
	for (int f = 0; f < TFR; f++) for (int i = 0; i < TLEN; i++) if (gSong.utab[2][f][i]) rsmNz++;
	check(rsmOk && rsmNz > 1000, "internal resample live output > USER 3");
	// WAV Export: 2-bar stereo mix & track stem via UI
	press(K_SELECT); tap(160, 68 + 7 * 21);   // SELECT > WAV EXPORT & SD TABLES
	tap(ITEM(0));                              // EXPORT MIX (2 BARS)
	int wavHdrOk = expClosed && expLen > 44 && !memcmp(expBuf, "RIFF", 4) && !memcmp(expBuf + 8, "WAVE", 4) && !memcmp(expBuf + 36, "data", 4);
	u32 dataSz = (u32)expBuf[40] | ((u32)expBuf[41] << 8) | ((u32)expBuf[42] << 16) | ((u32)expBuf[43] << 24);
	int expPeak = 0;
	for (int i = 44; i + 1 < expLen; i += 2) {
		short s = (short)((unsigned short)expBuf[i] | ((unsigned short)expBuf[i + 1] << 8));
		int a = s < 0 ? -s : s;
		if (a > expPeak) expPeak = a;
	}
	printf("  WAV export mix: %s, bytes=%d (data=%u), peak=%d\n", expName, expLen, dataSz, expPeak);
	check(wavHdrOk && expLen == (int)(44u + dataSz) && expPeak > 1000 && !strcmp(expName, "ACID_JAM_2B.WAV"), "WAV export 2-bar mix (valid RIFF/WAVE + audio)");
	press(K_SELECT); tap(160, 68 + 7 * 21);
	tap(ITEM(2));                              // EXPORT TRACK STEM (2B)
	check(expClosed && expLen > 44 && !strcmp(expName, "ACID_JAM_T1.WAV"), "WAV export track stem");
	// SD Library: Tagged Patch, Kit, Pattern, EFX Chain save/filter/load/delete + invalid guard
	engSongDefault(&gSong); engSongFix();
	// 1. Tagged Patch: save Track 0 as BASS ("SUB_BASS") and KICK ("BIG_KICK"), filter by BASS, load back preserving LEN & PATVOL
	gSong.p[0][P_TUNE] = 0.22f; gSong.p[0][P_FM] = 0.77f; gSong.dtype[0] = 1.f; snprintf(gSong.name[0], 8, "SUB808");
	snprintf(gNextInput, sizeof(gNextInput), "sub bass");
	press(K_SELECT); tap(160, 68 + 6 * 21);    // SELECT > SD LIBRARY (index 6)
	tap(130, 222);                             // SAVE T1 PATCH -> opens MN_LIBTAG
	tap(8 + 20, 32 + 2 * 42 + 18);             // pick BASS (index 4: row 2, col 0)
	check(gFakeLibN[LIB_PATCH] == 1, "SD Library: save tagged BASS patch");
	gSong.p[0][P_TUNE] = 0.81f; gSong.p[0][P_FM] = 0.11f; snprintf(gSong.name[0], 8, "THUMP");
	snprintf(gNextInput, sizeof(gNextInput), "big kick");
	tap(130, 222);                             // SAVE T1 PATCH
	tap(8 + 20, 32 + 0 * 42 + 18);             // pick KICK (index 0: row 0, col 0)
	check(gFakeLibN[LIB_PATCH] == 2, "SD Library: save tagged KICK patch");
	// Alter Track 0 sound + set custom P_LEN (32 steps) & P_PATVOL (50%) before loading BASS patch
	gSong.p[0][P_TUNE] = 0.95f; gSong.p[0][P_FM] = 0.05f; gSong.dtype[0] = 0.f; snprintf(gSong.name[0], 8, "OTHER");
	gSong.p[0][P_LEN] = 31.f / 127.f; engSetPatVol(0, 0.375f);
	tap(8 + 5 * 29 + 14, 32);                  // filter tag pill j=5 (BAS = PTAG_BASS)
	tap(OKB);                                  // load filtered item 0 ("SUB BASS")
	check(fabsf(gSong.p[0][P_TUNE] - 0.22f) < 0.01f && fabsf(gSong.p[0][P_FM] - 0.77f) < 0.01f && !strcmp(gSong.name[0], "SUB808") && engTrackLen(0) == 32 && fabsf(engPatVol(0) - 0.5f) < 0.01f, "SD Library: tag filter & load patch preserves LEN + PATVOL");
	// 2. Kit: save full 8-track kit, scramble sounds + change PATVOL/LEN, load back
	gSong.p[3][P_COLOR] = 0.91f; snprintf(gSong.name[3], 8, "CRISP");
	snprintf(gNextInput, sizeof(gNextInput), "my kit");
	press(K_SELECT); tap(160, 68 + 6 * 21);    // SD LIBRARY
	tap(8 + 1 * 66 + 32, 12);                  // KIT tab
	tap(130, 222);                             // SAVE KIT
	gSong.p[3][P_COLOR] = 0.12f; snprintf(gSong.name[3], 8, "FLAT");
	gSong.p[3][P_LEN] = 7.f / 127.f; engSetPatVol(3, 0.5f);
	tap(OKB);                                  // LOAD KIT
	check(gFakeLibN[LIB_KIT] == 1 && fabsf(gSong.p[3][P_COLOR] - 0.91f) < 0.01f && !strcmp(gSong.name[3], "CRISP") && engTrackLen(3) == 8 && fabsf(engPatVol(3) - 0.5f / 0.75f) < 0.02f, "SD Library: save & load full 8-track KIT preserving LEN + PATVOL");
	// 3. Pattern: save Pattern 0 (steps + P-lock + patMute + patVol), load onto Pattern 2
	gSong.curPat = 0; gSong.patMute[0] = 0x04; engSetPatVol(0, 0.6f);
	gSong.pat[0].s[1][7].on = 1; gSong.pat[0].s[1][7].vel = 123; engLockSet(0, 1, 7, P_TUNE, 0.88f);
	snprintf(gNextInput, sizeof(gNextInput), "funk pat");
	press(K_SELECT); tap(160, 68 + 6 * 21);    // SD LIBRARY
	tap(8 + 2 * 66 + 32, 12);                  // PAT tab
	tap(130, 222);                             // SAVE P1 PAT
	gSong.curPat = 2; gSong.pat[2].s[1][7].on = 0; gSong.patMute[2] = 0; engLockClear(2, 1, -1, -1);
	tap(OKB);                                  // LOAD into P3
	Lock* lk2 = engLockFind(2, 1, 7, P_TUNE);
	check(gFakeLibN[LIB_PAT] == 1 && gSong.pat[2].s[1][7].on && gSong.pat[2].s[1][7].vel == 123 && lk2 && lk2->val > 220 && gSong.patMute[2] == 0x04 && fabsf(engPatVol(2) - 0.6f / 0.75f) < 0.02f, "SD Library: save & load PATTERN (steps, locks, mute, patVol)");
	// 4. EFX Chain: save inserts/routing/color/sends/SC, change BPM + scramble FX, load back preserving BPM
	engSetBpm(128);
	gSong.fx[FX_E1T] = 11.f / (NEFX - 1); gSong.opt[OPT_EFXRT] = EFXRT_SER; gSong.opt[OPT_RVLC] = 65; gSong.m[M_VERB] = 0.72f; gSong.p[2][P_SCDUCK] = 0.25f;
	snprintf(gNextInput, sizeof(gNextInput), "dub chain");
	press(K_SELECT); tap(160, 68 + 6 * 21);    // SD LIBRARY
	tap(8 + 3 * 66 + 32, 12);                  // EFX tab
	tap(130, 222);                             // SAVE EFX
	engSetBpm(140); gSong.fx[FX_E1T] = 0.f; gSong.opt[OPT_EFXRT] = EFXRT_PAR; gSong.opt[OPT_RVLC] = 0; gSong.m[M_VERB] = 0.f; gSong.p[2][P_SCDUCK] = 1.f;
	tap(OKB);                                  // LOAD EFX
	check(gFakeLibN[LIB_EFX] == 1 && fabsf(engBpm() - 140.f) < 0.5f && gSong.opt[OPT_EFXRT] == EFXRT_SER && gSong.opt[OPT_RVLC] == 65 && fabsf(gSong.m[M_VERB] - 0.72f) < 0.01f && fabsf(gSong.p[2][P_SCDUCK] - 0.25f) < 0.01f, "SD Library: save & load EFX chain preserving BPM");
	// 5. Delete 2-tap confirm & invalid buffer guard
	press(K_SELECT); tap(160, 68 + 6 * 21);    // SD LIBRARY (still on EFX tab)
	tap(236, 222); check(gFakeLibN[LIB_EFX] == 1, "SD Library: DEL asks first");
	tap(236, 222); check(gFakeLibN[LIB_EFX] == 0, "SD Library: DEL removes on 2nd tap");
	unsigned char junk[64]; memset(junk, 0xAB, sizeof(junk));
	check(!engLibApply(LIB_PATCH, 0, junk, sizeof(junk)) && !engLibApply(LIB_KIT, 0, junk, sizeof(junk)) && !engLibApply(LIB_PAT, 0, junk, sizeof(junk)) && !engLibApply(LIB_EFX, 0, junk, sizeof(junk)), "SD Library: rejects invalid files cleanly");
	// Built-in Demo Session ("DUB BUTTER") from LOAD menu
	press(K_B);                                // close SD LIBRARY menu first
	openMenu(); tap(ITEM(4));                  // LOAD A SESSION
	tap(180, 226);                             // tap "DEMO: DUB BUTTER (X)" button
	float demoPk = 0.f; int demoClip = 0;
	engTransport(1);
	for (int k = 0; k < 20; k++) {
		engRenderF(L, R, 2048);
		for (int i = 0; i < 2048; i++) {
			float a = fabsf(L[i]) > fabsf(R[i]) ? fabsf(L[i]) : fabsf(R[i]);
			if (a > demoPk) demoPk = a;
			if (a >= 0.999f) demoClip++;
		}
	}
	engTransport(0);
	check(!strcmp(gSong.title, "DUB BUTTER") && gSong.songOn && gSong.chainN == 7 && demoPk > 0.15f && demoClip == 0, "Built-in DEMO session (DUB BUTTER) loads & renders cleanly");
	return fails != 0;
}
