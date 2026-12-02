#include <stdio.h>
#include <stdlib.h>
#include "../src/engine.h"
int main(int argc, char** argv) { (void)argc;   // solo t out.raw : one audition, 1.5 s, float mono-ish L, dry (fx off)
	engInit(32728); int t = atoi(argv[1]);
	gSong.m[M_DLY] = 0; gSong.m[M_VERB] = 0; gSong.m[M_VOL] = 1;
	static float l[49092], r[49092]; engAudition(t, 1.0f); engRenderF(l, r, 49092);
	FILE* f = fopen(argv[2], "wb"); for (int i = 0; i < 49092; i++) { float m = (l[i] + r[i]) * 0.5f; fwrite(&m, 4, 1, f); } fclose(f); return 0;
}
