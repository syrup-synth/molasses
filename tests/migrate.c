// old saves load: a MOL5 song and a MOL6 song come up as MOL7 with everything kept and the new rows off
#include <stdio.h>
#include <string.h>
#include "../src/engine.h"
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static int stepsKept(const Pattern6* o) {   // the widened patterns hold the same steps, with no notes
	for (int q = 0; q < NPAT; q++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) {
		const Step6* a = &o[q].s[t][i]; const Step* b = &gSong.pat[q].s[t][i];
		if (a->on != b->on || a->vel != b->vel || a->nudge != b->nudge || a->ratchet != b->ratchet || a->chance != b->chance || memcmp(a->lock, b->lock, NL) || b->note || b->slide) return 0;
	}
	return 1;
}
static void fillPats(Pattern6* p) {
	for (int q = 0; q < NPAT; q++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) {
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
			&& gSong.p[3][P_XY] == o.p[3][P_XY] && gSong.p[3][P_SYR] == 0 && gSong.p[0][P_SDEC] == 0.5f && gSong.p[2][P_BASS] == 0 && gSong.p[2][P_BCUT] == 0.45f && stepsKept(o.pat) && gSong.opt[OPT_SET] && gSong.opt[OPT_OCT] == 5, "MOL5 > MOL7");
	}
	{   // MOL6
		static Song6 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL6;
		for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP6; k++) o.p[t][k] = gSong.p[t][k]; o.p[t][P_SYR] = 0.7f; memcpy(o.name[t], gSong.name[t], 8); }
		memcpy(o.m, gSong.m, sizeof o.m); fillPats(o.pat); o.curPat = 6; o.nlocks[1] = 3; o.opt[OPT_SET] = 1; o.opt[OPT_MIN] = 4; o.opt[OPT_CLICK] = 2;
		memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
		check(gSong.magic == SONG_MAGIC && gSong.curPat == 6 && gSong.nlocks[1] == 3 && gSong.p[5][P_SYR] == 0.7f && gSong.p[5][P_BASS] == 0 && gSong.opt[OPT_MIN] == 4 && gSong.opt[OPT_CLICK] == 2
			&& gSong.opt[OPT_OCT] == 5 && stepsKept(o.pat), "MOL6 > MOL7");
	}
	printf("sizes: MOL5 %d, MOL6 %d, MOL7 %d\n", (int)sizeof(Song5), (int)sizeof(Song6), (int)sizeof(Song));
	return fails != 0;
}
