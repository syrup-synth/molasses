// MOLA: every Sound Structure, the AMP envelope, velocity / pressure mods, LEGATO + GLIDE, 22 effects, the input and USER tables
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../src/engine.h"
static float L[80000], R[80000];
static int bad;
extern long gHitLog[256]; extern float gHitVel[256]; extern int gHitN;
static void check(int ok, const char* what) { printf("%-52s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static void clean808(void) { engStructPick(0, 2); float* q = gSong.p[0]; q[P_M1] = 1.f; q[P_M1 + 2] = 0; q[P_M1 + 3] = 0; q[P_M1 + 5] = 0; q[P_M1 + 6] = 1.f; q[P_TABLE] = 0; q[P_POS] = 0; q[P_TICK] = 0; q[P_DRIVE] = 0; q[P_FTYPE] = 0; q[P_V1D] = 0; q[P_VTHRS] = 0; }
static void fresh(void) { gSong.magic = 0; engInit(32728); gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0; gSong.m[M_VOL] = 1; }
static float peak(int a, int b) { float p = 0; for (int i = a; i < b; i++) { float x = fabsf(L[i]); if (x > p) p = x; } return p; }
static int allFinite(int n) { for (int i = 0; i < n; i++) if (!isfinite(L[i]) || !isfinite(R[i])) return 0; return 1; }
static float pitchHz(int a, int b) {   // zero crossings
	int z = 0; for (int i = a + 1; i < b; i++) if (L[i - 1] < 0 && L[i] >= 0) z++; return z * 32728.f / (b - a);
}
int main(void) {
	// every structure, default macros, on track 1 at three pitches
	for (int s = 1; s < NSTRUCT; s++) {
		int ok = 1; float pkAll = 0;
		for (int n = 0; n < 3; n++) {
			fresh(); engStructPick(0, s); gSong.p[0][P_TUNE] = 0.2f + 0.25f * n; gSong.p[0][P_TABLE] = (float)(s % 8) / (NTAB - 1);
			if (s == 22) { static short tone[30000]; for (int i = 0; i < 30000; i++) tone[i] = (short)(10000.f * sinf(6.2832f * 180.f * i / 32728.f) * (i < 12000 ? 1.f : 0.f)); engInput(tone, 30000); }
			engAudition(0, 1.f); engRenderF(L, R, 80000);
			float pk = peak(0, 80000), tail = peak(76000, 80000), dc = 0; for (int i = 0; i < 20000; i++) dc += L[i]; dc /= 20000;
			int o = allFinite(80000) && pk > 0.05f && pk < 1.5f && tail < 0.01f && fabsf(dc) < 0.05f; if (!o) printf("  tune %d: peak %.2f tail %.4f dc %.3f finite %d\n", n, pk, tail, dc, allFinite(80000)); ok &= o; if (pk > pkAll) pkAll = pk;
		}
		char w[80]; snprintf(w, 80, "structure %2d %-12s (peak %.2f)", s, engStructName(s), pkAll); check(ok, w);
	}
	// every macro of every structure, swept 0 and 1: nothing blows up
	{ int ok = 1; for (int s = 1; s < NSTRUCT; s++) for (int k = 0; k < 8; k++) for (int e = 0; e < 2; e++) {
		fresh(); engStructPick(0, s); gSong.p[0][P_M1 + k] = (float)e; engAudition(0, 1.f); engRenderF(L, R, 20000);
		float pk = peak(0, 20000); if (!allFinite(20000) || pk > 3.f) { ok = 0; printf("  struct %d macro %d = %d: peak %.2f\n", s, k, e, pk); } }
	  check(ok, "every macro at its ends: finite, bounded"); }
	// AMP: attack slows the start, decay sets the length
	{ fresh(); clean808(); gSong.p[0][P_AATK] = 0.6f; engAudition(0, 1.f); engRenderF(L, R, 40000);
	  float early = peak(0, 300), later = peak(3000, 6000); check(early < later * 0.5f, "A.ATK: a slow attack");
	  fresh(); clean808(); gSong.p[0][P_ADEC] = 0.3f; engAudition(0, 1.f); engRenderF(L, R, 40000); float shortT = peak(20000, 24000);
	  fresh(); clean808(); gSong.p[0][P_ADEC] = 0.8f; engAudition(0, 1.f); engRenderF(L, R, 40000); float longT = peak(20000, 24000);
	  check(longT > shortT * 4.f, "A.DEC: longer rings longer"); }
	// CURVE: fuller holds more level halfway down
	{ fresh(); clean808(); gSong.p[0][P_LEVEL] = 0.3f; gSong.p[0][P_ADEC] = 0.2f; engAudition(0, 1.f); engRenderF(L, R, 40000); float e0 = peak(6000, 8000);
	  fresh(); clean808(); gSong.p[0][P_LEVEL] = 0.3f; gSong.p[0][P_ADEC] = 0.2f; gSong.p[0][P_ACURV] = 1.f; engAudition(0, 1.f); engRenderF(L, R, 40000); float e1 = peak(6000, 8000);
	  printf("  curve: %.3f -> %.3f\n", e0, e1); check(e1 > e0 * 1.5f, "CURVE: fuller holds the level"); }
	// velocity > MACRO (KICK 808 PUNCH) and > LEVEL: hard hits differ from soft ones by more than the VEL knob
	{ fresh(); engStructPick(0, 23); gSong.p[0][P_VEL] = 0; gSong.p[0][P_V1D] = 16.f / (NMT - 1); gSong.p[0][P_V1A] = 1.f;   // LEVEL, +100%
	  gSong.p[0][P_LEVEL] = 0.4f; engAudition(0, 0.1f); engRenderF(L, R, 8000); float soft = peak(0, 8000);
	  fresh(); engStructPick(0, 23); gSong.p[0][P_VEL] = 0; gSong.p[0][P_V1D] = 16.f / (NMT - 1); gSong.p[0][P_V1A] = 1.f; gSong.p[0][P_LEVEL] = 0.4f; engAudition(0, 1.f); engRenderF(L, R, 8000); float hard = peak(0, 8000);
	  check(hard > soft * 2.f, "VELOCITY > LEVEL"); }
	// pressure: a live target (PITCH) moves the note while it sounds
	{ fresh(); clean808(); gSong.p[0][P_ADEC] = 0.9f; gSong.p[0][P_TABLE] = 0; gSong.p[0][P_M1 + 1] = 0; gSong.p[0][P_M1 + 3] = 0;
	  gSong.p[0][P_P1D] = 1.f / (NMT - 1); gSong.p[0][P_P1A] = 0.5f + 0.5f * (12.f / 48.f);   // PITCH, +1 octave at full pressure
	  gPress[0] = 0; engAudition(0, 1.f); engRenderF(L, R, 16000); float f0 = pitchHz(4000, 16000);
	  gPress[0] = 1.f; engRenderF(L, R, 16000); float f1 = pitchHz(4000, 16000); gPress[0] = 0;
	  printf("  pressure: %.0f Hz -> %.0f Hz\n", f0, f1); check(f1 > f0 * 1.8f && f1 < f0 * 2.2f, "PRESSURE > PITCH while it sounds"); }
	// the mod envelope LOOP: an LFO (the pitch keeps coming back)
	{ fresh(); clean808();
	  gSong.p[0][P_MDEST] = 0; gSong.p[0][P_MAMT] = 0.7f; gSong.p[0][P_MATK] = 0.3f; gSong.p[0][P_MDEC] = 0.3f; gSong.p[0][P_MLOOP] = 1.f;
	  engAudition(0, 1.f); engRenderF(L, R, 80000); float lo = 1e9f, hi = 0; for (int w = 60000; w < 78000; w += 1000) { float f = pitchHz(w, w + 1000); if (f < lo) lo = f; if (f > hi) hi = f; }
	  printf("  loop, late in the note: %.0f .. %.0f Hz\n", lo, hi); check(hi > lo * 1.3f, "M.LOOP: still moving late in the note"); }
	// LEGATO + GLIDE: the second note doesn't restart, and slides
	{ fresh(); clean808(); gSong.p[0][P_LEGATO] = 1.f; gSong.p[0][P_SGLIDE] = 0.5f; gSong.p[0][P_M1 + 1] = 0.9f;
	  gSong.p[0][P_TUNE] = 0.5f; engAuditionNote(0, 1.f, 60, 0); engRenderF(L, R, 16000); float f0 = pitchHz(6000, 16000);
	  engAuditionNote(0, 1.f, 72, 0); engRenderF(L, R, 40000); float mid = pitchHz(0, 3000), f1 = pitchHz(30000, 40000);
	  printf("  glide: %.0f -> %.0f (just after: %.0f)\n", f0, f1, mid); check(f1 > f0 * 1.9f && mid < f1 * 0.9f, "LEGATO + GLIDE"); engNoteOff(0); }
	// 22 effects: every type on EFX 1 with a track through it, knobs at their ends: finite, bounded, not silent
	{ int ok = 1; for (int ty = 1; ty < NEFX; ty++) for (int e = 0; e < 3; e++) {
		fresh(); gSong.fx[FX_E1T] = (float)ty / (NEFX - 1); for (int k = 0; k < 3; k++) gSong.fx[FX_E1A + k] = e == 0 ? 0.f : e == 1 ? 1.f : 0.5f;
		gSong.p[1][P_BUS] = 0.5f; engAudition(1, 1.f); engRenderF(L, R, 30000);
		float pk = 0; for (int i = 0; i < 30000; i++) { float a = fabsf(L[i]) > fabsf(R[i]) ? fabsf(L[i]) : fabsf(R[i]); if (a > pk) pk = a; }
		if (!allFinite(30000) || pk > 1.2f || (e == 2 && pk < 0.01f)) { ok = 0; char n[16]; engFmtFx(FX_E1T, gSong.fx[FX_E1T], n); printf("  %s knobs %d: peak %.2f\n", n, e, pk); } }
	  check(ok, "22 insert effects"); }
	// the input: a 220 Hz tone in, heard on the mix (and on EFX 2, 12-bit)
	{ fresh(); static short in[16000]; for (int i = 0; i < 16000; i++) in[i] = (short)(12000.f * sinf(6.2832f * 220.f * i / 32728.f));
	  engInput(in, 16000); engRenderF(L, R, 16000); float off = peak(0, 16000);
	  fresh(); gSong.fx[FX_INLV] = 0.7f; engInput(in, 16000); engRenderF(L, R, 16000); float on = peak(0, 16000), f = pitchHz(2000, 16000);
	  fresh(); gSong.fx[FX_INLV] = 0.7f; gSong.fx[FX_INBUS] = 1.f; gSong.fx[FX_E2T] = 5.f / (NEFX - 1); engInput(in, 16000); engRenderF(L, R, 16000); float e2 = peak(0, 16000);
	  printf("  input: off %.3f on %.2f (%.0f Hz) via EFX 2 12-bit %.2f\n", off, on, f, e2); check(off < 0.001f && on > 0.1f && fabsf(f - 220.f) < 10.f && e2 > 0.05f, "INPUT: level, bus"); }
	// sampling a USER table from the input
	{ fresh(); static short in[40000]; for (int i = 0; i < 40000; i++) in[i] = (short)(9000.f * sinf(6.2832f * 128.f * i / 32728.f) + 4000.f * sinf(6.2832f * 384.f * i / 32728.f));
	  engSampleTable(2); for (int k = 0; k < 40; k++) { engInput(in + k * 1000, 1000); engRenderF(L, R, 1000); }
	  int st = engSampleState(); float pk = 0; int nz = 0; for (int f = 0; f < TFR; f++) for (int i = 0; i < TLEN; i++) { float v = gTables[NTAB9 + 2][f][i]; if (fabsf(v) > pk) pk = fabsf(v); nz += gSong.utab[2][f][i] != 0; }
	  check(st == 100 && pk > 0.98f && pk <= 1.f && nz > 1000, "SAMPLE: the input into USER 3");
	  // and a wavetable file's cycles (2048 each)
	  static short wt[2048 * 8]; for (int c = 0; c < 8; c++) for (int i = 0; i < 2048; i++) wt[c * 2048 + i] = (short)(20000.f * sinf(6.2832f * (c + 1) * i / 2048.f));
	  engUserTableFromPcm(0, wt, 2048 * 8); int z0 = 0, z15 = 0; for (int i = 1; i < TLEN; i++) { z0 += gTables[NTAB9][0][i - 1] < 0 && gTables[NTAB9][0][i] >= 0; z15 += gTables[NTAB9][15][i - 1] < 0 && gTables[NTAB9][15][i] >= 0; }
	  printf("  wavetable file: frame 1 crosses %d, frame 16 crosses %d\n", z0, z15); check(z0 <= 1 && z15 >= 7, "a .wav wavetable into USER 1"); }
	// DRIFT: hits move off the grid and wander in velocity, bounded (and stay exact at DRIFT = 0)
	{ fresh(); gSong.p[0][P_DRIFT] = 0.f; engSetBpm(120);
	  for (int i = 0; i < 16; i++) { gSong.pat[0].s[0][i].on = i % 4 == 0; gSong.pat[0].s[0][i].vel = 96; } for (int t = 1; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) gSong.pat[0].s[t][i].on = 0;
	  gHitN = 0; engTransport(1); engRenderF(L, R, 66000); float v0min = 2.f, v0max = 0.f;
	  for (int k = 0; k < gHitN; k++) { if (gHitVel[k] < v0min) v0min = gHitVel[k]; if (gHitVel[k] > v0max) v0max = gHitVel[k]; }
	  engTransport(0);
	  gSong.p[0][P_DRIFT] = 1.f;
	  long base = (long)engSampleClock(); gHitN = 0; engTransport(1); engRenderF(L, R, 66000); engRenderF(L, R, 66000); float sps = 32728.f * 60.f / 120.f / 4.f; int hits = 0, off = 0; float worst = 0, vmin = 2.f, vmax = 0.f;
	  for (int k = 0; k < gHitN; k++) { float st = (float)(gHitLog[k] - base) / sps, ph = st - 4.f * floorf(st / 4.f + 0.5f); hits++; if (fabsf(ph) > 0.02f) off++; if (fabsf(ph) > worst) worst = fabsf(ph);
	    if (gHitVel[k] < vmin) vmin = gHitVel[k];
	    if (gHitVel[k] > vmax) vmax = gHitVel[k]; }
	  printf("  drift: %d hits, %d off-grid (worst %.2f st), vel %.2f..%.2f (at 0: %.2f..%.2f)\n", hits, off, worst, vmin, vmax, v0min, v0max);
	  check(hits >= 6 && off >= 2 && worst < 0.3f && (v0max - v0min) < 1e-4f && (vmax - vmin) > 0.15f && vmin >= 0.08f && vmax <= 1.f, "DRIFT (timing + velocity)"); engTransport(0); }
	// V.THRS (velocity threshold): soft hit below cutoff stays at base pitch, hard hit above shifts up
	{ fresh(); clean808();
	  gSong.p[0][P_V1D] = 1.f / (NMT - 1); gSong.p[0][P_V1A] = 1.f; gSong.p[0][P_VTHRS] = 0.7f;
	  engAudition(0, 0.4f); engRenderF(L, R, 16000); float fSoft = pitchHz(2000, 14000);
	  fresh(); clean808();
	  gSong.p[0][P_V1D] = 1.f / (NMT - 1); gSong.p[0][P_V1A] = 1.f; gSong.p[0][P_VTHRS] = 0.7f;
	  engAudition(0, 1.0f); engRenderF(L, R, 16000); float fHard = pitchHz(2000, 14000);
	  printf("  V.THRS 70%%: vel 0.4 -> %.0f Hz, vel 1.0 -> %.0f Hz\n", fSoft, fHard);
	  check(fHard > fSoft * 1.3f, "V.THRS velocity threshold"); }
	// A.SPD (aftertouch slew): instant vs smoothed pressure ramp
	{ fresh(); clean808();
	  gSong.p[0][P_P1D] = 1.f / (NMT - 1); gSong.p[0][P_P1A] = 0.75f; gSong.p[0][P_ASPD] = 0.f;
	  gPress[0] = 1.f; engAudition(0, 1.f); engRenderF(L, R, 4000); float fInst = pitchHz(500, 3500);
	  fresh(); clean808();
	  gSong.p[0][P_P1D] = 1.f / (NMT - 1); gSong.p[0][P_P1A] = 0.75f; gSong.p[0][P_ASPD] = 0.85f;
	  gPress[0] = 1.f; engAudition(0, 1.f); engRenderF(L, R, 24000); float fEarly = pitchHz(500, 3500), fLate = pitchHz(18000, 23000);
	  gPress[0] = 0.f;
	  printf("  A.SPD: inst %.0f Hz, slew early %.0f -> late %.0f Hz\n", fInst, fEarly, fLate);
	  check(fEarly < fInst * 0.6f && fLate > fEarly * 1.4f, "A.SPD aftertouch slew"); }
	// Mod Env DELAY + 2nd target (M.DEL, M.DST2, M.AMT2)
	{ fresh(); clean808();
	  gSong.p[0][P_MDEST2] = 1.f / NMDEST; gSong.p[0][P_MAMT2] = 0.75f;   // 2nd target = PITCH +50% (+2 oct)
	  gSong.p[0][P_MDEL] = 0.65f; gSong.p[0][P_MATK] = 0.f; gSong.p[0][P_MDEC] = 0.9f;
	  engAudition(0, 1.f); engRenderF(L, R, 24000); float fPre = pitchHz(500, 4000), fPost = pitchHz(14000, 22000);
	  printf("  M.ENV2 + M.DEL: pre-delay %.0f Hz, post-delay %.0f Hz\n", fPre, fPost);
	  check(fPost > fPre * 1.5f, "Mod Env DELAY + 2nd target"); }
	// WT scan retrigger ON (RETR) vs OFF (FREE)
	{ static float a1[2048], a2[2048];
	  fresh(); gSong.p[0][P_WAVE] = 1.f; gSong.p[0][P_BODY] = 0; gSong.p[0][P_NOISE] = 0; gSong.p[0][P_CLICK] = 0;
	  gSong.p[0][P_TABLE] = 5.f / (NTAB - 1); gSong.p[0][P_POS] = 0.f; gSong.p[0][P_SCAN] = 1.f; gSong.p[0][P_STIME] = 0.4f; gSong.p[0][P_O1SMODE] = 3.f / (NSMODE - 1);
	  gSong.p[0][P_WTFREE] = 0.f;
	  engAudition(0, 1.f); engRenderF(L, R, 2048); memcpy(a1, L, sizeof(a1)); engRenderF(L, R, 20000);
	  engAudition(0, 1.f); engRenderF(L, R, 2048); memcpy(a2, L, sizeof(a2));
	  float dRetr = 0; for (int i = 0; i < 2048; i++) dRetr += fabsf(a1[i] - a2[i]); dRetr /= 2048.f;
	  gSong.p[0][P_WTFREE] = 1.f;
	  engRenderF(L, R, 20000);
	  engAudition(0, 1.f); engRenderF(L, R, 2048); memcpy(a1, L, sizeof(a1)); engRenderF(L, R, 12000);
	  engAudition(0, 1.f); engRenderF(L, R, 2048); memcpy(a2, L, sizeof(a2));
	  float dFree = 0; for (int i = 0; i < 2048; i++) dFree += fabsf(a1[i] - a2[i]); dFree /= 2048.f;
	  printf("  WT SCAN.R diff: RETR %.5f, FREE %.4f\n", dRetr, dFree);
	  check(dRetr < 0.002f && dFree > 0.02f, "WT scan retrigger RETR vs FREE"); }
	// 32 scales: strictly ascending valid MIDI notes across all 16 pads
	{ int ok = 1;
	  for (int sc = 0; sc < NSCALE; sc++) {
		int prev = 0;
		for (int p = 0; p < 16; p++) {
			int nt = engScaleNote(sc, 0, 5, p);
			if (nt < 1 || nt > 127 || (p > 0 && nt < prev)) ok = 0;
			prev = nt;
		}
	  }
	  int h0 = engScaleNote(22, 0, 5, 0), h2 = engScaleNote(22, 0, 5, 2), f1 = engScaleNote(31, 0, 5, 1);
	  printf("  32 scales: HIRAJOSH C=%d Eb=%d, 5TH INT G=%d\n", h0, h2, f1);
	  check(ok && NSCALE == 32 && h0 == 60 && h2 == 63 && f1 == 67, "32 scales valid and ordered"); }
	printf(bad ? "STRUCT: %d FAILED\n" : "structures ok\n", bad);
	return bad != 0;
}
