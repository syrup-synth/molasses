// every voice of every kit: one hit each, dry; prints peak, length and brightness for checking
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "../src/engine.h"
#include "../src/presets.h"
static float L[60000], R[60000];
int main(void) {
	engInit(32728); int bad = 0;
	int k0 = getenv("K") ? atoi(getenv("K")) : 0, k1 = getenv("K") ? k0 + 1 : NKIT;
	for (int k = k0; k < k1; k++) for (int t = 0; t < 8; t++) {
		for (int i = 0; i < NP; i++) gSong.p[t][i] = KIT_P[k][t][i];
		gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0; gSong.m[M_VOL] = 1;
		engInit(32728);   // fresh voices: nothing left ringing from the last one
		engAudition(t, 1.f); engRenderF(L, R, 60000);
		float pk = 0, e = 0, d = 0; int last = 0; for (int i = 0; i < 60000; i++) { float a = fabsf(L[i]) + fabsf(R[i]); if (a > pk) pk = a; }
		for (int i = 0; i < 60000; i++) { float a = fabsf(L[i]) + fabsf(R[i]); if (a > pk * 0.001f) last = i; if (i) { e += L[i] * L[i]; d += (L[i] - L[i - 1]) * (L[i] - L[i - 1]); } }
		float bright = e > 0 ? sqrtf(d / e) * 32728 / 6.283f : 0; int ok = isfinite(pk) && pk > 0.08f && pk < 1.4f;
		printf("%-7s %-6s peak %.2f  len %.2fs  ~%5.0f Hz %s\n", KIT_NAMES[k], KIT_TRACK[k][t], pk, last / 32728.f, bright, ok ? "" : "<-- CHECK");
		bad += !ok;
		if (getenv("DUMP")) { char fn[64]; snprintf(fn, 64, "/tmp/k%d_%d.raw", k, t); FILE* f = fopen(fn, "wb"); fwrite(L, 4, 60000, f); fclose(f); }
	}
	return bad != 0;
}
