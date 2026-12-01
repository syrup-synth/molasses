// trig conditions, FILL and parameter locks
#include <stdio.h>
#include <math.h>
#include "../src/engine.h"
extern long gHitLog[256]; extern int gHitN;
static float L[300000], R[300000];
int main(void) {
	engInit(32728); int bad = 0;
	mm_set(&gSong.pat[0], 0, sizeof(Pattern)); gSong.nlocks[0] = 0; gSong.m[M_SWING] = 0; engSetBpm(120);
	Step* s = gSong.pat[0].s[0];
	for (int i = 0; i < NSTEP; i++) { s[i].vel = 100; s[i].ratchet = 1; s[i].chance = 100; }
	s[0].on = 1; s[0].chance = 101 + COND_1_2;    // every other loop
	s[4].on = 1; s[4].chance = 101 + COND_FILL;   // only while FILL is held
	s[8].on = 1; s[8].chance = 101 + COND_1ST;    // only the first time
	double sps = 32728.0 * 60 / 120 / 4; int n = (int)(sps * 16 * 4) - 100;
	gHitN = 0; engTransport(1); engRenderF(L, R, n);
	int c0 = 0, c4 = 0, c8 = 0; for (int i = 0; i < gHitN; i++) { int st = (int)lround(gHitLog[i] / sps) % 16; c0 += st == 0; c4 += st == 4; c8 += st == 8; }
	printf("4 loops: 1:2 plays %d (want 2), FILL %d (want 0), 1ST %d (want 1)\n", c0, c4, c8); bad += c0 != 2 || c4 != 0 || c8 != 1;
	gFill = 1; gHitN = 0; engTransport(1); engRenderF(L, R, (int)(sps * 16) - 100); gFill = 0;
	int f4 = 0; for (int i = 0; i < gHitN; i++) f4 += (int)lround(gHitLog[i] / sps) % 16 == 4;
	printf("with FILL held: FILL step plays %d (want 1)\n", f4); bad += f4 != 1;
	// a lock: step 0 with LEVEL locked to 0 is silent; unlocked it sounds
	mm_set(&gSong.pat[0], 0, sizeof(Pattern)); s[0].on = 1; s[0].vel = 127; s[0].ratchet = 1; s[0].chance = 100;
	gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0;
	engLockSet(0, 0, 0, P_LEVEL, 0.f); engTransport(1); engRenderF(L, R, 3000); float pk = 0; for (int i = 0; i < 3000; i++) if (fabsf(L[i]) > pk) pk = fabsf(L[i]);
	engLockClear(0, 0, 0, -1); engTransport(0); engRenderF(L, R, 40000); engTransport(1); engRenderF(L, R, 3000); float pk2 = 0; for (int i = 0; i < 3000; i++) if (fabsf(L[i]) > pk2) pk2 = fabsf(L[i]);
	printf("LEVEL locked to 0: peak %.3f; unlocked: %.3f\n", pk, pk2); bad += pk > 0.01f || pk2 < 0.1f;
	return bad;
}
