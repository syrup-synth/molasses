// the 303 layer: notes from the steps play at their pitch, SLIDE glides without a new attack, accents are louder,
// SQUELCH and the 303 both sound, and nothing blows up at full resonance
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
#include "../src/presets.h"
static float L[200000], R[200000];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static int kitIdx(const char* n) { for (int k = 0; k < NKIT; k++) if (!strcmp(KIT_NAMES[k], n)) return k; return -1; }
static float pitchOf(const float* x, int n) {   // autocorrelation peak, 30..400 Hz
	const float SR = 32728; int best = 0; double bv = -1e9;
	for (int lag = (int)(SR / 400); lag < (int)(SR / 30) && lag < n / 2; lag++) { double s = 0; for (int i = 0; i < n / 2; i++) s += x[i] * x[i + lag]; s /= (double)(n / 2); if (s > bv) { bv = s; best = lag; } }
	// prefer the shortest lag with nearly the best correlation (not an octave below)
	for (int lag = (int)(SR / 400); lag < best; lag++) { double s = 0; for (int i = 0; i < n / 2; i++) s += x[i] * x[i + lag]; s /= (double)(n / 2); if (s > bv * 0.9) { best = lag; break; } }
	return best ? SR / (float)best : 0;
}
int main(void) {
	const float SR = 32728; gSong.magic = 0; engInit(SR);
	int k = kitIdx("ACID"); check(k >= 0, "ACID kit");
	for (int t = 0; t < 8; t++) for (int i = 0; i < NP; i++) gSong.p[t][i] = KIT_P[k][t][i];
	gSong.mute = 0x7F; gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0; gSong.x[X_ENS] = 0; gSong.m[M_SWING] = 0; engSetBpm(120);
	Pattern* p = &gSong.pat[0]; memset(p, 0, sizeof(*p));
	// a C2 then a C3 (an octave up), apart; then G2 sliding to C3
	int notes[4] = {60, 72, 67, 72}, at[4] = {0, 4, 8, 9};
	for (int j = 0; j < 4; j++) { Step* s = &p->s[7][at[j]]; s->on = 1; s->vel = 100; s->ratchet = 1; s->chance = 100; s->note = (u8)notes[j]; }
	p->s[7][9].slide = 1;
	float sps = SR * 60.f / 120.f / 4.f; int n = (int)(sps * 12);
	engTransport(1); engRenderF(L, R, n);
	float f0 = pitchOf(L + 300, (int)sps - 600), f1 = pitchOf(L + (int)(sps * 4) + 300, (int)sps - 600);
	printf("  C2 %.1f Hz (65.4), C3 %.1f Hz (130.8)\n", f0, f1);
	check(fabsf(f0 - 65.4f) < 3 && fabsf(f1 - 130.8f) < 5, "step NOTE plays its pitch");
	// the slide: no dip into a new attack at step 9 (the level just before and just after)
	float before = 0, after = 0; int s9 = (int)(sps * 9);
	for (int i = s9 - 400; i < s9; i++) before = fmaxf(before, fabsf(L[i]));
	for (int i = s9; i < s9 + 400; i++) after = fmaxf(after, fabsf(L[i]));
	float late = pitchOf(L + s9 + (int)(sps * 0.6f), (int)(sps * 0.9f));
	printf("  slide: %.2f > %.2f, then %.1f Hz (130.8)\n", before, after, late);
	check(before > 0.05f && after > before * 0.5f && fabsf(late - 130.8f) < 6, "SLIDE: legato into the note, gliding there");
	// gate: the note before a plain step ends (silence between step 0's note and step 4)
	float gap = 0; for (int i = (int)(sps * 3.2f); i < (int)(sps * 3.9f); i++) gap = fmaxf(gap, fabsf(L[i]));
	check(gap < 0.02f, "a plain note lets go after half a step");
	// accents louder
	engTransport(0); engRenderF(L, R, 20000); memset(p, 0, sizeof(*p));
	for (int j = 0; j < 2; j++) { Step* s = &p->s[7][j * 4]; s->on = 1; s->vel = j ? 127 : 70; s->ratchet = 1; s->chance = 100; s->note = 60; }
	engTransport(1); engRenderF(L, R, (int)(sps * 8));
	float a0 = 0, a1 = 0; for (int i = 0; i < (int)sps; i++) { a0 = fmaxf(a0, fabsf(L[i])); a1 = fmaxf(a1, fabsf(L[i + (int)(sps * 4)])); }
	printf("  soft %.2f, accent %.2f\n", a0, a1); check(a1 > a0 * 1.25f, "accent is louder");
	// SQUELCH kit, full resonance, every key: sound, no NaN, no runaway
	engTransport(0); k = kitIdx("SQLCH"); for (int i = 0; i < NP; i++) gSong.p[7][i] = KIT_P[k][7][i];
	gSong.p[7][P_BRES] = 1; memset(p, 0, sizeof(*p));
	for (int i = 0; i < 16; i++) { Step* s = &p->s[7][i]; s->on = 1; s->vel = (u8)(60 + i * 4); s->ratchet = 1; s->chance = 100; s->note = (u8)(48 + i * 2); s->slide = i & 1; }
	for (int w = 0; w < 3; w++) {
		gSong.p[7][P_BWAVE] = (float)w / 2; engTransport(1); engRenderF(L, R, (int)(sps * 16));
		float pk = 0; int bad = 0; for (int i = 0; i < (int)(sps * 16); i++) { if (L[i] != L[i]) bad = 1; pk = fmaxf(pk, fabsf(L[i])); }
		printf("  wave %d: peak %.2f\n", w, pk); check(!bad && pk > 0.1f && pk < 1.01f, w == 0 ? "SQUELCH at full resonance" : w == 1 ? "SAW at full resonance" : "SQUARE at full resonance");
		engTransport(0); engRenderF(L, R, 8000);
	}
	return fails != 0;
}
