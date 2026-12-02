// SONG, DIR and PERFORMANCE: play orders, the chain stepping on at bar lines and stopping at the end,
// STUTTER holding the playhead in its loop and coming back in time, VARISPEED
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
static float L[4096], R[4096];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static void run(int n) { while (n > 0) { int k = n > 4096 ? 4096 : n; engRenderF(L, R, k); n -= k; } }
int main(void) {
	const float SR = 32728; gSong.magic = 0; engInit(SR); engSetBpm(120); float sps = SR * 60.f / 120.f / 4.f;
	gSong.p[0][P_DIR] = (float)DIR_REV / (NDIR - 1); int ok = engStepIdx(0, 0, 16) == 15 && engStepIdx(0, 17, 16) == 14; check(ok, "REV");
	gSong.p[0][P_DIR] = (float)DIR_PING / (NDIR - 1); ok = 1; int want[20] = {0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1}; for (int j = 0; j < 12; j++) ok &= engStepIdx(0, j, 4) == want[j]; check(ok, "PING-PONG");
	gSong.p[0][P_DIR] = (float)DIR_RND / (NDIR - 1); ok = 1; int seen[16] = {0}; for (int j = 0; j < 200; j++) { int k = engStepIdx(0, j, 16); ok &= k >= 0 && k < 16 && k == engStepIdx(0, j, 16); seen[k] = 1; } for (int k = 0; k < 16; k++) ok &= seen[k]; check(ok, "RANDOM (in range, every step, repeatable)");
	gSong.p[0][P_DIR] = (float)DIR_FWD / (NDIR - 1);
	// SONG: P1 x2, P3 x1, ONCE
	gSong.songOn = 1; gSong.chainN = 2; gSong.chainPat[0] = 0; gSong.chainRep[0] = 1; gSong.chainPat[1] = 2; gSong.chainRep[1] = 0; gSong.chainLoop = 0;
	gSong.curPat = 5; engTransport(1); run(64); int p0 = gSong.curPat;
	run((int)(sps * 16)); int p1 = gSong.curPat; run((int)(sps * 16)); int p2 = gSong.curPat, i2 = gSongIdx; run((int)(sps * 16) + 64);
	printf("  pats %d %d %d (want 0 0 2), entry %d, playing at the end %d\n", p0, p1, p2, i2, gPlaying);
	check(p0 == 0 && p1 == 0 && p2 == 2 && i2 == 1 && !gPlaying, "SONG: entries for their bars, ONCE stops");
	gSong.chainLoop = 1; engTransport(1); run((int)(sps * 48) + 64); check(gPlaying && gSong.curPat == 0 && gSongIdx == 0, "SONG: LOOP goes round");
	engTransport(0); gSong.songOn = 0; run(64);
	// STUTTER 1/16 at step 5.3: the playhead stays in 5..6 while held; back where the song is after
	engTransport(1); run((int)(sps * 5.3f));
	gStutLen = 1; double mn = 99, mx = -1;
	for (int k = 0; k < 40; k++) { run((int)(sps * 0.25f)); double p = engPos16(); if (p < mn) mn = p; if (p > mx) mx = p; }
	gStutLen = 0; run(64); double after = engPos16(), real = 5.3 + 40 * 0.25 + 64.0 / sps;
	printf("  stutter range %.2f..%.2f, after %.2f (want %.2f)\n", mn, mx, after, real);
	check(mn >= 5.0 && mx < 6.05 && fabs(after - real) < 0.1, "STUTTER: loops, then back in time");
	// VARISPEED: twice as fast
	double a = engPos16(); gVari = 2.f; run((int)sps * 4); double b = engPos16(); gVari = 1.f;
	printf("  vari x2: %.2f steps in 4 steps' time\n", b - a); check(fabs((b - a) - 8.0) < 0.05, "VARISPEED");
	return fails != 0;
}
