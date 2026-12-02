// renders the screens to PPM for checking the layout: shots <name> <scenario>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/ui.h"
static u32 top[TOPW * SCRH], bot[BOTW * SCRH];
static void save(const char* fn) {
	FILE* f = fopen(fn, "wb"); int W = TOPW, H = SCRH * 2 + 8; fprintf(f, "P6 %d %d 255\n", W, H);
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { u32 c = 0;
		if (y < SCRH) c = top[y * TOPW + x]; else if (y >= SCRH + 8) { int bx = x - 40; if (bx >= 0 && bx < BOTW) c = bot[(y - SCRH - 8) * BOTW + bx]; }
		unsigned char p[3] = {c >> 16, c >> 8, c}; fwrite(p, 1, 3, f); }
	fclose(f);
}
static UiIn in;
static void step(int frames) { static float l[2048], r[2048]; for (int i = 0; i < frames; i++) { in.dt = 1.f / 60; if (in.down) in.held |= in.down; uiUpdate(&in); engRenderF(l, r, 545); in.held &= ~in.down; in.down = 0; in.up = 0; } }
static void press(u32 k) { in.down = k; step(1); in.up = k; step(1); }
static void tap(int x, int y, int hold) { in.touch = 1; in.tx = x; in.ty = y; step(hold); in.touch = 0; step(1); }
static void drag(int x, int y0, int y1) { in.touch = 1; in.tx = x; in.ty = y0; step(1); for (int k = 1; k <= 10; k++) { in.ty = y0 + (y1 - y0) * k / 10; step(1); } in.touch = 0; step(1); }
#define TAB(t) tap((t) * 40 + 20, 8, 2)
static void sub(int k, int n) { (void)n; tap(26 + k * 54 + 27, 32, 2); }   // the first five pills
#define DIAL(j) ((j) * 80 + 40)
#define CELL(i) 39 + ((i) % 8) * 35 + 17, 137 + ((i) / 8) * 52 + 24
static void browse(int i) { press(K_SELECT); tap(160, 68 + i * 21, 2); step(5); }
int main(int argc, char** argv) { (void)argc;
	engInit(32728); uiInit(); const char* sc = argv[2];
	press(K_START); step(40);   // START plays
	if (!strcmp(sc, "snd")) { TAB(2); drag(DIAL(0), 90, 70); step(10); drag(DIAL(1), 90, 80); }
	if (!strcmp(sc, "snd2")) { TAB(2); for (int k = 0; k < 4; k++) drag(DIAL(0), 90, 40); step(10); sub(1, 10); }
	if (!strcmp(sc, "cfg")) { TAB(0); drag(DIAL(0), 90, 60); }
	if (!strcmp(sc, "osc")) { TAB(1); sub(2, 7); drag(DIAL(0), 90, 60); drag(DIAL(1), 90, 70); }
	if (!strcmp(sc, "flt")) { TAB(3); drag(DIAL(0), 90, 80); drag(DIAL(1), 90, 100); drag(DIAL(2), 90, 50); }
	if (!strcmp(sc, "mod")) { TAB(4); drag(DIAL(0), 90, 70); drag(DIAL(1), 90, 60); sub(1, 4); drag(DIAL(0), 90, 80); in.touch = 0; }
	if (!strcmp(sc, "amp")) { TAB(5); drag(DIAL(0), 90, 85); drag(DIAL(1), 90, 60); drag(DIAL(3), 90, 60); }
	if (!strcmp(sc, "efx")) {
		TAB(6); drag(DIAL(0), 90, 70); drag(DIAL(1), 90, 60); sub(4, 7); drag(DIAL(0), 90, 60); sub(1, 7);
		int d0 = gSnipDiv;
		in.down = K_X; step(1); in.held = K_X; in.down = K_DRIGHT; step(1);
		if (!gSnipOn || gSnipDiv != d0 + 1) { fprintf(stderr, "X + D-Right snip loop failed (on=%d div=%d)\n", gSnipOn, gSnipDiv); return 1; }
		in.held = 0; in.up = K_X; step(1);
		if (gSnipOn) { fprintf(stderr, "X release did not stop snip loop\n"); return 1; }
	}
	if (!strcmp(sc, "mix")) { TAB(7); float l0 = gSong.p[1][P_LEVEL]; drag(DIAL(0), 75, 118); step(20); if (gSong.p[1][P_LEVEL] >= l0 - 0.1f) { fprintf(stderr, "mix fader did not move %.2f -> %.2f\n", l0, gSong.p[1][P_LEVEL]); return 1; } }
	if (!strcmp(sc, "func")) { TAB(2); in.down = K_Y; step(1); in.held = K_Y; step(5); }
	if (!strcmp(sc, "plock")) { TAB(2); in.down = K_L; step(1); in.held = K_L; tap(CELL(2), 2); in.held = K_L; drag(DIAL(1), 100, 60); in.held = K_L; step(3); }
	if (!strcmp(sc, "stephold")) { in.touch = 1; in.tx = 39 + 4 * 35 + 17; in.ty = 137 + 24; step(30); }
	if (!strcmp(sc, "mute")) {
		tap(10, 160, 2); tap(CELL(2), 2);
		tap(CELL(8 + 4), 2);   // tap: pattern mute on track 4
		tap(CELL(8 + 1), 30);  // hold: global mute on track 1
		in.down = K_Y; step(1); in.held = K_Y; tap(CELL(8 + 6), 2); in.held = 0; in.up = K_Y; step(1);
		if (!engMutedPat(4) || engMutedGlob(4) || !engMutedGlob(1) || !((gSolo >> 6) & 1)) { fprintf(stderr, "mute UI states wrong\n"); return 1; }
	}
	if (!strcmp(sc, "pad4d")) {
		tap(10, 160, 2); tap(10, 160, 2); TAB(4);
		in.touch = 1; in.tx = 39 + 3 * 35 + 17; in.ty = 225; step(2);
		in.held = K_DRIGHT; step(4);   // 4D pad + D-Right: 1/32 roll
		if (!(gRptMask & (1u << 3)) || fabsf(gRptG16 - 0.5f) > 0.01f) { fprintf(stderr, "4D D-pad roll failed (mask=%u g=%.2f)\n", gRptMask, gRptG16); return 1; }
		in.held = 0; step(2);
		if (gRptMask & (1u << 3)) { fprintf(stderr, "4D D-pad roll did not release\n"); return 1; }
		in.ty = 180; step(6);
		// test L + tap 4D pad HOLD latch preserves pressure after touch release, B releases it
		in.touch = 0; step(2);
		in.down = K_L; step(1); in.held = K_L;
		in.touch = 1; in.tx = 39 + 2 * 35 + 17; in.ty = 220; step(2);
		in.ty = 180; step(3);
		in.touch = 0; in.held = 0; in.up = K_L; step(2);
		if (gPress[2] < 0.3f) { fprintf(stderr, "4D HOLD latch did not keep pressure (%.2f)\n", gPress[2]); return 1; }
		press(K_B); step(1);
		if (gPress[2] > 0.01f) { fprintf(stderr, "B did not release 4D HOLD latch (%.2f)\n", gPress[2]); return 1; }
		in.touch = 1; in.tx = 39 + 3 * 35 + 17; in.ty = 225; step(2); in.ty = 180; step(4);
	}
	if (!strcmp(sc, "browse")) { press(K_SELECT); step(2); }
	if (!strcmp(sc, "recguard")) {
		tap(19, 137 + 52 + 20, 2); int a = gRecOn; tap(19, 137 + 52 + 20, 30); printf("rec after a tap %d, after a hold %d\n", a, gRecOn);
		// real-time motion recording: turn a dial while REC + PLAY is running, then B + tap dial to clear its locks
		TAB(3); float base = gSong.p[0][P_FCUT];
		in.touch = 1; in.tx = DIAL(1); in.ty = 95; step(1);
		for (int k = 1; k <= 40; k++) { in.ty = 95 - (k % 20) * 2; step(2); }
		in.touch = 0; step(2);
		if (!engParamHasLocks(gSong.curPat, 0, P_FCUT) || fabsf(gSong.p[0][P_FCUT] - base) > 0.01f) { fprintf(stderr, "motion rec failed (has=%d base=%.2f now=%.2f)\n", engParamHasLocks(gSong.curPat, 0, P_FCUT), base, gSong.p[0][P_FCUT]); return 1; }
		in.held = K_B; tap(DIAL(1), 90, 2); in.held = 0; step(1);
		if (engParamHasLocks(gSong.curPat, 0, P_FCUT)) { fprintf(stderr, "B + tap dial did not clear locks\n"); return 1; }
		TAB(2); step(1);
	}
	if (!strcmp(sc, "subpage")) { TAB(2); tap(305, 32, 2); tap(305, 32, 2); tap(305, 32, 2); tap(305, 32, 2); tap(305, 32, 2); step(2); }
	if (!strcmp(sc, "kits")) { float b0 = engBpm(); browse(0); tap(100, 80, 2); tap(100, 150, 2); if (engBpm() != b0) { fprintf(stderr, "beat changed bpm %.0f -> %.0f\n", b0, engBpm()); return 1; } }
	if (!strcmp(sc, "song")) { browse(1); }
	if (!strcmp(sc, "xy")) { browse(3); tap(260, 160, 1); in.touch = 1; in.tx = 250; in.ty = 90; step(3); }
	if (!strcmp(sc, "link")) { gLinkAvail = 1; browse(4); }
	if (!strcmp(sc, "menu")) { browse(5); step(10); }
	if (!strcmp(sc, "menuload")) { browse(5); step(2); tap(140, 34 + 4 * 24 + 10, 2); step(5); for (int k = 0; k < 10; k++) tap(296, 180, 2); step(10); }
	if (!strcmp(sc, "pads") || !strcmp(sc, "rec")) { gUiLatency = 0; browse(2); step(20);
		if (!strcmp(sc, "rec")) {
			engTransport(0); step(2);
			mm_set(&gSong.pat[0].s[0], 0, sizeof(gSong.pat[0].s[0])); engSetBpm(120); gSong.m[M_SWING] = 0;
			tap(30, 220, 1);   // REC on
			engTransport(1); step(1);   // play from the top
			while (engPos16() < 4.30 && engPos16() > -1) step(1);
			tap(210, 70, 1);   // pad 16 (top right): velocity 127
			gSong.tcStrength = 50; while (engPos16() < 9.30 && engPos16() > -1) step(1); tap(30, 170, 1);   // pad 1 (bottom left), half strength
			gSong.tc = TC_8; gSong.tcStrength = 100; while (engPos16() < 12.6 && engPos16() > -1) step(1); tap(90, 170, 1);   // 1/8 grid
			const Step* r = gSong.pat[0].s[0]; for (int i = 0; i < 16; i++) if (r[i].on) printf("step %d vel %d nudge %d\n", i, r[i].vel, r[i].nudge); }
		else { tap(30, 220, 1); in.touch = 1; in.tx = 100; in.ty = 100; step(2); } }
	uiDraw(top, bot); save(argv[1]); return 0;
}
