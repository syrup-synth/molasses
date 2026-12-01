// host test: render bars of the default song to a WAV, check timing and sanity
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../src/engine.h"
int main(int argc, char** argv) {
	float SR = 32728; engInit(SR); engTransport(1);
	int bars = 4; float bpm = engBpm(); int N = (int)(bars * 16 * SR * 60 / bpm / 4) + (int)SR * 2;
	static short buf[2 * 32728 * 30]; engRender(buf, N);
	int nan = 0, clip = 0; double rms = 0; for (int i = 0; i < 2 * N; i++) { if (buf[i] == 32767 || buf[i] == -32768) clip++; rms += (double)buf[i] * buf[i]; }
	rms = sqrt(rms / (2 * N)) / 32768;
	printf("frames %d bpm %.0f rms %.3f clipped %d\n", N, bpm, rms, clip);
	FILE* f = fopen(argc > 1 ? argv[1] : "out.wav", "wb"); int data = N * 4;
	unsigned hdr[11] = {0x46464952, 36 + data, 0x45564157, 0x20746d66, 16, 0x00020001, (unsigned)SR, (unsigned)SR * 4, 0x00100004, 0x61746164, data};
	fwrite(hdr, 4, 11, f); fwrite(buf, 2, 2 * N, f); fclose(f);
	return 0;
}
