// MOLC Tier 2: AUTO FILL, MOTION SMOOTH, groove tables, BRAIN, the DRNK / SKIP / CONV play orders, RMP+ / RMP- / LK12.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
extern long gHitLog[256]; extern float gHitVel[256]; extern int gHitN;
static float L[1 << 18], R[1 << 18];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728; static float sps;
static float pitch(int a, int n) {
	double first = -1, last = -1; int zc = 0;
	for (int i = a + 1; i < a + n; i++) if (L[i - 1] < 0 && L[i] >= 0) { double x = (i - 1) + (double)(-L[i - 1]) / (double)(L[i] - L[i - 1]); if (first < 0) first = x; last = x; zc++; }
	return zc > 1 ? (float)((zc - 1) * SR / (last - first)) : 0.f;
}
static double bright(int a, int n) { double s = 0, d = 0; for (int i = a + 1; i < a + n; i++) { double x = L[i] - L[i - 1]; d += x * x; s += (double)L[i] * L[i]; } return d / (s + 1e-12); }
static void clearAll(void) {
	for (int q = 0; q < NPAT; q++) { memset(&gSong.pat[q], 0, sizeof(Pattern)); gSong.nlocks[q] = 0; }
	gSong.curPat = 0; gSong.songOn = 0; gSong.m[M_SWING] = 0; gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0;
	gSong.autoFill = 0; gSong.smoothMask = 0; gSong.brainMask = 0; memset(gSong.groove, 0, sizeof gSong.groove); memset(gSong.brainRoot, 0, sizeof gSong.brainRoot);
	for (int t = 0; t < NTRK; t++) { float* p = gSong.p[t]; p[P_LEN] = 15.f / 127; p[P_RATE] = 7.f / 11; p[P_DIR] = 0; p[P_DICE] = 1; p[P_TSWING] = 0; p[P_GATE] = 0; p[P_LEVEL] = t ? 0 : 0.7f; p[P_SEND] = 0; p[P_SCK] = 0; p[P_DRIFT] = 0; }
}
static void tone(int t) {
	float* p = gSong.p[t]; p[P_STRUCT] = 0; p[P_WAVE] = 0; p[P_NOISE] = 0; p[P_CLICK] = 0; p[P_SYR] = 0; p[P_BASS] = 0; p[P_O2] = 0; p[P_TICK] = 0;
	p[P_BODY] = 1; p[P_SHAPE] = 0; p[P_DECAY] = 1; p[P_DROP] = 0; p[P_DRIVE] = 0; p[P_FILTER] = 1; p[P_FTYPE] = 0; p[P_VEL] = 0; p[P_TUNE] = (45.f - 24) / 72; p[P_TRANSP] = 0.5f; p[P_MDEST] = 0;
}
static Step* on(int t, int i) { Step* s = &gSong.pat[0].s[t][i]; s->on = STEP_TRIG; s->vel = 100; s->ratchet = 1; s->chance = 100; return s; }
static void playFor(float steps) { engTransport(0); engRenderF(L, R, 64); gHitN = 0; engTransport(1); engRenderF(L, R, (int)(sps * steps)); }
int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); sps = SR * 60.f / 120.f / 4.f;
	{   // AUTO FILL 2B: a FILL step plays in bars 2 and 4 only
		clearAll(); tone(0); on(0, 0)->chance = (u8)(101 + COND_FILL); Step* nf = on(0, 8); nf->chance = (u8)(101 + COND_NOTFILL); nf->vel = 60;
		gSong.autoFill = 1; playFor(63.5f); int fill = 0, nofill = 0; for (int i = 0; i < gHitN; i++) { if (gHitVel[i] < 0.6f) nofill++; else fill++; }
		gSong.autoFill = 0; playFor(63.5f); int off = gHitN;
		printf("  AUTO FILL 2B: %d FILL hits, %d !FILL hits over 4 bars; off: %d hits\n", fill, nofill, off);
		check(fill == 2 && nofill == 2 && off == 4, "AUTO FILL: the last bar of every 2");
	}
	{   // MOTION SMOOTH: a locked cutoff glides toward the next lock across the steps between
		clearAll(); tone(0); float* p = gSong.p[0]; p[P_BODY] = 0; p[P_WAVE] = 1; p[P_TABLE] = 0; p[P_POS] = 1; p[P_FTYPE] = 1.f / (NFTYPE - 1); p[P_FRES] = 0.1f; p[P_FENV] = 0.5f; p[P_FKEY] = 0;
		on(0, 0); engLockSet(0, 0, 0, P_FCUT, 0.2f); engLockSet(0, 0, 8, P_FCUT, 0.85f);
		gSong.smoothMask = 0; playFor(8); double a0 = bright((int)(sps * 0.5f), (int)(sps)), a1 = bright((int)(sps * 6.5f), (int)(sps));
		gSong.smoothMask = 1; playFor(8); double b0 = bright((int)(sps * 0.5f), (int)(sps)), b1 = bright((int)(sps * 6.5f), (int)(sps));
		printf("  SMOOTH: off %.4f > %.4f, on %.4f > %.4f\n", a0, a1, b0, b1);
		check(a1 < a0 * 1.5 && b1 > b0 * 3, "MOTION SMOOTH: cutoff glides to the next lock");
	}
	{   // groove tables: MPC62 pushes the odd 16ths a quarter step late, PUSH pulls everything early
		clearAll(); tone(0); for (int i = 0; i < 16; i++) on(0, i);
		gSong.groove[0] = GROOVE_MPC62; playFor(4.6f);
		double d01 = (double)(gHitLog[1] - gHitLog[0]) / sps, d12 = (double)(gHitLog[2] - gHitLog[1]) / sps;
		gSong.groove[0] = GROOVE_PUSH; playFor(4.6f); double d12p = (double)(gHitLog[2] - gHitLog[1]) / sps;
		printf("  MPC62: %.3f %.3f steps apart; PUSH: %.3f\n", d01, d12, d12p);
		check(fabs(d01 - 1.24) < 0.01 && fabs(d12 - 0.76) < 0.01 && fabs(d12p - 1.0) < 0.01, "GROOVE tables");
	}
	{   // BRAIN: +2 scale degrees in C major moves A2 up to C3
		clearAll(); tone(0); on(0, 0); gSong.opt[OPT_SCALE] = 1; gSong.opt[OPT_KEY] = 0;
		gSong.brainRoot[0] = 2; gSong.brainMask = 0; playFor(4); float f0 = pitch((int)(sps * 0.5f), (int)(sps * 3));
		gSong.brainMask = 1; playFor(4); float f1 = pitch((int)(sps * 0.5f), (int)(sps * 3));
		gSong.brainRoot[0] = -1; playFor(4); float f2 = pitch((int)(sps * 0.5f), (int)(sps * 3));
		printf("  BRAIN: off %.1f, +2 %.1f, -1 %.1f Hz\n", f0, f1, f2);
		check(fabsf(f0 - 110) < 1.5f && fabsf(f1 - 130.8f) < 1.5f && fabsf(f2 - 98.0f) < 1.5f, "BRAIN: the pattern transposes by scale degrees");
		gSong.brainMask = 0; gSong.brainRoot[0] = 0;
	}
	{   // DRNK / SKIP / CONV
		gSong.p[0][P_DIR] = (float)DIR_SKIP / (NDIR - 1); static const int sk[6] = {0, 2, 4, 1, 3, 5}; int ok = 1; for (int j = 0; j < 12; j++) ok &= engStepIdx(0, j, 6) == sk[j % 6];
		gSong.p[0][P_DIR] = (float)DIR_CONV / (NDIR - 1); static const int cv[6] = {0, 5, 1, 4, 2, 3}; for (int j = 0; j < 12; j++) ok &= engStepIdx(0, j, 6) == cv[j % 6];
		gSong.p[0][P_DIR] = (float)DIR_DRUNK / (NDIR - 1); int seen[16] = {0};
		for (int j = 0; j < 400; j++) { int k = engStepIdx(0, j, 16), d = ((k - (j % 16)) + 16) % 16; ok &= k >= 0 && k < 16 && (d == 0 || d == 1 || d == 15) && k == engStepIdx(0, j, 16); seen[k] = 1; }
		for (int k = 0; k < 16; k++) ok &= seen[k];
		gSong.p[0][P_DIR] = 0;
		check(ok, "DRNK / SKIP / CONV: in range, in order");
	}
	{   // RMP+ climbs a scale degree a pass, RMP- falls, LK12 locks on the even passes only
		clearAll(); tone(0); gSong.opt[OPT_SCALE] = 0; gSong.p[0][P_LEN] = 3.f / 127;   // 4 steps, chromatic
		Step* s = on(0, 0); s->chance = (u8)(101 + COND_RAMP_U); playFor(12);
		float u0 = pitch((int)(sps * 0.3f), (int)(sps * 3.4f)), u1 = pitch((int)(sps * 4.3f), (int)(sps * 3.4f)), u2 = pitch((int)(sps * 8.3f), (int)(sps * 3.4f));
		s->chance = (u8)(101 + COND_RAMP_D); playFor(12);
		float d1 = pitch((int)(sps * 4.3f), (int)(sps * 3.4f));
		s->chance = (u8)(101 + COND_LK12); s->lock[L_TUNE] = (u8)(1 + (int)(((57.f - 24) / 72) * 254.f + 0.5f)); playFor(12);
		float k0 = pitch((int)(sps * 0.3f), (int)(sps * 3.4f)), k1 = pitch((int)(sps * 4.3f), (int)(sps * 3.4f)), k2 = pitch((int)(sps * 8.3f), (int)(sps * 3.4f));
		printf("  RMP+: %.1f %.1f %.1f; RMP- pass 2: %.1f; LK12: %.1f %.1f %.1f Hz\n", u0, u1, u2, d1, k0, k1, k2);
		check(fabsf(u0 - 110) < 1.5f && fabsf(u1 - 116.5f) < 1.5f && fabsf(u2 - 123.5f) < 1.5f && fabsf(d1 - 103.8f) < 1.5f, "RMP+ / RMP-: a degree a pass");
		check(fabsf(k0 - 220) < 3 && fabsf(k1 - 110) < 1.5f && fabsf(k2 - 220) < 3, "LK12: locks on every other pass");
	}
	engTransport(0);
	return fails ? 1 : 0;
}
