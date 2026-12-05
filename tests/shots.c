// renders the screens to PPM for checking the 4x5 2D Window layout & Syrup DEVICE controls: shots <name> <scenario>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/ui.h"
static u32 top[TOPW * SCRH], bot[BOTW * SCRH];
static const char* const SHOT_LIB_N[4] = {"SUB_808", "CRISP_SNARE", "ACID_BASS", "GLASS_CHORD"};
static const int SHOT_LIB_T[4] = {PTAG_KICK, PTAG_SNARE, PTAG_BASS, PTAG_SYNTH};
int platLibList(int kind, int idx, char* name32, int* tagOut) {
	if (kind != LIB_PATCH || idx < 0 || idx >= 4) {
		if (name32) name32[0] = 0;
		return 0;
	}
	if (name32) snprintf(name32, 32, "%s", SHOT_LIB_N[idx]);
	if (tagOut) *tagOut = SHOT_LIB_T[idx];
	return 1;
}
static void save(const char* fn) {
	FILE* f = fopen(fn, "wb"); int W = TOPW, H = SCRH * 2 + 8; fprintf(f, "P6 %d %d 255\n", W, H);
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { u32 c = 0;
		if (y < SCRH) c = top[y * TOPW + x]; else if (y >= SCRH + 8) { int bx = x - 40; if (bx >= 0 && bx < BOTW) c = bot[(y - SCRH - 8) * BOTW + bx]; }
		unsigned char p[3] = {c >> 16, c >> 8, c}; fwrite(p, 1, 3, f); }
	fclose(f);
}
static UiIn in;
static void step(int frames) {
	static float l[2048], r[2048];
	for (int i = 0; i < frames; i++) {
		in.dt = 1.f / 60;
		if (in.down) in.held |= in.down;
		uiUpdate(&in);
		engRenderF(l, r, 545);
		in.held &= ~in.down;
		in.down = 0;
		in.up = 0;
	}
}
static void press(u32 k) { in.down = k; step(1); in.up = k; step(1); }
static void tap(int x, int y, int hold) { in.touch = 1; in.tx = x; in.ty = y; step(hold); in.touch = 0; step(1); }
static void drag(int x, int y0, int y1) { in.touch = 1; in.tx = x; in.ty = y0; step(1); for (int k = 1; k <= 10; k++) { in.ty = y0 + (y1 - y0) * k / 10; step(1); } in.touch = 0; step(1); }
static void dragXY(int x0, int y0, int x1, int y1) {
	in.touch = 1; in.tx = x0; in.ty = y0; step(1);
	for (int k = 1; k <= 10; k++) { in.tx = x0 + (x1 - x0) * k / 10; in.ty = y0 + (y1 - y0) * k / 10; step(1); }
	in.touch = 0; step(1);
}
#define ROW(r) tap(16, 24 + (r) * 33 + 16, 2)
#define COL(c) tap(34 + (c) * 57 + 28, 10, 2)
#define JUMP(r, c) do { ROW(r); COL(c); step(4); } while (0)
static void sub(int k, int n) { int pw = 286 / n; tap(34 + k * pw + pw / 2, 230, 2); step(2); }   // the page slider, along the bottom
#define STEP_PAD(i) (34 + ((i) % 8) * 35 + 17), (46 + ((i) / 8) * 96 + 44)
static void browse(int i) { press(K_SELECT); tap(160, 68 + i * 21, 2); step(5); }

