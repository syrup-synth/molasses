// renders the screens to PPM for checking the layout: shots <name> <scenario>
#include <stdio.h>
#include <string.h>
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
static void step(int frames) { static float l[2048], r[2048]; for (int i = 0; i < frames; i++) { in.dt = 1.f / 60; if (in.down) in.held |= in.down; uiUpdate(&in); engRenderF(l, r, 545); in.held &= ~in.down; in.down = 0; } }
static void tap(int x, int y, int hold) { in.touch = 1; in.tx = x; in.ty = y; step(hold); in.touch = 0; step(1); }
static void drag(int x, int y0, int y1) { in.touch = 1; in.tx = x; in.ty = y0; step(1); for (int k = 1; k <= 10; k++) { in.ty = y0 + (y1 - y0) * k / 10; step(1); } in.touch = 0; step(1); }
int main(int argc, char** argv) {
	engInit(32728); uiInit(); const char* sc = argv[2];
	in.down = K_DUP; step(1); step(40);
	if (!strcmp(sc, "shape")) { in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); step(30); tap(60, 5, 2); drag(100, 200, 160); }
	if (!strcmp(sc, "scroll")) { in.touch = 1; in.tx = 40; in.ty = 228; step(1); in.tx = 150; step(5); in.touch = 0; step(1); }
	if (!strcmp(sc, "link")) { gLinkAvail = 1; for (int k = 0; k < 15; k++) { in.down = K_R; step(1); } drag(20, 140, 60); gLinkMsg = "JOINED - FOLLOWING SYRUP"; gLinkRx = 0.2f; }
	if (!strcmp(sc, "kits")) { for (int k = 0; k < 12; k++) { in.down = K_R; step(1); } tap(100, 80, 2); tap(100, 150, 2); }
	if (!strcmp(sc, "color")) { for (int k = 0; k < 10; k++) { in.down = K_R; step(1); } step(30); drag(20, 100, 70); }
	if (!strcmp(sc, "bass")) { for (int k = 0; k < 12; k++) { in.down = K_R; step(1); } tap(155, 119, 2); tap(94, 219, 2); step(10); tap(300, 8, 2); in.down = K_L; step(1); step(20);
		for (int k = 0; k < 4; k++) tap(290, 72, 2); tap(290, 120, 2); step(70); in.touch = 1; in.tx = 100; in.ty = 150; step(3); }
	if (!strcmp(sc, "riff")) { for (int k = 0; k < 12; k++) { in.down = K_R; step(1); } tap(155, 119, 2); tap(160, 66, 2); step(60); }
	if (!strcmp(sc, "mix")) { for (int k = 0; k < 6; k++) { in.down = K_R; step(1); } step(30); tap(110, 189, 2); tap(51, 189, 2); step(30); }
	if (!strcmp(sc, "song")) { for (int k = 0; k < 13; k++) { in.down = K_R; step(1); } tap(32, 70, 2); for (int k = 0; k < 4; k++) tap(160, 70, 2); tap(60, 85, 2); tap(60, 85, 2); tap(100, 99, 2); tap(140, 85, 2); tap(20, 145, 2); tap(260, 145, 2); tap(260, 145, 2); tap(300, 145, 2); tap(300, 145, 2); tap(300, 145, 2); step(90); in.touch = 1; in.tx = 100; in.ty = 175; step(20); }
	if (!strcmp(sc, "seq")) { for (int k = 0; k < 5; k++) { in.down = K_R; step(1); } step(30); drag(20, 110, 60); drag(100, 110, 80); }
	if (!strcmp(sc, "osc2")) { in.down = K_R; step(1); step(30); drag(20, 110, 60); drag(300, 110, 70); drag(20, 190, 150); drag(140, 190, 160); }
	if (!strcmp(sc, "filt")) { in.down = K_R; step(1); in.down = K_R; step(1); step(30); drag(20, 110, 80); drag(180, 110, 70); drag(20, 190, 170); drag(60, 190, 160); }
	if (!strcmp(sc, "efx")) { for (int k = 0; k < 8; k++) { in.down = K_R; step(1); } step(30); drag(20, 110, 90); drag(60, 110, 70); drag(180, 110, 100); drag(20, 190, 150); drag(140, 190, 180); }
	if (!strcmp(sc, "mfx")) { for (int k = 0; k < 9; k++) { in.down = K_R; step(1); } step(30); drag(20, 110, 80); drag(100, 110, 140); drag(20, 190, 150); }
	if (!strcmp(sc, "menu")) { uiMenu(); step(10); }
	if (!strcmp(sc, "menuload")) { uiMenu(); step(2); tap(140, 34 + 4 * 24 + 10, 2); step(5); for (int k = 0; k < 10; k++) tap(296, 180, 2); step(10); }
	if (!strcmp(sc, "veldrag")) { drag(10, 40, 20); drag(48, 40, 58); }
	if (!strcmp(sc, "drum")) { in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); step(30); drag(20, 110, 40); drag(60, 110, 60); }
	if (!strcmp(sc, "fx")) { for (int k = 0; k < 7; k++) { in.down = K_R; step(1); } step(30); }
	if (!strcmp(sc, "ramp")) { tap(130, 5, 2); in.touch = 1; in.tx = 5; in.ty = 35; step(1); for (int k = 1; k <= 16; k++) { in.tx = 5 + k * 19; in.ty = 35 - k * 5; step(1); } in.touch = 0; step(1);
		const Step* r = gSong.pat[0].s[3]; for (int i = 0; i < 16; i++) printf("%d ", r[i].on ? r[i].vel : 0); printf("\n"); }
	if (!strcmp(sc, "rampdown")) { tap(130, 5, 2); in.touch = 1; in.tx = 300; in.ty = 30; step(1); for (int k = 1; k <= 10; k++) { in.tx = 300 - k * 12; in.ty = 30 + k * 7; step(1); } in.touch = 0; step(1);
		const Step* r = gSong.pat[0].s[3]; for (int i = 0; i < 16; i++) printf("%d ", r[i].on ? r[i].vel : 0); printf("\n"); }
	if (!strcmp(sc, "lock")) { tap(130, 5, 2); tap(110, 30, 30); drag(140, 100, 60); in.down = K_R; step(1); step(30); drag(60, 100, 60); drag(100, 180, 140); step(5);
		printf("locks in pattern: %d\n", gSong.nlocks[0]); }
	if (!strcmp(sc, "xy")) { for (int k = 0; k < 14; k++) { in.down = K_R; step(1); } step(20); tap(260, 160, 1); in.touch = 1; in.tx = 250; in.ty = 90; step(3); }
	if (!strcmp(sc, "seq")) { in.down = K_X; step(1); in.up = K_X; step(1); in.up = 0; in.cy = -1; step(12); in.cy = 0; in.cx = 1; step(20); in.cx = 0; step(1);
		in.down = K_A; in.held = K_A; step(1); in.held = 0; step(2); printf("cursor %d,%d\n", 0, 0); }
	if (!strcmp(sc, "pads") || !strcmp(sc, "rec")) { gUiLatency = 0; for (int k = 0; k < 11; k++) { in.down = K_R; step(1); } step(20);
		if (!strcmp(sc, "rec")) {
			mm_set(&gSong.pat[0].s[0], 0, sizeof(gSong.pat[0].s[0])); engSetBpm(120); gSong.m[M_SWING] = 0;
			tap(30, 220, 1);   // REC on
			engTransport(1); step(1);   // play from the top
			while (engPos16() < 4.30 && engPos16() > -1) step(1);
			tap(210, 70, 1);   // pad 16 (top right): velocity 127
			gSong.tcStrength = 50; while (engPos16() < 9.30 && engPos16() > -1) step(1); tap(30, 170, 1);   // pad 1 (bottom left), half strength
			gSong.tc = TC_8; gSong.tcStrength = 100; while (engPos16() < 12.6 && engPos16() > -1) step(1); tap(90, 170, 1);   // 1/8 grid
			const Step* r = gSong.pat[0].s[0]; for (int i = 0; i < 16; i++) if (r[i].on) printf("step %d vel %d nudge %d\n", i, r[i].vel, r[i].nudge); }
		else { tap(30, 220, 1); in.touch = 1; in.tx = 100; in.ty = 100; step(2); } }
	if (!strcmp(sc, "meters")) { float pk[NTRK] = {0}; for (int f = 0; f < 240; f++) { for (int k = 0; k < NTRK; k++) if (gMeter[k] > pk[k]) pk[k] = gMeter[k]; step(1); } for (int k = 0; k < NTRK; k++) printf("%s peak %.2f\n", gSong.name[k], pk[k]); in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); step(30); }
	if (!strcmp(sc, "master")) { in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); in.down = K_R; step(1); step(30); drag(60, 150, 120); step(8); }
	if (!strcmp(sc, "step")) { tap(130, 5, 2); tap(130, 30, 30); drag(220, 120, 80); in.cx = 0.8f; step(10); in.cx = 0; }
	uiDraw(top, bot); save(argv[1]); return 0;
}
