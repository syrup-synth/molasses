// old saves load: a MOL5 song and a MOL6 song come up as MOL7 with everything kept and the new rows off
#include <stdio.h>
#include <string.h>
#include "../src/engine.h"
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static int stepsKept(const Pattern6* o) {   // the widened patterns hold the same steps, with no notes; the new ones off
	for (int q = 0; q < NPAT; q++) for (int t = 0; t < NTRK; t++) for (int i = NSTEP7; i < NSTEP; i++) if (gSong.pat[q].s[t][i].on) return 0;
	for (int q = 0; q < NPAT; q++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP7; i++) {
		const Step6* a = &o[q].s[t][i]; const Step* b = &gSong.pat[q].s[t][i];
		if (a->on != b->on || a->vel != b->vel || a->nudge != b->nudge || a->ratchet != b->ratchet || a->chance != b->chance || memcmp(a->lock, b->lock, NL) || b->note || b->slide) return 0;
	}
	return 1;
}
static void fillPats(Pattern6* p) {
	for (int q = 0; q < NPAT; q++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP7; i++) {
		Step6* s = &p[q].s[t][i]; s->on = (i * 7 + t + q) % 3 == 0; s->vel = (u8)(20 + (i * 13 + t) % 100); s->nudge = (s8)((i % 5) - 2); s->ratchet = 1 + i % 3; s->chance = 100; s->lock[1] = (u8)(i % 4);
	}
}
int main(void) {
	engInit(32728);
	{   // MOL5
		static Song5 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL5;
		for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP5; k++) o.p[t][k] = gSong.p[t][k]; memcpy(o.name[t], gSong.name[t], 8); }
		memcpy(o.m, gSong.m, sizeof o.m); fillPats(o.pat); o.curPat = 3; o.mute = 5; o.nlocks[2] = 7; o.locks[2][0].par = 9; o.tc = TC_8; o.tcStrength = 60; o.x[2] = 0.33f;
		memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
		check(gSong.magic == SONG_MAGIC && gSong.curPat == 3 && gSong.mute == 5 && gSong.nlocks[2] == 7 && gSong.locks[2][0].par == 9 && gSong.tc == TC_8 && gSong.tcStrength == 60 && gSong.x[2] == 0.33f
			&& gSong.p[3][P_XY] == o.p[3][P_XY] && gSong.p[3][P_SYR] == 0 && gSong.p[0][P_SDEC] == 0.5f && gSong.p[2][P_BASS] == 0 && gSong.p[2][P_BCUT] == 0.45f && stepsKept(o.pat) && gSong.opt[OPT_SET] && gSong.opt[OPT_OCT] == 5, "MOL5 > MOLA");
	}
	{   // MOL6
		static Song6 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL6;
		for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP6; k++) o.p[t][k] = gSong.p[t][k]; o.p[t][P_SYR] = 0.7f; memcpy(o.name[t], gSong.name[t], 8); }
		memcpy(o.m, gSong.m, sizeof o.m); fillPats(o.pat); o.curPat = 6; o.nlocks[1] = 3; o.opt[OPT_SET] = 1; o.opt[OPT_MIN] = 4; o.opt[OPT_CLICK] = 2;
		memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
		check(gSong.magic == SONG_MAGIC && gSong.curPat == 6 && gSong.nlocks[1] == 3 && gSong.p[5][P_SYR] == 0.7f && gSong.p[5][P_BASS] == 0 && gSong.opt[OPT_MIN] == 4 && gSong.opt[OPT_CLICK] == 2
			&& gSong.opt[OPT_OCT] == 5 && stepsKept(o.pat), "MOL6 > MOLA");
	}
	{   // MOL7: LEN of 32 and 5 RATEs come up as the same length and note length; DIR moves to its knob; notes kept
		static Song7 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL7;
		for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP7; k++) o.p[t][k] = 0.3f; memcpy(o.name[t], "TRK", 4); o.p[t][P_LEN] = (float)(t * 4 + 3) / 31.f; o.p[t][P_RATE] = (float)(t % 5) / 4.f; o.dir[t] = (u8)(t % 4); }
		o.pat[1].s[7][5].on = 1; o.pat[1].s[7][5].note = 67; o.pat[1].s[7][5].slide = 1; o.pat[1].s[7][5].vel = 99; o.opt[OPT_SET] = 1; o.opt[OPT_OCT] = 5; o.chainN = 3; o.chainPat[2] = 4; o.songOn = 1;
		memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
		static const float RM[5] = {0.5f, 2.f / 3.f, 1.f, 4.f / 3.f, 2.f}; int ok = gSong.magic == SONG_MAGIC;
		for (int t = 0; t < NTRK; t++) { ok &= engTrackLen(t) == t * 4 + 4; ok &= engTrackRate(t) == RM[t % 5]; { static const int DM[4] = {DIR_FWD, DIR_REV, DIR_PING, DIR_RND}; ok &= pstep(gSong.p[t][P_DIR], NDIR) == DM[t % 4]; } ok &= gSong.p[t][P_DICE] == 1.f; }
		const Step* s7 = &gSong.pat[1].s[7][5]; ok &= s7->on && s7->note == 67 && s7->slide && s7->vel == 99 && !s7->gate && gSong.chainN == 3 && gSong.chainPat[2] == 4 && gSong.songOn;
		check(ok, "MOL7 > MOLA");
	}
	{   // MOL8: 8 tables become the first 8 of 64; 128 steps kept; OSC 2, the filter and mod envelope off
		static Song8 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL8;
		for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP8; k++) o.p[t][k] = 0.4f; o.p[t][P_TABLE] = (float)(t % 8) / 7.f; o.p[t][P_LEN] = 127.f / 127; memcpy(o.name[t], "TRK", 4); }
		o.pat[2].s[3][100].on = 1; o.pat[2].s[3][100].gate = 9; o.opt[OPT_SET] = 1; o.opt[OPT_OCT] = 5; o.chainN = 2; o.songOn = 1;
		memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
		int ok = gSong.magic == SONG_MAGIC;
		for (int t = 0; t < NTRK; t++) { ok &= pstep(gSong.p[t][P_TABLE], NTAB) == t % 8; ok &= gSong.p[t][P_O2] == 0 && pstep(gSong.p[t][P_FTYPE], NFTYPE) == 0 && gSong.p[t][P_MAMT] == 0.5f && gSong.p[t][P_DECAY] == 0.4f; ok &= engTrackLen(t) == 128; }
		ok &= gSong.pat[2].s[3][100].on && gSong.pat[2].s[3][100].gate == 9 && gSong.chainN == 2 && gSong.songOn;
		check(ok, "MOL8 > MOLA");
	}
	{   // MOL9: 96 knobs; tables, filter types and mod destinations (and locks on them) keep their meaning; structures off; the tail kept
		static Song9 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL9;
		for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP9; k++) o.p[t][k] = 0.35f; o.p[t][P_TABLE] = (float)(t * 9) / 63.f; o.p[t][P_O2TAB] = 63.f / 63.f; o.p[t][P_FTYPE] = (float)(t % 7) / 6.f; o.p[t][P_MDEST] = (float)(t % 10) / 9.f; memcpy(o.name[t], "TRK", 4); }
		o.nlocks[0] = 2; o.locks[0][0] = (Lock){1, 4, P_TABLE, 255}; o.locks[0][1] = (Lock){2, 5, P_FTYPE, (u8)(6.f / 6.f * 255.f)};
		o.opt[OPT_SET] = 1; o.opt[OPT_OCT] = 6; o.chainN = 4; o.fxSet = 1; o.fx[FX_E1T] = 3.f / 10.f; o.fx[FX_MFILT] = 0.3f; memcpy(o.title, "OLD JAM", 8); o.slot = 5;
		memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
		int ok = gSong.magic == SONG_MAGIC;
		for (int t = 0; t < NTRK; t++) { ok &= pstep(gSong.p[t][P_TABLE], NTAB) == t * 9 && pstep(gSong.p[t][P_O2TAB], NTAB) == 63 && pstep(gSong.p[t][P_FTYPE], NFTYPE) == t % 7 && pstep(gSong.p[t][P_MDEST], NMDEST) == t % 10;
			ok &= pstep(gSong.p[t][P_STRUCT], NSTRUCT) == 0 && gSong.p[t][P_V1A] == 0.5f && gSong.p[t][P_M1] == 0.5f && gSong.p[t][P_DECAY] == 0.35f; }
		ok &= pstep(gSong.locks[0][0].val / 255.f, NTAB) == 63 && pstep(gSong.locks[0][1].val / 255.f, NFTYPE) == 6;
		ok &= gSong.opt[OPT_OCT] == 6 && gSong.chainN == 4 && gSong.fxSet == 1 && pstep(gSong.fx[FX_E1T], NEFX) != 0 && gSong.fx[FX_MFILT] == 0.3f && !strcmp(gSong.title, "OLD JAM") && gSong.slot == 5 && gSong.fx[FX_INLV] == 0;
		ok &= gTables[NTAB9][3][64] > 0.99f;   // USER tables: never sampled = a sine
		check(ok, "MOL9 > MOLA");
	}
	printf("sizes: MOL5 %d, MOL6 %d, MOL7 %d, MOL8 %d, MOL9 %d, MOLA %d\n", (int)sizeof(Song5), (int)sizeof(Song6), (int)sizeof(Song7), (int)sizeof(Song8), (int)sizeof(Song9), (int)sizeof(Song));
	return fails != 0;
}
