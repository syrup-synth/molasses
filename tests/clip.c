// Clip Launcher unit tests: independent per-clip lengths, quantized launch, Ableton Scene Launch (empty stops),
// FL HOLD mode, 1-SHOT auto-return, LEGATO phase preservation, MARCH cycling, Capture Scene, and Clip Copy/Clear.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/engine.h"

static void check(int ok, const char* msg) {
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", msg);
		exit(1);
	}
}
static void run(int frames) {
	static float l[512], r[512];
	while (frames > 0) {
		int k = frames > 512 ? 512 : frames;
		engRenderF(l, r, k);
		frames -= k;
	}
}
static void clearAllPats(void) {
	for (int p = 0; p < NPAT; p++) {
		gSong.nlocks[p] = 0;
		gSong.patMute[p] = 0;
		for (int t = 0; t < NTRK; t++) {
			engClipClear(t, p);
		}
	}
}

int main(void) {
	engInit(32728.f);
	engSetBpm(120);   // 16th = 4091 samples, 1 beat = 16364 samples, 1 bar = 65456 samples
	float sps16 = 32728.f * 60.f / 120.f / 4.f;
	clearAllPats();

	// 1. Per-clip independent lengths across all 8 slots x 8 tracks (exact base-129 packing)
	static const int TEST_LENS[NPAT] = {4, 7, 16, 1, 32, 64, 128, 0};
	for (int t = 0; t < NTRK; t++) {
		for (int p = 0; p < NPAT; p++) {
			engSetClipLen(p, t, TEST_LENS[(p + t) % NPAT]);
		}
	}
	for (int t = 0; t < NTRK; t++) {
		for (int p = 0; p < NPAT; p++) {
			int want = TEST_LENS[(p + t) % NPAT];
			int got = engClipLenRaw(p, t);
			if (got != want) {
				fprintf(stderr, "clip len mismatch t=%d p=%d got=%d want=%d\n", t, p, got, want);
				return 1;
			}
		}
	}
	// Reset lengths cleanly
	clearAllPats();

	// 2. Independent lengths + independent clips playing simultaneously
	// Track 0 slot 0: 4-step clip with hit on step 0 (fires every 4 steps)
	// Track 1 slot 2: 6-step clip with hit on step 0 (fires every 6 steps)
	gSong.pat[0].s[0][0].on = 1;
	engSetClipLen(0, 0, 4);
	gSong.pat[2].s[1][0].on = 1;
	engSetClipLen(2, 1, 6);
	engClipLaunch(0, 0);
	engClipLaunch(1, 2);
	check(gClipMode == 1, "entering clip mode sets gClipMode");
	check(gClipPlay[0] == 0 && gClipPlay[1] == 2, "independent clips active");
	check(engPlayLen(0) == 4 && engPlayLen(1) == 6, "independent clip lengths active");

	// 3. Ableton Scene Launch default (empty slots stop track)
	// Scene 3 has hit on Track 0 only, Track 1 is empty
	gSong.pat[3].s[0][0].on = 1;
	gClipEmptyStop = 1;
	gClipQuant = CLQ_1BAR;
	engTransport(1);
	run((int)(sps16 * 2));   // 2 steps into bar 1
	engSceneLaunch(3);
	check(gClipQueue[0] == 3 && gClipQueue[1] == -1, "scene launch queues track 0 -> 3 and empty track 1 -> stop");
	check(gClipPlay[0] == 0 && gClipPlay[1] == 2, "quantized launch waits for bar boundary");
	run((int)(sps16 * 15));   // cross bar 1 -> bar 2
	check(gClipPlay[0] == 3 && gClipPlay[1] == -1, "bar boundary launches scene 3 and stops empty track 1");

	// Empty slot KEEP mode
	gClipEmptyStop = 0;
	gClipQuant = CLQ_BEAT;
	engClipLaunch(1, 2);   // queue track 1 back onto slot 2
	run((int)(sps16 * 5));
	check(gClipPlay[1] == 2, "beat-quantized launch fires on next beat");
	engSceneLaunch(3);
	run((int)(sps16 * 5));
	check(gClipPlay[0] == 3 && gClipPlay[1] == 2, "KEEP mode leaves track 1 running when scene slot empty");

	// 4. FL HOLD mode: plays clip while held, returns to previous on release
	gClipEmptyStop = 1;
	gClipQuant = CLQ_FREE;
	gClipTrig = CLM_HOLD;
	engClipLaunch(0, 0);
	check(gClipPlay[0] == 0 && gClipPrev[0] == 3, "HOLD switches immediately and saves prev");
	engClipRelease(0);
	check(gClipPlay[0] == 3, "HOLD release snaps back to prev clip");

	// 5. 1-SHOT mode: plays 4-step clip once then automatically returns to previous clip
	gClipTrig = CLM_1SHOT;
	engClipLaunch(0, 0);   // 4-step clip
	check(gClipPlay[0] == 0 && gClipOneShot[0] == 1, "1-SHOT started");
	run((int)(sps16 * 5));   // advance past 4 steps
	check(gClipPlay[0] == 3 && gClipOneShot[0] == 0, "1-SHOT auto-returned to prev clip after 4 steps");

	// 6. LEGATO mode: preserves phase position across clip switch
	gSong.pat[4].s[0][0].on = 1;
	engSetClipLen(4, 0, 16);
	engSetClipLen(3, 0, 16);
	gClipTrig = CLM_LEGATO;
	engTransport(0);
	engClipLaunch(0, 3);
	engTransport(1);
	run((int)(sps16 * 6) + 100);   // step ~6
	int stBefore = gPlayStep[0];
	engClipLaunch(0, 4);
	run(64);
	check(gClipPlay[0] == 4 && gPlayStep[0] >= stBefore && gPlayStep[0] <= stBefore + 1, "LEGATO preserves step phase");

	// 7. MARCH mode: tapping playing clip cycles to next populated clip
	gClipTrig = CLM_MARCH;
	engClipLaunch(0, 4);   // 4 is playing -> should march forward to 0 (next populated clip on track 0)
	check(gClipPlay[0] == 0, "MARCH advances to next populated clip");

	// 8. Capture Scene + Clip Copy + Locks
	engLockSet(0, 0, 0, P_FCUT, 0.25f);
	int cap = engClipCapture(-1);
	check(cap == 1, "capture picks first empty scene (slot 1)");
	check(engClipHasHits(1, 0) && engClipLenRaw(1, 0) == 4, "captured scene preserves track 0 hits & independent length");
	check(engLockFind(1, 0, 0, P_FCUT) != 0, "captured scene preserves track P-locks");
	check(engClipHasHits(1, 1) && engClipLenRaw(1, 1) == 6, "captured scene preserves track 1 clip & length");

	engClipCopy(0, 1, 7);
	check(engClipHasHits(7, 0) && engClipLenRaw(7, 0) == 4 && engLockFind(7, 0, 0, P_FCUT) != 0, "clip copy preserves hits, len, locks");
	engClipClear(0, 7);
	check(!engClipHasHits(7, 0) && engClipLenRaw(7, 0) == 0 && engLockFind(7, 0, 0, P_FCUT) == 0, "clip clear wipes hits, len, locks");

	printf("clips ok\n");
	return 0;
}
