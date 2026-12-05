// The Hexdrums pass (MOLB): a MOLA save converts (tail off, DIR / N.TYPE keep their meaning), PING2, the pattern
// master reset, CLK8 noise, pause / resume, and the master bus's parallel drive.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
static float L[1 << 17], R[1 << 17];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728;
static int allFinite(const float* x, int n) { for (int i = 0; i < n; i++) if (!(x[i] == x[i]) || x[i] > 1e6f || x[i] < -1e6f) return 0; return 1; }
static double rms(const float* x, int n) { double e = 0; for (int i = 0; i < n; i++) e += (double)x[i] * x[i]; return sqrt(e / n); }
int main(void) {
	engInit(SR);
	{   // MOLA > MOLB: the tail starts off; RND stays RND, RES stays RES (and a lock on N.TYPE moves with it)
		static Song s; memcpy(&s, &gSong, sizeof s);
		s.magic = SONG_MAGIC_MOLA;
		s.p[0][P_DIR] = 3.f / 4.f;  s.p[1][P_DIR] = 4.f / 4.f;  s.p[2][P_DIR] = 2.f / 4.f;   // RND, STUT, PING (MOLA scale)
		s.p[0][P_NTYPE] = 4.f / 4.f; s.p[1][P_NTYPE] = 2.f / 4.f;                          // RES, BROWN
		s.nlocks[1] = 1; s.locks[1][0].trk = 0; s.locks[1][0].step = 3; s.locks[1][0].par = P_NTYPE; s.locks[1][0].val = 191;   // PURPLE (3 of 0..4)
		s.mDrive = 0.7f; s.mBlend = 0.9f; s.patReset[2] = 3;   // junk past a MOLA file's end
		memcpy(&gSong, &s, sizeof s); engSongFix();
		check(gSong.magic == SONG_MAGIC && gSong.mDrive == 0 && gSong.mBlend == 0 && gSong.patReset[2] == 0, "MOLA > MOLB: tail off");
		check(pstep(gSong.p[0][P_DIR], NDIR) == DIR_RND && pstep(gSong.p[1][P_DIR], NDIR) == DIR_STUT && pstep(gSong.p[2][P_DIR], NDIR) == DIR_PING, "MOLA > MOLB: DIR kept");
		check(pstep(gSong.p[0][P_NTYPE], NNTYPE) == 4 && pstep(gSong.p[1][P_NTYPE], NNTYPE) == 2 && pstep((float)gSong.locks[1][0].val / 255.f, NNTYPE) == 3, "MOLA > MOLB: N.TYPE (and its lock) kept");
		check(engSongValid(&s, SONG_SIZE_MOLB) && engSongValid(&gSong, (int)sizeof(Song)), "MOLA and MOLB saves are valid");
		engSongFix(); check(pstep(gSong.p[0][P_DIR], NDIR) == DIR_RND, "a MOLB song isn't converted twice");
	}
	{   // PING2: 0 1 2 3 3 2 1 0 for 4 steps
		gSong.p[0][P_DIR] = (float)DIR_PING2 / (NDIR - 1);
		static const int want[12] = {0, 1, 2, 3, 3, 2, 1, 0, 0, 1, 2, 3}; int ok = 1;
		for (int j = 0; j < 12; j++) ok &= engStepIdx(0, j, 4) == want[j];
		check(ok, "PING2 (ends twice)");
		gSong.p[0][P_DIR] = 0;
	}
	engSetBpm(120); float sps = SR * 60.f / 120.f / 4.f;
	for (int q = 0; q < NPAT; q++) memset(&gSong.pat[q], 0, sizeof(Pattern));
	gSong.curPat = 0; gSong.songOn = 0;
	for (int t = 0; t < NTRK; t++) { gSong.p[t][P_LEN] = 15.f / 127; gSong.p[t][P_RATE] = 7.f / 11; gSong.p[t][P_DIR] = 0; gSong.p[t][P_DICE] = 1; gSong.p[t][P_TSWING] = 0; }
	gSong.m[M_SWING] = 0;
	{   // the pattern's master reset: a 5-step track starts over at master 16th 16
		gSong.p[1][P_LEN] = 4.f / 127;   // 5 steps
		gSong.patReset[0] = 1;
		engTransport(0); engRenderF(L, R, 64); engTransport(1);
		engRenderF(L, R, (int)(sps * 16.5f)); int at16 = gPlayStep[1];
		gSong.patReset[0] = 0; engTransport(0); engRenderF(L, R, 64); engTransport(1);
		engRenderF(L, R, (int)(sps * 16.5f)); int free16 = gPlayStep[1];
		printf("  5-step track at 16: reset %d, free %d\n", at16, free16);
		check(at16 == 0 && free16 == 1, "M.RST: back to step 1 at master 16");
		gSong.p[1][P_LEN] = 15.f / 127;
	}
	{   // pause / resume carries on; X stop starts over
		engTransport(0); engRenderF(L, R, 64); engTransport(1);
		engRenderF(L, R, (int)(sps * 5.5f)); int before = gPlayStep[0];
		engTransport(2); engRenderF(L, R, (int)(sps * 4)); int during = gPlayStep[0];
		check(!gPlaying && gPaused && during == before, "PAUSE holds the playhead");
		engTransport(1); engRenderF(L, R, 32); int after = gPlayStep[0];
		check(gPlaying && !gPaused && after == before, "RESUME carries on from the pause");
		engTransport(2); engTransport(0); check(!gPaused && !gPlaying, "STOP clears the pause");
		engTransport(1); engRenderF(L, R, 32); check(gPlayStep[0] == 0, "PLAY after STOP starts at step 1");
		engTransport(0);
	}
	{   // CLK8: stepped (runs of equal samples), not silent, finite
		engRenderF(L, R, 60000);
		for (int t = 0; t < NTRK; t++) gSong.p[t][P_LEVEL] = t ? 0 : 0.8f;
		float* p = gSong.p[0]; p[P_STRUCT] = 0; p[P_WAVE] = 0; p[P_BODY] = 0; p[P_CLICK] = 0; p[P_TICK] = 0; p[P_O2] = 0; p[P_SYR] = 0; p[P_BASS] = 0;
		p[P_NOISE] = 1; p[P_NDEC] = 1; p[P_NMODE] = 0; p[P_FTYPE] = 0; p[P_NTYPE] = 1.f; p[P_COLOR] = 0.2f; p[P_RES] = 0; p[P_SEND] = 0; p[P_DRIVE] = 0;
		gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0;
		check(pstep(p[P_NTYPE], NNTYPE) == 5, "N.TYPE 6 = CLK8");
		engAudition(0, 1.f); engRenderF(L, R, 8000);
		double r8 = rms(L + 2000, 4000), d8 = 0; for (int i = 2001; i < 6000; i++) d8 += (double)(L[i] - L[i - 1]) * (L[i] - L[i - 1]); d8 = sqrt(d8 / 3999);
		int ok8 = allFinite(L, 8000);
		engRenderF(L, R, 60000); p[P_NTYPE] = 0; engAudition(0, 1.f); engRenderF(L, R, 8000);   // WHITE, the same COLOR
		double rw = rms(L + 2000, 4000), dw = 0; for (int i = 2001; i < 6000; i++) dw += (double)(L[i] - L[i - 1]) * (L[i] - L[i - 1]); dw = sqrt(dw / 3999);
		printf("  CLK8: rms %.3f, edge %.3f; WHITE: rms %.3f, edge %.3f\n", r8, d8 / r8, rw, dw / rw);
		check(ok8 && r8 > 1.5 * rw && d8 / r8 < dw / rw, "CLK8 noise: held steps (its energy sits under the clock, more than WHITE through the same filter), finite");
	}
	{   // the master bus's parallel drive: louder, finite, still under the ceiling
		engRenderF(L, R, 60000);
		gSong.p[0][P_NTYPE] = 0; gSong.p[0][P_LEVEL] = 0.5f;
		gSong.mDrive = 0; gSong.mBlend = 0; engAudition(0, 0.6f); engRenderF(L, R, 6000); double dry = rms(L + 1000, 3000);
		engRenderF(L, R, 60000);
		gSong.mDrive = 0.8f; gSong.mBlend = 1.f; engAudition(0, 0.6f); engRenderF(L, R, 6000); double wet = rms(L + 1000, 3000);
		float pk = 0; for (int i = 0; i < 6000; i++) { float a = fabsf(L[i]); if (a > pk) pk = a; }
		printf("  M.DRV: dry %.3f, driven %.3f, peak %.3f\n", dry, wet, pk);
		check(allFinite(L, 6000) && wet > dry * 1.2 && pk <= 1.0f, "M.DRV + M.BLD: louder, clipped clean");
		gSong.mDrive = 0; gSong.mBlend = 0;
	}
	return fails ? 1 : 0;
}
