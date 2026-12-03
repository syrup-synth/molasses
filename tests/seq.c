// Phase 2 sequencer: 128 steps, 1/1 .. 1/64 note lengths, rolls up to 8, GATE note-offs, RANDOM in blocks,
// STUT, per-track swing and DICE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
extern long gHitLog[256]; extern int gHitN;
static float L[1 << 20], R[1 << 20];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728; static float sps;
static void clearAll(void) { for (int q = 0; q < NPAT; q++) memset(&gSong.pat[q], 0, sizeof(Pattern)); gSong.m[M_SWING] = 0; for (int t = 0; t < NTRK; t++) { gSong.p[t][P_LEN] = 15.f / 127; gSong.p[t][P_RATE] = 7.f / 11; gSong.p[t][P_DIR] = 0; gSong.p[t][P_DICE] = 1; gSong.p[t][P_TSWING] = 0; gSong.p[t][P_GATE] = 0; } }
static Step* on(int t, int i) { Step* s = &gSong.pat[0].s[t][i]; s->on = 1; s->vel = 100; s->ratchet = 1; s->chance = 100; return s; }
static long hitsFrom(int n) { engTransport(0); engRenderF(L, R, 64); gHitN = 0; long t0 = (long)engSampleClock(); engTransport(1); engRenderF(L, R, n); return t0; }
int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); sps = SR * 60.f / 120.f / 4.f;
	clearAll(); gSong.p[0][P_LEN] = 127.f / 127; on(0, 100);   // 128 steps: step 100 plays at 100 steps
	long t0 = hitsFrom((int)(sps * 101)); check(gHitN == 1 && fabs((gHitLog[0] - t0) / sps - 100) < 0.01, "128 steps (step 100)");
	clearAll(); gSong.p[0][P_RATE] = 11.f / 11; on(0, 0); on(0, 1); on(0, 2); on(0, 3);   // 1/64: four in one 16th
	t0 = hitsFrom((int)(sps * 1.0f) - 10); check(gHitN == 4 && fabs((gHitLog[3] - t0) / sps - 0.75) < 0.01, "1/64 note length");
	clearAll(); gSong.p[0][P_RATE] = 2.f / 11; on(0, 0); on(0, 1);   // 1/2T: 16/3 sixteenths apart
	t0 = hitsFrom((int)(sps * 6)); check(gHitN == 2 && fabs((gHitLog[1] - t0) / sps - 16.0 / 3) < 0.01, "1/2T note length");
	clearAll(); on(0, 0)->ratchet = 8; t0 = hitsFrom((int)(sps * 1) - 10); check(gHitN == 8, "ROLL x8");
	// GATE: a long-decay sound let go after a quarter step (after the last test's tails have gone)
	engTransport(0); engRenderF(L, R, 100000);
	clearAll(); gSong.p[1][P_DECAY] = 1; gSong.p[1][P_BODY] = 1; gSong.p[1][P_NOISE] = 0; gSong.p[1][P_WAVE] = 0; gSong.p[1][P_LEVEL] = 0.8f; gSong.p[1][P_SEND] = 0; gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0;
	on(1, 0); hitsFrom((int)(sps * 1)); float ring = 0; for (int i = (int)(sps * 0.6f); i < (int)(sps * 1); i++) ring = fmaxf(ring, fabsf(L[i]));
	gSong.pat[0].s[1][0].gate = 1; hitsFrom((int)(sps * 1)); float cut = 0; for (int i = (int)(sps * 0.6f); i < (int)(sps * 1); i++) cut = fmaxf(cut, fabsf(L[i]));
	for (int k = 0; k < 8; k++) { float m = 0; for (int i = (int)(k * sps / 8); i < (int)((k + 1) * sps / 8); i++) m = fmaxf(m, fabsf(L[i])); printf("%.3f ", m); } printf("\n");
	printf("  after 0.6 step: rings %.3f, gated %.4f\n", ring, cut); check(ring > 0.05f && cut < ring * 0.05f, "GATE lets go");
	// RANDOM in blocks of 4: each block of 4 counts plays 4 consecutive steps
	clearAll(); gSong.p[0][P_DIR] = (float)DIR_RND / (NDIR - 1); gSong.p[0][P_RNDSTP] = 3.f / 15; int ok = 1;
	for (long j = 0; j < 64; j += 4) { int a = engStepIdx(0, j, 16); ok &= a % 4 == 0; for (int k = 1; k < 4; k++) ok &= engStepIdx(0, j + k, 16) == a + k; }
	check(ok, "RANDOM STEP blocks of 4");
	// STUT: a held step repeats
	clearAll(); gSong.p[0][P_DIR] = (float)DIR_STUT / (NDIR - 1); gStutStep[0] = 5; ok = 1; for (long j = 0; j < 20; j++) ok &= engStepIdx(0, j, 16) == 5;
	gStutStep[0] = -1; ok &= engStepIdx(0, 7, 16) == 7; check(ok, "STUT holds a step");
	// per-track swing 75% on track 0 (global 0): its step 1 lands at 1.5
	clearAll(); gSong.p[0][P_TSWING] = 1.f; on(0, 1); on(1, 1); t0 = hitsFrom((int)(sps * 2));
	double a1 = -1, b1 = -1; for (int k = 0; k < gHitN; k++) { double x = (gHitLog[k] - t0) / sps; if (x > 1.25) a1 = x; else b1 = x; }
	printf("  swung %.2f, straight %.2f\n", a1, b1); check(fabs(a1 - 1.5) < 0.02 && fabs(b1 - 1.0) < 0.02, "per-track SWING");
	// DICE 50%: about half the hits
	clearAll(); gSong.p[0][P_DICE] = 1.f / 3; gSong.p[0][P_LEN] = 127.f / 127; for (int i = 0; i < 128; i++) on(0, i);
	hitsFrom((int)(sps * 128) - 10); printf("  dice 50%%: %d of 128\n", gHitN); check(gHitN > 40 && gHitN < 88, "DICE");
	// LEN x2 (engTrackDouble): doubles length, copies steps, notes, slides and P-locks; clear-by-param leaves other locks
	clearAll(); gSong.nlocks[0] = 0;
	Step* s2 = on(0, 2); s2->vel = 111; s2->note = 64; s2->slide = 1;
	engLockSet(0, 0, 2, P_FCUT, 0.25f); engLockSet(0, 0, 2, P_POS, 0.75f);
	int nlen = engTrackDouble(0, 0);
	const Step* d2 = &gSong.pat[0].s[0][18];
	Lock* lf = engLockFind(0, 0, 18, P_FCUT); Lock* lp = engLockFind(0, 0, 18, P_POS);
	check(nlen == 32 && engTrackLen(0) == 32 && d2->on && d2->vel == 111 && d2->note == 64 && d2->slide == 1 && lf && lp && abs((int)lf->val - 64) <= 1, "LEN x2 duplicates steps + locks");
	engLockClear(0, 0, -1, P_FCUT);
	check(!engParamHasLocks(0, 0, P_FCUT) && engParamHasLocks(0, 0, P_POS) && engLockFind(0, 0, 2, P_POS) && engLockFind(0, 0, 18, P_POS), "clear all locks for one parameter");
	// Track Transpose (TRANSP +/-24 st) and non-destructive Q-TIZE (0..100%)
	clearAll(); engTransport(0); gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0;
	{ float* p = gSong.p[0]; p[P_WAVE] = 0; p[P_NOISE] = 0; p[P_CLICK] = 0; p[P_BODY] = 1.f; p[P_SHAPE] = 0; p[P_DROP] = 0; p[P_DECAY] = 0.85f; p[P_TUNE] = 0.5f; p[P_LEVEL] = 0.85f; p[P_STRUCT] = 0; }
	on(0, 0);
	gSong.p[0][P_TRINIT] = 1.f; gSong.p[0][P_TRANSP] = 0.5f;   // 0 st
	engRenderF(L, R, 32768); hitsFrom(8192);
	int z0 = 0;
	for (int i = 1000; i < 5000; i++) if (L[i - 1] < 0 && L[i] >= 0) z0++;
	engTransport(0); engRenderF(L, R, 32768);
	gSong.p[0][P_TRANSP] = 36.f / 48.f;   // +12 st
	hitsFrom(8192);
	int zUp = 0;
	for (int i = 1000; i < 5000; i++) if (L[i - 1] < 0 && L[i] >= 0) zUp++;
	printf("  TRANSP zc: 0st=%d, +12st=%d\n", z0, zUp);
	check(z0 > 10 && zUp > z0 * 1.8f && zUp < z0 * 2.2f, "track TRANSP +12 st doubles step pitch");
	// Non-destructive Q-TIZE: step 4 nudged late (+40); Q-TIZE=0 keeps nudge, Q-TIZE=1 pulls to grid without altering st->nudge
	clearAll(); gSong.p[0][P_TRANSP] = 0.5f; on(0, 4)->nudge = 40;
	gSong.p[0][P_QTIZE] = 0.f; long t0a = hitsFrom((int)(sps * 10)); long tRaw = gHitN > 0 ? gHitLog[0] - t0a : -1;
	gSong.p[0][P_QTIZE] = 1.f; long t0b = hitsFrom((int)(sps * 10)); long tQt = gHitN > 0 ? gHitLog[0] - t0b : -1;
	long wantGrid = (long)(4.0 * sps + 0.5);
	printf("  Q-TIZE step 4 (nudge=+40): raw=%ld, qt100=%ld, grid=%ld, nudge=%d\n", tRaw, tQt, wantGrid, gSong.pat[0].s[0][4].nudge);
	check(tRaw > wantGrid + 800 && labs(tQt - wantGrid) <= 2 && gSong.pat[0].s[0][4].nudge == 40, "non-destructive Q-TIZE pulls nudge to grid");
	// Copy 16-step page (engPageCopy) + Swap Tracks (engTrackSwap)
	clearAll(); gSong.nlocks[0] = 0;
	Step* sp3 = on(0, 3); sp3->vel = 99; sp3->note = 67; sp3->slide = 1;
	engLockSet(0, 0, 3, P_FCUT, 0.42f);
	int cpLen = engPageCopy(0, 0, 0, 1);
	const Step* cp3 = &gSong.pat[0].s[0][19];
	Lock* cpL = engLockFind(0, 0, 19, P_FCUT);
	check(cpLen == 32 && engTrackLen(0) == 32 && cp3->on && cp3->vel == 99 && cp3->note == 67 && cp3->slide == 1 && cpL && abs((int)cpL->val - 107) <= 1, "engPageCopy copies 16 steps + locks and extends length");
	// Swap track 0 and track 3 (sounds, names, mute/solo bits, steps, and locks)
	char n0[8], n3[8]; memcpy(n0, gSong.name[0], 8); memcpy(n3, gSong.name[3], 8);
	gSong.p[0][P_TUNE] = 0.22f; gSong.p[3][P_TUNE] = 0.77f;
	gSong.mute = (u8)(1u << 0); gSong.patMute[0] = (u8)(1u << 3); gSolo = (u8)(1u << 0);
	int swOk = engTrackSwap(0, 3);
	check(swOk && !strcmp(gSong.name[3], n0) && !strcmp(gSong.name[0], n3)
		&& fabsf(gSong.p[3][P_TUNE] - 0.22f) < 0.001f && fabsf(gSong.p[0][P_TUNE] - 0.77f) < 0.001f
		&& (gSong.mute == (u8)(1u << 3)) && (gSong.patMute[0] == (u8)(1u << 0)) && (gSolo == (u8)(1u << 3))
		&& gSong.pat[0].s[3][19].on && gSong.pat[0].s[3][19].note == 67 && engLockFind(0, 3, 19, P_FCUT) && !engLockFind(0, 0, 19, P_FCUT),
		"engTrackSwap swaps sounds, names, mutes, steps & locks");
	return fails != 0;
}
