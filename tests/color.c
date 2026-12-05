// COLOR (DrumBrute-style tone accent): the track's live COLOR and a step's COLOR flip (played = live ^ step),
// smoothed into +0.35 WT position / +0.65 drive. Also: a step's gate keeps working with the COLOR bit set.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
static float L[1 << 17], R[1 << 17];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728; static float sps;
static void quiet(void) { engTransport(0); engRenderF(L, R, 60000); }
static double play(int live, int stepClr, int n) {   // one hit of track 0 from the sequencer: its energy
	quiet();
	for (int q = 0; q < NPAT; q++) memset(&gSong.pat[q], 0, sizeof(Pattern));
	gSong.p[0][P_CLR] = live ? 1.f : 0.f;
	Step* s = &gSong.pat[0].s[0][0]; s->on = 1; s->vel = 100; s->ratchet = 1; s->chance = 100; s->gate = stepClr ? STEP_CLR : 0;
	engTransport(1); engRenderF(L, R, n);
	double e = 0; for (int i = 0; i < n; i++) e += (double)L[i] * L[i] + (double)R[i] * R[i];
	return e;
}
int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); sps = SR * 60.f / 120.f / 4.f;
	gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0; gSong.m[M_SWING] = 0;
	for (int t = 0; t < NTRK; t++) { gSong.p[t][P_LEVEL] = t ? 0 : 0.7f; gSong.p[t][P_SEND] = 0; gSong.p[t][P_LEN] = 15.f / 127; gSong.p[t][P_RATE] = 7.f / 11; gSong.p[t][P_DICE] = 1; }
	gSong.p[0][P_STRUCT] = 0; gSong.p[0][P_WAVE] = 1; gSong.p[0][P_DRIVE] = 0.1f; gSong.p[0][P_DECAY] = 0.6f;
	int n = (int)(sps * 1.5f);
	double off = play(0, 0, n), on = play(1, 0, n), flipOn = play(0, 1, n), cancel = play(1, 1, n);
	printf("energy: off %.2f  live %.2f  step %.2f  live^step %.2f\n", off, on, flipOn, cancel);
	check(fabs(on - off) > off * 0.05, "live COLOR changes the sound");
	check(fabs(flipOn - on) < on * 0.01, "a step's COLOR alone = live COLOR");
	check(fabs(cancel - off) < off * 0.01, "live COLOR ^ step COLOR = off");
	// the gate (low 7 bits) still lets go with the COLOR bit set
	quiet(); for (int q = 0; q < NPAT; q++) memset(&gSong.pat[q], 0, sizeof(Pattern));
	gSong.p[0][P_DECAY] = 1; gSong.p[0][P_GATE] = 0;
	Step* s = &gSong.pat[0].s[0][0]; s->on = 1; s->vel = 100; s->ratchet = 1; s->chance = 100; s->gate = STEP_CLR | 1;
	engTransport(1); engRenderF(L, R, (int)sps);
	float tail = 0; for (int i = (int)(sps * 0.7f); i < (int)sps; i++) tail = fmaxf(tail, fabsf(L[i]));
	gSong.p[0][P_CLR] = 0; quiet(); s->gate = STEP_CLR; engTransport(1); engRenderF(L, R, (int)sps);
	float ring = 0; for (int i = (int)(sps * 0.7f); i < (int)sps; i++) ring = fmaxf(ring, fabsf(L[i]));
	printf("gate tail %.4f vs no gate %.4f\n", tail, ring);
	check(tail < ring * 0.5f, "step gate works with the COLOR bit");
	for (int i = 1; i < (int)sps; i++) if (fabsf(L[i] - L[i - 1]) > 0.5f) { check(0, "no clicks"); return 1; }
	return fails ? 1 : 0;
}
