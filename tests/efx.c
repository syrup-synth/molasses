// Phase 3: EFX 1 / 2 (every type), BUS routing, the sidechain compressor, the master filter
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
static float L[1 << 17], R[1 << 17];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728;
static float rms(int a, int b) { double s = 0; for (int i = a; i < b; i++) s += L[i] * L[i] + R[i] * R[i]; return (float)sqrt(s / (2.0 * (b - a))); }
static float bright(int a, int b) { double s = 0, d = 0; for (int i = a + 1; i < b; i++) { double x = L[i] - L[i - 1]; d += x * x; s += L[i] * L[i]; } return (float)(d / (s + 1e-12)); }
static int broken(int n) { for (int i = 0; i < n; i++) if (L[i] != L[i] || R[i] != R[i] || fabsf(L[i]) > 2) return 1; return 0; }
static void play(int n) { engTransport(0); engRenderF(L, R, 40000); engTransport(1); engRenderF(L, R, n); }
int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); float sps = SR * 60.f / 120.f / 4.f; int n = (int)(sps * 16);
	gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0; gSong.x[X_ENS] = 0; gSong.x[X_TAPE] = 0;
	for (int t = 0; t < NTRK; t++) gSong.p[t][P_SEND] = 0;
	check(gSong.fxSet && pstep(gSong.fx[FX_E1T], NEFX) == 0 && gSong.fx[FX_MFILT] == 0.5f, "defaults: effects off, filter open");
	play(n); float dry = rms(0, n), dryB = bright(0, n);
	// every effect type on EFX 1 with every track routed there
	for (int t = 0; t < NTRK; t++) gSong.p[t][P_BUS] = 0.5f;
	for (int ty = 1; ty < NEFX; ty++) {
		gSong.fx[FX_E1T] = (float)ty / (NEFX - 1); gSong.fx[FX_E1A] = 0.6f; gSong.fx[FX_E1B] = 0.7f; gSong.fx[FX_E1C] = 0.6f;
		if (ty == 6) { gSong.fx[FX_E1A] = 0; gSong.fx[FX_E1B] = 0.5f; gSong.fx[FX_E1C] = 0.5f; }   // ISOLATE: kill the lows
		play(n); float r = rms(0, n), b = bright(0, n); int bad = broken(n);
		printf("  %-8s level %.3f (dry %.3f) brightness %.3f (dry %.3f)%s\n", EFX_NAMES[ty], r, dry, b, dryB, bad ? "  BAD" : "");
		int ok = !bad && r > dry * 0.2f && r < dry * 3.f && (fabsf(r - dry) > dry * 0.01f || fabsf(b - dryB) > dryB * 0.02f);
		if (ty == 6) ok &= b > dryB * 1.3f;   // no lows: brighter
		check(ok, EFX_NAMES[ty]);
	}
	gSong.fx[FX_E1T] = 0; for (int t = 0; t < NTRK; t++) gSong.p[t][P_BUS] = 0;
	play(n); check(fabsf(rms(0, n) - dry) < dry * 0.01f, "EFX off / DIRECT: as before");
	// the sidechain: the kick keys, the hats duck on its beats
	memset(&gSong.pat[0], 0, sizeof(Pattern)); gSong.curPat = 0;
	for (int i = 0; i < 16; i++) { Step* s = &gSong.pat[0].s[3][i]; s->on = 1; s->vel = 100; s->ratchet = 1; s->chance = 100; }
	for (int i = 0; i < 16; i += 4) { Step* s = &gSong.pat[0].s[0][i]; s->on = 1; s->vel = 120; s->ratchet = 1; s->chance = 100; }
	gSong.mute = 0x01; play(n); float hatAlone = rms((int)(sps * 4), (int)(sps * 4.5f)); gSong.mute = 0;
	gSong.p[0][P_SCK] = 1; gSong.fx[FX_SCD] = 1; gSong.mute = 0; play(n);
	// measure the hats only: mute the kick's sound but keep its key
	float lvlKick = gSong.p[0][P_LEVEL]; gSong.p[0][P_LEVEL] = 0.0001f; play(n); float hatDucked = rms((int)(sps * 4), (int)(sps * 4.5f)); gSong.p[0][P_LEVEL] = lvlKick;
	printf("  hats on the kick: %.4f alone, %.4f ducked\n", hatAlone, hatDucked);
	check(hatDucked < hatAlone * 0.6f, "sidechain ducks the rest");
	gSong.p[0][P_SCK] = 0;
	// the master filter
	gSong.fx[FX_MFILT] = 0.15f; play(n); float lp = bright(0, n); gSong.fx[FX_MFILT] = 0.85f; play(n); float hp = bright(0, n); gSong.fx[FX_MFILT] = 0.5f; play(n); float off = bright(0, n);
	printf("  master filter brightness: LP %.3f, open %.3f, HP %.3f\n", lp, off, hp);
	check(lp < off * 0.5f && hp > off * 1.3f && !broken(n), "master filter");
	return fails != 0;
}
