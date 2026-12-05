// Phase 1 sound: the 64 tables, OSC 2, the 16 scan modes, noise colours, the tick, the filter types, the mod envelope
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
static float L[1 << 16], R[1 << 16];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728;
static void quiet(void) { for (int t = 0; t < NTRK; t++) { float* p = gSong.p[t]; p[P_WAVE] = p[P_BODY] = p[P_NOISE] = p[P_CLICK] = p[P_SYR] = p[P_BASS] = p[P_O2] = p[P_TICK] = 0; p[P_DRIVE] = 0; p[P_CRUSH] = 0; p[P_FILTER] = 1; p[P_SEND] = 0; p[P_LEVEL] = 0.7f; p[P_VEL] = 0; p[P_FTYPE] = 0; p[P_MAMT] = 0.5f; } gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0; gSong.x[X_ENS] = 0; gSong.x[X_TAPE] = 0; }
static int hit(int n) { engRenderF(L, R, 30000); engAudition(0, 1.f); engRenderF(L, R, n); int bad = 0; for (int i = 0; i < n; i++) if (L[i] != L[i] || fabsf(L[i]) > 4) bad = 1; return bad; }
static float rms(int a, int b) { double s = 0; for (int i = a; i < b; i++) s += L[i] * L[i]; return (float)sqrt(s / (b - a)); }
static float hf(int a, int b) { double s = 0, d = 0; for (int i = a + 1; i < b; i++) { double x = L[i] - L[i - 1]; d += x * x; s += L[i] * L[i]; } return (float)(d / (s + 1e-12)); }   // brightness: slope energy / energy
static float pitch(int a, int n) { int zc = 0; for (int i = a + 1; i < a + n; i++) if (L[i - 1] < 0 && L[i] >= 0) zc++; return zc * SR / n; }
int main(void) {
	gSong.magic = 0; engInit(SR); quiet();
	int ok = 1; for (int t = 0; t < NTAB; t++) for (int f = 0; f < TFR; f++) { float pk = 0; for (int i = 0; i < TLEN; i++) { float v = gTables[t][f][i]; if (v != v) ok = 0; if (fabsf(v) > pk) pk = fabsf(v); } if (pk < 0.99f || pk > 1.01f) { ok = 0; printf("  table %d frame %d peak %.2f\n", t, f, pk); } }
	check(ok, "64 tables, every frame normalised");
	float* p = gSong.p[0];
	// every table through the voice
	ok = 1; p[P_WAVE] = 1; p[P_DECAY] = 0.5f; p[P_WDEC] = 1; p[P_TUNE] = 0.5f;
	for (int t = 0; t < NTAB; t++) { p[P_TABLE] = (float)t / (NTAB - 1); p[P_POS] = 0.7f; ok &= !hit(4000) && rms(0, 4000) > 0.01f; }
	check(ok, "every table sounds");
	// OSC 2 an octave up
	quiet(); p[P_O2] = 1; p[P_O2TAB] = 0; p[P_O2POS] = 0; p[P_O2SEMI] = (24.f + 12.f) / 48; p[P_O2DEC] = 1; p[P_TUNE] = (45.f - 24) / 72;   // A2 = 110 Hz
	hit(16000); float f2 = pitch(2000, 8000); printf("  OSC 2 +12: %.0f Hz (220)\n", f2); check(fabsf(f2 - 220) < 12, "OSC 2 SEMI");
	// the 16 scan modes on OSC 2
	ok = 1; p[P_O2TAB] = 16.f / (NTAB - 1); p[P_O2POS] = 0; p[P_O2SCAN] = 1; p[P_O2STIME] = 0.4f; float base = 0;
	for (int m = 0; m < NSMODE; m++) { p[P_O2SMODE] = (float)m / 15; ok &= !hit(12000); float b = hf(4000, 12000); if (!m) base = b; (void)base; printf("  %-7s %.3f\n", SMODE_NAMES[m], b); }
	check(ok, "16 scan modes");
	// noise colours: pink and brown darker than white, purple brighter
	quiet(); p[P_NOISE] = 1; p[P_NDEC] = 1; p[P_NMODE] = 0; p[P_COLOR] = 1; p[P_RES] = 0;
	float br[NNTYPE]; for (int k = 0; k < NNTYPE_A; k++) { p[P_NTYPE] = (float)k / (NNTYPE - 1);   // the five filtered colours (CLK8: tests/hexdrums.c; the same noise run as before keeps the filter checks below steady)
		ok = !hit(8000); br[k] = hf(0, 8000); }
	printf("  white %.3f pink %.3f brown %.3f purple %.3f res %.3f\n", br[0], br[1], br[2], br[3], br[4]);
	check(br[1] < br[0] && br[2] < br[1] && br[3] > br[0], "noise colours");
	// filter types on white noise
	p[P_NTYPE] = 0; p[P_FCUT] = 0.5f; p[P_FRES] = 0.3f; float fb[NFTYPE], fr[NFTYPE];
	for (int k = 0; k < NFTYPE; k++) { p[P_FTYPE] = (float)k / (NFTYPE - 1); p[P_FGAIN] = 1; ok = !hit(8000); fb[k] = hf(0, 8000); fr[k] = rms(0, 8000); printf("  %s: bright %.3f level %.3f\n", FTYPE_NAMES[k], fb[k], fr[k]); }
	check(fb[1] < fb[0] * 0.5f && fb[2] > fb[1] && fr[4] > fr[0] && fr[5] > fr[0] && fr[6] > fr[0] * 0.99f, "filter types (LPF darker, HPF brighter, shelves / PEQ boost)");
	// the filter envelope sweeps it open, then shut
	p[P_FTYPE] = 1.f / 6; p[P_FCUT] = 0.2f; p[P_FENV] = 1; p[P_FDEC] = 0.3f; hit(16000); float early = hf(200, 1500), late = hf(12000, 16000);
	printf("  F.ENV: %.3f then %.3f\n", early, late); check(early > late * 2, "filter envelope");
	// the mod envelope on PITCH: higher at the start
	quiet(); p[P_BODY] = 1; p[P_DECAY] = 1; p[P_DROP] = 0; p[P_TUNE] = (45.f - 24) / 72; p[P_MDEST] = 0; p[P_MAMT] = 0.75f; p[P_MDEC] = 0.5f;
	hit(20000); float a = pitch(0, 800), b = pitch(14000, 6000); printf("  mod env PITCH: %.0f Hz then %.0f Hz\n", a, b);
	check(a > b * 2 && fabsf(b - 110) < 8, "mod envelope");
	// the tick: every shape (SINE, PULSE, H.SAW, BURST, CLICK) sounds, decays, formats, and differs from the rest
	quiet(); p[P_TICK] = 1; p[P_TTONE] = 0.3f; p[P_TDEC] = 0.6f;
	static float tw[NTTYPE][400]; float tb[NTTYPE]; int tok = 1;
	for (int k = 0; k < NTTYPE; k++) {
		p[P_TTYPE] = (float)k / (NTTYPE - 1);
		char nm[16]; engFmtParam(P_TTYPE, p[P_TTYPE], nm, 16);
		tok &= !strcmp(nm, TTYPE_NAMES[k]);
		tok &= !hit(3000);
		float tk = rms(0, 400), tail = rms(2200, 3000);
		tb[k] = hf(4, 400); memcpy(tw[k], L, sizeof(tw[k]));
		printf("  tick %-5s rms %.3f tail %.5f bright %.3f\n", nm, tk, tail, tb[k]);
		tok &= tk > 0.05f && tail < tk * 0.01f;
	}
	for (int a = 0; a < NTTYPE; a++) for (int b = a + 1; b < NTTYPE; b++) {
		double d = 0; for (int i = 0; i < 400; i++) { double x = tw[a][i] - tw[b][i]; d += x * x; }
		tok &= sqrt(d / 400.0) > 0.05;
	}
	check(tok && tb[1] > tb[0] * 2.f && tb[2] > tb[0] * 2.f && tb[4] > tb[0] * 4.f && tb[3] > tb[4], "10 tick shapes (SINE..CRACK)");
	return fails != 0;
}
