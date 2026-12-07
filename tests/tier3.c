// MOLD Tier 3: MOLC > MOLD migration, 303 P_BCUT motion smooth, bouncing-ball & octave ratchets (ACCEL / DECEL / OCT),
// scale + BRAIN arpeggiator, per-track CHAOS generative density, Scene A/B morph (respecting caExcl),
// and all 8 OP-XY / KO-II Punch-In Performance FX + punchLane automation.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
extern long gHitLog[256]; extern float gHitVel[256]; extern int gHitN;
static float L[1 << 18], R[1 << 18];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728; static float sps;
static double rmsAt(int a, int n) { double e = 0; for (int i = a; i < a + n; i++) e += (double)L[i] * L[i]; return sqrt(e / n); }
static double bright(int a, int n) { double s = 0, d = 0; for (int i = a + 1; i < a + n; i++) { double x = L[i] - L[i - 1]; d += x * x; s += (double)L[i] * L[i]; } return d / (s + 1e-12); }
static float pitch(int a, int n) {
	double first = -1, last = -1; int zc = 0;
	for (int i = a + 1; i < a + n; i++) if (L[i - 1] < 0 && L[i] >= 0) { double x = (i - 1) + (double)(-L[i - 1]) / (double)(L[i] - L[i - 1]); if (first < 0) first = x; last = x; zc++; }
	return zc > 1 ? (float)((zc - 1) * SR / (last - first)) : 0.f;
}
static int allFinite(int n) {
	for (int i = 0; i < n; i++) {
		if (!isfinite(L[i]) || !isfinite(R[i]) || fabsf(L[i]) > 1.05f || fabsf(R[i]) > 1.05f) return 0;
	}
	return 1;
}
static void clearAll(void) {
	for (int q = 0; q < NPAT; q++) { memset(&gSong.pat[q], 0, sizeof(Pattern)); gSong.nlocks[q] = 0; }
	gSong.curPat = 0; gSong.songOn = 0; gSong.m[M_SWING] = 0; gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0;
	gSong.autoFill = 0; gSong.smoothMask = 0; gSong.brainMask = 0; gSong.caExcl = 0;
	memset(gSong.groove, 0, sizeof gSong.groove); memset(gSong.brainRoot, 0, sizeof gSong.brainRoot);
	memset(gSong.arpMode, 0, sizeof gSong.arpMode); memset(gSong.arpRate, 0, sizeof gSong.arpRate); memset(gSong.arpSpan, 0, sizeof gSong.arpSpan);
	memset(gSong.eucPulses, 0, sizeof gSong.eucPulses); memset(gSong.eucRot, 0, sizeof gSong.eucRot);
	memset(gSong.punchLane, 0, sizeof gSong.punchLane);
	engSceneClear();
	gPunchMask = 0; gPunchLatch = 0; gPunchActive = 0;
	for (int t = 0; t < NTRK; t++) {
		float* p = gSong.p[t];
		p[P_LEN] = 15.f / 127; p[P_RATE] = 7.f / 11; p[P_DIR] = 0; p[P_DICE] = 1; p[P_TSWING] = 0;
		p[P_GATE] = 0; p[P_LEVEL] = t ? 0 : 0.7f; p[P_SEND] = 0; p[P_SCK] = 0; p[P_DRIFT] = 0; p[P_CHAOS] = 0;
	}
}
static void tone(int t) {
	float* p = gSong.p[t];
	p[P_STRUCT] = 0; p[P_WAVE] = 0; p[P_NOISE] = 0; p[P_CLICK] = 0; p[P_SYR] = 0; p[P_BASS] = 0; p[P_O2] = 0; p[P_TICK] = 0;
	p[P_BODY] = 1; p[P_SHAPE] = 0; p[P_DECAY] = 1; p[P_DROP] = 0; p[P_DRIVE] = 0; p[P_FILTER] = 1; p[P_FTYPE] = 0; p[P_VEL] = 0;
	p[P_TUNE] = (45.f - 24) / 72; p[P_TRANSP] = 0.5f; p[P_MDEST] = 0;
}
static Step* on(int t, int i) { Step* s = &gSong.pat[0].s[t][i]; s->on = STEP_TRIG; s->vel = 100; s->ratchet = 1; s->chance = 100; return s; }
static void playFor(float steps) { engTransport(0); engRenderF(L, R, 64); gHitN = 0; engTransport(1); engRenderF(L, R, (int)(sps * steps)); }