int main(int argc, char** argv) {
	(void)argc;
	engInit(32728); uiInit(); const char* sc = argv[2];
	press(K_X); step(40);   // Syrup DEVICE: X plays
	if (!gPlaying) { fprintf(stderr, "X did not start playback\n"); return 1; }
	if (!strcmp(sc, "snd")) {
		tap(16, 10, 2);   // corner Play/Pause button toggles playback
		if (gPlaying) { fprintf(stderr, "corner pause button did not stop playback\n"); return 1; }
		tap(16, 10, 2);
		if (!gPlaying) { fprintf(stderr, "corner play button did not resume playback\n"); return 1; }
	}

	if (!strcmp(sc, "snd")) {
		JUMP(0, 0);   // SND > STRUC
		drag(34 + 35 + 17, 150, 90); step(10);   // drag Macro 2 vertical fader
	}
	if (!strcmp(sc, "snd2")) {
		JUMP(0, 2); sub(3, 4);   // SND > LAYR > 303
		drag(34 + 71 * 2 + 35, 110, 65); step(6);
	}
	if (!strcmp(sc, "cfg")) {
		JUMP(3, 4);   // PRF > CFG
	}
	if (!strcmp(sc, "osc")) {
		JUMP(0, 1); sub(1, 4);   // SND > OSC > O2
		drag(34 + 35, 110, 70); step(6);
	}
	if (!strcmp(sc, "flt")) {
		JUMP(0, 3);   // SND > FLT: the CUT knob (first square), dragged down
		float c0 = gSong.p[0][P_FCUT];
		drag(34 + 35, 80, 130); step(6);
		if (fabsf(gSong.p[0][P_FCUT] - c0) < 0.05f) { fprintf(stderr, "FLT CUT knob drag did not move cutoff (%.2f -> %.2f)\n", c0, gSong.p[0][P_FCUT]); return 1; }
		{ static Song d; engSongDefault(&d);   // double tap: back to the default
		  tap(34 + 35, 80, 1); step(2); tap(34 + 35, 80, 1); step(2);
		  if (fabsf(gSong.p[0][P_FCUT] - d.p[0][P_FCUT]) > 0.001f) { fprintf(stderr, "double tap did not reset CUT (%.2f, default %.2f)\n", gSong.p[0][P_FCUT], d.p[0][P_FCUT]); return 1; } }
	}
	if (!strcmp(sc, "ctrlall")) {   // L+R + a knob: every track's CUT moves by the same amount; R's release doesn't page; RELOAD brings them back
		JUMP(0, 3);
		float b[NTRK]; for (int t = 0; t < NTRK; t++) { gSong.p[t][P_FCUT] = 0.1f + 0.02f * (float)t; b[t] = gSong.p[t][P_FCUT]; }
		press(K_START); step(3); tap(72, 200, 2); step(2); press(K_B); step(2);   // FUNC: MARK these
		in.down = K_L | K_R; step(1); in.held = K_L | K_R;
		drag(34 + 35, 110, 90);
		in.held = K_L | K_R; step(2);
		in.up = K_R; in.held = K_L; step(1); in.up = K_L; in.held = 0; step(2);
		float d0 = gSong.p[0][P_FCUT] - b[0];
		if (d0 < 0.05f) { fprintf(stderr, "CONTROL ALL: track 1 did not move (%.3f)\n", d0); return 1; }
		for (int t = 1; t < NTRK; t++) if (fabsf((gSong.p[t][P_FCUT] - b[t]) - d0) > 0.002f) { fprintf(stderr, "CONTROL ALL: track %d moved %.3f, track 1 %.3f\n", t + 1, gSong.p[t][P_FCUT] - b[t], d0); return 1; }
		press(K_START); step(3); tap(124, 200, 2); step(3);   // FUNC quick row: RELOAD
		for (int t = 0; t < NTRK; t++) if (fabsf(gSong.p[t][P_FCUT] - b[t]) > 0.002f) { fprintf(stderr, "RELOAD did not bring track %d back (%.3f vs %.3f)\n", t + 1, gSong.p[t][P_FCUT], b[t]); return 1; }
		press(K_B); step(2);
	}
	if (!strcmp(sc, "color")) {   // C: the track's live COLOR; L + step + C: that step flips it
		JUMP(2, 0);
		tap(16, 200, 2); step(2);
		if (gSong.p[0][P_CLR] < 0.5f) { fprintf(stderr, "C did not turn COLOR on\n"); return 1; }
		in.down = K_L; step(1); in.held = K_L;
		tap(STEP_PAD(4), 2); in.held = K_L;
		tap(16, 200, 2); in.held = K_L; step(2);
		if (!(gSong.pat[gSong.curPat].s[0][4].gate & STEP_CLR)) { fprintf(stderr, "L + C did not flip step 5's COLOR\n"); return 1; }
		in.held = K_L; step(3);
	}
	if (!strcmp(sc, "initsess")) {   // START > NEW SESSION (tap twice): a clean, blank session
		browse(5); step(2); tap(140, 34 + 1 * 24 + 10, 2); step(2); tap(140, 34 + 1 * 24 + 10, 2); step(5);
		int n = 0; for (int p = 0; p < NPAT; p++) { n += gSong.nlocks[p]; for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) n += gSong.pat[p].s[t][i].on; }
		if (n || gSong.chainN || gPlaying) { fprintf(stderr, "NEW SESSION is not blank (%d steps/locks, chain %d)\n", n, gSong.chainN); return 1; }
	}
	if (!strcmp(sc, "paint")) {   // hold C: COLOR PAINT; step taps flip COLOR (not on / off); hold again: off
		JUMP(2, 0);
		int on2 = gSong.pat[gSong.curPat].s[0][2].on;
		in.touch = 1; in.tx = 16; in.ty = 200; step(26); in.touch = 0; step(2);
		tap(STEP_PAD(2), 2); step(2);
		Step* st = &gSong.pat[gSong.curPat].s[0][2];
		if (!(st->gate & STEP_CLR) || st->on != on2) { fprintf(stderr, "COLOR PAINT: step 3 not flipped (gate %d, on %d was %d)\n", st->gate, st->on, on2); return 1; }
		if (gSong.p[0][P_CLR] > 0.5f) { fprintf(stderr, "COLOR PAINT: the hold also toggled live COLOR\n"); return 1; }
		step(3);
	}
	if (!strcmp(sc, "pause")) {   // the corner: tap pauses, tap resumes, hold stops
		tap(16, 10, 2); step(2);
		if (gPlaying || !gPaused) { fprintf(stderr, "corner tap did not pause\n"); return 1; }
		tap(16, 10, 2); step(2);
		if (!gPlaying || gPaused) { fprintf(stderr, "corner tap did not resume\n"); return 1; }
		in.touch = 1; in.tx = 16; in.ty = 10; step(30); in.touch = 0; step(2);
		if (gPlaying || gPaused) { fprintf(stderr, "corner hold did not stop\n"); return 1; }
		press(K_X); step(10); tap(16, 10, 2); step(2);   // paused for the picture
	}
	if (!strcmp(sc, "bus")) {   // FXM > MSTR > BUS: M.DRV and M.BLD
		JUMP(1, 3); sub(2, 3);
		drag(34 + 35 + 71, 110, 60); drag(34 + 35 + 142, 110, 60); step(4);
		if (gSong.mDrive < 0.05f || gSong.mBlend < 0.05f) { fprintf(stderr, "BUS: M.DRV %.2f M.BLD %.2f did not move\n", gSong.mDrive, gSong.mBlend); return 1; }
	}
	if (!strcmp(sc, "rst")) {   // SEQ > CLIPS > CHAIN: the RST button cycles this pattern's master reset
		JUMP(2, 4); sub(1, 2);
		tap(284, 68, 2); step(2);
		if (gSong.patReset[gSong.curPat] != 1) { fprintf(stderr, "RST: %d, wanted 1\n", gSong.patReset[gSong.curPat]); return 1; }
	}
	if (!strcmp(sc, "lockstep")) {   // SEQ > LOCKS > STEP: the ON button cycles OFF / ON / LCK / KIL; R.MD cycles the repeats
		JUMP(2, 1); sub(0, 2);
		Step* st = &gSong.pat[gSong.curPat].s[0][0];
		int k0 = st->on & 3;
		tap(263, 32, 2); step(2); tap(263, 32, 2); step(2);
		if ((st->on & 3) != ((k0 + 2) & 3)) { fprintf(stderr, "ON cycle: %d after two taps from %d\n", st->on & 3, k0); return 1; }
		while ((st->on & 3) != STEP_LOCK) { tap(263, 32, 2); step(2); }
		tap(300, 32, 2); step(2);
		if (RATCH_MODE(st->ratchet) != RM_UP) { fprintf(stderr, "R.MD: mode %d, wanted UP\n", RATCH_MODE(st->ratchet)); return 1; }
	}
	if (!strcmp(sc, "gen")) {   // SEQ > GROOV > GEN: EUC + four times = 4 hits spread over the track (and saved in MOLD)
		JUMP(2, 2); sub(2, 4);
		for (int k = 0; k < 4; k++) { tap(282, 80, 2); step(3); }
		int n = 0; for (int i = 0; i < engClipLen(gSong.curPat, 0); i++) n += gSong.pat[gSong.curPat].s[0][i].on == STEP_TRIG;
		if (n != 4 || gSong.eucPulses[0] != 4) { fprintf(stderr, "EUC: %d hits (saved %d), wanted 4\n", n, gSong.eucPulses[0]); return 1; }
	}
	if (!strcmp(sc, "shape")) {   // SEQ > LOCKS > BARS: SHAPE > SAW UP stamps rising locks on the lane
		JUMP(2, 1); sub(1, 2);
		tap(34 + 209, 32, 2); step(3); press(K_DDOWN); step(1); press(K_A); step(3);
		const Step* r = gSong.pat[gSong.curPat].s[0]; int up = r[0].lock[0] > 0;
		for (int i = 1; i < 16; i++) up &= r[i].lock[0] > r[i - 1].lock[0];
		if (!up) { fprintf(stderr, "SHAPE: lane not rising (%d %d %d)\n", r[0].lock[0], r[1].lock[0], r[15].lock[0]); return 1; }
	}
	if (!strcmp(sc, "caexcl")) {   // TRKS: L+R + a card leaves that track out of CONTROL ALL
		JUMP(2, 3);
		in.down = K_L | K_R; step(1); in.held = K_L | K_R;
		tap(140, 50, 2); in.held = K_L | K_R; step(1); in.up = K_L | K_R; in.held = 0; step(2);
		if (gSong.caExcl != 2) { fprintf(stderr, "CA EXCL: %d, wanted 2\n", gSong.caExcl); return 1; }
	}
	if (!strcmp(sc, "feel")) {   // SEQ > GROOV > FEEL: SMOOTH on for this track
		JUMP(2, 2); sub(3, 4);
		tap(140, 120, 2); step(3);
		if (!(gSong.smoothMask & 1)) { fprintf(stderr, "FEEL: SMOOTH not on (%d)\n", gSong.smoothMask); return 1; }
	}
	if (!strcmp(sc, "brain")) {   // CHAIN: BRN +1; TRKS: B + tap a card = it follows BRAIN
		JUMP(2, 4); sub(1, 2);
		tap(232, 68, 2); step(2);
		if (gSong.brainRoot[gSong.curPat] != 1) { fprintf(stderr, "BRN: %d, wanted 1\n", gSong.brainRoot[gSong.curPat]); return 1; }
		JUMP(2, 3);
		in.down = K_B; step(1); in.held = K_B; tap(140, 50, 2); in.held = K_B; step(1); in.up = K_B; in.held = 0; step(2);
		if (gSong.brainMask != 2) { fprintf(stderr, "BRAIN mask %d, wanted 2\n", gSong.brainMask); return 1; }
	}
	if (!strcmp(sc, "mod")) {
		JUMP(1, 1);   // FX/M > V/PRS
		dragXY(34 + 71 + 20, 80, 34 + 71 + 58, 80); step(6);
		// Verify 3DS accelerometer tilt modulation modes (PRESS, MFILT, XY)
		gTiltAmt = 1.f;
		gTiltMode = 1; for (int k = 0; k < 20; k++) uiTilt(0.8f, 0.f);
		float pTilt = gPress[0];
		gTiltMode = 2; for (int k = 0; k < 20; k++) uiTilt(0.f, 0.8f);
		float fTilt = gPerfFilt;
		gTiltMode = 3; for (int k = 0; k < 20; k++) uiTilt(0.6f, -0.5f);
		float xTilt = gXYx, yTilt = gXYy;
		gTiltMode = 0; uiTilt(0.f, 0.f); gPress[0] = 0.f; gPerfFilt = 0.f; gXYx = 0.f; gXYy = 0.f;
		if (pTilt < 0.5f || fTilt < 0.5f || xTilt < 0.3f || yTilt > -0.25f) {
			fprintf(stderr, "uiTilt failed (p=%.2f f=%.2f x=%.2f y=%.2f)\n", pTilt, fTilt, xTilt, yTilt);
			return 1;
		}
	}
	if (!strcmp(sc, "amp")) {
		JUMP(0, 4);   // SND > AMP (WYSIWYG ADR Canvas)
		dragXY(90, 60, 130, 80); step(6);
	}
	if (!strcmp(sc, "efx")) {
		JUMP(1, 2);   // FX/M > INSFX
		tap(34 + 35, 90, 2);   // open I1 type option picker window
		tap(16 + 72 + 36, 34 + 20, 2);   // pick CHORUS (index 1: col 1, row 0)
		if (pstep(gSong.fx[FX_E1T], NEFX) != 1) { fprintf(stderr, "I1 option picker did not pick CHORUS (got %d)\n", pstep(gSong.fx[FX_E1T], NEFX)); return 1; }
		int d0 = gSnipDiv;
		// SELECT + X = Audio Snip Loop; D-Right shifts length live
		in.down = K_SELECT; step(1); in.held = K_SELECT;
		in.down = K_X; step(1); in.held = K_SELECT | K_X;
		in.down = K_DRIGHT; step(1);
		if (!gSnipOn || gSnipDiv != d0 + 1) { fprintf(stderr, "SELECT+X + D-Right snip loop failed (on=%d div=%d)\n", gSnipOn, gSnipDiv); return 1; }
		in.held = 0; in.up = K_X | K_SELECT; step(1);
		if (gSnipOn) { fprintf(stderr, "X release did not stop snip loop\n"); return 1; }
	}
	if (!strcmp(sc, "mix")) {
		ROW(3); step(4);   // PRF > MIX (already col 0 sub 0: 8 full-height vertical faders)
		float l0 = gSong.p[1][P_LEVEL];
		drag(34 + 35 + 17, 70, 185); step(12);
		if (gSong.p[1][P_LEVEL] >= l0 - 0.1f) { fprintf(stderr, "mix fader did not move %.2f -> %.2f\n", l0, gSong.p[1][P_LEVEL]); return 1; }
	}
	if (!strcmp(sc, "func")) {
		press(K_START); step(4);   // START opens FUNC overlay on SND > STRUC
	}
	if (!strcmp(sc, "plock")) {
		JUMP(2, 0);   // SEQ > STEPS
		in.down = K_L; step(1); in.held = K_L;
		tap(STEP_PAD(2), 2);
		in.held = K_L;
		ROW(0); COL(3);   // jump to FLT while holding L
		in.held = K_L;
		dragXY(140, 75, 200, 50);
		in.held = K_L; step(3);
	}
	if (!strcmp(sc, "stephold")) {
		JUMP(2, 0);   // SEQ > STEPS (2x8 velocity pads)
		in.touch = 1; in.tx = 34 + 4 * 35 + 17; in.ty = 46 + 44; step(25);
	}
	if (!strcmp(sc, "mute")) {
		JUMP(2, 3);   // SEQ > TRKS (2x4 track cards)
		// Card for Track 4 (row 1, col 0): x=34..105, y=131..239; M button at x~54, y~222
		tap(34 + 20, 222, 2);   // tap: pattern mute on track 4
		// Card for Track 1 (row 0, col 1): x=105..176, y=22..130; M button at x~125, y~114
		tap(34 + 71 + 20, 114, 30);  // hold: global mute on track 1
		// Card for Track 6 (row 1, col 2): x=176..247, y=131..239; S button at x~225, y~222
		tap(34 + 71 * 2 + 52, 222, 2);
		if (!engMutedPat(4) || engMutedGlob(4) || !engMutedGlob(1) || !((gSolo >> 6) & 1)) {
			fprintf(stderr, "mute UI states wrong (p4=%d g4=%d g1=%d s6=%d)\n", engMutedPat(4), engMutedGlob(4), engMutedGlob(1), (gSolo >> 6) & 1);
			return 1;
		}
	}
	if (!strcmp(sc, "pad4d")) {
		JUMP(3, 1);   // PRF > 4D: 8 XY pads, 4 x 2 (pad t: column t % 4, row t / 4)
		in.touch = 1; in.tx = 34 + 3 * 71 + 35; in.ty = 22 + 54; step(2);   // pad 4, dead centre: the loudest hit
		in.held = K_DRIGHT; step(4);   // XY pad + D-Right: 1/32 roll
		if (!(gRptMask & (1u << 3)) || fabsf(gRptG16 - 0.5f) > 0.01f) { fprintf(stderr, "4D D-pad roll failed (mask=%u g=%.2f)\n", gRptMask, gRptG16); return 1; }
		in.held = 0; step(2);
		if (gRptMask & (1u << 3)) { fprintf(stderr, "4D D-pad roll did not release\n"); return 1; }
		in.tx += 30; in.ty -= 20; step(4);   // slide right + up: X (P1) and Y (P2) both move
		if (gPress[3] < 0.5f || gPressY[3] < 0.3f || !gPressXY[3]) { fprintf(stderr, "XY pad slide: X %.2f Y %.2f\n", gPress[3], gPressY[3]); return 1; }
		in.touch = 0; step(2);
		if (gPress[3] != 0 || gPressY[3] != 0 || gPressXY[3]) { fprintf(stderr, "XY pad release did not clear X / Y\n"); return 1; }
		// L + tap: HOLD latch keeps X / Y after the finger lifts; B releases it
		in.down = K_L; step(1); in.held = K_L;
		in.touch = 1; in.tx = 34 + 2 * 71 + 35; in.ty = 22 + 54; step(2);
		in.ty -= 30; step(3);
		in.touch = 0; in.held = 0; in.up = K_L; step(2);
		if (gPressY[2] < 0.3f) { fprintf(stderr, "4D HOLD latch did not keep Y (%.2f)\n", gPressY[2]); return 1; }
		press(K_B); step(1);
		if (gPressY[2] != 0 || gPress[2] != 0) { fprintf(stderr, "B did not release 4D HOLD latch (%.2f)\n", gPressY[2]); return 1; }
		in.touch = 1; in.tx = 34 + 0 * 71 + 10; in.ty = 22 + 25; step(2);   // pad 1, struck near its top-left: X is there at once, Y starts at 0
		if (gPress[0] > -0.5f || gPressY[0] != 0) { fprintf(stderr, "XY pad strike: X %.2f (want left) Y %.2f (want 0)\n", gPress[0], gPressY[0]); return 1; }
		in.ty += 20; step(3);   // slide down: Y goes negative
		if (gPressY[0] > -0.3f) { fprintf(stderr, "XY pad slide down: Y %.2f\n", gPressY[0]); return 1; }
		in.touch = 0; step(2);
		in.touch = 1; in.tx = 34 + 1 * 71 + 55; in.ty = 22 + 109 + 40; step(4);   // pad 6 held up-right of centre for the picture
	}
	if (!strcmp(sc, "initpat")) {
		press(K_START); step(2);
		tap(40 + 6 + 2 * 52 + 20, 200, 2);   // FUNC > INIT PAT
		int on = 0; for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) on += gSong.pat[gSong.curPat].s[t][i].on;
		if (on) { fprintf(stderr, "INIT PAT left %d steps on\n", on); return 1; }
	}
	if (!strcmp(sc, "note4d")) {
		JUMP(3, 1); sub(1, 3);   // PRF > 4D > NOTE
		in.touch = 1; in.tx = 34 + 12; in.ty = 22 + 60; step(2);   // pad 1, its left lane: the key's root
		in.tx += 40; step(3);   // glide right: up the scale
		if (gBend[0] < 1.f) { fprintf(stderr, "NOTE pad glide did not bend up (%.2f)\n", gBend[0]); return 1; }
	}
	if (!strcmp(sc, "roll4d")) {
		JUMP(3, 1); sub(2, 3);   // PRF > 4D > ROLL
		in.touch = 1; in.tx = 34 + 3 * 71 + 60; in.ty = 22 + 60; step(3);   // pad 4, its right lane: 1/64
		if (!(gRptMask & (1u << 3)) || gRptG16 > 0.3f) { fprintf(stderr, "ROLL pad: mask %u speed %.2f\n", gRptMask, gRptG16); return 1; }
		in.tx -= 45; step(3);   // slide left: slower
		if (gRptG16 < 0.9f) { fprintf(stderr, "ROLL pad slide did not slow the roll (%.2f)\n", gRptG16); return 1; }
		in.touch = 0; step(2); engTransport(0); step(4);
		in.touch = 1; in.tx = 34 + 3 * 71 + 50; in.ty = 22 + 60; step(2);   // stopped: press and hold a ROLL pad
		{ int f0 = gRptFreeN; step(60); printf("roll pad stopped: %d repeats in 1 s\n", gRptFreeN - f0);   // stopped: it free-runs at the tempo
		  if (gRptFreeN - f0 < 4) { fprintf(stderr, "ROLL pad held 1 s while stopped gave %d repeats\n", gRptFreeN - f0); return 1; } }
		in.touch = 0; step(2);
		engTransport(1); step(10);   // with the beat running: a held ROLL pad really repeats
		in.touch = 1; in.tx = 34 + 3 * 71 + 50; in.ty = 22 + 60; step(2);
		int w0 = gRptW; step(60); int hits = gRptW - w0;
		printf("roll pad: %d repeats in 1 s at %.2f\n", hits, gRptG16);
		if (hits < 4) { fprintf(stderr, "ROLL pad held 1 s while playing gave %d repeats\n", hits); return 1; }
	}
	if (!strcmp(sc, "recpad")) {
		tap(16, 215, 26);   // arm REC (hold), the pattern is playing
		if (!gRecOn) { fprintf(stderr, "REC did not arm\n"); return 1; }
		JUMP(3, 1); sub(0, 3);   // PRF > 4D > XY
		in.touch = 1; in.tx = 34 + 60; in.ty = 22 + 70; step(2);   // pad 1 (KICK), struck right of centre
		for (int k = 0; k < 90; k++) { in.ty = 22 + 70 - k / 3; step(1); }   // slide up while the pattern plays
		in.touch = 0; step(2);
		int px, py; float vx, vy;
		engPadLock(0, 0, 0.5f, &px, &vx); engPadLock(0, 1, 0.5f, &py, &vy);
		int hx = engParamHasLocks(gSong.curPat, 0, px), hy = engParamHasLocks(gSong.curPat, 0, py);
		printf("pad motion: X locks %d, Y locks %d\n", hx, hy);
		if (!hx || !hy) { fprintf(stderr, "REC did not record the pad's X / Y as step locks\n"); return 1; }
	}
	if (!strcmp(sc, "browse")) { press(K_SELECT); step(2); }
	if (!strcmp(sc, "recguard")) {
		// Pinned bottom-left REC button: short tap does NOT arm, hold 0.35s arms
		tap(16, 215, 2); int a = gRecOn;
		tap(16, 215, 26); printf("rec after a tap %d, after a hold %d\n", a, gRecOn);
		if (a != 0 || !gRecOn) { fprintf(stderr, "REC guard failed (a=%d rec=%d)\n", a, gRecOn); return 1; }
		// Real-time motion recording on SND > OSC > O1 > POS fader while REC + PLAY, then B + tap clears locks
		JUMP(0, 1); sub(0, 4);
		float base = gSong.p[0][P_POS];
		in.touch = 1; in.tx = 34 + 71 + 35; in.ty = 100; step(1);
		for (int k = 1; k <= 40; k++) { in.ty = 100 - (k % 20) * 2; step(2); }
		in.touch = 0; step(2);
		if (!engParamHasLocks(gSong.curPat, 0, P_POS) || fabsf(gSong.p[0][P_POS] - base) > 0.01f) {
			fprintf(stderr, "motion rec failed (has=%d base=%.2f now=%.2f)\n", engParamHasLocks(gSong.curPat, 0, P_POS), base, gSong.p[0][P_POS]);
			return 1;
		}
		in.held = K_B; tap(34 + 71 + 35, 90, 2); in.held = 0; step(1);
		if (engParamHasLocks(gSong.curPat, 0, P_POS)) { fprintf(stderr, "B + tap control did not clear locks\n"); return 1; }
		// Verify SELECT + Down = Panic stops transport cleanly
		in.down = K_SELECT; step(1); in.held = K_SELECT; in.down = K_DDOWN; step(1); in.held = 0; in.up = K_SELECT | K_DDOWN; step(2);
		if (gPlaying) { fprintf(stderr, "SELECT + Down panic did not stop playback\n"); return 1; }
		JUMP(0, 0); step(1);
	}
	if (!strcmp(sc, "subpage")) {
		JUMP(0, 1); sub(3, 4);   // SND > OSC > USR (12 USER wavetable buttons)
	}
	if (!strcmp(sc, "kits")) {
		float b0 = engBpm();
		browse(0);
		tap(100, 80, 2); tap(100, 150, 2);
		if (engBpm() != b0) { fprintf(stderr, "beat changed bpm %.0f -> %.0f\n", b0, engBpm()); return 1; }
	}
	if (!strcmp(sc, "song")) {
		JUMP(2, 4); sub(1, 2);   // SEQ > CLIPS > CHAIN (PAT VOL + Song Chain)
		float v0 = engPatVol(gSong.curPat);
		dragXY(160, 74, 70, 74); step(4);   // (the bar ends before BRN and RST)
		if (fabsf(engPatVol(gSong.curPat) - v0) < 0.1f) {
			fprintf(stderr, "SEQ > SONG PAT VOL drag did not move (%.2f -> %.2f)\n", v0, engPatVol(gSong.curPat));
			return 1;
		}
	}
	if (!strcmp(sc, "clips")) {
		engSongDemo(&gSong);
		engTransport(1);
		step(20);
		// Give a couple clips independent lengths for the visual shot
		engSetClipLen(1, 1, 8);    // Snare scene 2: 8-step half-bar fill
		engSetClipLen(2, 5, 12);   // Sub8 scene 3: 12-step polymetric bassline
		engSetClipLen(0, 3, 4);    // Chat scene 1: 4-step tight loop
		JUMP(2, 4);                // SEQ > CLIPS
		// Mix & match live clips across scenes + queue one to show butter-yellow launch cue
		tap(34 + 1 * 31 + 15, 22 + 39 + 1 * 33 + 16, 2);   // Track 2 -> Scene 2 (queued)
		step(6);
		if (!gClipMode || gClipQueue[1] != 1) {
			fprintf(stderr, "CLIPS tap did not queue track 2 -> scene 2 (mode=%d q=%d)\n", gClipMode, gClipQueue[1]);
			return 1;
		}
		// Advance past bar line so track 2 switches, then queue track 6 -> Scene 3
		step(110);
		tap(34 + 5 * 31 + 15, 22 + 39 + 2 * 33 + 16, 2);   // Track 6 -> Scene 3 (queued for screenshot)
		step(8);
	}
	if (!strcmp(sc, "xy")) { JUMP(3, 2); dragXY(150, 120, 240, 80); }
	if (!strcmp(sc, "punch")) {   // PRF > XY/SN > PUNCH: latch DUB WASH + record HP SWEEP into punchLane
		JUMP(3, 2); sub(2, 4);
		tap(34 + 35, 22 + 12, 2); step(2);   // LATCH ON
		tap(34 + 3 * 71 + 35, 22 + 26 + 85 + 40, 2); step(2);   // latch DUB WASH (row 1, col 3)
		if (!(gPunchLatch & (1u << PFX_WASH))) { fprintf(stderr, "PUNCH latch DUB WASH failed (%d)\n", gPunchLatch); return 1; }
		tap(34 + 35, 22 + 12, 2); step(2);   // back to MOMENTARY
		in.down = K_SELECT; step(1); in.held = K_SELECT; in.down = K_Y; step(1); in.held = 0; in.up = K_SELECT | K_Y; step(2);   // arm REC
		in.touch = 1; in.tx = 34 + 3 * 71 + 35; in.ty = 22 + 26 + 40; step(12); in.touch = 0; step(2);   // hold HP SWEEP while recording
		int any = 0; for (int i = 0; i < NSTEP; i++) if (gSong.punchLane[gSong.curPat][i] & (1u << PFX_HPF)) any = 1;
		if (!any) { fprintf(stderr, "PUNCH REC did not write HP SWEEP into punchLane\n"); return 1; }
		step(2);
	}
	if (!strcmp(sc, "scene")) {   // PRF > XY/SN > SCENE: capture A & B, exclude track 2, drag crossfader
		JUMP(3, 2); sub(3, 4);
		tap(34 + 5 + 55 + 27, 22 + 12, 2); step(2);   // CAP A
		gSong.p[0][P_FCUT] = 0.25f; gSong.p[1][P_TUNE] = 0.72f; gSong.p[5][P_BCUT] = 0.85f;
		tap(34 + 5 + 2 * 55 + 27, 22 + 12, 2); step(2);   // CAP B
		if (gSong.sceneMask != 3) { fprintf(stderr, "SCENE cap A/B mask %d, wanted 3\n", gSong.sceneMask); return 1; }
		tap(34 + 71 + 35, 22 + 118 + 16, 2); step(2);   // toggle EX on Track 2
		if (!(gSong.caExcl & 2)) { fprintf(stderr, "SCENE EX toggle on track 2 failed (%d)\n", gSong.caExcl); return 1; }
		dragXY(34 + 30, 22 + 65, 34 + 195, 22 + 65); step(4);   // drag crossfader to ~65%
		if (!gSceneOn || gSceneMorph < 0.45f) { fprintf(stderr, "SCENE crossfader failed (on=%d morph=%.2f)\n", gSceneOn, gSceneMorph); return 1; }
	}
	if (!strcmp(sc, "tier3ui")) {   // Button-only C + Euclid, MARK/RELOAD pattern steps, Step CPY/PST of LOCK+COLOR+pool lock, FEEL ARP+CHAOS
		// 1. Button-only COLOR (SELECT+A) and Euclid (SELECT+DRIGHT x 3, SELECT+B)
		JUMP(2, 0);
		in.down = K_SELECT; step(1); in.held = K_SELECT; in.down = K_A; step(1); in.held = 0; in.up = K_SELECT | K_A; step(2);
		if (gSong.p[0][P_CLR] < 0.5f) { fprintf(stderr, "SELECT+A did not toggle COLOR\n"); return 1; }
		for (int k = 0; k < 3; k++) {
			in.down = K_SELECT; step(1); in.held = K_SELECT; in.down = K_DRIGHT; step(1); in.held = 0; in.up = K_SELECT | K_DRIGHT; step(2);
		}
		in.down = K_SELECT; step(1); in.held = K_SELECT; in.down = K_B; step(1); in.held = 0; in.up = K_SELECT | K_B; step(2);
		if (gSong.eucPulses[0] != 3 || gSong.eucRot[0] != 1) { fprintf(stderr, "Button-only Euclid failed (p=%d r=%d)\n", gSong.eucPulses[0], gSong.eucRot[0]); return 1; }
		// 2. MARK / RELOAD restores pattern steps too
		press(K_START); step(2); tap(72, 200, 2); step(2); press(K_B); step(2);   // MARK
		u8 was0 = gSong.pat[0].s[0][1].on;
		gSong.pat[0].s[0][1].on = was0 ? STEP_OFF : STEP_TRIG;
		press(K_START); step(2); tap(124, 200, 2); step(2); press(K_B); step(2);   // RELOAD
		if (gSong.pat[0].s[0][1].on != was0) { fprintf(stderr, "MARK/RELOAD did not restore pattern step\n"); return 1; }
		// 3. Step CPY / PST preserves STEP_LOCK, STEP_CLR, RATCH_MODE, and pool P-locks
		JUMP(2, 1); sub(0, 2);
		Step* s0 = &gSong.pat[0].s[0][0];
		s0->on = STEP_LOCK; s0->gate |= STEP_CLR; s0->ratchet = (u8)(3 | (RM_ACCEL << 4));
		engLockSet(0, 0, 0, P_FCUT, 0.25f);
		tap(34 + 108 + 35 + 16, 22 + 11, 2); step(2);   // CPY
		tap(34 + 92, 22 + 11, 2); step(2);              // > step 2
		tap(34 + 108 + 70 + 16, 22 + 11, 2); step(2);   // PST
		Step* s1 = &gSong.pat[0].s[0][1];
		Lock* L1 = engLockFind(0, 0, 1, P_FCUT);
		if (s1->on != STEP_LOCK || !(s1->gate & STEP_CLR) || RATCH_MODE(s1->ratchet) != RM_ACCEL || !L1) {
			fprintf(stderr, "Step PST failed (on=%d clr=%d rm=%d lock=%d)\n", s1->on, s1->gate & STEP_CLR, RATCH_MODE(s1->ratchet), L1 != 0); return 1;
		}
		// 4. FEEL page: ARP + CHAOS visible and interactive
		JUMP(2, 2); sub(3, 4);
		tap(34 + 35, 22 + 115, 2); step(2);   // ARP up-arrow (row 1, col 0)
		drag(34 + 3 * 71 + 35, 22 + 165, 22 + 125); step(4);   // CHAOS knob drag (row 1, col 3)
		if (gSong.arpMode[0] == 0 || gSong.p[0][P_CHAOS] < 0.05f) {
			fprintf(stderr, "FEEL ARP/CHAOS failed (arp=%d chaos=%.2f)\n", gSong.arpMode[0], gSong.p[0][P_CHAOS]); return 1;
		}
	}
	if (!strcmp(sc, "link")) { gLinkAvail = 1; browse(4); }
	if (!strcmp(sc, "menu")) { browse(5); step(10); }
	if (!strcmp(sc, "lib")) { browse(6); step(6); }
	if (!strcmp(sc, "picker")) {
		JUMP(0, 0);   // SND > STRUC
		tap(34 + 35, 42, 2);   // open STRUCT picker (31 options, 2 pages)
		tap(16 + 248, 214, 2); // NEXT > to Page 2/2 (indices 16..30)
		tap(16 + 36, 34 + 20, 2); // pick index 16 (CLAP BURST)
		if (pstep(gSong.p[0][P_STRUCT], NSTRUCT) != 16) { fprintf(stderr, "STRUCT picker page 2 selection failed (got %d)\n", pstep(gSong.p[0][P_STRUCT], NSTRUCT)); return 1; }
		tap(34 + 35, 42, 2);   // reopen STRUCT picker (auto-opens on Page 2/2 showing active selection)
		step(2);
	}
	if (!strcmp(sc, "menuload")) { browse(5); step(2); tap(140, 34 + 4 * 24 + 10, 2); step(5); for (int k = 0; k < 10; k++) tap(296, 180, 2); step(10); }
	if (!strcmp(sc, "pads") || !strcmp(sc, "rec")) {
		gUiLatency = 0; browse(2); step(20);
		if (!strcmp(sc, "rec")) {
			engTransport(0); step(2);
			mm_set(&gSong.pat[0].s[0], 0, sizeof(gSong.pat[0].s[0])); engSetBpm(120); gSong.m[M_SWING] = 0;
			tap(30, 220, 1);
			engTransport(1); step(1);
			while (engPos16() < 4.30 && engPos16() > -1) step(1);
			tap(210, 70, 1);
			gSong.tcStrength = 50; while (engPos16() < 9.30 && engPos16() > -1) step(1); tap(30, 170, 1);
			gSong.tc = TC_8; gSong.tcStrength = 100; while (engPos16() < 12.6 && engPos16() > -1) step(1); tap(90, 170, 1);
			const Step* r = gSong.pat[0].s[0];
			for (int i = 0; i < 16; i++) if (r[i].on) printf("step %d vel %d nudge %d\n", i, r[i].vel, r[i].nudge);
		} else {
			tap(30, 220, 1); in.touch = 1; in.tx = 100; in.ty = 100; step(2);
		}
	}
	uiDraw(top, bot); save(argv[1]); return 0;
}
