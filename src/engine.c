// Molasses engine: 8 drum voices, each a wavetable oscillator plus a synth body (pitch drop, sine/tri/square,
// FM into the wavetable), filtered noise with clap bursts and a click. Ping-pong delay and a stereo reverb on a
// shared send. One clock: every hit (swing, nudge, ratchets) lands on its exact sample.
#include "engine.h"
#include "fx3p.h"

#define PI 3.14159265f
#define CTRL 16          // control-rate block (pitch, scan, filter coefficients)
#define CHUNK 32         // render chunk: events inside it land on their exact sample

Song gSong;
volatile int gPlaying;
volatile float gXYx, gXYy;
volatile int gHitFlash[NTRK];
volatile int gPlayStep[NTRK];
volatile int gQueuedPat = -1;
volatile int gFill;
volatile float gMeter[NTRK], gMeterL, gMeterR;
const char* TC_NAMES[NTC] = {"OFF", "1/32", "1/16T", "1/16", "1/8T", "1/8"};
const float TC_GRID[NTC] = {0.f, 0.5f, 2.f / 3.f, 1.f, 4.f / 3.f, 2.f};
volatile u32 gRptMask; volatile float gRptG16 = 1.f; volatile double gRptFrom[NTRK];
RptHit gRptLog[64]; volatile int gRptW;
volatile float gRptVel[NTRK] = {0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f};
volatile int gOvrPar[NTRK] = {-1, -1, -1, -1, -1, -1, -1, -1}; volatile float gOvrVal[NTRK];
const char* COND_NAMES[NCOND] = {"1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1ST", "!1ST", "FILL", "!FILL", "PRE", "!PRE"};
const char* XYT_NAMES[NXYT] = {"POS", "TUNE", "DECAY", "FM", "COLOR", "FILTER", "DRIVE", "SEND"};
static const int XYT_P[NXYT] = {P_POS, P_TUNE, P_DECAY, P_FM, P_COLOR, P_FILTER, P_DRIVE, P_SEND};
float gTables[NTAB][TFR][TLEN];

static float SR = 32728.f;
static double gPos16;                 // transport position in 16ths
static double gDoneTo;                // events before here have played (a LINK nudge back can't fire them twice, a nudge forward can't skip them)
static unsigned long long gClock;     // samples since start
static u32 gSeed = 0x1234567, gRunSeed = 1;
static volatile float gAud[NTRK];
static volatile int gLkCmd;            // LINK: 1 = start at gLkPos, 2 = stop, 3 = move by gLkPos
static volatile double gLkPos;     // audition requests (velocity, 0 = none)
#define SINN 4096
static float gSin[SINN + 1];

// ---------------------------------------------------------------- helpers (no libc)
void mm_set(void* d, int c, int n) { u8* p = (u8*)d; while (n-- > 0) *p++ = (u8)c; }
void mm_cpy(void* d, const void* s, int n) { u8* p = (u8*)d; const u8* q = (const u8*)s; while (n-- > 0) *p++ = *q++; }
int mm_itoa(int v, char* o) {
	char t[12]; int n = 0, k = 0, neg = v < 0; unsigned u = neg ? (unsigned)(-v) : (unsigned)v;
	do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 11);
	if (neg) o[k++] = '-';
	while (n) o[k++] = t[--n];
	o[k] = 0; return k;
}
void mm_str(char* o, int n, const char* a, const char* b, const char* c) {
	int k = 0; const char* s[3] = {a, b, c};
	for (int i = 0; i < 3; i++) if (s[i]) for (const char* p = s[i]; *p && k < n - 1; p++) o[k++] = *p;
	o[k] = 0;
}
static inline double floorx(double x) { long i = (long)x; return (double)i > x ? (double)(i - 1) : (double)i; }
static inline int mfloor(float x) { int i = (int)x; return (float)i > x ? i - 1 : i; }
float mm_sin(float x) {   // parabolic approximation, error < 0.001
	x *= 1.f / (2 * PI); x -= (float)mfloor(x + 0.5f);   // -0.5..0.5 turns
	float y = 8.f * x - 16.f * x * (x < 0 ? -x : x);
	return 0.225f * (y * (y < 0 ? -y : y) - y) + y;
}
float mm_exp2(float x) {
	if (x < -126) return 0;
	if (x > 126) x = 126;
	int i = mfloor(x); float f = x - (float)i;
	float p = 1.f + f * (0.69563f + f * (0.22657f + f * 0.07798f));
	union { float f; u32 u; } v; v.u = (u32)(i + 127) << 23; return v.f * p;
}
static inline float mtanh(float x) {
	if (x > 3.f) return 1.f;
	if (x < -3.f) return -1.f;
	float x2 = x * x; return x * (27.f + x2) / (27.f + 9.f * x2);
}
static inline float fabsf_(float x) { return x < 0 ? -x : x; }
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline u32 xrnd(void) { gSeed ^= gSeed << 13; gSeed ^= gSeed >> 17; gSeed ^= gSeed << 5; return gSeed; }
static inline float noise1(void) { return (float)(int)xrnd() * (1.f / 2147483648.f); }
static inline float sinT(float ph) { float x = ph * SINN; int i = (int)x; float f = x - (float)i; i &= SINN - 1; return gSin[i] + (gSin[i + 1] - gSin[i]) * f; }
static u32 hash2(u32 a, u32 b) { u32 h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return h; }
// time (seconds) to a coefficient that falls 60 dB over that time
static inline float coef60(float sec, float n) { return mm_exp2(-9.966f * n / (sec * SR + 1.f)); }
static inline int pstep(float v, int n) { int i = (int)(v * (float)(n - 1) + 0.5f); return i < 0 ? 0 : i >= n ? n - 1 : i; }

