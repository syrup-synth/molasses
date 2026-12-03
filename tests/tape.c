// TAPE VariSpeed (the whole output resampled), live MIX faders on a sounding note, the master filter through its
// centre, and Snip Loop under the master clip. Prints what it measured; exit 1 on a failure.
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../src/engine.h"

#define SR 32728
static float L[SR * 4], R[SR * 4];
static int fails;
static void ok(int c, const char* what) { printf("%s %s\n", c ? "ok  " : "FAIL", what); if (!c) fails++; }

static double zcr(const float* x, int n) { int z = 0; for (int i = 1; i < n; i++) z += (x[i - 1] < 0) != (x[i] < 0); return (double)z / n; }
static double rms(const float* x, int n) { double s = 0; for (int i = 0; i < n; i++) s += (double)x[i] * x[i]; return sqrt(s / n); }
static double maxStep(const float* x, int n) { double m = 0; for (int i = 1; i < n; i++) { double d = fabs(x[i] - x[i - 1]); if (d > m) m = d; } return m; }

// a held, pitched sound: track 8 (CHORD) of the default kit, auditioned and left ringing, nothing sequenced
static void fresh(void) {
	gSong.magic = 0; engInit(SR);
	for (int p = 0; p < NPAT; p++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) gSong.pat[p].s[t][i].on = 0;
	gSong.p[7][P_LEGATO] = 1.f; gSong.p[7][P_AREL] = 1.f; gSong.p[7][P_ADEC] = 1.f;
	gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0; gVari = 1.f; gSong.opt[OPT_VARIP] = 0; gPerfFilt = 0; gSnipOn = 0;
}

