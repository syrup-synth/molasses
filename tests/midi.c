// MIDI and the click: notes in play tracks, the sequencer's hits go out on the grid, clock out is 96 a bar,
// clock in starts the transport and sets the tempo, and the count-in starts PLAY exactly a bar later
#include <stdio.h>
#include <math.h>
#include "../src/engine.h"
static float L[400000], R[400000];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
int main(void) {
	const float SR = 32728; gSong.magic = 0; engInit(SR);
	for (int p = 0; p < NPAT; p++) mm_set(&gSong.pat[p], 0, sizeof(Pattern));
	float sps = 60.f / engBpm() / 4.f * SR;   // samples per step
	// a note in on channel 10: the snare plays
	engMidiIn(0x99, 38, 100); engRenderF(L, R, 2000); float pk = 0; for (int i = 0; i < 2000; i++) if (fabsf(L[i]) > pk) pk = fabsf(L[i]);
	check(pk > 0.05f && gMidiLogW == 1 && gMidiLog[0].t == 1, "note 38 on ch 10 plays the snare");
	engMidiIn(0x92, 38, 100); int w = gMidiLogW; engRenderF(L, R, 500); check(gMidiLogW == w, "channel 3 is ignored (IN = 10)");
	gSong.opt[OPT_MIN] = 16; engMidiIn(0x92, 36, 100); engRenderF(L, R, 500); check(gMidiLogW == w + 1 && gMidiLog[w & 63].t == 0, "OMNI takes any channel");
	engMidiIn(0xC9, 3, 0); engRenderF(L, R, 64); check(gSong.curPat == 3, "program change 3 = pattern 4"); gSong.curPat = 0;
	{ u8 a, b, c; unsigned long long t; while (engMidiOut(&a, &b, &c, &t)) {} }
	// out: kick on steps 0 and 4; clock 96 a bar
	Step* s = &gSong.pat[0].s[0][0]; s->on = 1; s->vel = 127; s->ratchet = 1; s->chance = 100; gSong.pat[0].s[0][4] = *s;
	gSong.m[M_SWING] = 0; gSong.opt[OPT_CLK] = 1;
	unsigned long long t0 = engSampleClock(); engTransport(1); engRenderF(L, R, (int)(sps * 16));
	int clk = 0, on = 0, off = 0, start = 0; double at[4]; u8 a, b, c; unsigned long long t;
	while (engMidiOut(&a, &b, &c, &t)) { if (a == 0xF8) clk++; if (a == 0xFA) start++; if (a == 0x99 && b == 36) { if (on < 4) at[on] = (double)(t - t0) / sps; on++; } if (a == 0x89) off++; }
	printf("  clock %d, kicks %d at steps %.3f %.3f, offs %d\n", clk, on, at[0], on > 1 ? at[1] : -1, off);
	check(start == 1 && (clk == 96 || clk == 97) && on == 2 && fabs(at[0]) < 0.01 && fabs(at[1] - 4) < 0.01 && off == 2, "MIDI OUT: START, 96 clocks a bar, kicks on the grid");
	engTransport(0); engRenderF(L, R, 64); gSong.opt[OPT_CLK] = 0; while (engMidiOut(&a, &b, &c, &t)) {}
	// clock in at 120: START, then ticks 1/48 s apart
	gSong.opt[OPT_CLK] = 2; float tick = SR * 60.f / 120.f / 24.f; double acc = 0;
	engMidiIn(0xFA, 0, 0);
	for (int k = 0; k < 24 * 8; k++) { engMidiIn(0xF8, 0, 0); acc += tick; int n = (int)acc; acc -= n; engRenderF(L, R, n); }
	printf("  following: playing %d bpm %.0f pos %.2f (want 32)\n", gPlaying, engBpm(), engPos16());
	check(gPlaying && fabsf(engBpm() - 120) <= 1 && fabs(engPos16() - 32) < 0.6, "MIDI clock in: starts, 120 BPM, on the step");
	engMidiIn(0xFC, 0, 0); engRenderF(L, R, 64); check(!gPlaying, "MIDI STOP stops"); gSong.opt[OPT_CLK] = 0;
	// count-in: a bar of clicks, then PLAY on the bar
	engSetBpm(120); sps = 60.f / engBpm() / 4.f * SR; gSong.opt[OPT_CLICK] = 1; gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0;
	engRenderF(L, R, 20000);
	engCountIn(1); int n = (int)(sps * 16) + 400; engRenderF(L, R, n);
	int beats = 0; for (int i = 1; i < n; i++) if (fabsf(L[i]) > 0.2f && fabsf(L[i - 1]) <= 0.2f && (i < 50 || fabsf(L[i - 50]) < 0.01f)) beats++;
	pk = 0; for (int i = 0; i < 2000; i++) if (fabsf(L[i]) > pk) pk = fabsf(L[i]);
	printf("  count-in: click peak %.2f, playing %d at %.3f steps\n", pk, gPlaying, engPos16());
	check(pk > 0.2f && gPlaying && fabs(engPos16() - 400.0 / sps) < 0.01, "count-in: clicks, then PLAY a bar later to the sample");
	return fails != 0;
}