int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); sps = SR * 60.f / 120.f / 4.f;
	// 1. MOLC > MOLD migration: new tail zeroed, MOLC fields & DIR kept
	{
		static Song s; memcpy(&s, &gSong, sizeof s); s.magic = SONG_MAGIC_MOLC;
		s.fxDuck = 0.6f; s.caExcl = 5; s.brainRoot[0] = 3; s.p[0][P_DIR] = (float)DIR_CONV / (float)(NDIR - 1);
		s.arpMode[0] = ARP_UP; s.eucPulses[1] = 5; s.sceneMask = 3; s.punchLane[0][0] = 7;
		memcpy(&gSong, &s, sizeof s); engSongFix();
		int z = !gSong.arpMode[0] && !gSong.eucPulses[1] && !gSong.sceneMask && !gSong.punchLane[0][0];
		int kept = gSong.fxDuck > 0.59f && gSong.caExcl == 5 && gSong.brainRoot[0] == 3 && pstep(gSong.p[0][P_DIR], NDIR) == DIR_CONV;
		check(gSong.magic == SONG_MAGIC && z && kept, "MOLC > MOLD: tail off, MOLC kept");
	}
	// 1b. NaN/Inf sanitization (IEEE-754 bit check, safe under -ffast-math) + live perf state reset on engSongFix
	{
		union { u32 u; float f; } qnan = {0x7FC00000u}, pinf = {0x7F800000u};
		gSong.mDrive = qnan.f; gSong.mBlend = pinf.f; gSong.fxDuck = qnan.f;
		gSong.sceneP[0][0][P_FCUT] = qnan.f; gSong.sceneFx[1][FX_MFILT] = pinf.f;
		gSong.sceneM[0][M_VERB] = qnan.f; gSong.sceneDrv[1][0] = pinf.f;
		gSceneOn = 1; gSceneMorph = 0.7f; gPunchMask = 3; gPunchLatch = 4; gPunchActive = 7;
		engSongFix();
		int clean = gSong.mDrive == 0.f && gSong.mBlend == 0.f && gSong.fxDuck == 0.f
			&& isfinite(gSong.sceneP[0][0][P_FCUT]) && isfinite(gSong.sceneFx[1][FX_MFILT])
			&& isfinite(gSong.sceneM[0][M_VERB]) && gSong.sceneDrv[1][0] == 0.f;
		int rst = !gSceneOn && gSceneMorph == 0.f && !gPunchMask && !gPunchLatch && !gPunchActive;
		check(clean && rst, "engSongFix: NaN/Inf bit-sanitization & live perf reset");
	}
	// 2. MOTION SMOOTH on 303 P_BCUT
	{
		clearAll(); tone(0);
		float* p = gSong.p[0]; p[P_BODY] = 0; p[P_BASS] = 1.f; p[P_BWAVE] = 0.5f; p[P_BCUT] = 0.1f; p[P_BRES] = 0.1f; p[P_BENV] = 0.f; p[P_BACC] = 0.f; p[P_GATE] = 32.f / 32.f;
		on(0, 0); engLockSet(0, 0, 0, P_BCUT, 0.10f); engLockSet(0, 0, 8, P_BCUT, 0.90f);
		gSong.smoothMask = 0; playFor(8.f); double a0 = bright((int)(sps * 0.5f), (int)sps), a1 = bright((int)(sps * 6.5f), (int)sps);
		gSong.smoothMask = 1; playFor(8.f); double b0 = bright((int)(sps * 0.5f), (int)sps), b1 = bright((int)(sps * 6.5f), (int)sps);
		printf("  303 SMOOTH P_BCUT: off %.4f > %.4f, on %.4f > %.4f\n", a0, a1, b0, b1);
		check(a1 < a0 * 1.6 && b1 > b0 * 2.5, "MOTION SMOOTH: 303 P_BCUT glides to next lock");
	}
	// 3. Bouncing-ball ratchets (ACCEL / DECEL) + octave-climbing (OCT)
	{
		clearAll(); tone(0); gSong.p[0][P_DECAY] = 0.25f;
		Step* s = on(0, 0); s->ratchet = (u8)(4 | (RM_ACCEL << 4));
		playFor(1.2f);
		long g0 = gHitLog[1] - gHitLog[0], g1 = gHitLog[2] - gHitLog[1], g2 = gHitLog[3] - gHitLog[2];
		int accOk = gHitN == 4 && g0 > g1 && g1 > g2;
		s->ratchet = (u8)(4 | (RM_DECEL << 4));
		playFor(1.2f);
		long d0 = gHitLog[1] - gHitLog[0], d1 = gHitLog[2] - gHitLog[1], d2 = gHitLog[3] - gHitLog[2];
		int decOk = gHitN == 4 && d0 < d1 && d1 < d2;
		printf("  RATCH ACCEL gaps: %ld %ld %ld; DECEL gaps: %ld %ld %ld\n", g0, g1, g2, d0, d1, d2);
		check(accOk && decOk, "REPEATS: ACCEL and DECEL bouncing-ball timing");

		clearAll(); tone(0); gSong.p[0][P_RATE] = 3.f / 11;   // 1/4 step so each ratchet hit is long enough to pitch-measure
		s = on(0, 0); s->ratchet = (u8)(3 | (RM_OCT << 4));
		playFor(4.f);
		float step3 = sps * 4.f / 3.f;
		float f0 = pitch((int)(step3 * 0.2f), (int)(step3 * 0.6f));
		float f1 = pitch((int)(step3 * 1.2f), (int)(step3 * 0.6f));
		float f2 = pitch((int)(step3 * 2.2f), (int)(step3 * 0.6f));
		printf("  RATCH OCT pitches: %.1f, %.1f, %.1f Hz\n", f0, f1, f2);
		check(fabsf(f0 - 110.f) < 4.f && fabsf(f1 - 220.f) < 6.f && fabsf(f2 - 440.f) < 12.f, "REPEATS: RM_OCT octave climb");
	}
	// 4. Scale & BRAIN-synced Arpeggiator
	{
		clearAll(); tone(0); gSong.opt[OPT_SCALE] = 1; gSong.opt[OPT_KEY] = 0;   // C major
		gSong.p[0][P_TUNE] = (48.f - 24) / 72;   // C3 = 130.8 Hz
		gSong.arpMode[0] = ARP_UP; gSong.arpRate[0] = ARPR_16; gSong.arpSpan[0] = ARPS_TRI;
		on(0, 0);
		playFor(3.8f);
		float p0 = pitch((int)(sps * 0.2f), (int)(sps * 0.6f));
		float p1 = pitch((int)(sps * 1.2f), (int)(sps * 0.6f));
		float p2 = pitch((int)(sps * 2.2f), (int)(sps * 0.6f));
		// Now enable BRAIN +2 scale degrees (C3 -> E3 = 164.8 Hz)
		gSong.brainMask = 1; gSong.brainRoot[0] = 2;
		playFor(1.8f);
		float pb = pitch((int)(sps * 0.2f), (int)(sps * 0.6f));
		printf("  ARP UP TRI: %.1f, %.1f, %.1f Hz (BRAIN +2: %.1f Hz)\n", p0, p1, p2, pb);
		check(gHitN >= 2 && fabsf(p0 - 130.8f) < 4.f && fabsf(p1 - 164.8f) < 5.f && fabsf(p2 - 196.0f) < 6.f && fabsf(pb - 164.8f) < 5.f, "ARP: UP triad follows SCALE + BRAIN");
	}
	// 5. CHAOS live generative density
	{
		clearAll(); tone(0);
		gSong.p[0][P_CHAOS] = 0.f; playFor(16.f); int h0 = gHitN;
		gSong.p[0][P_CHAOS] = 0.85f; playFor(16.f); int h1 = gHitN;
		printf("  CHAOS empty track: off %d hits, 85%% %d ghost hits\n", h0, h1);
		check(h0 == 0 && h1 >= 3 && h1 <= 15, "CHAOS: generates live ghost hits when > 0");
	}
	// 6. Octatrack / Rytm Performance Scenes (A/B Morph + caExcl)
	{
		clearAll(); tone(0); tone(1);
		gSong.p[0][P_LEVEL] = 0.7f; gSong.p[1][P_LEVEL] = 0.f;
		gSong.p[0][P_TUNE] = (45.f - 24) / 72;   // A2 = 110 Hz
		gSong.p[1][P_TUNE] = (45.f - 24) / 72;
		engSceneCapture(0);
		gSong.p[0][P_TUNE] = (57.f - 24) / 72;   // A3 = 220 Hz
		gSong.p[1][P_TUNE] = (57.f - 24) / 72;
		engSceneCapture(1);
		gSong.caExcl = (u8)(1u << 1);   // exclude Track 2
		gSceneOn = 1; gSceneMorph = 0.5f;
		on(0, 0); playFor(3.f);
		float fm0 = pitch((int)(sps * 0.5f), (int)(sps * 2.f));   // halfway between A2 and A3 (~155.6 Hz)
		// Check excluded Track 2 stays at live 220 Hz (silence track 0 cleanly first via engPanic)
		engPanic(); engRenderF(L, R, 64);
		gSong.p[0][P_LEVEL] = 0.f; gSong.p[1][P_LEVEL] = 0.7f;
		memset(&gSong.pat[0].s[0], 0, sizeof(gSong.pat[0].s[0])); on(1, 0);
		playFor(3.f);
		float fm1 = pitch((int)(sps * 0.5f), (int)(sps * 2.f));
		int d0 = engSceneDiffTrack(0);
		engSceneSwap();
		engSceneRecall(1);   // swapped: slot 1 now holds original Scene A (110 Hz)
		float recalled = gSong.p[0][P_TUNE];
		printf("  SCENE A/B: trk0 morph50 %.1f Hz, trk1(EX) %.1f Hz, diff %d\n", fm0, fm1, d0);
		check(fabsf(fm0 - 155.6f) < 6.f && fabsf(fm1 - 220.f) < 6.f && d0 == 1 && fabsf(recalled - (45.f - 24) / 72) < 0.002f, "SCENE A/B: morph, caExcl, swap & recall");
	}
	// 7. All 8 Punch-In Performance FX + punchLane automation
	{
		clearAll(); tone(0);
		gSong.p[0][P_BODY] = 0; gSong.p[0][P_WAVE] = 1.f; gSong.p[0][P_TABLE] = 0; gSong.p[0][P_POS] = 1.f;   // bright square wave
		for (int i = 0; i < 16; i += 2) on(0, i);
		playFor(8.f);
		double dryBr = bright((int)(sps * 4.f), (int)(sps * 3.f));
		double dryRms = rmsAt((int)(sps * 4.f), (int)(sps * 3.f));
		int finiteOk = allFinite((int)(sps * 8.f));

		// Test every single Punch-In FX for finite/bounded audio + key DSP signatures
		gPunchMask = (u8)(1u << PFX_HPF); playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		double hpfBr = bright((int)(sps * 4.f), (int)(sps * 3.f));

		gPunchMask = (u8)(1u << PFX_LPF); playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		double lpfBr = bright((int)(sps * 4.f), (int)(sps * 3.f));

		gPunchMask = (u8)(1u << PFX_TAPE); playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		double tapeTail = rmsAt((int)(sps * 6.5f), (int)(sps * 1.2f));

		gPunchMask = (u8)(1u << PFX_HALF); playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		gPunchMask = (u8)(1u << PFX_REV);  playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		gPunchMask = (u8)(1u << PFX_CRUSH); playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		gPunchMask = (u8)(1u << PFX_SCAT); playFor(8.f); finiteOk &= allFinite((int)(sps * 8.f));
		double scatRms = rmsAt((int)(sps * 4.f), (int)(sps * 3.f));

		// DUB WASH: single mid-freq hit (440 Hz) on step 0, hold wash across steps 0..4, release, measure dub echo + reverb tail
		clearAll(); tone(0); gSong.p[0][P_TUNE] = (69.f - 24) / 72; gSong.p[0][P_DECAY] = 0.25f; on(0, 0);
		gPunchMask = (u8)(1u << PFX_WASH);
		engTransport(0); engRenderF(L, R, 64); engTransport(1);
		int n1 = (int)(sps * 4.f), n2 = (int)(sps * 4.f);
		engRenderF(L, R, n1);
		gPunchMask = 0;
		engRenderF(L + n1, R + n1, n2);
		finiteOk &= allFinite(n1 + n2);
		double washTail = rmsAt(n1 + (int)(sps * 1.0f), (int)(sps * 2.5f));

		// punchLane step automation: bit PFX_CRUSH on steps 2..3
		gSong.punchLane[0][2] = (u8)(1u << PFX_CRUSH);
		gSong.punchLane[0][3] = (u8)(1u << PFX_CRUSH);
		playFor(2.5f);
		int laneAct = (gPunchActive >> PFX_CRUSH) & 1;

		printf("  PUNCH FX: dryBr %.4f hpfBr %.4f lpfBr %.4f tapeTail %.4f scatRms %.4f/%.4f washTail %.4f laneAct %d finite %d\n",
			dryBr, hpfBr, lpfBr, tapeTail, scatRms, dryRms, washTail, laneAct, finiteOk);
		check(finiteOk && hpfBr > dryBr * 1.8 && lpfBr < dryBr * 0.5 && tapeTail < dryRms * 0.2 && scatRms < dryRms * 0.85 && washTail > 0.01 && laneAct == 1,
			"PUNCH-IN FX: all 8 FX finite, DSP verified, punchLane automation ok");
	}
	engTransport(0);
	return fails ? 1 : 0;
}