// ---------------------------------------------------------------- parameter info
const ParamInfo PINFO[NP] = {
	{"TABLE", "WAVETABLE: which table the wave layer plays", NTAB},
	{"POS", "WT POS: where in the table the hit settles", 0},
	{"SCAN", "SCAN: the hit starts this far up (or down) the table and sweeps back to POS", 0},
	{"SWEEP", "SCAN TIME: how fast the sweep lands on POS", 0},
	{"FM", "FM: the synth body bends the wavetable's phase", 0},
	{"WAVE", "WAVE: level of the wavetable layer", 0},
	{"OCT", "WAVE OCTAVE: the wave layer against the body's pitch", 5},
	{"W.DEC", "WAVE DECAY: the wave layer's length against DECAY", 0},
	{"TUNE", "TUNE: the drum's pitch", 0},
	{"DROP", "PITCH DROP: semitones the hit falls through (the kick's thump)", 0},
	{"FALL", "DROP TIME: how fast the pitch falls", 0},
	{"SHAPE", "BODY SHAPE: sine > triangle > square", 0},
	{"BODY", "BODY: level of the synth oscillator", 0},
	{"DECAY", "DECAY: length of the tone", 0},
	{"CLICK", "CLICK: a tick on the front of the hit", 0},
	{"DRIVE", "DRIVE: saturates the whole voice", 0},
	{"NOISE", "NOISE: level of the noise layer", 0},
	{"N.DEC", "NOISE DECAY: length of the noise", 0},
	{"COLOR", "COLOR: the noise filter's frequency", 0},
	{"RES", "RES: the noise filter's resonance", 0},
	{"MODE", "NOISE: LP/BP/HP, GB/GB7 chip noise, MTL = 808 six-square metal, BELL = 808 cowbell", 7},
	{"BURST", "BURST: re-hits the noise like a clap", 5},
	{"FILT", "FILTER: low pass on the whole voice (top = open)", 0},
	{"CRUSH", "CRUSH: bottom notch = CHIP (4-bit stepped volume), higher = bit crush", 0},
	{"LEVEL", "LEVEL: track volume", 0},
	{"PAN", "PAN", 0},
	{"SEND", "SEND: to the delay and reverb", 0},
	{"CHOKE", "CHOKE: tracks in the same group cut each other off", 4},
	{"VEL", "VELOCITY: how much step velocity changes the level", 0},
	{"LEN", "LENGTH: this track's steps (polymeters)", NSTEP},
	{"RATE", "RATE: this track's step size", 5},
	{"XY", "XY: how much the circle pad moves this track (X = POS, Y = TUNE)", 0},
};
const ParamInfo MINFO[NM] = {
	{"BPM", "TEMPO", 201},
	{"SWING", "SWING: delays every second step", 0},
	{"DELAY", "DELAY: return level", 0},
	{"TIME", "DELAY TIME, in steps", 6},
	{"FDBK", "DELAY FEEDBACK (ping-pong)", 0},
	{"VERB", "REVERB: return level", 0},
	{"SIZE", "REVERB SIZE", 0},
	{"VOL", "MASTER VOLUME", 0},
};
const ParamInfo LINFO[NL + 4] = {
	{"VEL", "STEP VELOCITY (circle pad up / down)", 127},
	{"NUDGE", "NUDGE: early / late (circle pad left / right)", 0},
	{"RATCH", "RATCHET: repeats inside the step", 4},
	{"PROB", "CHANCE: how often the step plays", 0},
	{"L.POS", "LOCK WT POS for this step (bottom = off)", 0},
	{"L.TUN", "LOCK TUNE for this step (bottom = off)", 0},
	{"L.DEC", "LOCK DECAY for this step (bottom = off)", 0},
	{"L.FM", "LOCK FM for this step (bottom = off)", 0},
};
const ParamInfo XINFO[NX] = {
	{"ENSEM", "ENSEMBLE: CHORUS ABOVE THE KICK", 0},
	{"DEPTH", "ENSEMBLE DEPTH", 0},
	{"TAPE", "TAPE SATURATION ON THE MIX", 0},
	{"BITS", "LO-FI: FEWER BITS", 0},
	{"RATE", "LO-FI: LOWER SAMPLE RATE", 0},
	{"VTONE", "REVERB TONE: DARK TO BRIGHT", 0},
	{"VDIFF", "REVERB: ECHOEY TO SMOOTH", 0},
	{"DTONE", "DELAY REPEATS: DARK TO BRIGHT", 0},
};
const char* TABLE_NAMES[NTAB] = {"BASIC", "METAL", "FORMANT", "HARMONIC", "FOLD", "PULSE", "BITS", "GRIT"};
const char* TABLE_SHORT[NTAB] = {"BASIC", "METAL", "FORMT", "HARMO", "FOLD", "PULSE", "BITS", "GRIT"};
static const char* NMODE_N[7] = {"LP", "BP", "HP", "GB", "GB7", "MTL", "BELL"};
static const char* RATE_N[5] = {"1/32", "1/16T", "1/16", "1/8T", "1/8"};
static const float RATE_M[5] = {0.5f, 2.f / 3.f, 1.f, 4.f / 3.f, 2.f};
static const int DTIME_S[6] = {1, 2, 3, 4, 6, 8};

static void fmtPct(float v, char* o) { int k = mm_itoa((int)(v * 100.f + 0.5f), o); o[k] = 0; }
static void fmtBip(float v, char* o) { int i = (int)((v - 0.5f) * 200.f + (v >= 0.5f ? 0.5f : -0.5f)); int k = 0; if (i > 0) o[k++] = '+'; mm_itoa(i, o + k); }
static void fmtMs(float sec, char* o) {
	if (sec >= 1.f) { int k = mm_itoa((int)sec, o); o[k++] = '.'; o[k++] = (char)('0' + ((int)(sec * 10.f)) % 10); o[k++] = 'S'; o[k] = 0; }
	else { int k = mm_itoa((int)(sec * 1000.f + 0.5f), o); o[k++] = 'M'; o[k++] = 'S'; o[k] = 0; }
}
static float tDecay(float v) { return 0.015f * mm_exp2(v * 7.4f); }     // 15 ms .. 2.5 s
static float tNoise(float v) { return 0.008f * mm_exp2(v * 7.5f); }     // 8 ms .. 1.4 s
static float tPitch(float v) { return 0.004f * mm_exp2(v * 6.6f); }     // 4 ms .. 390 ms
static float tScan(float v) { return 0.004f * mm_exp2(v * 8.f); }       // 4 ms .. 1 s
static float tuneMidi(float v) { return 24.f + v * 72.f; }
static float tuneHz(float m) { return 440.f * mm_exp2((m - 69.f) / 12.f); }
static float colorHz(float v) { return 60.f * mm_exp2(v * 8.f); }       // 60 Hz .. 15 kHz

