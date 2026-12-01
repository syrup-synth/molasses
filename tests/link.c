// LINK follower: a simulated Syrup host (step packets on a 60 Hz loop, with jitter) starts mid-way; Molasses must
// start on its step, then lock: kick hits within a few ms of the host's own steps, none doubled or dropped.
#include <stdio.h>
#include <math.h>
#include "../src/engine.h"
extern long gHitLog[256]; extern int gHitN;
int main(void) {
	float SR = 32728; engInit(SR);
	mm_set(&gSong.pat[0], 0, sizeof(Pattern)); gSong.m[M_SWING] = 0;
	for (int i = 0; i < 16; i += 4) { Step* s = &gSong.pat[0].s[0][i]; s->on = 1; s->vel = 127; s->ratchet = 1; s->chance = 100; }
	int bpm = 120; double sps = SR * 60.0 / bpm / 4.0;
	double hostStart = 0.37 * SR;   // the host presses PLAY at 0.37 s; its step k starts at hostStart + k * sps
	static float L[600], R[600]; int frame = 545; long t = 0; int last = -2; unsigned rnd = 7;
	engSetBpm(100);   // a different tempo until the first packet
	for (int f = 0; f < 60 * 12; f++) {
		// main loop: what the host has sent by now (it sends when it notices a new step on its own 60 Hz loop, plus air time)
		rnd = rnd * 1103515245u + 12345u; double jitter = (double)(rnd >> 16 & 1023) / 1023.0 * 0.016 * SR + 0.004 * SR;
		double hs = (t - jitter - hostStart) / sps; int step = hs < 0 ? -1 : (int)hs;
		if (step != last || f % 30 == 0) { engLinkFollow(step < 0 ? -1 : step & 255, 256, bpm, 0); last = step; }
		engRenderF(L, R, frame); t += frame;
	}
	// compare the kicks with the host's quarter notes, after the first two bars (the lock-in)
	int bad = 0, n = 0; double worst = 0, lo = 1e9, hi = -1e9, sum = 0;
	for (int i = 0; i < gHitN; i++) {
		double k = (gHitLog[i] - hostStart) / sps; long kq = lround(k / 4.0) * 4; double errMs = (k - kq) * sps / SR * 1000.0;
		if (kq < 32) continue;
		n++; if (fabs(errMs) > worst) worst = fabs(errMs); sum += errMs; if (errMs < lo) lo = errMs; if (errMs > hi) hi = errMs;
		if (i && fabs((double)(gHitLog[i] - gHitLog[i - 1]) - 4 * sps) > 0.25 * sps && kq > 32) { printf("gap/double at hit %d\n", i); bad++; }
	}

	// packets land 4..20 ms after the host's steps (the loop + the air): the follower should sit near their average
	// (12 ms, which DELAY takes out) and wobble far less than the packets do
	if (n && (hi - lo > 12 || sum / n > 30)) bad++;
	printf("hits after lock: %d  average %.1f ms behind the host, spread %.1f ms  bad %d\n", n, n ? sum / n : 0, hi - lo, bad);
	return bad || n < 16;
}
