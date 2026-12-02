#include <stdio.h>
#include <string.h>
#include "../src/engine.h"
int main(void) {
	engInit(32728); static Song5 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL5;
	for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP5; k++) o.p[t][k] = gSong.p[t][k]; memcpy(o.name[t], gSong.name[t], 8); }
	memcpy(o.m, gSong.m, sizeof o.m); memcpy(o.pat, gSong.pat, sizeof o.pat); o.curPat = 3; o.mute = 5; o.nlocks[2] = 7; o.locks[2][0].par = 9; o.tc = TC_8; o.tcStrength = 60; o.x[2] = 0.33f;
	memset(&gSong, 0, sizeof gSong); memcpy(&gSong, &o, sizeof o); engInit(32728);
	int ok = gSong.magic == SONG_MAGIC && gSong.curPat == 3 && gSong.mute == 5 && gSong.nlocks[2] == 7 && gSong.locks[2][0].par == 9 && gSong.tc == TC_8 && gSong.tcStrength == 60 && gSong.x[2] == 0.33f
		&& gSong.p[3][P_XY] == o.p[3][P_XY] && gSong.p[3][P_SYR] == 0 && gSong.p[0][P_SDEC] == 0.5f && !memcmp(gSong.pat, o.pat, sizeof o.pat);
	printf("MOL5 > MOL6: %s (sizes %d > %d)\n", ok ? "ok" : "FAIL", (int)sizeof(Song5), (int)sizeof(Song)); return !ok;
}