void engFmtParam(int idx, float v, char* o, int n) {
	(void)n;
	switch (idx) {
	case P_TABLE: mm_str(o, n, TABLE_SHORT[pstep(v, NTAB)], 0, 0); return;
	case P_SCAN: case P_PAN: fmtBip(v, o); return;
	case P_STIME: fmtMs(tScan(v), o); return;
	case P_WOCT: { int i = pstep(v, 5) - 2; int k = 0; if (i > 0) o[k++] = '+'; mm_itoa(i, o + k); return; }
	case P_WDEC: { int k = mm_itoa((int)(0.05f * mm_exp2(v * 5.32f) * 100.f), o); o[k++] = '%'; o[k] = 0; return; }
	case P_TUNE: { static const char* NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		int m = (int)(tuneMidi(v) + 0.5f); char oc[4]; mm_itoa(m / 12 - 1, oc); mm_str(o, n, NN[m % 12], oc, 0); return; }
	case P_DROP: { int k = mm_itoa((int)(v * 48.f + 0.5f), o); o[k++] = 'S'; o[k++] = 'T'; o[k] = 0; return; }
	case P_PTIME: fmtMs(tPitch(v), o); return;
	case P_DECAY: fmtMs(tDecay(v), o); return;
	case P_NDEC: fmtMs(tNoise(v), o); return;
	case P_COLOR: { float hz = colorHz(v); if (hz >= 1000.f) { int k = mm_itoa((int)(hz / 1000.f), o); o[k++] = '.'; o[k++] = (char)('0' + ((int)(hz / 100.f)) % 10); o[k++] = 'K'; o[k] = 0; } else mm_itoa((int)hz, o); return; }
	case P_NMODE: mm_str(o, n, NMODE_N[pstep(v, 7)], 0, 0); return;
	case P_BURST: { int b = pstep(v, 5); if (!b) mm_str(o, n, "OFF", 0, 0); else { int k = mm_itoa(b + 1, o); o[k++] = 'X'; o[k] = 0; } return; }
	case P_FILTER: if (v > 0.985f) { mm_str(o, n, "OPEN", 0, 0); return; } { float hz = colorHz(v); int k = mm_itoa(hz >= 1000.f ? (int)(hz / 1000.f) : (int)hz, o); if (hz >= 1000.f) o[k++] = 'K'; o[k] = 0; } return;
	case P_CRUSH: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } if (v < 0.1f) { mm_str(o, n, "CHIP", 0, 0); return; } { int k = mm_itoa(12 - (int)(v * 10.f), o); o[k++] = 'B'; o[k] = 0; } return;
	case P_CHOKE: { static const char* C[4] = {"OFF", "A", "B", "C"}; mm_str(o, n, C[pstep(v, 4)], 0, 0); return; }
	case P_LEN: mm_itoa(pstep(v, NSTEP) + 1, o); return;
	case P_RATE: mm_str(o, n, RATE_N[pstep(v, 5)], 0, 0); return;
	default: fmtPct(v, o); return;
	}
}
void engFmtMaster(int idx, float v, char* o, int n) {
	switch (idx) {
	case M_BPM: mm_itoa(40 + pstep(v, 201), o); return;
	case M_SWING: { int k = mm_itoa(50 + (int)(v * 25.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
	case M_DTIME: { int s = DTIME_S[pstep(v, 6)]; int k = mm_itoa(s, o); o[k++] = '/'; o[k++] = '1'; o[k++] = '6'; o[k] = 0; return; }
	default: fmtPct(v, o); (void)n; return;
	}
}
static const char* DRV_N[4] = {"SOFT", "OD", "FOLD", "TAPE"};
void engFmtDrive(float v, char* o, int n) { mm_str(o, n, DRV_N[pstep(v, 4)], 0, 0); }
void engFmtColor(int idx, float v, char* o, int n) { if ((idx == X_BITS || idx == X_RATE || idx == X_ENS || idx == X_TAPE) && v < 0.005f) { mm_str(o, n, "OFF", 0, 0); return; } fmtPct(v, o); }
float engBpm(void) { return (float)(40 + pstep(gSong.m[M_BPM], 201)); }
void engSetBpm(int bpm) { if (bpm >= 40 && bpm <= 240) gSong.m[M_BPM] = (float)(bpm - 40) / 200.f; }
int engTrackLen(int t) { return pstep(gSong.p[t][P_LEN], NSTEP) + 1; }
unsigned long long engSampleClock(void) { return gClock; }

// ---------------------------------------------------------------- parameter locks
Lock* engLockFind(int pat, int trk, int step, int par) {
	Lock* L = gSong.locks[pat]; int n = gSong.nlocks[pat];
	for (int i = 0; i < n; i++) if (L[i].trk == trk && L[i].step == step && L[i].par == par) return &L[i];
	return 0;
}
int engLockSet(int pat, int trk, int step, int par, float v) {
	int iv = (int)(v * 255.f + 0.5f); iv = iv < 0 ? 0 : iv > 255 ? 255 : iv;
	Lock* l = engLockFind(pat, trk, step, par);
	if (l) { l->val = (u8)iv; return 1; }
	if (gSong.nlocks[pat] >= NLOCK) return 0;
	l = &gSong.locks[pat][gSong.nlocks[pat]]; l->trk = (u8)trk; l->step = (u8)step; l->par = (u8)par; l->val = (u8)iv;
	__sync_synchronize(); gSong.nlocks[pat]++;
	return 1;
}
void engLockClear(int pat, int trk, int step, int par) {
	Lock* L = gSong.locks[pat]; int n = gSong.nlocks[pat], k = 0;
	for (int i = 0; i < n; i++) if (!(L[i].trk == trk && L[i].step == step && (par < 0 || L[i].par == par))) L[k++] = L[i];
	gSong.nlocks[pat] = (u8)k;
}
int engStepHasLocks(int pat, int trk, int step) {
	const Lock* L = gSong.locks[pat]; int n = gSong.nlocks[pat];
	for (int i = 0; i < n; i++) if (L[i].trk == trk && L[i].step == step) return 1;
	return 0;
}

// ---------------------------------------------------------------- wavetables
static void normFrame(float* f) {
	float dc = 0, pk = 0; for (int i = 0; i < TLEN; i++) dc += f[i]; dc /= TLEN;
	for (int i = 0; i < TLEN; i++) { f[i] -= dc; if (fabsf_(f[i]) > pk) pk = fabsf_(f[i]); }
	if (pk > 0) for (int i = 0; i < TLEN; i++) f[i] /= pk;
}
static float sq(float ph, float pw) { ph -= (float)mfloor(ph); return ph < pw ? 1.f : -1.f; }
static void genTables(void) {
	for (int f = 0; f < TFR; f++) {
		float x = (float)f / (TFR - 1);
		for (int i = 0; i < TLEN; i++) {
			float ph = (float)i / TLEN, s = mm_sin(2 * PI * ph);
			// BASIC: sine > triangle > saw > square
			float tri = 1.f - 4.f * fabsf_(ph - 0.5f), saw = 2.f * ph - 1.f, sqr = ph < 0.5f ? 1.f : -1.f, a = x * 3.f, v;
			if (a < 1) v = s + (tri - s) * a; else if (a < 2) v = tri + (saw - tri) * (a - 1); else v = saw + (sqr - saw) * (a - 2);
			gTables[0][f][i] = v;
			// METAL: six squares at clangy harmonics (808 cymbal style); the frames detune and brighten them
			{ static const float H[6] = {2, 3, 5, 7, 11, 13}; float m = 0;
			  for (int k = 0; k < 6; k++) m += sq(ph * (H[k] + x * (float)(k + 1) * 0.5f * (k & 1 ? 1 : -1) + (float)(int)(x * 4) * (k == 5)), 0.5f) * (k < 3 ? 1.f : 0.4f + x * 0.8f);
			  gTables[1][f][i] = m; }
			// FORMANT: harmonics shaped by a moving vowel peak
			{ float c = 2.f + x * 18.f, m = 0; for (int h = 1; h <= 28; h++) { float d = ((float)h - c) / 2.2f; float g = mm_exp2(-d * d * 1.44f) + 0.3f / (float)h; m += g * mm_sin(2 * PI * ph * (float)h); } gTables[2][f][i] = m; }
			// HARMONIC: additive, one more partial per frame (sine up to a bright saw-organ)
			{ float m = 0; int nh = 1 + f * 2; for (int h = 1; h <= nh; h++) m += mm_sin(2 * PI * ph * (float)h) / (float)h * (h & 1 ? 1.f : 0.6f); gTables[3][f][i] = m; }
			// FOLD: a sine folded harder each frame
			{ float g = 1.f + x * 7.f, y = s * g; for (int k = 0; k < 8; k++) { if (y > 1) y = 2 - y; else if (y < -1) y = -2 - y; } gTables[4][f][i] = y; }
			// PULSE: 50% down to a thin 4%
			gTables[5][f][i] = sq(ph, 0.5f - x * 0.46f);
			// BITS: a sine with fewer and fewer levels
			{ float lv = (float)(32 >> (f / 3)); if (lv < 1) lv = 1; gTables[6][f][i] = (float)mfloor(s * lv + 0.5f) / lv; }
		}
		// GRIT: random cycles, smooth at the bottom, raw at the top
		{ u32 sd = 0xABCD + (u32)f * 7919u; float y = 0, a = 0.03f + x * x * 0.97f;
		  for (int r = 0; r < 2; r++) for (int i = 0; i < TLEN; i++) { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; float n = (float)(int)sd * (1.f / 2147483648.f); y += (n - y) * a; if (r) gTables[7][f][i] = y; } }
		for (int t = 0; t < NTAB; t++) normFrame(gTables[t][f]);
	}
}

// ---------------------------------------------------------------- voices
typedef struct {
	int on, dying; unsigned t;
	float vel;
	float phB, phW, base, drop, ep, pc16, woct;
	float es, sc16, pos, scan; const float (*tab)[TLEN];
	float aW, cW, aB, cB, aN, cN, cNb, aC, cC;
	int burst, burstLeft; unsigned burstGap, burstAt;
	float fm, lW, lB, lN, lC, shape, drv, drvG, crushL; int dtype; float odPre, odPost;
	int nmode; float nf, nq, nlo, nbd;
	u32 lfsr; float lph, linc; int stepEnv;
	float mph[6], minc[6];   // MTL / BELL: the 808's square oscillators (six for the hats and cymbal, two for the cowbell)   // chip noise (Game Boy style register) and the 4-bit stepped volume
	float filt, ff, flo, fbd;
	float gl, gr, send, fade, fadeC;
	float incB, incW, fpos;
} Voice;
static Voice gV[NTRK][2];
#ifdef MOL_TEST
long gHitLog[256]; int gHitN; static int gChunkAt;
#endif

static void voiceCtrl(Voice* v) {
	float f = v->base * mm_exp2(v->drop * v->ep * (1.f / 12.f));
	if (f > SR * 0.45f) f = SR * 0.45f;
	v->incB = f / SR; v->incW = f * v->woct / SR;
	if (v->incW > 0.5f) v->incW = 0.5f;
	v->fpos = clampf(v->pos + v->scan * v->es, 0.f, 1.f) * (TFR - 1);
	v->ep *= v->pc16; v->es *= v->sc16;
}

static void voiceStart(int t, float vel, const Step* st, int si) {
	float Pl[NP]; for (int k = 0; k < NP; k++) Pl[k] = gSong.p[t][k];
	if (si >= 0) {   // this step's parameter locks
		const Lock* L = gSong.locks[gSong.curPat]; int nl = gSong.nlocks[gSong.curPat];
		for (int k = 0; k < nl; k++) if (L[k].trk == t && L[k].step == si && L[k].par < NP) Pl[L[k].par] = (float)L[k].val / 255.f;
	}
	if (si < 0 && !st && gOvrPar[t] >= 0 && gOvrPar[t] < NP) Pl[gOvrPar[t]] = gOvrVal[t];   // a held 16-LEVELS pad
	{   // XY (touch page or circle pad): each axis moves its target, as much as the track's XY knob says
		float xy = Pl[P_XY];
		for (int a = 0; a < 2; a++) { float ax = a ? gXYy : gXYx; int tg = gSong.xyTarget[a] % NXYT; float span = tg == XYT_TUNE ? 0.17f : 0.5f;
			int p = XYT_P[tg]; Pl[p] = clampf(Pl[p] + ax * span * xy, 0, 1); }
	}
	float* P = Pl;
	Voice* old = &gV[t][0];
	if (old->on) { gV[t][1] = *old; gV[t][1].dying = 1; gV[t][1].fadeC = coef60(0.004f, 1); }   // the last hit fades out under the new one (no click)
	Voice* v = &gV[t][0]; mm_set(v, 0, sizeof(*v));
	float pos = P[P_POS], tune = P[P_TUNE], dec = P[P_DECAY], fm = P[P_FM];
	if (st) {
		if (st->lock[L_POS]) pos = (float)(st->lock[L_POS] - 1) / 254.f;
		if (st->lock[L_TUNE]) tune = (float)(st->lock[L_TUNE] - 1) / 254.f;
		if (st->lock[L_DEC]) dec = (float)(st->lock[L_DEC] - 1) / 254.f;
		if (st->lock[L_FM]) fm = (float)(st->lock[L_FM] - 1) / 254.f;
	}
	v->on = 1; v->fade = 1; v->vel = 1.f - P[P_VEL] + P[P_VEL] * vel;
	v->tab = (const float (*)[TLEN])gTables[pstep(P[P_TABLE], NTAB)];
	v->pos = pos; v->scan = (P[P_SCAN] - 0.5f) * 2.f; v->es = 1; v->sc16 = coef60(tScan(P[P_STIME]), CTRL) ;
	v->base = tuneHz(tuneMidi(tune)); v->drop = P[P_DROP] * 48.f; v->ep = 1; v->pc16 = coef60(tPitch(P[P_PTIME]), CTRL);
	v->woct = mm_exp2((float)(pstep(P[P_WOCT], 5) - 2));
	float td = tDecay(dec);
	v->aB = 1; v->cB = coef60(td, 1);
	v->aW = 1; v->cW = coef60(td * 0.05f * mm_exp2(P[P_WDEC] * 5.32f), 1);
	v->aN = 1; v->cN = coef60(tNoise(P[P_NDEC]), 1);
	v->burst = pstep(P[P_BURST], 5); v->burstLeft = v->burst; v->burstGap = (unsigned)(0.0105f * SR); v->burstAt = v->burstGap;
	v->cNb = coef60(0.012f, 1);
	v->aC = P[P_CLICK] > 0.001f ? 1.f : 0; v->cC = coef60(0.006f, 1);
	v->fm = fm * fm * 1.5f;
	v->lW = P[P_WAVE] * P[P_WAVE]; v->lB = P[P_BODY] * P[P_BODY]; v->lN = P[P_NOISE] * P[P_NOISE]; v->lC = P[P_CLICK] * 0.8f;
	v->shape = P[P_SHAPE];
	v->drv = P[P_DRIVE]; v->drvG = 1.f + v->drv * v->drv * 14.f;
	v->dtype = pstep(gSong.dtype[t], 4); if (v->dtype == 1) odGains(0.3f + v->drv * 0.7f, &v->odPre, &v->odPost);
	v->crushL = P[P_CRUSH] >= 0.1f ? mm_exp2(11.f - P[P_CRUSH] * 10.f) : 0;
	v->nmode = pstep(P[P_NMODE], 7);
	if (v->nmode >= 5) {   // the 808's own frequencies, moved by TUNE (A4 = as built)
		static const float M808[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.f, 800.f}, B808[2] = {540.f, 800.f};
		float r = v->base / 440.f;
		for (int k = 0; k < 6; k++) { v->mph[k] = (float)k * 0.13f; v->minc[k] = (v->nmode == 5 ? M808[k] : k < 2 ? B808[k] : 0.f) * r / SR; }
	}
	v->lfsr = 0x7FFF; v->lph = 0; v->linc = colorHz(P[P_COLOR]) * 2.f / SR;   // GB noise: COLOR is the register's clock (120 Hz .. 30 kHz)
	v->stepEnv = P[P_CRUSH] > 0.01f && P[P_CRUSH] < 0.1f;   // CHIP
	{ float fc = colorHz(P[P_COLOR]); if (fc > SR * 0.3f) fc = SR * 0.3f; v->nf = 2.f * mm_sin(PI * fc / (2.f * SR)); v->nq = 1.9f - P[P_RES] * 1.82f; if (v->nq > 1.95f - v->nf) v->nq = 1.95f - v->nf; }
	v->filt = P[P_FILTER] < 0.985f;
	{ float fc = colorHz(P[P_FILTER]); if (fc > SR * 0.22f) fc = SR * 0.22f; v->ff = 2.f * mm_sin(PI * fc / (2.f * SR)); }
	{ float pan = P[P_PAN], lev = P[P_LEVEL] * P[P_LEVEL] * 1.3f; v->gl = lev * mm_sin(PI * 0.5f * (1.f - pan)) * 1.414f; v->gr = lev * mm_sin(PI * 0.5f * pan) * 1.414f; }
	v->send = P[P_SEND] * P[P_SEND];
	voiceCtrl(v);
	// choke: same group cuts the others off
	int g = pstep(P[P_CHOKE], 4);
	if (g) for (int o = 0; o < NTRK; o++) if (o != t && pstep(gSong.p[o][P_CHOKE], 4) == g)
		for (int k = 0; k < 2; k++) if (gV[o][k].on && !gV[o][k].dying) { gV[o][k].dying = 1; gV[o][k].fadeC = coef60(0.012f, 1); }
	gHitFlash[t] = 255;
}

static float gBusL[CHUNK], gBusR[CHUNK], gSend[CHUNK];

static float gPkT;   // the loudest sample of the voice being run (for its track's meter)
static void voiceRun(Voice* v, int off, int n) {
	for (int i = off; i < off + n; i++) {
		if ((v->t & (CTRL - 1)) == 0 && v->t) voiceCtrl(v);
		float nz = noise1();
		// synth body: sine > triangle > square
		float pb = v->phB, s = sinT(pb), b;
		if (v->shape < 0.5f) { float tri = pb < 0.25f ? 4.f * pb : pb < 0.75f ? 2.f - 4.f * pb : 4.f * pb - 4.f; b = s + (tri - s) * v->shape * 2.f; }
		else { float tri = pb < 0.25f ? 4.f * pb : pb < 0.75f ? 2.f - 4.f * pb : 4.f * pb - 4.f; float q = pb < 0.5f ? 1.f : -1.f; b = tri + (q - tri) * (v->shape - 0.5f) * 2.f; }
		v->phB += v->incB; if (v->phB >= 1.f) v->phB -= 1.f;
		// wavetable, phase bent by the body (FM)
		float pw = v->phW + b * v->fm; pw -= (float)mfloor(pw);
		float x = pw * TLEN; int ix = (int)x; float fx = x - (float)ix; int ix1 = (ix + 1) & (TLEN - 1); ix &= TLEN - 1;
		int fi = (int)v->fpos; float ff = v->fpos - (float)fi; int fi1 = fi + 1 < TFR ? fi + 1 : fi;
		const float* A = v->tab[fi]; const float* B = v->tab[fi1];
		float wa = A[ix] + (A[ix1] - A[ix]) * fx, wb = B[ix] + (B[ix1] - B[ix]) * fx, w = wa + (wb - wa) * ff;
		v->phW += v->incW; if (v->phW >= 1.f) v->phW -= 1.f;
		// noise through its filter
		float nOut;
		if (v->nmode == 3 || v->nmode == 4) {   // chip noise: a 15-bit LFSR (GB7: the short 7-bit loop, metallic), clocked by COLOR
			v->lph += v->linc;
			while (v->lph >= 1.f) { v->lph -= 1.f; u32 bt = (v->lfsr ^ (v->lfsr >> 1)) & 1; v->lfsr = (v->lfsr >> 1) | (bt << 14); if (v->nmode == 4) v->lfsr = (v->lfsr & ~0x40u) | (bt << 6); }
			nOut = (v->lfsr & 1) ? 0.6f : -0.6f;
		} else {
			float hi = 0;
			float src = nz;
			if (v->nmode >= 5) {   // squares at clangy, unrelated frequencies: the 808's metal
				src = 0; int nk = v->nmode == 5 ? 6 : 2;
				for (int k = 0; k < nk; k++) { v->mph[k] += v->minc[k]; if (v->mph[k] >= 1.f) v->mph[k] -= 1.f; src += v->mph[k] < 0.5f ? 1.f : -1.f; }
				src *= v->nmode == 5 ? 0.33f : 0.6f;
			}
			for (int o = 0; o < 2; o++) { hi = src - v->nlo - v->nq * v->nbd; v->nbd += v->nf * hi; v->nlo += v->nf * v->nbd; }   // 2x oversampled: stays stable up top
			if (v->nbd > 8.f) v->nbd = 8.f; else if (v->nbd < -8.f) v->nbd = -8.f;
			nOut = v->nmode == 0 ? v->nlo : v->nmode == 1 || v->nmode == 6 ? v->nbd * 0.8f : hi;
		}
		// clap bursts: the noise re-hits a few times before its real decay
		if (v->burstLeft) {
			v->aN *= v->cNb;
			if (v->t >= v->burstAt) { v->aN = 1.f; v->burstLeft--; v->burstAt += v->burstGap; }
		} else v->aN *= v->cN;
		v->aW *= v->cW; v->aB *= v->cB; v->aC *= v->cC;
		float att = v->t < 24 ? (float)(v->t + 1) * (1.f / 24.f) : 1.f;
		float aW = v->aW, aB = v->aB, aN = v->aN;
		if (v->stepEnv) { aW = (float)(int)(aW * 15.f) * (1.f / 15.f); aB = (float)(int)(aB * 15.f) * (1.f / 15.f); aN = (float)(int)(aN * 15.f) * (1.f / 15.f); }   // 4-bit volume, like the old chips
		float y = (w * v->lW * aW + b * v->lB * aB) * att + nOut * v->lN * aN + nz * v->lC * v->aC;
		if (v->filt) for (int o = 0; o < 2; o++) { float h2 = y - v->flo - 1.1f * v->fbd; v->fbd += v->ff * h2; v->flo += v->ff * v->fbd; }
		if (v->filt) y = v->flo;
		switch (v->dtype) {   // DRIVE: SOFT (tanh), OD (DaisySP overdrive), FOLD (DaisySP wavefolder), TAPE (Airwindows saturation)
		case 1: y = odRun(y, v->odPre, v->odPost) * 0.7f; break;
		case 2: y = foldProcess(y, 1.f + v->drv * 5.f) * 0.85f; break;
		case 3: y = tapeSat(y * (1.f + v->drv * 3.f)) * (1.f / (1.f + v->drv * 0.8f)); break;
		default: y = mtanh(y * v->drvG) * (1.f / (1.f + v->drv * 0.6f));
		}
		if (v->crushL > 0) y = (float)mfloor(y * v->crushL + 0.5f) / v->crushL;
		y *= v->vel * v->fade;
		if (v->dying) { v->fade *= v->fadeC; }
		{ float a = y * v->gl, b = y * v->gr; a = a < 0 ? -a : a; b = b < 0 ? -b : b; if (a > gPkT) gPkT = a; if (b > gPkT) gPkT = b; }
		gBusL[i] += y * v->gl; gBusR[i] += y * v->gr; gSend[i] += y * v->send;
		v->t++;
	}
	float lvl = v->aW * v->lW + v->aB * v->lB + v->aN * v->lN + v->aC * v->lC;
	if ((v->t > 64 && lvl * v->fade < 0.00005f && !v->burstLeft) || v->fade < 0.0001f) v->on = 0;
}

// ---------------------------------------------------------------- effects
// DELAY: a tape-style ping-pong. TIME glides (no clicks), the repeats lose lows and highs (D.TONE) and saturate
// instead of clipping, with a slow wow. REVERB: Mutable Instruments' Rings / Elements reverb (fx3p.c) after a short
// pre-delay. COLOR: Rings' ensemble on everything above the kick, Airwindows DeRez and TapeHack2. Then the returns
// duck a little under the drums, a glue compressor and a soft clipper.
#define DLMAX 106000
static float gDlL[DLMAX], gDlR[DLMAX]; static int gDlW; static float gDlT = -1, gDlLp[2], gDlHp[2], gWow;
static float gPreBuf[4800]; static int gPreW;   // reverb pre-delay (up to ~0.1 s at 48 kHz)
static float gDuck, gComp = 1.f, gDcX[2], gDcY[2], gEnsLp[2];

static void fxInit(void) {
	mm_set(gDlL, 0, sizeof(gDlL)); mm_set(gDlR, 0, sizeof(gDlR)); gDlW = 0; gDlT = -1;
	mm_set(gPreBuf, 0, sizeof(gPreBuf)); gPreW = 0;
	mrvInit(SR); ensInit(SR);
}

static void fxRun(float* l, float* r, int n, float sps) {
	float dly = gSong.m[M_DLY], fbk = gSong.m[M_DFB] * 1.05f, verb = gSong.m[M_VERB], size = gSong.m[M_VSIZE];
	float want = (float)DTIME_S[pstep(gSong.m[M_DTIME], 6)] * sps; if (want > DLMAX - 8) want = DLMAX - 8; if (want < 4) want = 4;
	if (gDlT < 0) gDlT = want;
	const float* X = gSong.x;
	mrvSet(0.1f + size * 0.86f, 0.45f + X[X_VDIFF] * 0.3f, 0.25f + X[X_VTONE] * 0.6f);   // Rings: time, diffusion, lp
	int pre = (int)((0.002f + size * 0.04f) * SR); if (pre > 4799) pre = 4799;
	float vol = gSong.m[M_VOL];
	float glide = 1.f - mm_exp2(-1.f / (0.06f * SR));   // TIME glides over ~60 ms
	float lpk = 1.f - mm_exp2(-6.283f * (1500.f * mm_exp2(X[X_DTONE] * 2.6f)) / SR * 1.4427f), hpk = 1.f - mm_exp2(-6.283f * 140.f / SR * 1.4427f);
	float ensk = 1.f - mm_exp2(-6.283f * 220.f / SR * 1.4427f);   // the ensemble skips everything under ~220 Hz (kicks stay put)
	float rel = mm_exp2(-1.4427f / (0.12f * SR)), att = mm_exp2(-1.4427f / (0.004f * SR)), crel = mm_exp2(-1.4427f / (0.15f * SR)), catt = mm_exp2(-1.4427f / (0.003f * SR));
	gWow += (float)n * 0.5f / SR; if (gWow > 1.f) gWow -= 1.f;
	float wow = mm_sin(gWow * 6.2832f) * 0.0012f;
	int ens = X[X_ENS] > 0.005f, lofi = X[X_BITS] > 0.005f || X[X_RATE] > 0.005f;
	for (int i = 0; i < n; i++) {
		float in = gSend[i];
		// ---- tape delay
		gDlT += (want * (1.f + wow) - gDlT) * glide;
		float rp = (float)gDlW - gDlT; while (rp < 0) rp += DLMAX;
		int r0 = (int)rp; float fr = rp - (float)r0; int r1 = r0 + 1 >= DLMAX ? 0 : r0 + 1;
		float dL = gDlL[r0] + (gDlL[r1] - gDlL[r0]) * fr, dR = gDlR[r0] + (gDlR[r1] - gDlR[r0]) * fr;
		for (int c = 0; c < 2; c++) { float x = c ? dL : dR; gDlLp[c] += (x - gDlLp[c]) * lpk; gDlHp[c] += (gDlLp[c] - gDlHp[c]) * hpk; }
		float fL = mtanh((gDlLp[0] - gDlHp[0]) * fbk * 1.1f) * 0.92f, fR = mtanh((gDlLp[1] - gDlHp[1]) * fbk * 1.1f) * 0.92f;
		gDlL[gDlW] = in + fL; gDlR[gDlW] = fR;
		if (++gDlW >= DLMAX) gDlW = 0;
		// ---- reverb (Mutable Instruments), after a short pre-delay
		gPreBuf[gPreW] = in + (dL + dR) * 0.2f * dly;
		int pr = gPreW - pre; if (pr < 0) pr += 4800;
		if (++gPreW >= 4800) gPreW = 0;
		float oL, oR; mrvProcess(gPreBuf[pr], &oL, &oR);
		// ---- the returns duck a little under the drums
		float dry = fabsf_(l[i]) + fabsf_(r[i]);
		gDuck = dry > gDuck ? dry + (gDuck - dry) * att : dry + (gDuck - dry) * rel;
		float dk = 1.f / (1.f + gDuck * 0.6f);
		float L = l[i] + (dL * dly + oL * 1.4f * verb) * dk, R = r[i] + (dR * dly + oR * 1.4f * verb) * dk;
		// ---- COLOR: ensemble on the highs, DeRez, tape
		if (ens) {
			gEnsLp[0] += (L - gEnsLp[0]) * ensk; gEnsLp[1] += (R - gEnsLp[1]) * ensk;
			float hl = L - gEnsLp[0], hr = R - gEnsLp[1];
			ensProcess(&hl, &hr, X[X_ENS], 0.15f + X[X_EDEPTH] * 0.85f);
			L = gEnsLp[0] + hl; R = gEnsLp[1] + hr;
		}
		if (lofi) derezProcess(&L, &R, X[X_RATE], X[X_BITS]);
		tapeProcess(&L, &R, X[X_TAPE]);
		// ---- master: DC blocker, glue compressor, soft clip
		float yl = L - gDcX[0] + 0.9985f * gDcY[0]; gDcX[0] = L; gDcY[0] = yl;
		float yr = R - gDcX[1] + 0.9985f * gDcY[1]; gDcX[1] = R; gDcY[1] = yr;
		float pk = fabsf_(yl) > fabsf_(yr) ? fabsf_(yl) : fabsf_(yr);
		float g = pk > 0.5f ? 0.5f / pk + (1.f - 0.5f / pk) * 0.4f : 1.f;   // 2.5:1 over -6 dB
		gComp = g < gComp ? g + (gComp - g) * catt : g + (gComp - g) * crel;
		l[i] = mtanh(yl * gComp * 1.15f) * vol; r[i] = mtanh(yr * gComp * 1.15f) * vol;
		{ float a = fabsf_(l[i]), b = fabsf_(r[i]); if (a > gMeterL) gMeterL = a; if (b > gMeterR) gMeterR = b; }
	}
}

// ---------------------------------------------------------------- clock and sequencer
typedef struct { int off, t, si; float vel; const Step* st; double at; } Ev;

static float stepsPerSample(void) { return engBpm() * 4.f / 60.f / SR; }

// does step j of track t play this time round? probability, or a trig condition (Elektron's set)
static int stepPlays(int t, long j, int len, const Pattern* pat, int depth) {
	const Step* st = &pat->s[t][j % len]; int c = st->chance;
	if (c == 100) return 1;
	if (c < 100) return (int)(hash2((u32)j, (u32)t * 131u + gRunSeed) % 100u) < c;
	c -= 101; long loop = j / len;
	switch (c) {
	case COND_1_2: return loop % 2 == 0; case COND_2_2: return loop % 2 == 1;
	case COND_1_3: return loop % 3 == 0; case COND_2_3: return loop % 3 == 1; case COND_3_3: return loop % 3 == 2;
	case COND_1_4: return loop % 4 == 0; case COND_2_4: return loop % 4 == 1; case COND_3_4: return loop % 4 == 2; case COND_4_4: return loop % 4 == 3;
	case COND_1ST: return loop == 0; case COND_NOT1ST: return loop != 0;
	case COND_FILL: return gFill; case COND_NOTFILL: return !gFill;
	case COND_PRE: case COND_NOTPRE: {   // the last conditional step before this one on the track
		int r = 1;
		if (depth < 4) for (long k = j - 1; k >= 0 && k > j - len; k--) {
			const Step* p = &pat->s[t][k % len];
			if (p->on && p->chance != 100) { r = stepPlays(t, k, len, pat, depth + 1); break; }
		}
		return c == COND_PRE ? r : !r; }
	}
	return 1;
}

static int gatherEvents2(double from, double p0, double p1, float sps16, Ev* ev, int maxEv) {
	int ne = 0;
	if (!gPlaying) return 0;
	float swing = gSong.m[M_SWING] * 0.5f;
	for (int t = 0; t < NTRK; t++) {
		float rm = RATE_M[pstep(gSong.p[t][P_RATE], 5)]; int len = engTrackLen(t);
		long j0 = (long)(from / rm) - 2, j1 = (long)(p1 / rm) + 2; if (j0 < 0) j0 = 0;
		for (long j = j0; j <= j1; j++) {
			// the pattern playing at this step's bar
			const Pattern* pat = &gSong.pat[gSong.curPat];
			const Step* st = &pat->s[t][j % len];
			if (!st->on) continue;
			double tm = (double)j * rm + ((j & 1) ? swing * rm : 0) + (double)st->nudge / 133.3 * rm;
			int R = st->ratchet < 1 ? 1 : st->ratchet > 4 ? 4 : st->ratchet;
			for (int r = 0; r < R; r++) {
				double e = tm + (double)r * rm / R;
				if (e < from || e >= p1) continue;
				if (st->chance != 100 && !stepPlays(t, j, len, pat, 0)) break;
				if ((gSong.mute >> t) & 1) continue;
				if (ne < maxEv) { ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = (float)st->vel / 127.f * (r ? 0.85f : 1.f); ev[ne].st = st; ev[ne].at = e; ev[ne].si = (int)(j % len); ne++; }
			}
		}
	}
	// NOTE REPEAT: held tracks on the TC grid, from just after the press
	if (gRptMask) for (int t = 0; t < NTRK; t++) if ((gRptMask >> t) & 1) {
		double g = gRptG16 > 0.1f ? gRptG16 : 1.0, st = from > gRptFrom[t] ? from : gRptFrom[t];
		long k0 = (long)(st / g); if ((double)k0 * g < st) k0++;
		for (long k = k0; (double)k * g < p1; k++) {
			double e = (double)k * g;
			if ((gSong.mute >> t) & 1) continue;
			if (ne < maxEv) { ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = gRptVel[t]; ev[ne].st = 0; ev[ne].at = e; ev[ne].si = -1; ne++;
				RptHit* h = &gRptLog[gRptW & 63]; h->t = t; h->at = e; __sync_synchronize(); gRptW++; }
		}
	}
	// sort by offset
	for (int i = 1; i < ne; i++) { Ev k = ev[i]; int j = i - 1; while (j >= 0 && ev[j].off > k.off) { ev[j + 1] = ev[j]; j--; } ev[j + 1] = k; }
	return ne;
}

static void renderChunk(float* l, float* r, int n) {
	mm_set(gBusL, 0, sizeof(float) * n); mm_set(gBusR, 0, sizeof(float) * n); mm_set(gSend, 0, sizeof(float) * n);
	for (int t = 0; t < NTRK; t++) if (gAud[t] > 0) { voiceStart(t, gAud[t], 0, -1); gAud[t] = 0; }
	if (gLkCmd) {
		int c = gLkCmd; double v = gLkPos; gLkCmd = 0;
		if (c == 1) { gPos16 = v < 0 ? 0 : v; gDoneTo = gPos16; gRunSeed++; if (gQueuedPat >= 0) { gSong.curPat = gQueuedPat; gQueuedPat = -1; } gPlaying = 1; }
		else if (c == 2) gPlaying = 0;
		else if (c == 3 && gPlaying) { gPos16 += v; if (gPos16 < 0) gPos16 = 0; }
	}
	float sps16 = stepsPerSample();
	double p0 = gPos16, p1 = gPos16 + (double)sps16 * n;
	if (gPlaying && gQueuedPat >= 0 && (long)(p1 / 16.0) > (long)(p0 / 16.0)) { gSong.curPat = gQueuedPat; gQueuedPat = -1; }
	if (gDoneTo < p0 - 0.5 || gDoneTo > p1 + 2.0 || !gPlaying) gDoneTo = p0;   // a real jump: start clean from here
	Ev ev[48]; int ne = gatherEvents2(gDoneTo < p0 ? gDoneTo : p0, p0, p1, sps16, ev, 48), keep = 0;
	for (int e = 0; e < ne; e++) {   // drop what already played; what a forward nudge stepped over plays now
		if (ev[e].at < gDoneTo) continue;
		if (ev[e].off < 0) ev[e].off = 0;
		ev[keep++] = ev[e];
	}
	ne = keep; if (p1 > gDoneTo) gDoneTo = p1;
	int at = 0;
	for (int e = 0; e <= ne; e++) {
		int upto = e < ne ? ev[e].off : n; if (upto > n) upto = n; if (upto < at) upto = at;
		if (upto > at) for (int t = 0; t < NTRK; t++) { gPkT = 0; for (int k = 0; k < 2; k++) if (gV[t][k].on) voiceRun(&gV[t][k], at, upto - at); if (gPkT > gMeter[t]) gMeter[t] = gPkT; }
		at = upto;
		if (e < ne) {
#ifdef MOL_TEST
			if (gHitN < 256) gHitLog[gHitN++] = (long)gClock + at;
#endif
			voiceStart(ev[e].t, ev[e].vel, ev[e].st, ev[e].si);
		}
	}
	if (gPlaying) {
		gPos16 = p1;
		for (int t = 0; t < NTRK; t++) { float rm = RATE_M[pstep(gSong.p[t][P_RATE], 5)]; gPlayStep[t] = (int)((long)(gPos16 / rm) % engTrackLen(t)); }
	}
	for (int i = 0; i < n; i++) { l[i] = gBusL[i]; r[i] = gBusR[i]; }
	fxRun(l, r, n, 1.f / sps16);
	gClock += (unsigned long long)n;
}

void engRenderF(float* l, float* r, int frames) {
	while (frames > 0) { int n = frames < CHUNK ? frames : CHUNK; renderChunk(l, r, n); l += n; r += n; frames -= n; }
}
void engRender(short* out, int frames) {
	float l[CHUNK], r[CHUNK];
	while (frames > 0) {
		int n = frames < CHUNK ? frames : CHUNK; renderChunk(l, r, n);
		for (int i = 0; i < n; i++) { float a = l[i] * 32767.f, b = r[i] * 32767.f; out[2 * i] = (short)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); out[2 * i + 1] = (short)(b > 32767 ? 32767 : b < -32768 ? -32768 : b); }
		out += 2 * n; frames -= n;
	}
}

// SYRUP LINK, the follower's side (the same rule as Syrup's): the host sends its step count (mod 256 on local
// wireless, mod 8 over IR) when each step starts, and a heartbeat with the same step twice a second. Take the tempo,
// follow PLAY / STOP, and pull the transport onto the host's a little at each new step (no jumps, no double hits),
// or jump there when it's more than a step and a half out. offset16: the link's delay, in steps, added on.
void engLinkFollow(int step, int mod, int bpm, double offset16) {
	static int last = -2;
	engSetBpm(bpm);
	if (step < 0) { if (gPlaying) gLkCmd = 2; last = -1; return; }
	if (!gPlaying) { gLkPos = (double)step + offset16; gLkCmd = 1; last = step; return; }   // the host started: start on its step
	if (step == last) return;   // heartbeat
	last = step;
	double mine = gPos16 - (double)((long)(gPos16 / mod) * mod), d = (double)step + offset16 - mine;
	while (d >= mod * 0.5) d -= mod;
	while (d < -mod * 0.5) d += mod;
	if (d > 1.5 || d < -1.5) { gLkPos = d; gLkCmd = 3;
		return; }
	double c = d * 0.3; if (c > 0.08) c = 0.08; if (c < -0.08) c = -0.08;
	gLkPos = c; gLkCmd = 3;
}
float engTrackRate(int t) { return RATE_M[pstep(gSong.p[t][P_RATE], 5)]; }
double engPos16(void) { return gPlaying ? gPos16 : -1.0; }
int engStepNow(void) { return gPlaying ? (int)((long)gPos16 & 255) : -1; }

void engAudition(int t, float vel) { if (t >= 0 && t < NTRK) gAud[t] = vel; }
void engTransport(int play) {
	if (play) { gPos16 = 0; gDoneTo = 0; gRunSeed++; if (gQueuedPat >= 0) { gSong.curPat = gQueuedPat; gQueuedPat = -1; } gPlaying = 1; }
	else gPlaying = 0;
}
void engPatternQueue(int p) { if (p < 0 || p >= NPAT) return; if (gPlaying) gQueuedPat = p; else gSong.curPat = p; }

// ---------------------------------------------------------------- kit and default song
// presets: TABLE POS SCAN S.TIME FM WAVE W.OCT W.DEC | TUNE DROP P.TIME SHAPE BODY DECAY CLICK DRIVE |
//          NOISE N.DEC COLOR RES N.MODE BURST FILTER CRUSH | LEVEL PAN SEND CHOKE VEL LEN RATE XY
static const float KIT[8][NP] = {
	/* KICK  */ {0.00f, 0.05f, 0.80f, 0.30f, 0.10f, 0.45f, 0.50f, 0.35f,  0.10f, 0.62f, 0.42f, 0.00f, 0.95f, 0.66f, 0.55f, 0.30f,  0.00f, 0.20f, 0.50f, 0.00f, 0.0000f, 0.00f, 1.00f, 0.00f,  0.86f, 0.50f, 0.04f, 0.00f, 0.50f, 15.f / 31, 0.50f, 0.25f},
	/* SNARE */ {0.43f, 0.20f, 0.70f, 0.20f, 0.25f, 0.45f, 0.50f, 0.30f,  0.40f, 0.30f, 0.25f, 0.20f, 0.55f, 0.38f, 0.25f, 0.25f,  0.85f, 0.58f, 0.68f, 0.30f, 0.1667f, 0.00f, 1.00f, 0.00f,  0.74f, 0.48f, 0.40f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.40f},
	/* CLAP  */ {0.00f, 0.00f, 0.50f, 0.20f, 0.00f, 0.00f, 0.50f, 0.30f,  0.50f, 0.00f, 0.20f, 0.00f, 0.00f, 0.20f, 0.10f, 0.20f,  1.00f, 0.45f, 0.66f, 0.45f, 0.1667f, 0.75f, 1.00f, 0.00f,  0.80f, 0.55f, 0.50f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.30f},
	/* CL HAT*/ {0.14f, 0.40f, 0.85f, 0.15f, 0.30f, 0.55f, 0.75f, 0.70f,  0.62f, 0.05f, 0.10f, 0.80f, 0.00f, 0.30f, 0.10f, 0.10f,  0.80f, 0.33f, 0.88f, 0.20f, 0.3333f, 0.00f, 1.00f, 0.00f,  0.70f, 0.58f, 0.25f, 1.f / 3, 0.70f, 15.f / 31, 0.50f, 0.50f},
	/* OP HAT*/ {0.14f, 0.55f, 0.80f, 0.40f, 0.30f, 0.55f, 0.75f, 0.80f,  0.62f, 0.05f, 0.10f, 0.80f, 0.00f, 0.58f, 0.10f, 0.10f,  0.75f, 0.62f, 0.90f, 0.20f, 0.3333f, 0.00f, 1.00f, 0.00f,  0.65f, 0.42f, 0.38f, 1.f / 3, 0.60f, 15.f / 31, 0.50f, 0.50f},
	/* TOM   */ {0.57f, 0.30f, 0.75f, 0.30f, 0.15f, 0.40f, 0.50f, 0.50f,  0.33f, 0.30f, 0.45f, 0.10f, 0.85f, 0.55f, 0.25f, 0.30f,  0.10f, 0.10f, 0.40f, 0.00f, 0.0000f, 0.00f, 1.00f, 0.00f,  0.70f, 0.35f, 0.38f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.40f},
	/* PERC  */ {0.28f, 0.50f, 0.80f, 0.25f, 0.45f, 0.75f, 0.75f, 0.55f,  0.55f, 0.15f, 0.15f, 0.50f, 0.30f, 0.30f, 0.30f, 0.20f,  0.00f, 0.10f, 0.50f, 0.00f, 0.0000f, 0.00f, 1.00f, 0.00f,  0.70f, 0.68f, 0.45f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.60f},
	/* ZAP   */ {0.71f, 0.60f, 0.90f, 0.55f, 0.50f, 0.80f, 0.50f, 0.80f,  0.45f, 0.85f, 0.55f, 0.70f, 0.50f, 0.50f, 0.00f, 0.40f,  0.00f, 0.10f, 0.50f, 0.00f, 0.0000f, 0.00f, 0.75f, 0.30f,  0.75f, 0.50f, 0.50f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.70f},
};
static const char* KITN[8] = {"KICK", "SNARE", "CLAP", "CHAT", "OHAT", "TOM", "PERC", "ZAP"};

void engKitPreset(Song* s, int t, int kind) {
	for (int k = 0; k < NP; k++) s->p[t][k] = KIT[kind][k];
	mm_str(s->name[t], 8, KITN[kind], 0, 0);
}

static void put(Pattern* p, int t, int st, int vel) { Step* s = &p->s[t][st]; s->on = 1; s->vel = (u8)vel; s->ratchet = 1; s->chance = 100; }
static void engColorDefault(Song* s) {   // the COLOR page as a MOL3 song had it: everything off, the old tones
	for (int i = 0; i < NX; i++) s->x[i] = 0; for (int t = 0; t < NTRK; t++) s->dtype[t] = 0;
	s->x[X_EDEPTH] = 0.4f; s->x[X_VTONE] = 0.6f; s->x[X_VDIFF] = 0.6f; s->x[X_DTONE] = 0.6f;
}
void engSongDefault(Song* s) {
	mm_set(s, 0, sizeof(*s)); s->magic = SONG_MAGIC;
	for (int t = 0; t < NTRK; t++) engKitPreset(s, t, t);
	for (int p = 0; p < NPAT; p++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) { Step* st = &s->pat[p].s[t][i]; st->vel = 100; st->ratchet = 1; st->chance = 100; }
	s->m[M_BPM] = (92.f - 40.f) / 200.f; s->m[M_SWING] = 0.18f; s->m[M_DLY] = 0.32f; s->m[M_DTIME] = 0.4f; s->m[M_DFB] = 0.45f;
	s->m[M_VERB] = 0.5f; s->m[M_VSIZE] = 0.55f; s->m[M_VOL] = 0.85f;
	engColorDefault(s); s->x[X_TAPE] = 0.2f; s->xyTarget[0] = XYT_POS; s->xyTarget[1] = XYT_TUNE; s->tc = TC_16; s->tcStrength = 100;
	// pattern 1: a starting groove, so PLAY makes a beat
	Pattern* p = &s->pat[0];
	put(p, 0, 0, 120); put(p, 0, 7, 90); put(p, 0, 10, 110);
	put(p, 1, 4, 115); put(p, 1, 12, 118); put(p, 1, 15, 60);
	put(p, 2, 12, 100);
	for (int i = 0; i < 16; i += 2) put(p, 3, i, i % 4 ? 70 : 105);
	put(p, 3, 13, 55); p->s[3][13].nudge = 12;
	put(p, 4, 14, 90);
	put(p, 5, 11, 85);
	put(p, 6, 3, 80); put(p, 6, 9, 70); p->s[6][9].lock[L_POS] = 230;
	put(p, 6, 6, 60); p->s[6][6].chance = 50;
	put(p, 3, 6, 90); p->s[3][6].ratchet = 3;
}

void engInit(float sampleRate) {
	SR = sampleRate;
	for (int i = 0; i <= SINN; i++) gSin[i] = mm_sin(2.f * PI * (float)i / SINN);
	genTables(); fxInit();
	mm_set(gV, 0, sizeof(gV));
	if (gSong.magic == 0x4D4F4C32) {   // MOL2: N.MODE had 5 positions (LP BP HP GB GB7); now 7
		for (int t = 0; t < NTRK; t++) gSong.p[t][P_NMODE] = (float)pstep(gSong.p[t][P_NMODE], 5) / 6.f;
		gSong.magic = SONG_MAGIC_MOL3;
	}
	if (gSong.magic == SONG_MAGIC_MOL3) { engColorDefault(&gSong); gSong.magic = SONG_MAGIC_MOL4; }   // MOL3: no COLOR page yet
	if (gSong.magic == SONG_MAGIC_MOL4) {   // MOL4: no lock pool or XY targets yet
		mm_set(gSong.locks, 0, sizeof(gSong.locks)); mm_set(gSong.nlocks, 0, sizeof(gSong.nlocks));
		gSong.xyTarget[0] = XYT_POS; gSong.xyTarget[1] = XYT_TUNE; gSong.magic = SONG_MAGIC;
	}
	if (gSong.tc >= NTC || (gSong.tc == 0 && gSong.tcStrength == 0)) { gSong.tc = TC_16; gSong.tcStrength = 100;   // a MOL5 save from before TC
	}
	if (gSong.magic != SONG_MAGIC) engSongDefault(&gSong);
}
