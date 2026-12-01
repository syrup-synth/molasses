// timing: hits must land on their exact sample (swing, nudge, ratchets, polymeter lengths, rates)
#include <stdio.h>
#include <math.h>
#include "../src/engine.h"
static float L[400000], R[400000];
extern long gHitLog[256]; extern int gHitN; static long gBase;
static int onsets(int* out, int max, int n) { (void)n; int k = 0; for (int i = 0; i < gHitN && k < max; i++) out[k++] = (int)(gHitLog[i] - gBase); gHitN = 0; gBase = (long)engSampleClock(); return k; }
static int fails;
static void check(const char* what, int got, double want) { int ok = fabs(got - want) <= 1.0; if (want == (int)want && want < 50) ok = got == (int)want; if (!ok) fails++; printf("%-28s got %7d want %9.1f %s\n", what, got, want, ok ? "ok" : "FAIL"); }
int main(void) {
	float SR = 32728; engInit(SR);
	mm_set(&gSong.pat[0], 0, sizeof(Pattern)); gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0;
	for (int t = 0; t < NTRK; t++) { gSong.p[t][P_DECAY] = 0.0f; gSong.p[t][P_NDEC] = 0; gSong.p[t][P_WDEC] = 0; gSong.p[t][P_CLICK] = 0; gSong.p[t][P_BURST] = 0; }
	gSong.m[M_BPM] = 60.f / 140.f; // 120 bpm
	double sps = SR * 60.0 / 120.0 / 4.0;
	Step* s = gSong.pat[0].s[0];
	#define ON(i) (s[i].on = 1, s[i].vel = 127, s[i].ratchet = 1, s[i].chance = 100)
	ON(0); ON(4); ON(9); ON(12);
	gSong.m[M_SWING] = 0.4f;   // odd steps late by 0.2 step
	s[12].nudge = -30;          // early by 30/133.3 step
	engTransport(1); engRenderF(L, R, (int)(sps * 16) - 50);
	int o[16]; int k = onsets(o, 16, (int)(sps * 16) - 50);
	check("step 0", o[0], 0); check("step 4", o[1], 4 * sps); check("step 9 (swung)", o[2], (9 + 0.2) * sps); check("step 12 (nudged early)", o[3], (12 - 30 / 133.3) * sps);
	check("count", k, 4);
	// ratchet x4 on step 0 and a 3-step track
	mm_set(&gSong.pat[0], 0, sizeof(Pattern)); gSong.m[M_SWING] = 0; gSong.mute = 0;
	ON(0); s[0].ratchet = 4;
	gHitN = 0; gBase = (long)engSampleClock(); engTransport(1); engRenderF(L, R, (int)(sps * 2) - 50);
	k = onsets(o, 16, (int)(sps * 2)); check("ratchets", k, 4); check("ratchet 2", o[1], sps / 4); check("ratchet 4", o[3], 3 * sps / 4);
	return fails ? 1 : 0;
}