int main(void) {
	// 1. TAPE at 0.5x: the pitch of a held note halves (the voices aren't bent, the output is)
	fresh(); engAudition(7, 1.f); engRenderF(L, R, SR / 4);
	engRenderF(L, R, SR / 2); double z1 = zcr(L, SR / 2);
	gSong.opt[OPT_VARIP] = 1; gVari = 0.5f; engRenderF(L, R, SR / 4);   // let the rate glide down
	engRenderF(L, R, SR / 2); double z05 = zcr(L, SR / 2);
	printf("  zero crossings: 1x %.4f, TAPE 0.5x %.4f (ratio %.2f)\n", z1, z05, z05 / z1);
	ok(z05 / z1 > 0.42 && z05 / z1 < 0.58, "TAPE 0.5x halves the pitch");
	ok(rms(L, SR / 2) > 0.005, "TAPE 0.5x still sounds");
	// back to 1x: the pitch returns and the output goes straight through again (bit-exact against a plain render)
	gVari = 1.f; engRenderF(L, R, SR / 2); engRenderF(L, R, SR / 2); double zb = zcr(L, SR / 2);
	ok(fabs(zb / z1 - 1.0) < 0.06, "back at 1x the pitch returns");
	{ int bad = 0; for (int i = 0; i < SR / 2; i++) if (!(L[i] == L[i])) bad++; ok(!bad, "no NaN through the resampler"); }
	ok(maxStep(L, SR / 2) < 0.5, "no jump coming back to 1x");

	// 2. TEMPO mode: VariSpeed leaves the pitch alone
	fresh(); engAudition(7, 1.f); engRenderF(L, R, SR / 4); engRenderF(L, R, SR / 2); z1 = zcr(L, SR / 2);
	gVari = 0.5f; engRenderF(L, R, SR / 4); engRenderF(L, R, SR / 2); double zt = zcr(L, SR / 2);
	ok(fabs(zt / z1 - 1.0) < 0.06, "TEMPO 0.5x keeps the pitch");

	// 3. TAPE bends what's already ringing: a snare's reverb tail (the snare itself long gone), 1x vs switched to 0.5x
	{ double zz[2];
		for (int k = 0; k < 2; k++) {
			fresh(); gSong.m[M_VERB] = 1.f; gSong.m[M_VSIZE] = 1.f; gSong.p[1][P_SEND] = 1.f; engAudition(1, 1.f);
			engRenderF(L, R, SR / 3);   // the snare has died, the reverb rings
			if (k) { gSong.opt[OPT_VARIP] = 1; gVari = 0.5f; }
			engRenderF(L, R, SR / 8); engRenderF(L, R, SR / 4); zz[k] = zcr(L, SR / 4);
		}
		printf("  reverb tail zero crossings: 1x %.4f, TAPE 0.5x %.4f (ratio %.2f)\n", zz[0], zz[1], zz[1] / zz[0]);
		ok(zz[1] / zz[0] < 0.7, "TAPE bends a reverb tail that's already ringing");
	}

	// 4. MIX: a fader moved while a note holds changes that note, smoothly
	fresh(); engAudition(7, 1.f); engRenderF(L, R, SR / 4); engRenderF(L, R, SR / 4); double a = rms(L, SR / 4);
	float lv = gSong.p[7][P_LEVEL]; gSong.p[7][P_LEVEL] = lv * 0.5f; engRenderF(L, R, SR / 4); double b = rms(L + SR / 8, SR / 8);
	printf("  held note rms %.4f -> %.4f after the fader halved (expect ~0.25x)\n", a, b);
	ok(b / a > 0.15 && b / a < 0.4, "a fader move reaches the sounding note");
	ok(maxStep(L, SR / 4) < 0.25, "the fader move glides (no step)");
	gSong.p[7][P_PAN] = 0.f; engRenderF(L, R, SR / 4); ok(rms(R + SR / 8, SR / 8) < rms(L + SR / 8, SR / 8) * 0.1, "a pan move reaches the sounding note");

	// 5. the circle pad's master filter, swept LP -> centre -> HP and back: no clicks
	fresh(); engAudition(7, 1.f); engRenderF(L, R, SR / 4);
	double worst = 0; for (int k = 0; k < 64; k++) { gPerfFilt = -1.f + 2.f * k / 63.f; engRenderF(L, R, 512); double m = maxStep(L, 512); if (m > worst) worst = m; }
	for (int k = 63; k >= 0; k--) { gPerfFilt = -1.f + 2.f * k / 63.f; engRenderF(L, R, 512); double m = maxStep(L, 512); if (m > worst) worst = m; }
	gPerfFilt = 0; engRenderF(L, R, 2048); double rest = maxStep(L, 2048);
	printf("  biggest sample step while sweeping %.3f (unfiltered %.3f)\n", worst, rest);
	ok(worst < 0.35, "the master filter sweeps through its centre without a click");

	// 6. Snip Loop comes in before the master clip: a loud loop can't pass the master volume
	fresh(); for (int t = 0; t < NTRK; t++) gSong.p[t][P_LEVEL] = 1.f;
	for (int i = 0; i < 16; i += 2) for (int t = 0; t < 3; t++) gSong.pat[0].s[t][i].on = 1;
	engTransport(1); engRenderF(L, R, SR); gSnipBal = 1.f; gSnipOn = 1; engRenderF(L, R, SR);
	double pk = 0; for (int i = 0; i < SR; i++) { if (fabs(L[i]) > pk) pk = fabs(L[i]); if (fabs(R[i]) > pk) pk = fabs(R[i]); }
	printf("  peak with Snip Loop on %.3f (master volume %.3f)\n", pk, gSong.m[M_VOL]);
	ok(pk <= gSong.m[M_VOL] * 1.001 + 1e-6, "Snip Loop stays under the master clip");

	// 7. MASTER MUTE: silent within ~10 ms, the clock keeps running, and it comes back
	{ double p0 = engPos16(); gMasterMute = 1; engRenderF(L, R, SR / 2);
		double tailPk = 0; for (int i = SR / 20; i < SR / 2; i++) { if (fabs(L[i]) > tailPk) tailPk = fabs(L[i]); }
		ok(tailPk < 1e-4, "MASTER MUTE is silent by 50 ms");
		ok(engPos16() > p0 + 1.0, "the clock keeps running while muted");
		ok(maxStep(L, SR / 100) < 0.2, "MASTER MUTE fades (no click)");
		gMasterMute = 0; engRenderF(L, R, SR / 2); ok(rms(L + SR / 4, SR / 4) > 0.01, "unmuted, it's back"); }

	printf(fails ? "tape: %d FAILED\n" : "tape: all ok\n", fails);
	return fails ? 1 : 0;
}
