// Molasses on the 3DS / 2DS: the shared engine streams into one stereo DSP channel at the DSP's own rate; the UI is
// drawn into plain buffers and copied to the (rotated) framebuffers. The song saves to sdmc:/3ds/molasses/song.bin.
#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "../../src/engine.h"
#include "../../src/ui.h"
#include "link.h"

#define DSPRATE 32728.f
#define NBUF 3
#define BUFN 256                 // frames per wave buffer (~7.8 ms): ~23 ms of audio in flight
#define SAVE_PATH "sdmc:/3ds/molasses/song.bin"

static ndspWaveBuf gWb[NBUF];
static s16* gPcm;
static LightEvent gAudEv;
static volatile int gAudRun = 1;
static Thread gAudThr;
static int gAudioOK;

static void audCb(void* d) { (void)d; LightEvent_Signal(&gAudEv); }
static void audThread(void* a) {
	(void)a;
	while (gAudRun) {
		for (int i = 0; i < NBUF; i++) if (gWb[i].status == NDSP_WBUF_DONE) {
			engRender(gWb[i].data_pcm16, BUFN);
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
	LightEvent_Init(&gAudEv, RESET_ONESHOT);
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
	int ok = (s.magic == SONG_MAGIC && got == (int)sizeof(s)) || ((s.magic == SONG_MAGIC_OLD || s.magic == SONG_MAGIC_MOL3) && got >= SONG_SIZE_MOL3) || (s.magic == SONG_MAGIC_MOL4 && got >= SONG_SIZE_MOL4);   // older saves are shorter: engInit converts them
	if (ok) gSong = s;
	return ok;
}
static void songSave(void) {
	mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/molasses", 0777);
	FILE* f = fopen(SAVE_PATH ".part", "wb"); if (!f) return;
	int ok = fwrite(&gSong, 1, sizeof(gSong), f) == sizeof(gSong); fclose(f);
	if (ok) { remove(SAVE_PATH); rename(SAVE_PATH ".part", SAVE_PATH); } else remove(SAVE_PATH ".part");
}

// the 3DS framebuffers are 240 tall and stored column by column, bottom row first, BGR
static void blit(gfxScreen_t scr, const u32* src, int w) {
	u8* fb = gfxGetFramebuffer(scr, GFX_LEFT, NULL, NULL);
	for (int x = 0; x < w; x++) {
		u8* col = fb + x * 240 * 3;
		for (int y = 0; y < 240; y++) { u32 c = src[y * w + x]; u8* p = col + (239 - y) * 3; p[0] = (u8)c; p[1] = (u8)(c >> 8); p[2] = (u8)(c >> 16); }
	}
}

static u32 gTop[TOPW * SCRH], gBot[BOTW * SCRH];

int main(void) {
	gfxInitDefault();
	gfxSetDoubleBuffering(GFX_TOP, true); gfxSetDoubleBuffering(GFX_BOTTOM, true);
	osSetSpeedupEnable(true);   // New 3DS / New 2DS: the faster clock (the Old 2DS just runs as is)
	songLoad();
	engInit(DSPRATE);
	uiInit();
	linkInit();
	gAudioOK = audioInit();
	if (!gAudioOK) uiNotice("NO SOUND: NEEDS /3DS/DSPFIRM.CDC", "OPEN SYRUP ONCE, OR RUN DSP1");
	bool isNew = false; APT_CheckNew3DS(&isNew);
	int frameN = 0;   // Old 2DS / 3DS: the screens redraw at 30 fps so the audio keeps its headroom
	u64 last = osGetTime(), lastChange = 0; int dirty = 0;
	while (aptMainLoop()) {
		hidScanInput();
		u32 kd = hidKeysDown(), kh = hidKeysHeld(), ku = hidKeysUp();
		if ((kh & KEY_SELECT) && (kd & KEY_START)) break;   // SELECT + START: quit (HOME works too)
		UiIn in; memset(&in, 0, sizeof(in));
		in.down = kd; in.held = kh; in.up = ku;
		if (kh & KEY_TOUCH) { touchPosition tp; hidTouchRead(&tp); in.touch = 1; in.tx = tp.px; in.ty = tp.py; }
		circlePosition cp; hidCircleRead(&cp); in.cx = cp.dx / 156.f; in.cy = cp.dy / 156.f;
		circlePosition cs; hidCstickRead(&cs); in.sx = cs.dx / 156.f; in.sy = cs.dy / 156.f;
		in.cx = in.cx > 1 ? 1 : in.cx < -1 ? -1 : in.cx;
		in.cy = in.cy > 1 ? 1 : in.cy < -1 ? -1 : in.cy;
		u64 now = osGetTime(); in.dt = (float)(now - last) / 1000.f; if (in.dt > 0.1f) in.dt = 0.1f; last = now;
		if (uiUpdate(&in)) { dirty = 1; lastChange = now; }
		linkTick(in.dt);
		if (dirty && now - lastChange > 2500 && !(kh & KEY_TOUCH)) { songSave(); dirty = 0; }   // saves a moment after you stop editing
		if (isNew || (frameN++ & 1) == 0) {
			uiDraw(gTop, gBot);
			blit(GFX_TOP, gTop, TOPW); blit(GFX_BOTTOM, gBot, BOTW);
			gfxFlushBuffers(); gfxSwapBuffers();
		}
		gspWaitForVBlank();
	}
	linkExit();
	if (dirty) songSave();
	if (gAudioOK) audioExit();
	gfxExit();
	return 0;
}
