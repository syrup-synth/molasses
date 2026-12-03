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
	printf("  count-in: %d clicks, click peak %.2f, playing %d at %.3f steps\n", beats, pk, gPlaying, engPos16());
	check(pk > 0.2f && gPlaying && fabs(engPos16() - 400.0 / sps) < 0.01, "count-in: clicks, then PLAY a bar later to the sample");
	// CH 1-8 per-track MIDI mode: chromatic pitch & pressure per channel, chromatic MIDI OUT per track
	engTransport(0); gSong.opt[OPT_CLICK] = 0; gSong.opt[OPT_MAP] = 2; gSong.opt[OPT_MIN] = 9; gSong.opt[OPT_MOUT] = 9;
	engRenderF(L, R, 20000);
	{ float* p = gSong.p[7]; p[P_WAVE] = 0; p[P_NOISE] = 0; p[P_CLICK] = 0; p[P_BODY] = 1.f; p[P_SHAPE] = 0; p[P_DROP] = 0; p[P_DECAY] = 0.9f; p[P_TUNE] = 0.5f; p[P_LEVEL] = 0.8f; p[P_STRUCT] = 0; }
	int w0 = gMidiLogW;
	engMidiIn(0x97, 60, 110); engRenderF(L, R, 12000);
	int z1 = 0; for (int i = 2000; i < 10000; i++) if (L[i - 1] < 0 && L[i] >= 0) z1++;
	engMidiIn(0x97, 72, 110); engRenderF(L, R, 12000);
	int z2 = 0; for (int i = 2000; i < 10000; i++) if (L[i - 1] < 0 && L[i] >= 0) z2++;
	engMidiIn(0xD7, 100, 0); engRenderF(L, R, 256);
	printf("  CH 1-8: zc C4=%d C5=%d press7=%.2f press0=%.2f\n", z1, z2, gPress[7], gPress[0]);
	check(gMidiLogW == w0 + 2 && gMidiLog[w0 & 63].t == 7 && z2 > z1 * 1.8f && z2 < z1 * 2.2f && gPress[7] > 0.7f && gPress[0] < 0.05f, "CH 1-8 MIDI IN: chromatic pitch + per-track pressure");
	// CH 1-8 MIDI OUT: track 0 on ch 1 (note 48), track 7 on ch 8 (note 67)
	while (engMidiOut(&a, &b, &c, &t)) {}
	for (int p = 0; p < NPAT; p++) mm_set(&gSong.pat[p], 0, sizeof(Pattern));
	gSong.pat[0].s[0][0].on = 1; gSong.pat[0].s[0][0].vel = 100; gSong.pat[0].s[0][0].ratchet = 1; gSong.pat[0].s[0][0].chance = 100; gSong.pat[0].s[0][0].note = 48;
	gSong.pat[0].s[7][2].on = 1; gSong.pat[0].s[7][2].vel = 110; gSong.pat[0].s[7][2].ratchet = 1; gSong.pat[0].s[7][2].chance = 100; gSong.pat[0].s[7][2].note = 67;
	engTransport(1); engRenderF(L, R, (int)(sps * 8));
	int got0 = 0, got7 = 0, off0 = 0, off7 = 0;
	while (engMidiOut(&a, &b, &c, &t)) {
		if (a == 0x90 && b == 48) got0++;
		if (a == 0x97 && b == 67) got7++;
		if (a == 0x80 && b == 48) off0++;
		if (a == 0x87 && b == 67) off7++;
	}
	check(got0 == 1 && got7 == 1 && off0 == 1 && off7 == 1, "CH 1-8 MIDI OUT: per-track channels + chromatic notes");
	// Editable per-track MIDI note map (P_MNOTE): override track 0 to note 60 (C4), verify IN & OUT, then reset to AUTO
	engTransport(0); engRenderF(L, R, 64);
	while (engMidiOut(&a, &b, &c, &t)) {}
	gSong.opt[OPT_MAP] = 0; gSong.opt[OPT_MIN] = 9; gSong.opt[OPT_MOUT] = 9;
	gSong.p[0][P_MNOTE] = 61.f / 128.f;   // cm=61 -> MIDI note 60 (C4)
	int tIn = engMidiTrackOf(60);
	for (int p = 0; p < NPAT; p++) mm_set(&gSong.pat[p], 0, sizeof(Pattern));
	gSong.pat[0].s[0][0].on = 1; gSong.pat[0].s[0][0].vel = 110; gSong.pat[0].s[0][0].ratchet = 1; gSong.pat[0].s[0][0].chance = 100;
	engTransport(1); engRenderF(L, R, (int)(sps * 4));
	int got60 = 0, got36 = 0;
	while (engMidiOut(&a, &b, &c, &t)) {
		if (a == 0x99 && b == 60) got60++;
		if (a == 0x99 && b == 36) got36++;
	}
	gSong.p[0][P_MNOTE] = 0.f;   // AUTO restores GM note 36
	int tAuto = engMidiTrackOf(36);
	printf("  P_MNOTE override: trackOf(60)=%d out60=%d out36=%d autoTrackOf(36)=%d\n", tIn, got60, got36, tAuto);
	check(tIn == 0 && got60 == 1 && got36 == 0 && tAuto == 0, "editable per-track MIDI note map (P_MNOTE IN & OUT)");
	return fails != 0;
}
