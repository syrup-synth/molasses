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
	// Pattern mute vs Global mute + Mute Mode (PTN vs SND)
	engTransport(0); gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0; gSong.mute = 0; memset(gSong.patMute, 0, sizeof(gSong.patMute));
	gSong.pat[0].s[0][0].on = 1; gSong.pat[0].s[0][0].vel = 110; gSong.pat[0].s[0][0].ratchet = 1; gSong.pat[0].s[0][0].chance = 100;
	gSong.pat[1].s[0][0] = gSong.pat[0].s[0][0];
	gSong.patMute[0] = 1;   // track 0 muted on pattern 0 only
	gSong.curPat = 0; check(engMutedPat(0) && !engMutedGlob(0) && engSilent(0), "pattern mute active on P1");
	gSong.curPat = 1; check(!engMutedPat(0) && !engSilent(0), "pattern mute clears on P2");
	gSong.mute = 1;   // track 0 globally muted
	gSong.curPat = 0; int s0 = engSilent(0);
	gSong.curPat = 1; int s1 = engSilent(0);
	check(s0 && s1 && engMutedGlob(0), "global mute persists across pattern switches");
	// Mute Mode: SND (1) silences audition too; PTN (0) still auditions muted track
	run(65536);
	gSong.opt[OPT_MUTE] = 1; engAudition(0, 1.f); engRenderF(L, R, 2048);
	float pkSnd = 0;
	for (int i = 0; i < 2048; i++) {
		float v = fabsf(L[i]);
		if (v > pkSnd) pkSnd = v;
	}
	gSong.opt[OPT_MUTE] = 0; engAudition(0, 1.f); engRenderF(L, R, 2048);
	float pkPtn = 0;
	for (int i = 0; i < 2048; i++) {
		float v = fabsf(L[i]);
		if (v > pkPtn) pkPtn = v;
	}
	printf("  mute mode audition peak: PTN %.3f, SND %.5f\n", pkPtn, pkSnd);
	check(pkPtn > 0.1f && pkSnd < 0.001f, "mute mode PTN (pads play) vs SND (all silent)");
	// Live performance macros: REL.ALL, LEN.ALL, MUTE BUS, pitch-linked VARI SPEED
	gSong.mute = 0; memset(gSong.patMute, 0, sizeof(gSong.patMute)); gSong.opt[OPT_MUTE] = 0;
	{ float* p = gSong.p[0]; p[P_WAVE] = 0; p[P_NOISE] = 0; p[P_CLICK] = 0; p[P_BODY] = 1.f; p[P_SHAPE] = 0; p[P_DROP] = 0; p[P_DECAY] = 0.5f; p[P_TUNE] = 0.5f; p[P_LEVEL] = 0.85f; p[P_STRUCT] = 0; }
	// REL.ALL: 0.0 (short) vs 1.0 (long)
	gPerfRel = 0.f; run(32768); engAudition(0, 1.f); run(8192); engRenderF(L, R, 2048);
	float pkShort = 0;
	for (int i = 0; i < 2048; i++) {
		float v = fabsf(L[i]);
		if (v > pkShort) pkShort = v;
	}
	gPerfRel = 1.f; run(32768); engAudition(0, 1.f); run(8192); engRenderF(L, R, 2048);
	float pkLong = 0;
	for (int i = 0; i < 2048; i++) {
		float v = fabsf(L[i]);
		if (v > pkLong) pkLong = v;
	}
	gPerfRel = 0.5f;
	printf("  REL.ALL tail @ 0.25s: short %.4f, long %.4f\n", pkShort, pkLong);
	check(pkLong > pkShort * 3.f && pkLong > 0.05f, "REL.ALL scales voice decay/release live");
	// LEN.ALL: scales playback length without touching P_LEN
	gSong.p[0][P_LEN] = 15.f / 127.f;
	gPerfLen = 0.25f; int pl4 = engPlayLen(0), tl = engTrackLen(0);
	gPerfLen = 1.f; int pl16 = engPlayLen(0);
	check(tl == 16 && pl4 == 4 && pl16 == 16, "LEN.ALL shrinks playback length non-destructively");
	// MUTE BUS (SEND): cuts new reverb input while letting existing reverb tail ring out
	gSong.p[0][P_SEND] = 1.f; gSong.m[M_VERB] = 1.f; gSong.m[M_VSIZE] = 0.7f; gSong.p[0][P_DECAY] = 0.1f;
	gMuteBus = 3; run(98304); engAudition(0, 1.f); run(16384); engRenderF(L, R, 4096);
	float tailMuted = 0;
	for (int i = 0; i < 4096; i++) tailMuted += L[i] * L[i];
	gMuteBus = 0; run(98304); engAudition(0, 1.f); run(16384); engRenderF(L, R, 4096);
	float tailOpen = 0;
	for (int i = 0; i < 4096; i++) tailOpen += L[i] * L[i];
	tailMuted = sqrtf(tailMuted / 4096.f); tailOpen = sqrtf(tailOpen / 4096.f);
	printf("  MUTE BUS SEND tail: open %.4f, muted %.5f\n", tailOpen, tailMuted);
	check(tailOpen > 0.01f && tailMuted < tailOpen * 0.1f, "MUTE BUS cuts reverb send input");
	// Pitch-linked VARI SPEED: OPT_VARIP = 1 doubles pitch when gVari = 2.0
	gSong.m[M_VERB] = 0; gSong.p[0][P_SEND] = 0; gSong.p[0][P_DECAY] = 0.85f;
	gSong.opt[OPT_VARIP] = 1; gVari = 1.f; run(32768); engAudition(0, 1.f); run(1024); engRenderF(L, R, 4096);
	int z1 = 0;
	for (int i = 1; i < 4096; i++) if (L[i - 1] < 0 && L[i] >= 0) z1++;
	gVari = 2.f; run(32768); engAudition(0, 1.f); run(1024); engRenderF(L, R, 4096);
	int z2 = 0;
	for (int i = 1; i < 4096; i++) if (L[i - 1] < 0 && L[i] >= 0) z2++;
	gVari = 1.f; gSong.opt[OPT_VARIP] = 0;
	printf("  VARI TAPE pitch zc: 1x=%d, 2x=%d\n", z1, z2);
	check(z1 > 10 && z2 > z1 * 1.8f && z2 < z1 * 2.2f, "pitch-linked VARI SPEED (TAPE mode)");
	// Per-pattern volume (P_PATVOL): 0.75 = 100% (gain 1.0), 0.375 = 50% (gain 0.5), 0.0 = 0%; preserved across engTrackSwap
	check(fabsf(engPatVol(0) - 1.0f) < 0.01f, "per-pattern volume defaults to 100% (gain 1.0)");
	engSetPatVol(0, 0.75f); engSetPatVol(1, 0.375f); engSetPatVol(2, 0.f);
	gSong.curPat = 0; run(4096); engAudition(0, 1.f); engRenderF(L, R, 2048);
	float pv0 = 0;
	for (int i = 0; i < 2048; i++) { float v = fabsf(L[i]); if (v > pv0) pv0 = v; }
	gSong.curPat = 1; run(16384); engAudition(0, 1.f); engRenderF(L, R, 2048);
	float pv1 = 0;
	for (int i = 0; i < 2048; i++) { float v = fabsf(L[i]); if (v > pv1) pv1 = v; }
	gSong.curPat = 2; run(16384); engAudition(0, 1.f); engRenderF(L, R, 2048);
	float pv2 = 0;
	for (int i = 0; i < 2048; i++) { float v = fabsf(L[i]); if (v > pv2) pv2 = v; }
	printf("  PAT VOL peak: P1(100%%)=%.3f, P2(50%%)=%.3f, P3(0%%)=%.5f\n", pv0, pv1, pv2);
	check(pv0 > 0.1f && pv1 > pv0 * 0.35f && pv1 < pv0 * 0.65f && pv2 < 0.001f, "per-pattern volume scales master output");
	engTrackSwap(0, 1);
	check(fabsf(engPatVol(0) - 1.0f) < 0.01f && fabsf(engPatVol(1) - 0.5f) < 0.01f, "engTrackSwap preserves per-pattern volumes");
	engSetPatVol(0, 0.75f); engSetPatVol(1, 0.75f); engSetPatVol(2, 0.75f); gSong.curPat = 0;
	return fails != 0;
}
