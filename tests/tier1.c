// MOLC Tier 1: the format (MOLB songs and older library patterns keep their play order), trigless LOCK / KILL steps,
// TUNE.Q, track shift and Euclid, the repeat modes (UP / DN / FLAM), FX.DCK, and the chance actions.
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
static float pitch(int a, int n) {   // the period between the first and last rising zero crossings (interpolated)
	double first = -1, last = -1; int zc = 0;
	for (int i = a + 1; i < a + n; i++) if (L[i - 1] < 0 && L[i] >= 0) { double x = (i - 1) + (double)(-L[i - 1]) / (double)(L[i] - L[i - 1]); if (first < 0) first = x; last = x; zc++; }
	return zc > 1 ? (float)((zc - 1) * SR / (last - first)) : 0.f;
}
static void clearAll(void) {
	for (int q = 0; q < NPAT; q++) memset(&gSong.pat[q], 0, sizeof(Pattern));
	gSong.nlocks[0] = 0; gSong.curPat = 0; gSong.songOn = 0; gSong.m[M_SWING] = 0; gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0;
	for (int t = 0; t < NTRK; t++) { float* p = gSong.p[t]; p[P_LEN] = 15.f / 127; p[P_RATE] = 7.f / 11; p[P_DIR] = 0; p[P_DICE] = 1; p[P_TSWING] = 0; p[P_GATE] = 0; p[P_LEVEL] = t ? 0 : 0.7f; p[P_SEND] = 0; p[P_SCK] = 0; p[P_DRIFT] = 0; }
}
static void tone(int t) {   // a plain, long sine body: easy to read the pitch of
	float* p = gSong.p[t]; p[P_STRUCT] = 0; p[P_WAVE] = 0; p[P_NOISE] = 0; p[P_CLICK] = 0; p[P_SYR] = 0; p[P_BASS] = 0; p[P_O2] = 0; p[P_TICK] = 0;
	p[P_BODY] = 1; p[P_SHAPE] = 0; p[P_DECAY] = 1; p[P_DROP] = 0; p[P_DRIVE] = 0; p[P_FILTER] = 1; p[P_FTYPE] = 0; p[P_VEL] = 0; p[P_TUNE] = (45.f - 24) / 72; p[P_TRANSP] = 0.5f; p[P_MDEST] = 0;
}
static Step* on(int t, int i, int kind) { Step* s = &gSong.pat[0].s[t][i]; s->on = (u8)kind; s->vel = 100; s->ratchet = 1; s->chance = 100; return s; }
static void playFor(float steps) { engTransport(0); engRenderF(L, R, 64); gHitN = 0; engTransport(1); engRenderF(L, R, (int)(sps * steps)); }
int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); sps = SR * 60.f / 120.f / 4.f;
	{   // MOLB > MOLC: the new tail off, DIR keeps its order
		static Song s; memcpy(&s, &gSong, sizeof s); s.magic = SONG_MAGIC_MOLB;
		s.p[0][P_DIR] = (float)4 / 5; s.p[1][P_DIR] = (float)3 / 5;   // RND, PP2 (MOLB scale)
		s.fxDuck = 0.8f; s.caExcl = 9; s.autoFill = 3; s.smoothMask = 5; s.groove[2] = 4; s.brainMask = 3; s.brainRoot[1] = 7;
		memcpy(&gSong, &s, sizeof s); engSongFix();
		int z = gSong.fxDuck == 0 && !gSong.caExcl && !gSong.autoFill && !gSong.smoothMask && !gSong.groove[2] && !gSong.brainMask && !gSong.brainRoot[1];
		check(gSong.magic == SONG_MAGIC && z, "MOLB > MOLC: tail off");
		check(pstep(gSong.p[0][P_DIR], NDIR) == DIR_RND && pstep(gSong.p[1][P_DIR], NDIR) == DIR_PING2, "MOLB > MOLC: DIR kept");
	}
	{   // library patterns from MOLB (v2) and MOLA (v1) keep their play order
		static unsigned char buf[1 << 16]; static unsigned char keep[1 << 16];
		gSong.p[0][P_DIR] = (float)4 / 5; int n = engLibPack(2, 0, "T", 0, buf, sizeof buf); memcpy(keep, buf, (size_t)n);
		buf[4] = 2; engLibApply(2, 1, buf, n); int v2 = pstep(gSong.p[0][P_DIR], NDIR);
		memcpy(buf, keep, (size_t)n); gSong.p[0][P_DIR] = (float)3 / 4; n = engLibPack(2, 0, "T", 0, buf, sizeof buf); buf[4] = 1; engLibApply(2, 1, buf, n); int v1 = pstep(gSong.p[0][P_DIR], NDIR);
		gSong.p[0][P_DIR] = (float)DIR_SKIP / (NDIR - 1); n = engLibPack(2, 0, "T", 0, buf, sizeof buf); engLibApply(2, 1, buf, n); int v3 = pstep(gSong.p[0][P_DIR], NDIR);
		printf("  library DIR: v2 %d v1 %d v3 %d\n", v2, v1, v3);
		check(n > 0 && v2 == DIR_RND && v1 == DIR_RND && v3 == DIR_SKIP, "library patterns v1 / v2 / v3: DIR kept");
		gSong.p[0][P_DIR] = 0;
	}
	clearAll(); tone(0);
	{   // a LOCK step moves the sounding note's pitch with no new hit; a KILL step stops it
		on(0, 0, STEP_TRIG); Step* lk = on(0, 4, STEP_LOCK); lk->lock[L_TUNE] = (u8)(1 + (int)(((57.f - 24) / 72) * 254.f + 0.5f));   // A3
		on(0, 10, STEP_KILL);
		playFor(14);
		float f0 = pitch((int)(sps * 1), (int)(sps * 2.5f)), f1 = pitch((int)(sps * 5), (int)(sps * 4));
		double before = rmsAt((int)(sps * 3), (int)(sps * 0.8f)), after = rmsAt((int)(sps * 4.2f), (int)(sps * 0.8f)), killed = rmsAt((int)(sps * 11), (int)(sps * 2));
		printf("  LOCK: %.0f Hz then %.0f Hz, level %.3f > %.3f; KILL: %.4f\n", f0, f1, before, after, killed);
		check(fabsf(f0 - 110) < 6 && fabsf(f1 - 220) < 10 && after < before * 1.25, "LOCK step: the note moves, no new attack");
		check(killed < before * 0.02, "KILL step: the note stops");
	}
	{   // TUNE.Q: a tune between notes lands on the semitone (SEMI) / the scale (SCALE)
		clearAll(); tone(0); gSong.p[0][P_TUNE] = (45.4f - 24) / 72; on(0, 0, STEP_TRIG);
		gSong.opt[OPT_VARIP] &= 1; playFor(4); float fFree = pitch((int)(sps * 0.5f), (int)(sps * 3));
		gSong.opt[OPT_VARIP] = (u8)((gSong.opt[OPT_VARIP] & 1) | (1 << 1)); playFor(4); float fSemi = pitch((int)(sps * 0.5f), (int)(sps * 3));
		gSong.p[0][P_TUNE] = (46.f - 24) / 72; gSong.opt[OPT_SCALE] = 1; gSong.opt[OPT_KEY] = 0;   // A#2 in C major: B2 or A2
		gSong.opt[OPT_VARIP] = (u8)((gSong.opt[OPT_VARIP] & 1) | (2 << 1)); playFor(4); float fScale = pitch((int)(sps * 0.5f), (int)(sps * 3));
		gSong.opt[OPT_VARIP] &= 1;
		printf("  TUNE.Q: FREE %.1f, SEMI %.1f, SCALE %.1f Hz\n", fFree, fSemi, fScale);
		check(fFree > 111.5f && fabsf(fSemi - 110) < 1.5f && (fabsf(fScale - 110) < 1.5f || fabsf(fScale - 123.5f) < 1.5f), "TUNE.Q: SEMI and SCALE");
	}
	{   // Euclid and shift
		clearAll(); engEuclid(0, 1, 5, 0); int n = 0, pos[16], k = 0; for (int i = 0; i < 16; i++) if (gSong.pat[0].s[1][i].on == STEP_TRIG) { n++; pos[k++] = i; }
		printf("  EUC 5/16: %d hits at %d %d %d %d %d\n", n, pos[0], pos[1], pos[2], pos[3], pos[4]);
		int even = n == 5 && pos[0] == 0; for (int i = 1; i < k; i++) even &= pos[i] - pos[i - 1] == 3 || pos[i] - pos[i - 1] == 4;
		check(even, "EUCLID 5 of 16: even spread");
		engLockSet(0, 1, 3, P_FCUT, 0.3f); int had = gSong.pat[0].s[1][3].on;
		engTrackShift(0, 1, 1);
		int moved = gSong.pat[0].s[1][4].on == had && gSong.pat[0].s[1][0].on == (pos[k - 1] == 15) && gSong.locks[0][gSong.nlocks[0] - 1].step == 4;
		engTrackShift(0, 1, -1);
		check(moved && gSong.pat[0].s[1][3].on == had && gSong.locks[0][gSong.nlocks[0] - 1].step == 3, "SHIFT > then <: steps and locks go round");
	}
	{   // repeats: ramp up, ramp down, a flam's grace hit 22 ms early
		clearAll(); tone(0); Step* s = on(0, 2, STEP_TRIG); s->ratchet = (u8)(4 | (RM_UP << 4));
		playFor(4); int up = gHitN == 4; for (int i = 1; i < gHitN; i++) up &= gHitVel[i] > gHitVel[i - 1];
		s->ratchet = (u8)(4 | (RM_DN << 4)); playFor(4); int dn = gHitN == 4; for (int i = 1; i < gHitN; i++) dn &= gHitVel[i] < gHitVel[i - 1];
		s->ratchet = (u8)(1 | (RM_FLAM << 4)); playFor(4);
		float gap = gHitN == 2 ? (float)(gHitLog[1] - gHitLog[0]) / SR * 1000.f : -1;
		printf("  FLAM: %d hits, %.1f ms apart, grace %.2f of %.2f\n", gHitN, gap, gHitN == 2 ? gHitVel[0] : 0, gHitN == 2 ? gHitVel[1] : 0);
		check(up && dn, "REPEATS: RAMP UP / DOWN");
		check(gHitN == 2 && fabsf(gap - 22) < 1.5f && fabsf(gHitVel[0] / gHitVel[1] - 0.55f) < 0.02f, "FLAM: a soft grace hit 22 ms early");
	}
	{   // FX.DCK: the sidechain key ducks the reverb return too
		clearAll(); tone(0); tone(1);
		gSong.p[1][P_LEVEL] = 0.6f; gSong.p[1][P_SEND] = 1; gSong.p[1][P_TUNE] = (69.f - 24) / 72; gSong.m[M_VERB] = 0.8f; gSong.m[M_VSIZE] = 0.8f;
		gSong.p[0][P_LEVEL] = 0.0001f; gSong.p[0][P_SCK] = 1; gSong.fx[FX_SCD] = 1; gSong.fx[FX_SCR] = 0.5f; gSong.p[1][P_SCDUCK] = 0;   // the key is silent; track 2 itself isn't ducked
		on(1, 0, STEP_TRIG); for (int i = 4; i < 16; i += 2) on(0, i, STEP_TRIG);
		gSong.fxDuck = 0; playFor(16); double wet0 = rmsAt((int)(sps * 8), (int)(sps * 6));
		gSong.fxDuck = 1; playFor(16); double wet1 = rmsAt((int)(sps * 8), (int)(sps * 6));
		printf("  FX.DCK: return %.4f > %.4f\n", wet0, wet1);
		check(wet1 < wet0 * 0.8, "FX.DCK: the returns duck under the key");
		gSong.fxDuck = 0; gSong.fx[FX_SCD] = 0; gSong.p[0][P_SCK] = 0; gSong.m[M_VERB] = 0;
	}
	{   // chance actions: always play; VEL? sometimes rolls a new velocity
		clearAll(); tone(0); for (int i = 0; i < 16; i++) { Step* s = on(0, i, STEP_TRIG); s->vel = 127; s->chance = (u8)(101 + (i % 3 == 0 ? COND_VEL : i % 3 == 1 ? COND_OCT : COND_WT)); }
		playFor(63.5f); int same = 0, rolled = 0, inRange = 1;
		for (int i = 0; i < gHitN; i++) { if (gHitVel[i] > 0.999f) same++; else rolled++; inRange &= gHitVel[i] >= 0.35f && gHitVel[i] <= 1.f; }
		printf("  chance actions: %d hits, %d kept velocity, %d rolled (of 22 VEL? steps)\n", gHitN, same, rolled);
		check(gHitN == 64 && rolled >= 5 && rolled <= 17 && inRange, "OCT? / WT? / VEL?: every step plays, VEL? rolls about half");
	}
	engTransport(0);
	return fails ? 1 : 0;
}
