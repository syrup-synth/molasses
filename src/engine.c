// Molasses engine: 8 drum voices, each a wavetable oscillator plus a synth body (pitch drop, sine/tri/square,
// FM into the wavetable), filtered noise with clap bursts and a click. Ping-pong delay and a stereo reverb on a
// shared send. One clock: every hit (swing, nudge, ratchets) lands on its exact sample.
#include "engine.h"
#include "fx3p.h"

#define PI 3.14159265f
#define DENORM 1e-18f   // a tiny DC added into feedback loops: decaying tails never reach denormals (slow on ARM11 VFP and in WASM)
#define CTRL 16          // control-rate block (pitch, scan, filter coefficients)
#define CHUNK 32         // render chunk: events inside it land on their exact sample

Song gSong;
volatile int gPlaying;
volatile float gXYx, gXYy;
volatile int gHitFlash[NTRK];
volatile int gPlayStep[NTRK];
volatile int gQueuedPat = -1;
volatile int gFill, gAutoFillOn;
volatile float gMeter[NTRK], gMeterL, gMeterR;
const char* TC_NAMES[NTC] = {"OFF", "1/32", "1/16T", "1/16", "1/8T", "1/8"};
const float TC_GRID[NTC] = {0.f, 0.5f, 2.f / 3.f, 1.f, 4.f / 3.f, 2.f};
volatile int gRptFreeN; volatile u32 gRptMask; volatile float gRptG16 = 1.f; volatile double gRptFrom[NTRK];
RptHit gRptLog[64]; volatile int gRptW;
volatile float gRptVel[NTRK] = {0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f};
volatile int gOvrPar[NTRK] = {-1, -1, -1, -1, -1, -1, -1, -1}; volatile float gOvrVal[NTRK];
const char* COND_NAMES[NCOND] = {"1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1ST", "!1ST", "FILL", "!FILL", "PRE", "!PRE", "OCT?", "WT?", "VEL?", "RMP+", "RMP-", "LK12"};
const char* XYT_NAMES[NXYT] = {"POS", "TUNE", "DECAY", "FM", "COLOR", "FILTER", "DRIVE", "SEND", "SMART"};
static const int XYT_P[NXYT] = {P_POS, P_TUNE, P_DECAY, P_FM, P_COLOR, P_FILTER, P_DRIVE, P_SEND, -1};
float gTables[NTAB][TFR][TLEN];

static float SR = 32728.f;
static double gPos16;                 // transport position in 16ths
static double gDoneTo;                // events before here have played (a LINK nudge back can't fire them twice, a nudge forward can't skip them)
static unsigned long long gClock;     // samples since start
static u32 gSeed = 0x1234567, gRunSeed = 1;
static volatile float gAud[NTRK];
volatile u8 gSolo;   // soloed tracks (not saved): while any is soloed, only they play
// Ableton / FL Style 8x8 Clip Launcher state
const char* CLQ_NAMES[NCLQ] = {"FREE", "1/4", "1/2", "1B", "2B", "4B"};
const char* CLM_NAMES[NCLM] = {"LATCH", "HOLD", "1-SH", "LEGA", "MRCH"};
static const double CLQ_G[NCLQ] = {0.0, 4.0, 8.0, 16.0, 32.0, 64.0};
volatile u8 gClipMode;
volatile u8 gClipQuant = CLQ_1BAR;
volatile u8 gClipTrig = CLM_LATCH;
volatile u8 gClipEmptyStop = 1;
volatile s8 gClipPlay[NTRK];
volatile s8 gClipQueue[NTRK] = {-2, -2, -2, -2, -2, -2, -2, -2};
volatile s8 gClipPrev[NTRK] = {-1, -1, -1, -1, -1, -1, -1, -1};
volatile u8 gClipOneShot[NTRK];
volatile s8 gClipSceneQ = -1;
static double gClipOrig[NTRK];
static volatile u8 gClipHoldMask;

int engActivePat(int t) {
	if (t < 0 || t >= NTRK) return gSong.curPat;
	if (!gClipMode) return gSong.curPat;
	return (int)gClipPlay[t];
}
int engMutedPat(int t) {
	int cp = engActivePat(t);
	if (cp < 0) return 0;
	return (gSong.patMute[cp % NPAT] >> t) & 1;
}
int engMutedGlob(int t) { return (gSong.mute >> t) & 1; }
int engSilent(int t) { return engMutedPat(t) || engMutedGlob(t) || (gSolo && !((gSolo >> t) & 1)); }
static volatile int gAudNote[NTRK], gAudSlide[NTRK], gAudHold[NTRK], gNoteOff[NTRK];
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
float mm_log2(float x) {   // log2, good to ~0.01
	union { float f; u32 i; } u; u.f = x; float e = (float)(int)((u.i >> 23) & 255) - 127.f; u.i = (u.i & 0x007FFFFF) | 0x3F800000;
	float m = u.f; return e + (-0.34484843f * m + 2.02466578f) * m - 1.67487759f;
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
static inline float fsqrt_(float x) {   // IEEE-754 fast sqrt + 2 Newton steps (< 1e-6 rel error, zero libc)
	if (x <= 0.f) return 0.f;
	union { float f; u32 i; } u; u.f = x; u.i = 0x1FBD1DF5u + (u.i >> 1);
	float y = u.f;
	y = 0.5f * (y + x / y);
	y = 0.5f * (y + x / y);
	return y;
}
static inline float herm4(float xm1, float x0, float x1, float x2, float t) {   // 4-point cubic Hermite interpolation
	float c1 = 0.5f * (x1 - xm1);
	float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
	float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
	return ((c3 * t + c2) * t + c1) * t + x0;
}
typedef struct { float x1, f1; } Adaa;   // 1st-order ADAA algebraic saturator: f(x) = x / sqrt(1 + x^2), F1(x) = x^2 / (sqrt(1 + x^2) + 1)
static inline float adaaSoft(Adaa* s, float x) {
	float f1 = (x * x) / (fsqrt_(1.f + x * x) + 1.f), d = x - s->x1, y;
	if (fabsf_(d) > 1e-4f) y = (f1 - s->f1) / d;
	else { float m = 0.5f * (x + s->x1); y = m / fsqrt_(1.f + m * m); }
	s->x1 = x; s->f1 = f1;
	return y;
}
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline u32 xrnd(void) { gSeed ^= gSeed << 13; gSeed ^= gSeed >> 17; gSeed ^= gSeed << 5; return gSeed; }
static inline float noise1(void) { return (float)(int)xrnd() * (1.f / 2147483648.f); }
static inline float sinT(float ph) { float x = ph * SINN; int i = (int)x; float f = x - (float)i; i &= SINN - 1; return gSin[i] + (gSin[i + 1] - gSin[i]) * f; }
static inline float tanTurns(float ph) { return sinT(ph) / sinT(0.25f - ph); }   // tan(2 pi ph), ph < 0.25
static u32 hash2(u32 a, u32 b) { u32 h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return h; }
// time (seconds) to a coefficient that falls 60 dB over that time
static inline float coef60(float sec, float n) { float c = mm_exp2(-9.966f * n / (sec * SR + 1.f)); return c < 0.99999f ? c : 0.99999f; }   // (mm_exp2 reads a little high right under 0: the kits are tuned to that; never let it pass 1)
static inline float coefA(float sec, float n) {   // the same, exactly -60 dB at sec (the structures use this)
	float x = -6.9078f * n / (sec * SR + 1.f); if (x < -0.5f) return mm_exp2(x * 1.442695f);
	return 1.f + x * (1.f + x * (0.5f + x * (0.16666667f + x * 0.041666667f)));
}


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
	{"LEN", "LENGTH: this track's steps (polymeters, up to 128)", NSTEP},
	{"RATE", "NOTE LENGTH: this track's step, 1/1 .. 1/64 (T = triplet)", NRATE},
	{"XY", "XY: how much the circle pad moves this track (X = POS, Y = TUNE)", 0},
	{"DRUM", "DRUM: level of Syrup's drum engine on this track (bottom = off)", 0},
	{"KIT", "KIT: Syrup's kits. 808 909 LOFI CHIP PERC, WAVE = made of this track's wavetable", NSKIT},
	{"SOUND", "SOUND: which drum of the kit", NSSND},
	{"P.ENV", "PITCH ENV: the drum starts this far above (or below) TUNE", 0},
	{"P.DEC", "PITCH ENV DECAY: how fast it falls back to TUNE", 0},
	{"S.DEC", "DECAY: shorter or longer than the kit's drum (centre = as built)", 0},
	{"TONE", "TONE: darker below centre, thinner above", 0},
	{"S.DRV", "DRIVE: saturates the drum", 0},
	{"303", "303: level of the bass synth on this track (bottom = off). Notes: STEP NOTE, or PADS in NOTES mode", 0},
	{"WAVE", "WAVE: SQUELCH = Syrup's patch (dirty filter), SAW / SQUARE = a 303 (acid filter)", NBWAVE},
	{"CUT", "CUTOFF", 0},
	{"RES", "RESONANCE", 0},
	{"ENV", "ENV MOD: how far the filter sweeps up on each note", 0},
	{"DEC", "DECAY: how long the sweep takes to fall", 0},
	{"ACC", "ACCENT: hard hits (velocity 92+) open it further, harder, and stack", 0},
	{"GLIDE", "GLIDE: how long a SLIDE step takes to get there", 0},
	{"DIR", "PLAY ORDER: FWD, REV, PING-PONG, PP2 (ENDS TWICE), RANDOM, STUT (HOLD A STEP), DRNK (RANDOM WALK), SKIP (ODDS THEN EVENS), CONV (OUTSIDE IN)", NDIR},
	{"RND.ST", "RANDOM STEP: RANDOM jumps in blocks this long", 16},
	{"SWING", "SWING for this track (GLOBAL = the FX page's)", 0},
	{"DICE", "DICE: how likely each hit is to play", 0},
	{"GATE", "GATE: how long notes hold (AUTO = drums ring, 303 half a step)", 33},
	{"DRIFT", "HUMANIZE: timing & velocity drift", 0},
	{"Q-TIZE", "QUANTIZE: pulls recorded nudge toward the grid live (non-destructive)", 0},
	{"TRANSP", "TRANSPOSE: shifts sequenced notes -24..+24 semitones", 49},
	{"BUS", "OUTPUT: DIRECT, or through EFX 1 / EFX 2", 3}, {"SC", "SIDECHAIN KEY: this track ducks everything else", 0},
	{"", "", 0},
	{"SC.RCV", "SIDECHAIN DUCK RECEIVE: 0% = immune, 100% = full duck", 0},
	{"P.VOL", "PATTERN VOLUME: level-match patterns in SONG mode", 0},
	{"M.NOTE", "CUSTOM MIDI NOTE: AUTO (GM/C1) or C-1..G9", 129},
	{"CHAOS", "CHAOS: live generative density (ghost hits & rhythmic variation)", 0}, {"", "", 0},
	{"OSC 2", "OSC 2: level of the second wavetable oscillator", 0},
	{"TABLE", "OSC 2 WAVETABLE: 68 (CRUSH FOLD SHAPER DUTY MORPH FORMULA GLITCH, USER 1-4)", NTAB},
	{"POS", "OSC 2 POSITION in its table", 0},
	{"SEMI", "OSC 2 PITCH in semitones from the track's", 49},
	{"FINE", "OSC 2 FINE tune (cents)", 0},
	{"SCAN", "OSC 2 SCAN depth: how far its position moves", 0},
	{"SPEED", "OSC 2 SCAN SPEED (the time of one sweep / cycle)", 0},
	{"MODE", "OSC 2 SCAN MODE: 16 ways to move through the table", NSMODE},
	{"MODE1", "OSC 1 SCAN MODE (the TONE page's SCAN / SWEEP)", NSMODE},
	{"O2 DEC", "OSC 2 DECAY", 0},
	{"O2 FM", "OSC 2 FM from the body", 0},
	{"N.TYPE", "NOISE COLOUR: WHITE PINK BROWN PURPLE RES CLK8 (STEPPED 8-BIT, CLOCKED BY COLOR)", NNTYPE},
	{"TICK", "TICK: a short pitched tick on the attack", 0},
	{"T.TONE", "TICK TONE", 0},
	{"T.DEC", "TICK DECAY", 0},
	{"T.TYPE", "TICK: SINE PULSE H.SAW BURST CLICK SNAP METAL WOOD ZAP CRACK", NTTYPE},
	{"TYPE", "FILTER TYPE: OFF LPF HPF BPF LSF HSF PEQ NOTCH", NFTYPE},
	{"CUT", "FILTER CUTOFF", 0},
	{"RES", "FILTER RESONANCE", 0},
	{"GAIN", "FILTER GAIN (shelves and PEQ)", 0},
	{"F.ENV", "FILTER ENVELOPE amount (up or down, 8 octaves)", 0},
	{"F.ATK", "FILTER ENVELOPE ATTACK", 0},
	{"F.DEC", "FILTER ENVELOPE DECAY", 0},
	{"KEY", "FILTER KEY TRACKING (follows the note)", 0},
	{"M.DST", "MOD ENVELOPE destination", NMDEST},
	{"M.AMT", "MOD ENVELOPE amount (up or down)", 0},
	{"M.ATK", "MOD ENVELOPE ATTACK", 0},
	{"M.DEC", "MOD ENVELOPE DECAY", 0},
	{"M.LOOP", "MOD ENVELOPE: ONE SHOT, or LOOP (it cycles like an LFO)", 2},
	{"M.DEL", "MOD ENVELOPE DELAY before attack starts", 0},
	{"M.DST2", "MOD ENVELOPE 2nd destination (OFF, or 26 live targets)", NMDEST + 1},
	{"M.AMT2", "MOD ENVELOPE 2nd target amount (up or down)", 0},
	{"STRUCT", "SOUND STRUCTURE: OFF = the layers; or one of 22 routings (kicks, snares, claps, metal, toms, synth)", NSTRUCT},
	{"LEGATO", "LEGATO: a new note carries on from the last one (no new attack)", 2},
	{"GLIDE", "GLIDE: the pitch slides from the last note (OFF: only SLIDE steps, quickly)", 0},
	{"", "", 0}, {"", "", 0}, {"", "", 0}, {"COLOR", "COLOR: TONE ACCENT (+TIMBRE, +DRIVE). A STEP'S C FLIPS IT FOR THAT HIT", 2}, {"", "", 0},
	{"M1", "MACRO 1 OF THE STRUCTURE", 0}, {"M2", "MACRO 2", 0}, {"M3", "MACRO 3", 0}, {"M4", "MACRO 4", 0},
	{"M5", "MACRO 5", 0}, {"M6", "MACRO 6", 0}, {"M7", "MACRO 7", 0}, {"M8", "MACRO 8", 0},
	{"A.ATK", "AMP ATTACK (a structure's envelope)", 0},
	{"A.DEC", "AMP DECAY (a structure's envelope)", 0},
	{"A.REL", "AMP RELEASE: after the GATE / a held note lets go", 0},
	{"CURVE", "AMP CURVE: EXP, fuller up the knob (towards linear, log)", 0},
	{"CLIP", "CLIP: a clipper after the amp, the last thing on the track", 0},
	{"V.THRS", "VELOCITY THRESHOLD: vel mod fires only above cutoff", 0},
	{"A.SPD", "AFTERTOUCH SLEW: smooths 4D pressure slides", 0},
	{"SCAN.R", "WT SCAN RETRIGGER: RETR per hit, or FREE running", 2},
	{"V1.DST", "VELOCITY > target 1 (OFF, or one of 65)", NMT}, {"V1.AMT", "VELOCITY > amount 1 (up or down)", 0},
	{"V2.DST", "VELOCITY > target 2", NMT}, {"V2.AMT", "VELOCITY > amount 2", 0},
	{"P1.DST", "PRESSURE > target 1 (MIDI aftertouch, or slide on a held pad). Live targets keep moving", NMT}, {"P1.AMT", "PRESSURE > amount 1", 0},
	{"P2.DST", "PRESSURE > target 2", NMT}, {"P2.AMT", "PRESSURE > amount 2", 0},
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
	{"ROLL", "ROLL: repeats inside the step", 8},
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
// 64 wavetables, CyDrums-style: the original 8, then CRUSH, FOLD, SHAPER, DUTY, MORPH, FORMULA and GLITCH, 8 each
const char* TABLE_NAMES[NTAB] = {"BASIC", "METAL", "FORMANT", "HARMONIC", "FOLD", "PULSE", "BITS", "GRIT",
	"CR SINE", "CR SAW", "CR TRI", "CR SQUARE", "CR ORGAN", "CR VOX", "CR FM", "CR RATE",
	"FD SINE", "FD TRI", "FD SAW", "FD DUAL", "FD ASYM", "FD HARM", "FD PULSE", "FD WRAP",
	"SH TANH", "SH HARD", "SH CHEBY2", "SH CHEBY3", "SH CHEBY5", "SH SIGN", "SH RECT", "SH CUBIC",
	"DT PULSE", "DT SAWPW", "DT DOUBLE", "DT TRIPLE", "DT STAIR", "DT GATE", "DT PWM", "DT SKEW",
	"MO SIN-SAW", "MO SAW-SQR", "MO SQR-TRI", "MO TRI-SIN", "MO SIN-SQR", "MO VOWEL", "MO BELL", "MO SYNC",
	"FX SINSIN", "FX SIN3", "FX ODD", "FX EVEN", "FX FM2", "FX FM3", "FX RING", "FX PHASE",
	"GL STEPS", "GL HOLD", "GL MASK", "GL XOR", "GL SHUF", "GL DROP", "GL NOISE", "GL CHIRP", "USER 1", "USER 2", "USER 3", "USER 4"};
const char* TABLE_SHORT[NTAB] = {"BASIC", "METAL", "FORMT", "HARMO", "FOLD", "PULSE", "BITS", "GRIT",
	"CRSIN", "CRSAW", "CRTRI", "CRSQR", "CRORG", "CRVOX", "CRFM", "CRRAT",
	"FDSIN", "FDTRI", "FDSAW", "FDDUA", "FDASY", "FDHRM", "FDPLS", "FDWRP",
	"SHTNH", "SHHRD", "SHCH2", "SHCH3", "SHCH5", "SHSGN", "SHRCT", "SHCUB",
	"DTPLS", "DTSAW", "DTDBL", "DTTRI", "DTSTR", "DTGAT", "DTPWM", "DTSKW",
	"MOSSW", "MOSSQ", "MOQTR", "MOTRS", "MOSNQ", "MOVOW", "MOBEL", "MOSYN",
	"FXSIN", "FXSN3", "FXODD", "FXEVN", "FXFM2", "FXFM3", "FXRNG", "FXPHS",
	"GLSTP", "GLHLD", "GLMSK", "GLXOR", "GLSHF", "GLDRP", "GLNSE", "GLCHR", "USER1", "USER2", "USER3", "USER4"};
const char* SMODE_NAMES[NSMODE] = {"SWEEP", "FWD", "REV", "SAW", "RAMP", "TRI", "SINE", "RANDOM", "SMOOTH", "STEP 2", "STEP 3", "STEP 4", "STEP 8", "BOUNCE", "EXP", "LOG"};
const char* FTYPE_NAMES[NFTYPE] = {"OFF", "LPF", "HPF", "BPF", "LSF", "HSF", "PEQ", "NOTCH"};
const char* TTYPE_NAMES[NTTYPE] = {"SINE", "PULSE", "H.SAW", "BURST", "CLICK", "SNAP", "METAL", "WOOD", "ZAP", "CRACK"};
const char* EFXRT_NAMES[NEFXRT] = {"PAR", "SER", "SER-M", "PAR-M", "SPLIT"};
const char* SNIP_NAMES[NSNIP] = {"1/1", "1/2", "1/4", "1/8", "1/12", "1/16", "1/24", "1/32", "1/48", "1/64", "1/128"};
static const char* NTYPE_N[NNTYPE] = {"WHITE", "PINK", "BROWN", "PURPLE", "RES", "CLK8"};
// mod targets: OFF, then the live ones (the mod envelope's; pressure moves them while a note sounds), then the
// ones a hit sets as it starts (velocity, and pressure at the hit). 65 in all.
static const int MT_P[NMT] = {-1,
	P_TUNE, P_POS, P_O2POS, P_O2SEMI, P_FM, P_FCUT, P_COLOR, P_O2, P_NOISE, P_WAVE, P_FRES, P_SCAN, P_O2SCAN, P_TICK, P_DRIVE, P_LEVEL, P_PAN, P_BODY,
	P_M1, P_M2, P_M3, P_M4, P_M5, P_M6, P_M7, P_M8,
	P_DECAY, P_DROP, P_PTIME, P_SHAPE, P_CLICK, P_NDEC, P_SEND, P_STIME, P_WDEC, P_O2DEC, P_O2FM, P_O2FINE, P_TTONE, P_TDEC, P_FENV, P_FATK, P_FDEC, P_FGAIN,
	P_MAMT, P_MATK, P_MDEC, P_TABLE, P_O2TAB, P_CRUSH, P_FILTER, P_RES, P_SDEC, P_STONE, P_PENV, P_SDRV, P_BCUT, P_BRES, P_BENV, P_BACC,
	P_AATK, P_ADEC, P_AREL, P_ACURV, P_ACLIP};
static const char* MT_N[NMT] = {"OFF",
	"PITCH", "O1 POS", "O2 POS", "O2 PITCH", "FM", "CUTOFF", "N.COLOR", "O2 LVL", "NOISE", "WAVE", "F.RES", "SCAN 1", "SCAN 2", "TICK", "DRIVE", "LEVEL", "PAN", "BODY",
	"MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "MACRO 5", "MACRO 6", "MACRO 7", "MACRO 8",
	"DECAY", "DROP", "FALL", "SHAPE", "CLICK", "N.DEC", "SEND", "S.TIME", "W.DEC", "O2 DEC", "O2 FM", "O2 FINE", "T.TONE", "T.DEC", "F.ENV", "F.ATK", "F.DEC", "F.GAIN",
	"M.AMT", "M.ATK", "M.DEC", "TABLE", "O2 TAB", "CRUSH", "LOWPASS", "N.RES", "D.DEC", "D.TONE", "P.ENV", "D.DRIVE", "303 CUT", "303 RES", "303 ENV", "303 ACC",
	"A.ATK", "A.DEC", "A.REL", "CURVE", "CLIP"};
#define MDEST_N (MT_N + 1)
static const char* NMODE_N[7] = {"LP", "BP", "HP", "GB", "GB7", "MTL", "BELL"};
static const char* RATE_N[NRATE] = {"1/1", "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64"};
static const float RATE_M[NRATE] = {16.f, 8.f, 16.f / 3.f, 4.f, 8.f / 3.f, 2.f, 4.f / 3.f, 1.f, 2.f / 3.f, 0.5f, 1.f / 3.f, 0.25f};   // a step, in 16ths
#define RATE_1_16 7
static float stepsPerSample(void);
static const int DTIME_S[6] = {1, 2, 3, 4, 6, 8};

const char* SKIT_NAMES[NSKIT] = {"808", "909", "LOFI", "CHIP", "PERC", "WAVE"};
static const char* SSND_D[NSSND] = {"KICK", "SNARE", "CL HAT", "OP HAT", "CLAP", "RIM", "LO TOM", "HI TOM", "BELL", "CRASH"};
static const char* SSND_P[NSSND] = {"SHAKER", "MARACA", "CABASA", "TAMB", "GUIRO", "CLAVES", "CONGA L", "CONGA H", "BONGO", "WOOD"};
int gFmtTrk;
static const char* BWAVE_N0[NBWAVE] = {"SQLCH", "SAW", "SQUARE"};
const char* SCALE_NAMES[NSCALE] = {
	"CHROMA", "MAJOR", "MINOR", "DORIAN", "PHRYG", "LYDIAN", "MIXO", "HARM MIN", "PENT MAJ", "PENT MIN", "BLUES", "ACID",
	"RAGA 1", "RAGA 2", "RAGA 3", "ARABIC", "SPANISH", "GYPSY", "MIN GYPS", "EGYPTIAN",
	"HAWAIIAN", "PELOG", "HIRAJOSH", "IN-SEN", "IWATO", "KUMOI", "MIYAKO", "RYUKYU",
	"CHINESE", "WHOLE TN", "DIM WH", "5TH INT"
};
static const u8 SCALE_IV[NSCALE][13] = {   // semitones in an octave, then 12
	{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}, {0, 2, 4, 5, 7, 9, 11, 12}, {0, 2, 3, 5, 7, 8, 10, 12}, {0, 2, 3, 5, 7, 9, 10, 12},
	{0, 1, 3, 5, 7, 8, 10, 12}, {0, 2, 4, 6, 7, 9, 11, 12}, {0, 2, 4, 5, 7, 9, 10, 12}, {0, 2, 3, 5, 7, 8, 11, 12},
	{0, 2, 4, 7, 9, 12}, {0, 3, 5, 7, 10, 12}, {0, 3, 5, 6, 7, 10, 12}, {0, 1, 3, 5, 7, 10, 12},
	{0, 1, 4, 5, 7, 8, 11, 12}, {0, 1, 4, 6, 7, 9, 11, 12}, {0, 1, 3, 6, 7, 8, 11, 12}, {0, 2, 4, 5, 6, 8, 10, 12},
	{0, 1, 3, 4, 5, 7, 8, 10, 12}, {0, 1, 4, 5, 7, 8, 10, 12}, {0, 2, 3, 6, 7, 8, 11, 12}, {0, 2, 5, 7, 10, 12},
	{0, 2, 3, 5, 7, 9, 11, 12}, {0, 1, 3, 7, 8, 12}, {0, 2, 3, 7, 8, 12}, {0, 1, 5, 7, 10, 12},
	{0, 1, 5, 6, 10, 12}, {0, 2, 3, 7, 9, 12}, {0, 1, 5, 7, 8, 12}, {0, 4, 5, 7, 11, 12},
	{0, 4, 6, 7, 11, 12}, {0, 2, 4, 6, 8, 10, 12}, {0, 2, 3, 5, 6, 8, 9, 11, 12}, {0, 7, 12}
};
int engScaleNote(int scale, int key, int oct, int i) {   // like CyDrums' PAD mode: the scale's notes only, up from KEY in OCT
	if (scale < 0 || scale >= NSCALE) scale = 0;
	const u8* iv = SCALE_IV[scale]; int n = 0; while (iv[n + 1] != 12) n++; n++;   // notes per octave
	int note = 60 + (oct - 5) * 12 + key + (i / n) * 12 + iv[i % n];
	return note < 1 ? 1 : note > 127 ? 127 : note;
}
void engNoteName(int note, char* o) {
	static const char* NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	int k = 0; const char* a = NN[note % 12]; while (*a) o[k++] = *a++; int oc = note / 12 - 1; if (oc < 0) { o[k++] = '-'; oc = -oc; } o[k++] = (char)('0' + oc % 10); o[k] = 0;
}
void fmtGate(int g, char* o) {   // g / 4 steps: 1/4, 1/2, 3/4, 1, 1.25 ...
	int k = 0; if (g >= 4) k = mm_itoa(g / 4, o);
	if (g % 4) { if (g >= 4) o[k++] = '.'; else o[k++] = '0', o[k++] = '.'; static const char* F[4] = {"", "25", "5", "75"}; const char* f = F[g % 4]; while (*f) o[k++] = *f++; }
	o[k++] = 'S'; o[k++] = 'T'; o[k] = 0;
}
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
static float tickHz(float v) { return 200.f * mm_exp2(v * 5.3f); }      // 200 Hz .. 8 kHz
static float envAtk(float v) { return 0.0005f + 0.002f * mm_exp2(v * 10.f) - 0.002f; }   // 0.5 ms .. 2 s
static float envDec(float v) { return 0.005f * mm_exp2(v * 10.f); }     // 5 ms .. 5 s
static void fmtHz(float hz, char* o) { int k; if (hz >= 1000.f) { int d = (int)(hz / 100.f + 0.5f); k = mm_itoa(d / 10, o); if (d < 100) { o[k++] = '.'; k += mm_itoa(d % 10, o + k); } o[k++] = 'K'; } else { k = mm_itoa((int)(hz + 0.5f), o); o[k++] = 'H'; o[k++] = 'Z'; } o[k] = 0; }

void engFmtParam(int idx, float v, char* o, int n) {
	(void)n;
	switch (idx) {
	case P_TABLE: case P_O2TAB: mm_str(o, n, TABLE_SHORT[pstep(v, NTAB)], 0, 0); return;
	case P_O2: case P_TICK: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } fmtPct(v, o); return;
	case P_O2SEMI: { int i = pstep(v, 49) - 24, k = 0; if (i > 0) o[k++] = '+'; k += mm_itoa(i, o + k); o[k++] = 'S'; o[k++] = 'T'; o[k] = 0; return; }
	case P_O2FINE: { int i = (int)((v - 0.5f) * 100.f + (v >= 0.5f ? 0.5f : -0.5f)), k = 0; if (i > 0) o[k++] = '+'; k += mm_itoa(i, o + k); o[k++] = 'C'; o[k] = 0; return; }
	case P_O2SCAN: case P_FENV: case P_MAMT: case P_MAMT2: fmtBip(v, o); return;
	case P_O2STIME: fmtMs(tScan(v) * 4.f, o); return;
	case P_O2SMODE: case P_O1SMODE: mm_str(o, n, SMODE_NAMES[pstep(v, NSMODE)], 0, 0); return;
	case P_O2DEC: fmtMs(tDecay(v), o); return;
	case P_NTYPE: mm_str(o, n, NTYPE_N[pstep(v, NNTYPE)], 0, 0); return;
	case P_TTONE: fmtHz(tickHz(v), o); return;
	case P_TDEC: fmtMs(0.0005f * mm_exp2(v * 6.f), o); return;
	case P_TTYPE: mm_str(o, n, TTYPE_NAMES[pstep(v, NTTYPE)], 0, 0); return;
	case P_FTYPE: mm_str(o, n, FTYPE_NAMES[pstep(v, NFTYPE)], 0, 0); return;
	case P_FCUT: fmtHz(20.f * mm_exp2(v * 9.966f), o); return;
	case P_FGAIN: { int i = (int)((v - 0.5f) * 36.f + (v >= 0.5f ? 0.5f : -0.5f)), k = 0; if (i > 0) o[k++] = '+'; k += mm_itoa(i, o + k); o[k++] = 'D'; o[k++] = 'B'; o[k] = 0; return; }
	case P_FATK: case P_MATK: fmtMs(envAtk(v), o); return;
	case P_FDEC: case P_MDEC: fmtMs(envDec(v), o); return;
	case P_MDEST: case P_MDEST2: case P_V1D: case P_V2D: case P_P1D: case P_P2D: {
		int d = idx == P_MDEST ? pstep(v, NMDEST) + 1 : idx == P_MDEST2 ? pstep(v, NMDEST + 1) : pstep(v, NMT);
		int t = gFmtTrk >= 0 && gFmtTrk < NTRK ? gFmtTrk : 0;
		if (d >= 19 && d <= 26 && pstep(gSong.p[t][P_STRUCT], NSTRUCT)) { mm_str(o, n, engMacroName(t, d - 19), 0, 0); return; }
		mm_str(o, n, MT_N[d], 0, 0); return; }
	case P_MDEL: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } fmtMs(0.002f * mm_exp2(v * 10.f), o); return;
	case P_VTHRS: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } { int k = mm_itoa((int)(v * 100.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
	case P_ASPD: if (v < 0.01f) { mm_str(o, n, "INST", 0, 0); return; } fmtMs(0.01f * mm_exp2(v * 6.9f), o); return;
	case P_WTFREE: mm_str(o, n, pstep(v, 2) ? "FREE" : "RETR", 0, 0); return;
	case P_V1A: case P_V2A: case P_P1A: case P_P2A: fmtBip(v, o); return;
	case P_MLOOP: mm_str(o, n, pstep(v, 2) ? "LOOP" : "ONE", 0, 0); return;
	case P_STRUCT: mm_str(o, n, engStructShort(pstep(v, NSTRUCT)), 0, 0); return;
	case P_LEGATO: mm_str(o, n, pstep(v, 2) ? "ON" : "OFF", 0, 0); return;
	case P_SGLIDE: if (v < 0.005f) { mm_str(o, n, "OFF", 0, 0); return; } fmtMs(0.005f + v * v * 0.8f, o); return;
	case P_AATK: fmtMs(envAtk(v), o); return;
	case P_ADEC: fmtMs(envDec(v), o); return;
	case P_AREL: fmtMs(0.03f * mm_exp2(v * 7.4f), o); return;
	case P_ACURV: if (v < 0.03f) { mm_str(o, n, "EXP", 0, 0); return; } fmtPct(v, o); return;
	case P_ACLIP: case P_DRIFT: case P_CHAOS: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } fmtPct(v, o); return;
	case P_QTIZE: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } { int k = mm_itoa((int)(v * 100.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
	case P_TRANSP: { int i = pstep(v, 49) - 24, k = 0; if (i > 0) o[k++] = '+'; k += mm_itoa(i, o + k); o[k++] = 'S'; o[k++] = 'T'; o[k] = 0; return; }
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
	case P_RATE: mm_str(o, n, RATE_N[pstep(v, NRATE)], 0, 0); return;
	case P_DIR: { static const char* DN[NDIR] = {"FWD", "REV", "PING", "PP2", "RND", "STUT", "DRNK", "SKIP", "CONV"}; mm_str(o, n, DN[pstep(v, NDIR)], 0, 0); return; }
	case P_RNDSTP: mm_itoa(pstep(v, 16) + 1, o); return;
	case P_TSWING: if (v < 0.02f) { mm_str(o, n, "GLOBAL", 0, 0); return; } { int k = mm_itoa(50 + (int)((v - 0.02f) / 0.98f * 25.f + 0.5f), o); o[k++] = '%'; o[k] = 0; } return;
	case P_DICE: { int k = mm_itoa(25 + (int)(v * 75.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
	case P_BUS: { static const char* B[3] = {"DRY", "EFX 1", "EFX 2"}; mm_str(o, n, B[pstep(v, 3)], 0, 0); return; }
	case P_SCK: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } fmtPct(v, o); return;
	case P_SCDUCK: fmtPct(v, o); return;
	case P_PATVOL: { int pc = (int)(v / 0.75f * 100.f + 0.5f); int k = mm_itoa(pc, o); o[k++] = '%'; o[k] = 0; return; }
	case P_MNOTE: { int m = pstep(v, 129); if (!m) { mm_str(o, n, "AUTO", 0, 0); return; } engNoteName(m - 1, o); return; }
	case P_GATE: { int g = pstep(v, 33); if (!g) { mm_str(o, n, "AUTO", 0, 0); return; } fmtGate(g, o); return; }
	case P_SYR: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } fmtPct(v, o); return;
	case P_SKIT: mm_str(o, n, SKIT_NAMES[pstep(v, NSKIT)], 0, 0); return;
	case P_SSND: { int t = gFmtTrk >= 0 && gFmtTrk < NTRK ? gFmtTrk : 0; mm_str(o, n, (pstep(gSong.p[t][P_SKIT], NSKIT) == 4 ? SSND_P : SSND_D)[pstep(v, NSSND)], 0, 0); return; }
	case P_PENV: { int i = (int)((v - 0.5f) * 72.f + (v >= 0.5f ? 0.5f : -0.5f)); int k = 0; if (i > 0) o[k++] = '+'; k += mm_itoa(i, o + k); o[k++] = 'S'; o[k++] = 'T'; o[k] = 0; return; }
	case P_PDEC: fmtMs(0.002f * mm_exp2(v * 8.f), o); return;
	case P_SDEC: { int k = mm_itoa((int)(mm_exp2((v - 0.5f) * 4.f) * 100.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
	case P_STONE: fmtBip(v, o); return;
	case P_BASS: if (v < 0.01f) { mm_str(o, n, "OFF", 0, 0); return; } fmtPct(v, o); return;
	case P_BWAVE: mm_str(o, n, BWAVE_N0[pstep(v, NBWAVE)], 0, 0); return;
	case P_BCUT: { float hz = 30.f * mm_exp2(v * 9.058f); if (hz >= 1000.f) { int k = mm_itoa((int)(hz / 100.f + 0.5f) / 10, o); o[k++] = '.'; k += mm_itoa((int)(hz / 100.f + 0.5f) % 10, o + k); o[k++] = 'K'; o[k] = 0; } else { int k = mm_itoa((int)(hz + 0.5f), o); o[k++] = 'H'; o[k++] = 'Z'; o[k] = 0; } return; }
	case P_BDEC: fmtMs(0.03f * mm_exp2(v * 6.f) * 1.6f, o); return;
	case P_GLIDE: fmtMs(0.015f + v * v * 0.25f, o); return;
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
// Per-clip independent length (0 = inherit track P_LEN, 1..128 = custom) packed in exact base-129 integers across P_SN3..P_SN5
int engClipLenRaw(int pat, int trk) {
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return 0;
	int slot = pat < 3 ? P_SN3 : pat < 6 ? P_SN4 : P_SN5;
	int sub = pat < 3 ? pat : pat < 6 ? pat - 3 : pat - 6;
	int v = (int)(gSong.p[trk][slot] + 0.5f);
	if (v <= 0) return 0;
	for (int k = 0; k < sub; k++) v /= 129;
	int len = v % 129;
	return (len >= 1 && len <= NSTEP) ? len : 0;
}
int engClipLen(int pat, int trk) {
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return engTrackLen(trk < 0 ? 0 : trk >= NTRK ? NTRK - 1 : trk);
	int raw = engClipLenRaw(pat, trk);
	return raw > 0 ? raw : engTrackLen(trk);
}
void engSetClipLen(int pat, int trk, int len) {
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return;
	if (len < 0) len = 0;
	if (len > NSTEP) len = NSTEP;
	int slot = pat < 3 ? P_SN3 : pat < 6 ? P_SN4 : P_SN5;
	int base = pat < 3 ? 0 : pat < 6 ? 3 : 6;
	int cnt = pat < 6 ? 3 : 2;
	int vals[3] = {0, 0, 0};
	for (int k = 0; k < cnt; k++) vals[k] = engClipLenRaw(base + k, trk);
	vals[pat - base] = len;
	int packed = vals[0] + vals[1] * 129 + vals[2] * 129 * 129;
	gSong.p[trk][slot] = (float)packed;
	__sync_synchronize();
}
int engClipHasHits(int pat, int trk) {
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return 0;
	int len = engClipLen(pat, trk);
	const Step* s = gSong.pat[pat].s[trk];
	for (int i = 0; i < len; i++) {
		if (s[i].on) return 1;
	}
	return 0;
}
int engPlayLen(int t) {
	int cp = engActivePat(t);
	int len = cp >= 0 ? engClipLen(cp, t) : engTrackLen(t);
	float f = gPerfLen;
	if (f >= 0.995f) return len;
	if (f < 0.01f) f = 0.01f;
	int n = (int)((float)len * f + 0.5f);
	if (n < 1) n = 1;
	if (n > len) n = len;
	return n;
}
static void clipApplyTrack(int t, int pat, double atPos, int trigMode) {
	if (t < 0 || t >= NTRK) return;
	if (trigMode == CLM_HOLD || trigMode == CLM_1SHOT) {
		if (!gClipOneShot[t] && !((gClipHoldMask >> t) & 1)) {
			gClipPrev[t] = gClipPlay[t];
		}
	}
	gClipPlay[t] = (s8)pat;
	gClipQueue[t] = -2;
	gClipOneShot[t] = (u8)(trigMode == CLM_1SHOT && pat >= 0);
	if (trigMode != CLM_LEGATO) gClipOrig[t] = atPos;
	if (pat < 0) engNoteOff(t);
}
void engClipInit(void) {
	gClipMode = 0;
	gClipQuant = CLQ_1BAR;
	gClipTrig = CLM_LATCH;
	gClipEmptyStop = 1;
	gClipSceneQ = -1;
	gClipHoldMask = 0;
	for (int t = 0; t < NTRK; t++) {
		gClipPlay[t] = (s8)(gSong.curPat % NPAT);
		gClipQueue[t] = -2;
		gClipPrev[t] = -1;
		gClipOneShot[t] = 0;
		gClipOrig[t] = 0.0;
	}
	__sync_synchronize();
}
void engClipEnter(void) {
	if (gClipMode) return;
	int cur = gSong.curPat % NPAT;
	for (int t = 0; t < NTRK; t++) {
		gClipPlay[t] = (s8)cur;
		gClipQueue[t] = -2;
		gClipPrev[t] = (s8)cur;
		gClipOneShot[t] = 0;
		gClipOrig[t] = 0.0;
	}
	gClipSceneQ = -1;
	gClipHoldMask = 0;
	gSong.songOn = 0;
	gQueuedPat = -1;
	__sync_synchronize();
	gClipMode = 1;
}
void engClipLaunch(int t, int pat) {
	if (t < 0 || t >= NTRK) return;
	engClipEnter();
	int tm = gClipTrig;
	if (tm == CLM_MARCH && pat >= 0 && pat == gClipPlay[t]) {
		for (int k = 1; k < NPAT; k++) {
			int np = (pat + k) % NPAT;
			if (engClipHasHits(np, t)) { pat = np; break; }
		}
	}
	if (pat >= 0 && !engClipHasHits(pat, t) && gClipEmptyStop) pat = -1;
	if (pat < -1) pat = -1;
	if (pat >= NPAT) pat = NPAT - 1;
	if (tm == CLM_HOLD && pat >= 0) {
		if (!((gClipHoldMask >> t) & 1)) gClipPrev[t] = gClipPlay[t];
		gClipHoldMask |= (u8)(1u << t);
	}
	if (!gPlaying || gClipQuant == CLQ_FREE) {
		clipApplyTrack(t, pat, gPlaying ? gPos16 : 0.0, tm);
		__sync_synchronize();
		return;
	}
	if (gClipQueue[t] == pat && tm != CLM_HOLD) {
		gClipQueue[t] = -2;   // second tap cancels pending launch
	} else {
		gClipQueue[t] = (s8)pat;
	}
	__sync_synchronize();
}
void engClipRelease(int t) {
	if (t < 0 || t >= NTRK) return;
	if (!((gClipHoldMask >> t) & 1)) return;
	gClipHoldMask &= (u8)~(1u << t);
	int prev = gClipPrev[t];
	if (!gPlaying || gClipQuant == CLQ_FREE) {
		gClipPlay[t] = (s8)prev;
		gClipQueue[t] = -2;
		gClipOneShot[t] = 0;
		if (prev < 0) engNoteOff(t);
	} else {
		gClipQueue[t] = (s8)prev;
	}
	__sync_synchronize();
}
void engClipStop(int t, int immediate) {
	if (t < 0 || t >= NTRK) return;
	engClipEnter();
	gClipHoldMask &= (u8)~(1u << t);
	if (immediate || !gPlaying || gClipQuant == CLQ_FREE) {
		clipApplyTrack(t, -1, gPlaying ? gPos16 : 0.0, CLM_LATCH);
	} else {
		gClipQueue[t] = (gClipQueue[t] == -1) ? -2 : -1;
	}
	__sync_synchronize();
}
void engClipStopAll(int immediate) {
	engClipEnter();
	gClipSceneQ = -1;
	gClipHoldMask = 0;
	for (int t = 0; t < NTRK; t++) {
		if (immediate || !gPlaying || gClipQuant == CLQ_FREE) {
			clipApplyTrack(t, -1, gPlaying ? gPos16 : 0.0, CLM_LATCH);
		} else {
			gClipQueue[t] = -1;
		}
	}
	__sync_synchronize();
}
void engSceneLaunch(int scene) {
	if (scene < 0 || scene >= NPAT) return;
	engClipEnter();
	gSong.curPat = scene;
	gClipHoldMask = 0;
	int imm = (!gPlaying || gClipQuant == CLQ_FREE);
	gClipSceneQ = imm ? -1 : (s8)scene;
	for (int t = 0; t < NTRK; t++) {
		int target = -2;
		if (engClipHasHits(scene, t)) target = scene;
		else if (gClipEmptyStop) target = -1;
		if (target == -2) continue;
		if (imm) clipApplyTrack(t, target, gPlaying ? gPos16 : 0.0, gClipTrig == CLM_LEGATO ? CLM_LEGATO : CLM_LATCH);
		else gClipQueue[t] = (s8)target;
	}
	__sync_synchronize();
}
void engClipCopy(int trk, int srcPat, int dstPat) {
	if (trk < 0 || trk >= NTRK || srcPat < 0 || srcPat >= NPAT || dstPat < 0 || dstPat >= NPAT || srcPat == dstPat) return;
	mm_cpy(gSong.pat[dstPat].s[trk], gSong.pat[srcPat].s[trk], sizeof(Step) * NSTEP);
	engSetClipLen(dstPat, trk, engClipLenRaw(srcPat, trk));
	engLockClear(dstPat, trk, -1, -1);
	int nl = gSong.nlocks[srcPat];
	for (int i = 0; i < nl; i++) {
		const Lock* L = &gSong.locks[srcPat][i];
		if (L->trk == trk) engLockSet(dstPat, trk, L->step, L->par, (float)L->val / 255.f);
	}
	__sync_synchronize();
}
void engClipClear(int trk, int pat) {
	if (trk < 0 || trk >= NTRK || pat < 0 || pat >= NPAT) return;
	for (int i = 0; i < NSTEP; i++) {
		Step* d = &gSong.pat[pat].s[trk][i];
		mm_set(d, 0, sizeof(*d));
		d->vel = 100;
		d->ratchet = 1;
		d->chance = 100;
	}
	engLockClear(pat, trk, -1, -1);
	engSetClipLen(pat, trk, 0);
	__sync_synchronize();
}
int engClipCapture(int dstScene) {
	if (dstScene < 0) {
		for (int p = 0; p < NPAT; p++) {
			int any = 0;
			for (int t = 0; t < NTRK; t++) {
				if (engClipHasHits(p, t)) { any = 1; break; }
			}
			if (!any) { dstScene = p; break; }
		}
		if (dstScene < 0) return -1;
	}
	if (dstScene >= NPAT) return -1;
	for (int t = 0; t < NTRK; t++) {
		int src = engActivePat(t);
		if (src < 0) engClipClear(t, dstScene);
		else if (src != dstScene) engClipCopy(t, src, dstScene);
	}
	return dstScene;
}
float engClipQuantPhase(void) {
	if (!gPlaying) return 0.f;
	double q = CLQ_G[gClipQuant % NCLQ];
	if (q <= 0.5) return 0.f;
	double rem = gPos16 - floorx(gPos16 / q) * q;
	float f = (float)(rem / q);
	return f < 0.f ? 0.f : f > 1.f ? 1.f : f;
}
float engClipProgress(int t) {
	if (t < 0 || t >= NTRK) return 0.f;
	int cp = engActivePat(t);
	if (cp < 0) return 0.f;
	int len = engPlayLen(t);
	if (len <= 1) return 0.f;
	float rm = RATE_M[pstep(gSong.p[t][P_RATE], NRATE)];
	double rel = (gPlaying ? gPos16 : 0.0) - (gClipMode ? gClipOrig[t] : 0.0);
	if (rel < 0.0) rel = 0.0;
	double span = (double)len * (double)rm;
	double pos = rel - floorx(rel / span) * span;
	float f = (float)(pos / span);
	return f < 0.f ? 0.f : f > 1.f ? 1.f : f;
}
float engPatVol(int pat) {
	if (pat < 0 || pat >= NPAT) return 1.f;
	if (gSong.p[pat][P_EXINIT] < 0.5f) return 1.f;
	return gSong.p[pat][P_PATVOL] * (1.f / 0.75f);
}
void engSetPatVol(int pat, float v) {
	if (pat < 0 || pat >= NPAT) return;
	v = clampf(v, 0.f, 1.f);
	if (gSong.p[pat][P_EXINIT] < 0.5f) {
		gSong.p[pat][P_SCDUCK] = 1.f;
		gSong.p[pat][P_EXINIT] = 1.f;
	}
	gSong.p[pat][P_PATVOL] = v;
	__sync_synchronize();
}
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
void engTrackShift(int pat, int trk, int dir) {   // SHF < / >: the steps (and their pool locks) slide round within the track's length
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return;
	int len = engClipLen(pat, trk); if (len < 2 || len > NSTEP) return;
	Step* row = gSong.pat[pat].s[trk];
	if (dir < 0) { Step f = row[0]; for (int i = 0; i < len - 1; i++) row[i] = row[i + 1]; row[len - 1] = f; }
	else { Step l = row[len - 1]; for (int i = len - 1; i > 0; i--) row[i] = row[i - 1]; row[0] = l; }
	Lock* L = gSong.locks[pat]; int nl = gSong.nlocks[pat] < NLOCK ? gSong.nlocks[pat] : NLOCK;
	for (int k = 0; k < nl; k++) if (L[k].trk == trk && L[k].step < len) L[k].step = (u8)((L[k].step + (dir < 0 ? len - 1 : 1)) % len);
	__sync_synchronize();
}
void engEuclid(int pat, int trk, int pulses, int rot) {   // EUC: pulses spread as evenly as they go (Bresenham), rotated; the other steps go off
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return;
	int len = engClipLen(pat, trk); if (len < 1 || len > NSTEP) return;
	pulses = pulses < 0 ? 0 : pulses > len ? len : pulses;
	rot = ((rot % len) + len) % len;
	Step* row = gSong.pat[pat].s[trk];
	for (int i = 0; i < len; i++) {
		int k = (i + len - rot) % len;
		int on = pulses > 0 && (k * pulses) % len < pulses;   // the Bresenham line: a hit wherever the count steps up
		Step* st = &row[i];
		if (on) { if (st->on != STEP_TRIG) { st->on = STEP_TRIG; if (!st->vel) st->vel = 100; if (!(st->ratchet & RATCH_CNT)) st->ratchet = (u8)((st->ratchet & 0xF0) | 1); if (!st->chance) st->chance = 100; } }
		else if (st->on == STEP_TRIG) st->on = STEP_OFF;
	}
	__sync_synchronize();
}
void engLockClear(int pat, int trk, int step, int par) {
	Lock* L = gSong.locks[pat]; int n = gSong.nlocks[pat], k = 0;
	for (int i = 0; i < n; i++) if (!(L[i].trk == trk && (step < 0 || L[i].step == step) && (par < 0 || L[i].par == par))) L[k++] = L[i];
	gSong.nlocks[pat] = (u8)k;
}
int engStepHasLocks(int pat, int trk, int step) {
	const Lock* L = gSong.locks[pat]; int n = gSong.nlocks[pat];
	for (int i = 0; i < n; i++) if (L[i].trk == trk && L[i].step == step) return 1;
	return 0;
}
int engParamHasLocks(int pat, int trk, int par) {
	const Lock* L = gSong.locks[pat]; int n = gSong.nlocks[pat];
	for (int i = 0; i < n; i++) if (L[i].trk == trk && L[i].par == par) return 1;
	return 0;
}
int engTrackDouble(int pat, int trk) {   // double track length (up to NSTEP), copying steps + parameter locks
	int len = engTrackLen(trk);
	if (len >= NSTEP) return len;
	int nlen = len * 2;
	if (nlen > NSTEP) nlen = NSTEP;
	Step* row = gSong.pat[pat].s[trk];
	for (int i = len; i < nlen; i++) row[i] = row[i - len];
	int n = gSong.nlocks[pat];
	for (int i = 0; i < n; i++) {
		Lock L = gSong.locks[pat][i];
		if (L.trk == trk && L.step < len && (int)L.step + len < nlen)
			engLockSet(pat, trk, (int)L.step + len, L.par, (float)L.val / 255.f);
	}
	gSong.p[trk][P_LEN] = (float)(nlen - 1) / (float)(NSTEP - 1);
	__sync_synchronize();
	return nlen;
}
int engTrackSpread(int trk) {   // finer steps, same groove: every pattern's step i moves to 2i (its locks too), length x2
	int len = engTrackLen(trk);
	if (trk < 0 || trk >= NTRK || len * 2 > NSTEP) return 0;
	for (int pat = 0; pat < NPAT; pat++) {
		Step* row = gSong.pat[pat].s[trk];
		for (int i = len - 1; i >= 0; i--) { row[2 * i] = row[i]; mm_set(&row[2 * i + 1], 0, sizeof(Step)); }
		for (int i = 0; i < len; i++) { Step* e = &row[2 * i + 1]; e->vel = 100; e->ratchet = 1; e->chance = 100; }
		Lock* L = gSong.locks[pat];
		for (int i = 0; i < gSong.nlocks[pat]; i++) if (L[i].trk == trk) L[i].step = (u8)(L[i].step * 2);
		for (int i = 0; i < len; i++) {   // a step is half as long now: nudges and gates double (in steps), a big nudge lands on the new step beside it
			Step* e = &row[2 * i];
			if (e->gate & STEP_GATE) { int g2 = (e->gate & STEP_GATE) * 2; e->gate = (u8)((e->gate & STEP_CLR) | (g2 > STEP_GATE ? STEP_GATE : g2)); }
			int n = e->nudge * 2, to = 2 * i;
			if (n > 37 && to + 1 < len * 2 && !row[to + 1].on) { to++; n -= 75; }
			else if (n < -37 && to > 0 && !row[to - 1].on) { to--; n += 75; }
			e->nudge = (s8)(n > 60 ? 60 : n < -60 ? -60 : n);
			if (to != 2 * i) { row[to] = *e; mm_set(e, 0, sizeof(Step)); e->vel = 100; e->ratchet = 1; e->chance = 100;
				for (int k = 0; k < gSong.nlocks[pat]; k++) if (L[k].trk == trk && L[k].step == 2 * i) L[k].step = (u8)to; }
		}
	}
	gSong.p[trk][P_LEN] = (float)(len * 2 - 1) / (float)(NSTEP - 1);
	__sync_synchronize();
	return len * 2;
}
int engPageCopy(int pat, int trk, int srcPage, int dstPage) {
	if (pat < 0 || pat >= NPAT || trk < 0 || trk >= NTRK) return 0;
	if (srcPage < 0 || srcPage >= 8 || dstPage < 0 || dstPage >= 8 || srcPage == dstPage) return 0;
	int s0 = srcPage * 16, d0 = dstPage * 16;
	Step* row = gSong.pat[pat].s[trk];
	for (int i = 0; i < 16; i++) {
		row[d0 + i] = row[s0 + i];
		engLockClear(pat, trk, d0 + i, -1);
	}
	int n = gSong.nlocks[pat];
	for (int i = 0; i < n; i++) {
		Lock L = gSong.locks[pat][i];
		if (L.trk == trk && L.step >= s0 && L.step < s0 + 16) {
			engLockSet(pat, trk, d0 + ((int)L.step - s0), L.par, (float)L.val / 255.f);
		}
	}
	int need = d0 + 16;
	int cur = engTrackLen(trk);
	if (need > cur) {
		gSong.p[trk][P_LEN] = (float)(need - 1) / (float)(NSTEP - 1);
		cur = need;
	}
	__sync_synchronize();
	return cur;
}
static u8 swapBit(u8 m, int a, int b) {
	int ba = (m >> a) & 1, bb = (m >> b) & 1;
	m &= (u8)~((1u << a) | (1u << b));
	if (bb) m |= (u8)(1u << a);
	if (ba) m |= (u8)(1u << b);
	return m;
}
int engTrackSwap(int tA, int tB) {
	if (tA < 0 || tA >= NTRK || tB < 0 || tB >= NTRK || tA == tB) return 0;
	float tp[NP];
	float pvA = gSong.p[tA][P_PATVOL], pvB = gSong.p[tB][P_PATVOL];
	mm_cpy(tp, gSong.p[tA], sizeof(tp));
	mm_cpy(gSong.p[tA], gSong.p[tB], sizeof(tp));
	mm_cpy(gSong.p[tB], tp, sizeof(tp));
	gSong.p[tA][P_PATVOL] = pvA;
	gSong.p[tB][P_PATVOL] = pvB;
	char tn[8];
	mm_cpy(tn, gSong.name[tA], 8);
	mm_cpy(gSong.name[tA], gSong.name[tB], 8);
	mm_cpy(gSong.name[tB], tn, 8);
	float td = gSong.dtype[tA];
	gSong.dtype[tA] = gSong.dtype[tB];
	gSong.dtype[tB] = td;
	gSong.mute = swapBit(gSong.mute, tA, tB);
	gSolo = swapBit(gSolo, tA, tB);
	for (int p = 0; p < NPAT; p++) {
		gSong.patMute[p] = swapBit(gSong.patMute[p], tA, tB);
		Step ts[NSTEP];
		mm_cpy(ts, gSong.pat[p].s[tA], sizeof(ts));
		mm_cpy(gSong.pat[p].s[tA], gSong.pat[p].s[tB], sizeof(ts));
		mm_cpy(gSong.pat[p].s[tB], ts, sizeof(ts));
		int nl = gSong.nlocks[p];
		for (int i = 0; i < nl; i++) {
			if (gSong.locks[p][i].trk == tA) gSong.locks[p][i].trk = (u8)tB;
			else if (gSong.locks[p][i].trk == tB) gSong.locks[p][i].trk = (u8)tA;
		}
	}
	__sync_synchronize();
	return 1;
}

// ---------------------------------------------------------------- wavetables
static void normFrame(float* f) {
	float dc = 0, pk = 0; for (int i = 0; i < TLEN; i++) dc += f[i]; dc /= TLEN;
	for (int i = 0; i < TLEN; i++) { f[i] -= dc; if (fabsf_(f[i]) > pk) pk = fabsf_(f[i]); }
	if (pk > 0) for (int i = 0; i < TLEN; i++) f[i] /= pk;
}
static float sq(float ph, float pw) { ph -= (float)mfloor(ph); return ph < pw ? 1.f : -1.f; }
// the other 56 tables: CRUSH, FOLD, SHAPER, DUTY, MORPH, FORMULA, GLITCH (8 each). Frame 0 is the mildest, 15 the most.
static inline float frc(float x) { return x - (float)mfloor(x); }
static inline float S1(float ph) { return mm_sin(2 * PI * frc(ph)); }
static inline float TRI(float ph) { ph = frc(ph); return 1.f - 4.f * fabsf_(ph - 0.5f); }
static inline float SAW(float ph) { return 2.f * frc(ph) - 1.f; }
static inline float qnt(float y, float lv) { return (float)mfloor(y * lv + 0.5f) / lv; }
static inline float fold(float y) { for (int k = 0; k < 12; k++) { if (y > 1) y = 2 - y; else if (y < -1) y = -2 - y; else break; } return y; }
static u32 gTabSeed;
static inline float trnd(void) { gTabSeed ^= gTabSeed << 13; gTabSeed ^= gTabSeed >> 17; gTabSeed ^= gTabSeed << 5; return (float)(gTabSeed & 0xFFFF) / 32768.f - 1.f; }
static void genTables2(void) {
	for (int f = 0; f < TFR; f++) {
		float x = (float)f / (TFR - 1), lv = mm_exp2(6.f - x * 5.f), g = 1.f + x * 7.f;
		int hold = 1 + (int)(x * 31.f);
		float rnd[16]; gTabSeed = 0x51ED + (u32)f * 131u; for (int k = 0; k < 16; k++) rnd[k] = trnd();
		int perm[8] = {0, 1, 2, 3, 4, 5, 6, 7}; gTabSeed = 0x77AA; for (int k = 0; k < f / 2 && k < 8; k++) { int a = (int)((trnd() + 1.f) * 3.99f), b = 7 - a; int t = perm[a]; perm[a] = perm[b]; perm[b] = t; }
		gTabSeed = 0xC0FFEE + (u32)f;
		for (int i = 0; i < TLEN; i++) {
			float ph = (float)i / TLEN, s = S1(ph), y;
			#define W(n, v) gTables[n][f][i] = (v)
			// CRUSH
			W(8, qnt(s, lv)); W(9, qnt(SAW(ph), lv)); W(10, qnt(TRI(ph), lv));
			{ float phq = (float)mfloor(ph * (float)(64 >> (f / 3))) / (float)(64 >> (f / 3)); W(11, sq(phq + 0.001f, 0.5f) * 0.5f + S1(phq) * 0.5f); }
			W(12, qnt((s + 0.5f * S1(ph * 2) + 0.3f * S1(ph * 3) + 0.2f * S1(ph * 4)) * 0.5f, lv));
			W(13, qnt(gTables[2][f][i], lv));
			W(14, qnt(mm_sin(2 * PI * ph + 2.f * S1(ph * 2)), lv));
			{ int ih = (i / hold) * hold; W(15, S1((float)ih / TLEN)); }
			// FOLD
			W(16, fold(s * g)); W(17, fold(TRI(ph) * g)); W(18, fold(SAW(ph) * g)); W(19, fold((s + 0.5f * S1(ph * 2)) * g));
			W(20, fold(s * g + x * 0.8f)); W(21, fold((s + 0.4f * S1(ph * 3) + 0.25f * S1(ph * 5)) * g)); W(22, fold((s + 0.3f * S1(ph * 3)) * g * 1.2f));
			y = s * g; y = y - 2.f * (float)mfloor((y + 1.f) * 0.5f); W(23, y);
			// SHAPER
			W(24, mtanh(s * (1.f + x * 10.f))); y = s * (1.f + x * 6.f); W(25, y > 1 ? 1 : y < -1 ? -1 : y);
			W(26, s + (2.f * s * s - 1.f - s) * x); W(27, s + (4.f * s * s * s - 3.f * s - s) * x);
			{ float s3 = s * s * s, s5 = s3 * s * s; W(28, s + (16.f * s5 - 20.f * s3 + 5.f * s - s) * x); }
			W(29, s / (fabsf_(s) + 0.02f + (1.f - x) * 0.98f));   // toward a square
			W(30, s + (fabsf_(s) * 2.f - 1.f - s) * x);
			W(31, s * (1.f + x * 2.f) - x * 1.6f * s * s * s);
			// DUTY
			W(32, sq(ph, 0.5f + x * 0.46f));
			{ float w = 1.f - x * 0.9f; W(33, ph < w ? 2.f * ph / w - 1.f : -1.f); }
			{ float w = 0.5f - x * 0.45f; W(34, sq(ph * 2.f, w) * (ph < 0.5f ? 1.f : 0.5f)); W(35, sq(ph * 3.f, w) * (ph < 0.34f ? 1.f : ph < 0.67f ? 0.7f : 0.4f)); }
			{ float k = 2.f + x * 14.f; W(36, (float)mfloor(ph * k) / k * 2.f - 1.f); }
			{ float w = 1.f - x * 0.85f; W(37, ph < w ? S1(ph / w) : 0.f); }
			W(38, SAW(ph) - SAW(ph + 0.5f - x * 0.48f));
			{ float a = 0.5f - x * 0.48f; W(39, ph < a ? 2.f * ph / a - 1.f : 1.f - 2.f * (ph - a) / (1.f - a)); }
			// MORPH
			W(40, s + (SAW(ph) - s) * x); W(41, SAW(ph) + (sq(ph, 0.5f) - SAW(ph)) * x); W(42, sq(ph, 0.5f) + (TRI(ph) - sq(ph, 0.5f)) * x);
			W(43, TRI(ph) + (s - TRI(ph)) * x); W(44, s + (sq(ph, 0.5f) - s) * x);
			{ static const float F1[5] = {7.3f, 5.3f, 2.7f, 5.7f, 3.0f}, F2[5] = {11.f, 18.f, 22.f, 8.5f, 7.f};   // A E I O U, in harmonics of a low voice
			  float u = x * 4.f; int k0 = (int)u; if (k0 > 3) k0 = 3; float w = u - (float)k0, c1 = F1[k0] + (F1[k0 + 1] - F1[k0]) * w, c2 = F2[k0] + (F2[k0 + 1] - F2[k0]) * w, m = 0;
			  for (int h = 1; h <= 26; h++) { float d1 = ((float)h - c1) / 1.6f, d2 = ((float)h - c2) / 2.4f; m += (mm_exp2(-d1 * d1 * 1.44f) + 0.6f * mm_exp2(-d2 * d2 * 1.44f) + 0.15f / (float)h) * S1(ph * (float)h); }
			  W(45, m); }
			W(46, mm_sin(2 * PI * ph + x * 4.f * S1(ph * 4.f)) * (1.f - 0.3f * x) + 0.3f * x * S1(ph * 7.f));
			{ float q = frc(ph * (1.f + 7.f * x)); W(47, (2.f * q - 1.f) * (1.f - ph * 0.3f)); }
			// FORMULA
			W(48, mm_sin(2 * PI * ph + x * 3.f * s));
			{ float a = fabsf_(s), m = a; for (int k = 0; k < (int)(x * 6.f); k++) m *= a; W(49, s < 0 ? -m : m); }
			{ float m = 0; int nh = 1 + f; for (int h = 0; h < nh; h++) { int k = 2 * h + 1; m += S1(ph * (float)k) / (float)k; } W(50, m); }
			{ float m = s; int nh = f; for (int h = 1; h <= nh; h++) m += S1(ph * (float)(2 * h)) / (float)(2 * h) * 1.5f; W(51, m); }
			W(52, mm_sin(2 * PI * ph + x * 5.f * S1(ph * 2.f))); W(53, mm_sin(2 * PI * ph + x * 5.f * S1(ph * 3.f)));
			W(54, x < 0.01f ? s : s * S1(ph * (float)(1 + (int)(x * 7.f + 0.5f))));
			{ float d = 0.5f - x * 0.45f, p2 = ph < d ? ph * 0.5f / d : 0.5f + (ph - d) * 0.5f / (1.f - d); W(55, -mm_sin(2 * PI * p2 + PI * 0.5f)); }
			// GLITCH
			{ int ns = 2 + f; W(56, rnd[(i * ns / TLEN) % 16]); }
			{ int blk = 1 + (int)((rnd[(i * 8 / TLEN) % 16] + 1.f) * (1.f + x * 20.f)); int ih = (i / blk) * blk; W(57, S1((float)ih / TLEN)); }
			{ int v8 = (int)(s * 127.f); int mask = 0xFF << (int)(x * 6.f); W(58, (float)(v8 & mask) / 127.f); }
			{ int a = (int)(SAW(ph) * 127.f) & 0xFF, b = (int)((s * 127.f) * x) & 0xFF; W(59, (float)((signed char)(a ^ b)) / 127.f); }
			{ int seg = i * 8 / TLEN, from = perm[seg]; W(60, S1(((float)from + (float)(i % (TLEN / 8)) / (float)(TLEN / 8)) / 8.f)); }
			{ int seg = i * 16 / TLEN; W(61, rnd[seg] < -1.f + x * 1.4f ? 0.f : s); }
			W(62, s * (1.f - x) + trnd() * x * 0.8f);
			W(63, S1(ph * (1.f + x * 8.f * ph)));   // a chirp inside the cycle
			#undef W
		}
		for (int t = NTAB8; t < NTAB9; t++) normFrame(gTables[t][f]);
	}
}

// ---------------------------------------------------------------- band-limited copies (mipmaps) of every table
// Level l keeps harmonics up to 128 >> l. A voice reads the level whose top harmonic stays under Nyquist at its pitch,
// so high notes don't alias. Same 256 samples a frame at every level: the readers don't change.
#define NMIP 5
static float gMip[NMIP][NTAB][TFR][TLEN];
static float gTw[TLEN / 2][2];   // the FFT's twiddles
static void fft256(float* re, float* im, int inv) {   // in place, radix 2 (inverse: unscaled)
	for (int i = 1, j = 0; i < TLEN; i++) { int b = TLEN >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
	for (int len = 2; len <= TLEN; len <<= 1) { int h = len >> 1, st = TLEN / len;
		for (int i = 0; i < TLEN; i += len) for (int k = 0; k < h; k++) {
			float c = gTw[k * st][0], sn = inv ? -gTw[k * st][1] : gTw[k * st][1];
			float xr = re[i + k + h] * c + im[i + k + h] * sn, xi = im[i + k + h] * c - re[i + k + h] * sn;
			re[i + k + h] = re[i + k] - xr; im[i + k + h] = im[i + k] - xi; re[i + k] += xr; im[i + k] += xi; } }
}
static void mipBuild(int t) {   // table t's levels 1..NMIP from level 0 (gTables): one FFT, then two levels per inverse
	if (gTw[1][0] == 0) for (int k = 0; k < TLEN / 2; k++) {   // exact twiddles (Taylor in double: x stays under pi)
		double x = 6.283185307179586 * k / TLEN, c = 0, sn = 0, tc = 1, ts = x;
		for (int j = 1; j < 30; j += 2) { sn += ts; c += tc; ts *= -x * x / ((j + 1) * (j + 2)); tc *= -x * x / (j * (j + 1)); }
		gTw[k][0] = (float)c; gTw[k][1] = (float)sn; }
	static float Xr[TLEN], Xi[TLEN], Zr[TLEN], Zi[TLEN];
	for (int f = 0; f < TFR; f++) {
		for (int i = 0; i < TLEN; i++) { Xr[i] = gTables[t][f][i]; Xi[i] = 0; }
		fft256(Xr, Xi, 0);
		for (int l = 1; l <= NMIP; l += 2) {   // levels l and l + 1 at once: Z = A + iB, its inverse = a + ib
			int ha = 128 >> l, hb = l + 1 <= NMIP ? 128 >> (l + 1) : -1;
			for (int k = 0; k < TLEN; k++) { int h = k <= TLEN / 2 ? k : TLEN - k; float ar = h <= ha ? Xr[k] : 0, ai = h <= ha ? Xi[k] : 0, br = h <= hb ? Xr[k] : 0, bi = h <= hb ? Xi[k] : 0;
				Zr[k] = ar - bi; Zi[k] = ai + br; }
			fft256(Zr, Zi, 1);
			for (int i = 0; i < TLEN; i++) { gMip[l - 1][t][f][i] = Zr[i] * (1.f / TLEN); if (hb >= 0) gMip[l][t][f][i] = Zi[i] * (1.f / TLEN); }
		}
	}
}
static inline const float (*mipTab(int t, float inc))[TLEN] {   // table t at the level for a phase step of inc
	int l = 0; float top = 128.f * inc; while (l < NMIP && top > 0.7f) { top *= 0.5f; l++; }   // 0.7: a little folds back, but only above ~0.3 SR
	return l ? (const float (*)[TLEN])gMip[l - 1][t] : (const float (*)[TLEN])gTables[t];
}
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
		for (int t = 0; t < NTAB8; t++) normFrame(gTables[t][f]);
	}
	genTables2();
	for (int t = 0; t < NTAB9; t++) mipBuild(t);
}

// ---------------------------------------------------------------- voices
typedef struct {   // the DRUM layer: one of Syrup's drums (see syGen)
	int on, kit, d, n; u32 seed, lfsr;
	float ph, ph2, lp, bp1, bp2, hp, prev, lph, hold, tlp, ta, tone, drvG, drvN;
	float L, F, dm, tune, penv, ptau, inc, a, y0, y1, lS;
} Syr;
typedef struct {   // the 303 layer (see bassRun)
	int on, wave, held, gate, shN;
	float ph[3], inc[3], hz, hzT, glk, shv, s[3], sv[2], dc, g, hn, hn2, f, q;
	float amp, atk, atkInc, dC, rC, fenv, fC, acc, wow, cut, cutMod, res, envAmt, accAmt, drv, lvl;
} Bass;
typedef struct {
	int on, dying; unsigned t, offAt;   // offAt: the GATE's note-off (0 = none)
	float vel;
	float phB, phW, base, drop, ep, pc16, woct;
	float es, sc16, pos, scan; const float (*tab)[TLEN]; int tabI, tab2I;   // tabI / tab2I: which table (tab / tab2 point at its level)
	float aW, cW, aB, cB, aN, cN, cNb, aC, cC;
	int burst, burstLeft; unsigned burstGap, burstAt;
	float fm, lW, lB, lN, lC, shape, drv, drvG, drvInv, crushL; int dtype; float odPre, odPost, adx;
	int nmode; float nf, nq, nlo, nbd;
	u32 lfsr; float lph, linc; int stepEnv;
	float mph[6], minc[6];   // MTL / BELL: the 808's square oscillators (six for the hats and cymbal, two for the cowbell)   // chip noise (Game Boy style register) and the 4-bit stepped volume
	float filt, ff, flo, fbd;
	float gl, gr, send, fade, fadeC;
	float incB, incW, fpos;
	Syr sy;
	Bass bs;
	// Phase 1 (CyDrums' engine): OSC 2, scan modes, noise colour, tick, filter with its envelope, mod envelope
	float phW2, incW2, fpos2, pos2, scan2, st1, st2, semi2, lO2, aO2, cO2, fm2, fmMod; const float (*tab2)[TLEN];
	int sm1, sm2; long rIdx[2]; float rCur[2], rPrev[2];
	int ntype; float pk0, pk1, pk2, brown, prevN, rlo, rbd, ncolor;
	float nPhase, nHold, nInc;   // CLK8: a sample-and-hold of 8-bit noise, clocked by COLOR
	float lT, aT, cT, phT, incT; int ttype;
	int ftype; float fcut, fres, fA, fenvAmt, fkey, fic1, fic2, fa1, fa2, fa3, fk, fd[4];
	float sfa[3][4], sfad[3][4]; int nSvf;   // precomputed TPT SVF (a1, a2, a3, k) + per-sample ramps for Sound Structures
	const float *w1A, *w1B, *w2A, *w2B; float w1F, w2F;
	const float *chA[4], *chB[4]; float chF[4];
	float fe, fAtkInc, fDecC; int fStage;
	int mdest, mdest2; float mamt, mamt2, me, mAtkInc, mDecC; int mStage; unsigned mDelSamp;
	float prSlew, prSlewY, prK, freeT0; int wtFree;
	float mW, mN, mO2, keyNote;
	// MOLA: live mod offsets (mod envelope + pressure), the Sound Structure, its ADR amp envelope, glide
	int trk, pDst[2]; float pAmt[2], lo[NLT];
	float clr, clrT;   // COLOR: smoothed (1.5 ms) and its target, set when the hit starts
	float panB, levB, drvB, scanB, scan2B, mT, mB, mL;
	float levL, panL, sndL, sendB, dgl, dgr, dsend;   // MIX: the track's fader / pan / send when the note began; ramps toward the live values
	int stt; float mac[8], macB[8], stF, sk[24], sph[8], sinc[8], se[8], sc[8], sz[8], sprev[2];
	int sbLeft, sbCnt; unsigned sbAt; float sbGap, sbRnd;
	float aE, aInc, aDecC, aSh, aShP, aCurv, clip, clipInv, relT; int aSt;
	float glOff, glC;
	float* ks; int ksW; float ksLp;
	float drift, stOct; int mLoop;
	float pe, peC, lfo, sSide, gz[2], aDecMul, hitVel; int holdAmp;
	float scMorph0;   // MOLD: Scene A/B morph position captured at voiceStart
} Voice;
#define KSLEN 2048
static float gKs[NTRK][2][KSLEN];
static Voice gV[NTRK][2];
// ---------------------------------------------------------------- DRUM: Syrup's drum engine, played live
// Syrup synthesises its kits (808 909 LOFI CHIP PERC WAVE, ten drums each) into samples and plays them back at
// a pitch. Here the same circuits run live, one synth sample at a time at Syrup's own 32728 Hz, read out at
// TUNE + P.ENV the way Syrup plays its sample: the pitch and the time scale together, like a tape. Syrup's
// SOUND editor knobs work the same way: DECAY warps the loudness (and the length), TONE darkens or thins,
// DRIVE saturates. WAVE kit drums are made of this track's own wavetable at its POS.
#define SYR_SR 32728.f
static float syLen(int kit, int d) {   // Syrup's drum lengths (seconds)
	static const float PERCLEN[NSSND] = {0.16f, 0.1f, 0.12f, 0.35f, 0.3f, 0.1f, 0.45f, 0.35f, 0.25f, 0.12f};
	static const float WAVELEN[NSSND] = {0.55f, 0.25f, 0.08f, 0.4f, 0.3f, 0.06f, 0.4f, 0.35f, 0.3f, 1.2f};
	if (kit == 4) return PERCLEN[d];
	if (kit == 5) return WAVELEN[d];
	switch (d) {
	case 0: return 0.6f; case 1: return 0.3f; case 2: return kit == 1 ? 0.12f : 0.07f; case 3: return kit == 1 ? 0.5f : 0.4f;
	case 4: return 0.35f; case 5: return 0.08f; case 6: return 0.5f; case 7: return 0.4f; case 8: return 0.3f;
	default: return kit == 2 ? 0.9f : 1.4f;
	}
}
static inline float sexp(float x) { return mm_exp2(x * 1.442695f); }   // e^x
static inline float frac1(float x) { return x - (float)mfloor(x); }
static inline float ssin(float turns) { return sinT(frac1(turns)); }   // sin(2 pi turns)
static float metal808(float t, float k) {   // the 808's cymbal / hat source: six squares at odd ratios
	static const float F[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
	float s = 0; for (int j = 0; j < 6; j++) s += frac1(t * F[j] * k) < 0.5f ? 1.f : -1.f;
	return s * (1.f / 6.f);
}
static float wdRead(const Voice* v, float pos, float ph) {   // this track's wavetable at pos, phase ph (cycles)
	pos = clampf(pos, 0, 1); ph = frac1(ph);
	float fp = pos * (TFR - 1); int f0 = (int)fp; if (f0 > TFR - 2) f0 = TFR - 2; float u = fp - (float)f0;
	float x = ph * TLEN; int i = (int)x; float fx = x - (float)i; int i1 = (i + 1) & (TLEN - 1); i &= TLEN - 1;
	const float* A = gTables[v->tabI][f0]; const float* B = gTables[v->tabI][f0 + 1];
	float a = A[i] + (A[i1] - A[i]) * fx, b = B[i] + (B[i1] - B[i]) * fx;
	return a + (b - a) * u;
}
static inline void lfsrStep(u32* l, int sh) { u32 b = (*l ^ (*l >> 1)) & 1; *l = sh ? ((*l >> 1) & ~0x40u) | (b << 6) | (b << 14) : (*l >> 1) | (b << 14); }
// one sample of drum d of kit kit at synth time t (Syrup's drumBuild, sample for sample); ta = t warped by DECAY
static float syGen(Voice* vo, float t, float ta) {
	Syr* s = &vo->sy; int kit = s->kit, d = s->d; const float sr = SYR_SR; float v = 0;
	s->seed = s->seed * 1664525u + 1013904223u; float nz = (float)((s->seed >> 9) & 0xFFFF) / 32768.f - 1.f;
	if (kit == 5) {   // WAVE kit: every drum made of the wavetable (at POS)
		float P = vo->pos, rp = (float)((s->seed >> 8) & 0xFFFF) / 65536.f, tn = wdRead(vo, P, rp);   // table noise: the table read at random phases
		s->hp = tn - s->prev; s->prev = tn;
		switch (d) {
		case 0: { float f = 45 + 210 * sexp(-t * 32); s->ph += f / sr; float ps = P + (1 - P) * sexp(-t * 22);
			v = mtanh(wdRead(vo, ps, s->ph) * 2.6f) * sexp(-ta * 4.0f) + (t < 0.003f ? ssin(1200 * t) * sexp(-t * 900) * 0.5f : 0); break; }
		case 1: { s->ph += 190 * (1 + 0.35f * sexp(-t * 45)) / sr; v = wdRead(vo, P, s->ph) * sexp(-ta * 20) * 0.55f + s->hp * sexp(-ta * 15) * 0.55f; break; }
		case 2: case 3: case 9: { s->ph += 6300.f / sr; v = s->hp * (0.5f + 0.5f * wdRead(vo, 1 - P, s->ph)) * sexp(-ta * (d == 2 ? 40 : d == 3 ? 7 : 2.4f)) * (d == 9 ? 0.7f : d == 2 ? 1.6f : 0.9f); v = clampf(v, -1, 1); break; }
		case 4: { float tt = t < 0.03f ? t - 0.01f * (float)mfloor(t * 100.f) : ta - 0.02f; s->bp1 += (s->hp - s->bp1) * 0.5f; v = s->bp1 * sexp(-tt * (t < 0.03f ? 170 : 15)) * 1.6f; break; }
		case 5: { s->ph += 1650.f / sr; v = wdRead(vo, P, s->ph) * sexp(-ta * 70) * 0.7f; break; }
		case 6: case 7: { float f0 = d == 6 ? 105 : 165, f = f0 * (1 + 0.6f * sexp(-t * 25)); s->ph += f / sr; v = mtanh(wdRead(vo, P + (1 - P) * sexp(-t * 30), s->ph) * 1.3f) * sexp(-ta * 8) * 0.8f; break; }
		default: { s->ph += 560.f / sr; s->ph2 += 837.f / sr; float x = wdRead(vo, P, s->ph), y2 = wdRead(vo, P, s->ph2); v = mtanh((x * y2 * 2.2f + x * 0.35f) * 1.4f) * sexp(-ta * 8) * 0.9f; break; }
		}
	} else if (kit == 4) {   // PERC kit
		s->hp = nz - s->prev; s->prev = nz;
		switch (d) {
		case 0: { float e = t < 0.018f ? t / 0.018f : sexp(-(ta - 0.018f) * 28); s->lp += (s->hp - s->lp) * 0.7f; v = s->lp * e * 0.9f; break; }   // shaker
		case 1: v = s->hp * sexp(-ta * 45) * 0.8f; break;   // maracas
		case 2: { float e = t < 0.004f ? t / 0.004f : sexp(-(ta - 0.004f) * 30); v = s->hp * e * (0.7f + 0.3f * ssin(3100 * t)) * 0.8f; break; }   // cabasa
		case 3: { float j = ssin(5300 * t) + ssin(7100 * t) * 0.8f + ssin(9400 * t) * 0.6f;   // tambourine
			v = (s->hp * 0.6f + s->hp * j * 0.35f) * sexp(-ta * 11) * 0.6f + (t < 0.003f ? nz * 0.3f : 0); break; }
		case 4: { float p4 = t - 0.022f * (float)mfloor(t / 0.022f); v = s->hp * sexp(-p4 * 220) * (t < 0.26f ? 1 : 0) * (1 - t * 2.5f) * 0.9f; break; }   // guiro
		case 5: v = ssin(2500 * t) * sexp(-ta * 42) * 0.8f; break;   // claves
		case 6: case 7: { float f0 = d == 6 ? 190 : 300, f = f0 * (1 + 0.15f * sexp(-t * 40)); s->ph += f / sr;   // congas
			v = ssin(s->ph) * sexp(-ta * (d == 6 ? 8 : 10)) * 0.85f + (t < 0.004f ? s->hp * 0.45f : 0); break; }
		case 8: { float f = 420 * (1 + 0.1f * sexp(-t * 60)); s->ph += f / sr; v = ssin(s->ph) * sexp(-ta * 17) * 0.8f + (t < 0.003f ? s->hp * 0.35f : 0); break; }   // bongo
		default: v = (ssin(1050 * t) * 0.7f + ssin(1720 * t) * 0.4f) * sexp(-ta * 48) * 0.8f; break;   // woodblock
		}
	} else if (d == 0) {   // kick: falling sine, a click, kit-shaped decay
		float f0 = kit == 1 ? 56 : (kit == 2 ? 52 : 45), f1 = kit == 3 ? 400 : kit == 1 ? 330 : kit == 2 ? 150 : 115;
		float sw = kit == 1 ? 48 : kit == 0 ? 22 : 35, dec = kit == 0 ? 1.5f : (kit == 1 ? 6.5f : 4.5f);
		float f = f0 + (f1 - f0) * sexp(-t * sw);
		s->ph += f / sr; v = ssin(s->ph) * sexp(-ta * dec);
		if (kit == 1) { s->hp = nz - s->prev; s->prev = nz; if (t < 0.006f) v += s->hp * 0.7f * (1 - t / 0.006f); v = mtanh(v * 1.6f); }
		else if (t < 0.004f) v += nz * (kit == 0 ? 0.15f : 0.4f);
		if (t < 0.003f && kit != 3) v += ssin(1200 * t) * sexp(-t * 900) * (kit == 0 ? 0.3f : 0.6f);
		if (kit == 3) { v = v > 0 ? 0.8f : -0.8f; v *= (float)mfloor(sexp(-ta * 6) * 15) / 15; }
		if (kit == 2) v = mtanh(v * 3.0f) * 0.85f;
	} else if (d == 1) {   // snare: body tone + filtered noise
		s->lp += (nz - s->lp) * (kit == 2 ? 0.22f : 0.55f);
		if (kit == 0) { s->hp = nz - s->prev; s->prev = nz;
			v = ssin(180 * t) * sexp(-ta * 20) * 0.55f + ssin(330 * t) * sexp(-ta * 28) * 0.35f + s->hp * sexp(-ta * 19) * 0.45f; }
		else if (kit == 1) { s->ph += 195 * (1 + 0.4f * sexp(-t * 60)) / sr; s->hp = nz - s->prev; s->prev = nz;
			v = mtanh((ssin(s->ph) * sexp(-ta * 24) * 0.5f + (s->hp * 0.6f + nz * 0.4f) * sexp(-ta * 11) * 0.85f) * 1.4f); }
		else { float body = ssin((kit == 2 ? 160 : 185) * t) * sexp(-ta * 18);
			float sn = (kit == 2 ? s->lp * 1.6f : nz - s->lp * 0.6f) * sexp(-ta * (kit == 2 ? 12 : 17));
			v = body * 0.55f + sn * (kit == 3 ? 0.3f : 0.8f); }
		if (kit == 3) {   // 15-bit LFSR clocked at 9 kHz, 4-bit stepped decay
			s->lph += 9000.f / sr; while (s->lph >= 1) { s->lph -= 1; lfsrStep(&s->lfsr, 0); }
			float e = (float)mfloor(sexp(-ta * 15) * 15) / 15; v = ((s->lfsr & 1) ? 0.6f : -0.6f) * e + (t < 0.03f ? (frac1(t * 220) < 0.5f ? 0.3f : -0.3f) * e : 0);
		}
	} else if (d >= 3) {   // the rest of the kit
		float e;
		switch (d) {
		case 3:   // open hat
			s->hp = nz - s->prev; s->prev = nz; s->bp1 += (s->hp - s->bp1) * 0.6f;
			if (kit == 0) { float m = metal808(t, 1); float mh = m - s->bp2; s->bp2 = m; v = mh * sexp(-ta * 7.0f) * 0.55f; }
			else if (kit == 1) { float m = metal808(t, 1.7f); float mh = m - s->bp2; s->bp2 = m; v = (s->hp * 0.5f + mh * 0.4f) * sexp(-ta * 5.5f) * 0.6f; }
			else v = (kit == 2 ? s->bp1 : s->hp) * sexp(-ta * 8.0f) * 0.55f;
			if (kit == 3) { s->lph += 30000.f / sr; while (s->lph >= 1) { s->lph -= 1; lfsrStep(&s->lfsr, 1); } v = ((s->lfsr & 1) ? 0.4f : -0.4f) * ((float)mfloor(sexp(-ta * 8) * 15) / 15); }
			break;
		case 4: {   // clap: three quick bursts then a tail of band-passed noise
			float tt = t < 0.03f ? t - 0.01f * (float)mfloor(t * 100.f) : ta - 0.02f;
			s->bp1 += (nz - s->bp1) * 0.45f; s->bp2 += (s->bp1 - s->bp2) * 0.45f; float band = s->bp1 - s->bp2;
			e = sexp(-tt * (t < 0.03f ? 180 : (kit == 1 ? 22 : 16))); v = band * e * 2.2f;
			if (kit == 3) { s->lfsr ^= (s->lfsr << 3) ^ (s->lfsr >> 5); v = ((s->lfsr & 1) ? 0.5f : -0.5f) * (float)mfloor(e * 15) / 15; }
			break; }
		case 5:   // rim
			v = (ssin(1650 * t) * 0.7f + ssin(520 * t) * 0.5f) * sexp(-ta * 140) + (t < 0.002f ? nz * 0.5f : 0);
			if (kit == 3) v = v > 0 ? 0.5f * sexp(-ta * 120) : -0.5f * sexp(-ta * 120);
			break;
		case 6: case 7: {   // toms
			float f0 = d == 6 ? 95 : 150, f = f0 * (1 + 0.6f * sexp(-t * 25));
			s->ph += f / sr; v = ssin(s->ph) * sexp(-ta * (d == 6 ? 7 : 9)) + (t < 0.003f ? nz * 0.25f : 0);
			if (kit == 3) v = (v > 0 ? 0.65f : -0.65f) * (float)mfloor(sexp(-ta * (d == 6 ? 7 : 9)) * 15) / 15 * (d == 7 ? 0.75f : 1);
			if (kit == 2) v = mtanh(v * 2.0f) * 0.85f;
			break; }
		case 8: {   // cowbell: the 808's two squares
			s->ph += 540 / sr; s->ph2 += 800 / sr;
			float sq2 = (frac1(s->ph) < 0.5f ? 0.5f : -0.5f) + (frac1(s->ph2) < 0.5f ? 0.5f : -0.5f);
			s->lp += (sq2 - s->lp) * (kit == 3 ? 1.0f : 0.35f); v = s->lp * (t < 0.01f ? 1.0f : sexp(-(ta - 0.01f) * 9)) * (kit == 3 ? 0.35f : 0.55f);
			break; }
		default: {   // crash
			s->hp = nz - s->prev; s->prev = nz; s->lp += (s->hp - s->lp) * 0.6f;
			v = (s->hp * 0.6f + s->lp * 0.4f) * sexp(-ta * (kit == 2 ? 4.5f : 2.6f)) * 0.5f;
			if (kit == 0) { float m = metal808(t, 1.3f); float mh = m - s->bp2; s->bp2 = m; v = (mh * 0.6f + s->hp * 0.25f) * sexp(-ta * 2.2f) * 0.5f; }
			if (kit == 3) { s->lph += 30000.f / sr; while (s->lph >= 1) { s->lph -= 1; lfsrStep(&s->lfsr, 0); } v = ((s->lfsr & 1) ? 0.3f : -0.3f) * (float)mfloor(sexp(-ta * 2.6f) * 15) / 15; }
			break; }
		}
		if (kit == 2) v = (float)mfloor(v * 10 + 0.5f) / 10;   // LOFI: coarse steps
	} else {   // closed hat
		s->hp = nz - s->prev; s->prev = nz;
		if (kit == 0) { float m = metal808(t, 1); float mh = m - s->bp2; s->bp2 = m; v = mh * sexp(-ta * 60) * 0.7f; }
		else if (kit == 1) { float m = metal808(t, 1.7f); float mh = m - s->bp2; s->bp2 = m; v = (s->hp * 0.55f + mh * 0.45f) * sexp(-ta * 32) * 0.75f; }
		else { s->bp1 += (s->hp - s->bp1) * 0.5f; v = s->bp1 * sexp(-ta * 40) * 0.9f; }
		if (kit == 3) { s->lph += 30000.f / sr; while (s->lph >= 1) { s->lph -= 1; lfsrStep(&s->lfsr, 1); } v = ((s->lfsr & 1) ? 0.45f : -0.45f) * ((float)mfloor(sexp(-ta * 60) * 15) / 15); }
	}
	if (kit == 2) { if ((s->n & 3) == 0) s->hold = v; v = (float)mfloor(s->hold * 32 + 0.5f) / 32; }   // LOFI: an old sampler, ~8 kHz, 6-bit
	if (kit == 3) v *= 0.6f;   // CHIP: squares are all edge
	v = clampf(v, -1, 1);
	// Syrup's SOUND editor: TONE, DRIVE
	if (s->tone < 0) { s->tlp += (v - s->tlp) * s->ta; v = s->tlp; }
	else if (s->tone > 0) { s->tlp += (v - s->tlp) * s->ta; v = (v - s->tlp) * (1 + s->tone); }
	if (s->drvG > 1.001f) v = mtanh(v * s->drvG) * s->drvN;
	// every drum fades out over its last 30 ms (Syrup's drums do, so none ends mid-swing)
	{ float left = s->L - t; if (left < s->F) v *= left > 0 ? left / s->F : 0; }
	s->n++;
	return v;
}
static void syStart(Voice* v, const float* P, float tuneSemis) {
	Syr* s = &v->sy; mm_set(s, 0, sizeof(*s));
	s->lS = P[P_SYR] * P[P_SYR]; if (s->lS < 0.0001f) return;
	s->on = 1; s->kit = pstep(P[P_SKIT], NSKIT); s->d = pstep(P[P_SSND], NSSND);
	s->seed = 1234u + (u32)s->d * 77u + (xrnd() & 0xFFFF); s->lfsr = 0x7FFF;
	s->dm = mm_exp2((P[P_SDEC] - 0.5f) * 4.f);   // DECAY: x0.25 .. x4, centre = as built
	s->L = syLen(s->kit, s->d) * s->dm; { float F = s->L / 6.f; s->F = F < 0.0306f ? F : 0.0306f; }
	s->tune = tuneSemis; s->penv = (P[P_PENV] - 0.5f) * 72.f; s->ptau = 0.002f * mm_exp2(P[P_PDEC] * 8.f);
	s->tone = (P[P_STONE] - 0.5f) * 2.f; if (s->tone > -0.02f && s->tone < 0.02f) s->tone = 0;
	s->ta = s->tone < 0 ? mm_exp2(s->tone * 6.644f) : 1.f - s->tone * 0.97f;
	{ float dr = P[P_SDRV] * 100.f; s->drvG = 1.f + dr * 0.08f; s->drvN = s->drvG > 1.001f ? 1.f / mtanh(s->drvG) : 1.f; }
	s->a = 1.f;   // start: generate the first two samples on the first read
}
static inline float syRun(Voice* v) {   // one output sample: the synth read at its rate, linearly interpolated
	Syr* s = &v->sy;
	s->a += s->inc;
	while (s->a >= 1.f) { s->a -= 1.f; s->y0 = s->y1; float t = (float)s->n * (1.f / SYR_SR); s->y1 = t < s->L ? syGen(v, t, t / s->dm) : 0; if (t >= s->L + 0.002f) s->on = 0; }
	return s->y0 + (s->y1 - s->y0) * s->a;
}
static inline void syCtrl(Voice* v) {   // the read rate: TUNE, plus P.ENV falling away over P.DEC (real time)
	Syr* s = &v->sy; float semi = s->tune;
	if (s->penv != 0) semi += s->penv * sexp(-((float)v->t / SR) / s->ptau);
	float vp = 1.f;   // TAPE VariSpeed bends the whole output (tapeOut), not the voices
	s->inc = mm_exp2(semi * (1.f / 12.f)) * vp * (SYR_SR / SR);
}

// ---------------------------------------------------------------- 303: Syrup's SQUELCH as an instrument
// SQUELCH is Syrup's patch: a narrow pulse in two detuned voices, a sync saw whose shape jumps at 7 Hz (the
// chatter), Syrup's DIRTY filter (a 2-pole SVF whose resonance clips hard) swept by a quick envelope, mono with
// glide. SAW / SQUARE are a 303's oscillators through Syrup's ACID filter (three stages, asymmetric squelch).
// Notes come from the steps (NOTE, SLIDE) or the pads; ACC (accent) follows velocity: hard hits open the filter,
// shorten its sweep, and stack up over consecutive accents like a 303's.
static inline float ftanh(float x) { if (x > 3) return 1; if (x < -3) return -1; float x2 = x * x; return x * (27 + x2) / (27 + 9 * x2); }   // Syrup's
static inline float blep(float t, float dt) {   // polyBLEP: rounds a step's corner so it doesn't alias
	if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
	if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
	return 0;
}
static float gAccWow[NTRK];   // the accent sweep: consecutive accents stack (a 303's capacitor)
static inline float pulseB(float ph, float dt, float w) {   // band-limited pulse, width w
	float y = ph < w ? 1.f : -1.f; y += blep(ph, dt); float p2 = ph - w; if (p2 < 0) p2 += 1.f; y -= blep(p2, dt); return y;
}
static inline float blepInv(float t, float dt, float invDt) {
	if (t < dt) { t *= invDt; return t + t - t * t - 1.f; }
	if (t > 1.f - dt) { t = (t - 1.f) * invDt; return t * t + t + t + 1.f; }
	return 0;
}
static inline float pulseBInv(float ph, float dt, float invDt, float w) {
	float y = ph < w ? 1.f : -1.f;
	y += blepInv(ph, dt, invDt);
	float p2 = ph - w;
	if (p2 < 0) p2 += 1.f;
	y -= blepInv(p2, dt, invDt);
	return y;
}
static void bassCtrl(Voice* v) {   // control rate: glide, the filter's cutoff from its envelope and the accent
	Bass* b = &v->bs;
	b->hz += (b->hzT - b->hz) * b->glk;
	float c = b->cut + b->cutMod + b->envAmt * b->fenv * (1.f + b->acc * b->accAmt * 0.8f) + b->acc * b->accAmt * 0.12f * (1.f + b->wow);
	c = clampf(c, 0, 1);
	float hz = 30.f * mm_exp2(c * 9.058f);   // 30 Hz .. 16 kHz (Syrup's curve)
	if (hz > SR * 0.42f) hz = SR * 0.42f;
	float g2 = tanTurns(hz / (4.f * SR));   // 2x oversampled TPT bilinear warp: tan(pi * hz / (2*SR))
	float G = g2 / (1.f + g2);
	b->g = G; b->hn = 1.f - G; b->hn2 = G * G;
	b->f = g2; b->q = (1.9f - b->res * 1.85f) * 0.6f;
	if (b->q < 0.03f) b->q = 0.03f;
	float vp = 1.f;   // TAPE VariSpeed bends the whole output (tapeOut), not the voices
	float bhz = b->hz * vp;
	b->inc[0] = bhz * 1.0032f / SR; b->inc[1] = bhz * 0.9968f / SR; b->inc[2] = bhz / SR;   // two voices, 11 cents apart
}
static inline float bassRun(Voice* v) {
	Bass* b = &v->bs;
	// envelopes: amp A 3 ms > decay to 0.6 (Syrup's ENV 1) while the gate is open, then a quick release; filter: falls away
	if (b->gate > 0) { b->gate--; if (!b->gate) b->held = 0; }
	if (b->held || b->gate > 0) { if (b->atk < 1.f) { b->atk += b->atkInc; if (b->atk > 1.f) b->atk = 1.f; b->amp = b->atk; } else b->amp = 0.6f + (b->amp - 0.6f) * b->dC; }
	else b->amp *= b->rC;
	b->fenv *= b->fC;
	if (b->amp < 0.0002f && !b->held && b->gate <= 0) { b->on = 0; return 0; }
	float x;
	if (b->wave == 0) {   // SQUELCH: narrow pulse x2 (DC-compensated: 1 - 2*0.1475 = +0.705) + the chattering sync saw
		if (--b->shN <= 0) { b->shN = (int)(SR / 7.f); b->shv = noise1(); }
		float m = clampf(0.3f + b->shv * 0.35f, 0, 1), p = b->ph[2], q = p * (1.f + 7.f * m); q -= (float)mfloor(q);
		x = ((pulseB(b->ph[0], b->inc[0], 0.1475f) + 0.705f) + (pulseB(b->ph[1], b->inc[1], 0.1475f) + 0.705f)) * 0.5f + (2.f * q - 1.f) * (1.f - p * 0.3f) * 0.4f;
	} else if (b->wave == 1) x = 2.f * b->ph[2] - 1.f - blep(b->ph[2], b->inc[2]);   // saw
	else x = pulseB(b->ph[2], b->inc[2], 0.5f);   // square
	for (int k = 0; k < 3; k++) { b->ph[k] += b->inc[k]; if (b->ph[k] >= 1.f) b->ph[k] -= 1.f; }
	float in = x * b->drv, y;
	if (b->wave == 0) {   // 2x oversampled ZDF/TPT DIRTY SVF (exact cutoff tuning, unconditionally stable, clipped resonance)
		float g = b->f, k = b->q, a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2, acc = 0.f;
		for (int os = 0; os < 2; os++) {
			float s0 = ftanh(b->sv[0] * 1.6f) * 0.625f;
			float v3 = in + DENORM - b->sv[1], v1 = a1 * s0 + a2 * v3, v2 = b->sv[1] + a2 * s0 + a3 * v3;
			b->sv[0] = ftanh(2.f * v1 - b->sv[0]); b->sv[1] = 2.f * v2 - b->sv[1];
			acc += v2;
		}
		y = acc * 0.425f;
		b->dc += (y + DENORM - b->dc) * 0.004f;
		y -= b->dc;
	} else {   // 2x oversampled ZDF/TPT ACID 18: 3-pole ladder, exact cutoff, asymmetric squelch
		float G = b->g, oG = b->hn, G2 = b->hn2, G3 = G2 * G;
		float k = b->res * 5.8f, invFb = 1.f / (1.f + k * G3), acc = 0.f;
		for (int os = 0; os < 2; os++) {
			float S = oG * (G2 * b->s[0] + G * b->s[1] + b->s[2]);
			float u = ftanh((in + DENORM - k * S) * invFb) + 0.02f * b->s[2] * b->s[2];
			float v0 = (u - b->s[0]) * G, y0 = v0 + b->s[0]; b->s[0] = y0 + v0;
			float v1 = (y0 - b->s[1]) * G, y1 = v1 + b->s[1]; b->s[1] = y1 + v1;
			float v2 = (ftanh(y1 * 1.2f) * (1.f / 1.2f) - b->s[2]) * G, y2 = v2 + b->s[2]; b->s[2] = y2 + v2;
			acc += y2;
		}
		y = acc * 0.5f * (1.f + b->res * 1.8f);
	}
	return y * b->amp * b->lvl;
}
// a note on the 303 layer. old = the voice it slides from (or NULL); gate = samples the note is held (-1 = until engNoteOff)
static void bassStart(Voice* v, int t, const float* P, float midi, float vel, const Voice* old, int slide, int gate) {
	Bass* b = &v->bs;
	float lv = P[P_BASS] * P[P_BASS]; if (lv < 0.0001f) { b->on = 0; return; }
	float hz = 440.f * mm_exp2((midi - 69.f) / 12.f);
	float acc = clampf((vel - 0.72f) / 0.25f, 0, 1);   // hard hits (velocity 92 and up) are accents
	int legato = slide && old && old->bs.on && (old->bs.held || old->bs.gate > 0 || old->bs.amp > 0.05f);
	if (legato) { *b = old->bs; }   // carry on the same note: no new envelopes, just glide there
	else {
		mm_set(b, 0, sizeof(*b)); b->on = 1; b->hz = hz; b->atkInc = 1.f / (0.003f * SR); b->fenv = 1.f; b->shN = 1;
		b->wow = gAccWow[t] = gAccWow[t] * 0.55f + acc;   // consecutive accents climb
	}
	b->hzT = hz; b->on = 1;
	{ float gt = 0.015f + P[P_GLIDE] * P[P_GLIDE] * 0.25f; b->glk = 1.f - sexp(-(float)CTRL / (gt * SR)); if (!legato) b->glk = 1.f; }
	b->wave = pstep(P[P_BWAVE], NBWAVE); b->cut = P[P_BCUT]; b->res = P[P_BRES]; b->envAmt = P[P_BENV]; b->accAmt = P[P_BACC];
	if (!legato) b->acc = acc;
	float relM = mm_exp2((clampf(gPerfRel, 0.f, 1.f) - 0.5f) * 4.f);
	float dec = 0.03f * mm_exp2(P[P_BDEC] * 6.f) * relM;
	if (b->acc > 0) dec *= 1.f - 0.6f * b->acc * b->accAmt;   // accents: a shorter, harder sweep
	b->fC = coef60(dec * 1.6f, 1); b->dC = coef60(0.3f * relM, 1); b->rC = coef60(0.06f * relM, 1);
	b->drv = b->wave == 0 ? 3.4f : 1.8f;
	b->lvl = lv * (b->wave == 0 ? 0.62f : 0.5f) * (1.f + 0.6f * b->acc * b->accAmt) * (0.55f + 0.45f * vel);
	if (gate < 0) { b->held = 1; b->gate = 0; } else { b->held = 0; b->gate = gate < 1 ? 1 : gate; }
	bassCtrl(v);
}

#ifdef MOL_TEST
long gHitLog[256]; float gHitVel[256]; int gHitN;
#endif

static float scanOff(Voice* v, int k) {   // where a scan mode has the position (0..1 of its depth), at the voice's time
	int m = k ? v->sm2 : v->sm1; float st = k ? v->st2 : v->st1;
	float t = v->wtFree ? (v->freeT0 + (float)v->t / SR) : ((float)v->t / SR);
	float u = t / (st > 0.001f ? st : 0.001f);
	switch (m) {
	case 1: return u < 1 ? u : 1;   // FWD
	case 2: return u < 1 ? 1 - u : 0;   // REV
	case 3: return frc(u);   // SAW (loops)
	case 4: return 1 - frc(u);   // RAMP down
	case 5: return TRI(u) * 0.5f + 0.5f;   // TRI
	case 6: return 0.5f + 0.5f * sinT(frc(u));   // SINE
	case 7: case 8: {   // RANDOM (sample and hold), SMOOTH (glides between)
		long ix = (long)u; if (ix != v->rIdx[k]) { v->rIdx[k] = ix; v->rPrev[k] = v->rCur[k]; v->rCur[k] = (noise1() + 1.f) * 0.5f; }
		if (m == 7) return v->rCur[k];
		float w = frc(u); return v->rPrev[k] + (v->rCur[k] - v->rPrev[k]) * w; }
	case 9: case 10: case 11: case 12: { static const float N[4] = {2, 3, 4, 8}; float n = N[m - 9], q = (float)mfloor((u < 0.9999f ? u : 0.9999f) * n) / (n - 1.f); return q > 1 ? 1 : q; }
	case 13: { float b = sinT(frc(u * 0.5f)); b = b < 0 ? -b : b; return b * mm_exp2(-u * 0.7f); }   // BOUNCE
	case 14: return 1.f - mm_exp2(-u * 4.3f);   // EXP
	case 15: { float a = u < 1 ? u : 1; return a * a * a; }   // LOG
	default: return v->wtFree ? (0.5f + 0.5f * sinT(frc(u))) : v->es;   // SWEEP: from the far end, back to POS (FREE: continuous)
	}
}
static inline float envStep(float* e, int* stage, float atkInc, float decC) {   // an AD envelope, a control block at a time
	if (*stage == 0) { *e += atkInc; if (*e >= 1.f) { *e = 1.f; *stage = 1; } } else *e *= decC;
	return *e;
}
static inline float hzK(float hz) { return 1.f - sexp(-2.f * PI * hz / SR); }   // a one-pole's coefficient
static float gInBuf[CHUNK];   // this chunk's input (EXT GATE reads it while the voices run)
#include "structs.inc"
int engPadLock(int t, int axis, float v, int* par, float* val) {   // a 4D pad axis (-1..1) as a step lock: which parameter and value it amounts to (0: nothing)
	if (t < 0 || t >= NTRK) return 0;
	const float* P = gSong.p[t];
	int d = pstep(P[axis ? P_P2D : P_P1D], NMT);
	if (d > 0 && MT_P[d] >= 0) {   // the lane's destination, as a hit with this much pressure would set it
		int p = MT_P[d]; float amt = (P[axis ? P_P2A : P_P1A] - 0.5f) * 2.f, span = p == P_TUNE ? 1.f / 6.f : p == P_O2SEMI ? 0.25f : 1.f;
		*par = p; *val = clampf(P[p] + amt * v * span, 0, 1); return 1;
	}
	int stt = pstep(P[P_STRUCT], NSTRUCT);   // no lane: what SMART moves
	if (stt > 0) { int m = axis ? STR[stt].xyY : STR[stt].xyX; if (m < 0 || m > 7) return 0; *par = P_M1 + m; *val = clampf(P[P_M1 + m] + v * 0.5f, 0, 1); return 1; }
	if (axis == 0) {
		if (pstep(P[P_FTYPE], NFTYPE) > 0) { *par = P_FCUT; *val = clampf(P[P_FCUT] + v * 0.35f, 0, 1); }
		else { *par = P_POS; *val = clampf(P[P_POS] + v * 0.5f, 0, 1); }
	} else {
		if (P[P_NOISE] > P[P_WAVE]) { *par = P_COLOR; *val = clampf(P[P_COLOR] + v * 0.5f, 0, 1); }
		else { *par = P_TUNE; *val = clampf(P[P_TUNE] + v * (0.17f * 48.f / 72.f), 0, 1); }
	}
	return 1;
}
void engSmartAxisName(int trk, int axis, char* o, int max) {   // what SMART moves on this track: the structure's XY macro, or cutoff / WT POS (X), N.COLOR / TUNE (Y)
	int t = trk >= 0 && trk < NTRK ? trk : 0;
	int stt = pstep(gSong.p[t][P_STRUCT], NSTRUCT);
	if (stt > 0) { int mIdx = axis ? STR[stt].xyY : STR[stt].xyX; mm_str(o, max, (mIdx >= 0 && mIdx < 8) ? STR[stt].m[mIdx] : "MACRO", 0, 0); return; }
	if (axis == 0) mm_str(o, max, pstep(gSong.p[t][P_FTYPE], NFTYPE) > 0 ? "CUTOFF" : "WT POS", 0, 0);
	else mm_str(o, max, gSong.p[t][P_NOISE] > gSong.p[t][P_WAVE] ? "N.COLOR" : "TUNE", 0, 0);
}
void engXyAxisName(int trk, int axis, char* o, int max) {
	int tg = gSong.xyTarget[axis & 1] % NXYT;
	if (tg != XYT_SMART) { mm_str(o, max, axis ? "Y:" : "X:", XYT_NAMES[tg], 0); return; }
	int t = trk >= 0 && trk < NTRK ? trk : 0;
	int stt = pstep(gSong.p[t][P_STRUCT], NSTRUCT);
	const char* nm = 0;
	if (stt > 0) {
		int mIdx = axis ? STR[stt].xyY : STR[stt].xyX;
		nm = (mIdx >= 0 && mIdx < 8) ? STR[stt].m[mIdx] : "MACRO";
	} else if (axis == 0) {
		nm = pstep(gSong.p[t][P_FTYPE], NFTYPE) > 0 ? "CUTOFF" : "WT POS";
	} else {
		nm = gSong.p[t][P_NOISE] > gSong.p[t][P_WAVE] ? "N.COLOR" : "TUNE";
	}
	mm_str(o, max, axis ? "Y*" : "X*", nm, 0);
}
static void smartAxis(const Voice* v, float* lo, int a, float ax, float amt) {   // the SMART XY mapping (TangiMap), one axis
	if (v->stt > 0) {
		int mIdx = a ? STR[v->stt].xyY : STR[v->stt].xyX;
		if (mIdx >= 0 && mIdx < 8) lo[18 + mIdx] += ax * 0.5f * amt;
	} else if (a == 0) {
		if (v->ftype > 0) lo[5] += ax * 0.35f * amt;
		else lo[1] += ax * 0.5f * amt;
	} else {
		if (v->lN > v->lW) lo[6] += ax * 0.5f * amt;
		else lo[0] += ax * 0.17f * amt;
	}
}
// MOLD: Performance Scenes (A/B crossfader morph, respects caExcl) + Arpeggiator + Punch-In FX names
const char* ARP_NAMES[NARP]   = {"OFF", "UP", "DN", "U/D", "RND", "STRM"};
const char* ARPR_NAMES[NARPR] = {"1/16", "1/8", "1/32", "1/16T", "1/8T"};
const char* ARPS_NAMES[NARPS] = {"TRI", "7TH", "OCT", "2OCT", "5TH"};
const char* PUNCH_NAMES[NPUNCH] = {"TAPE STP", "HALF-TM", "REVERSE", "HP SWEEP", "LP DIVE", "CRUSH", "SCATTER", "DUB WASH"};
volatile u8 gPunchMask, gPunchLatch, gPunchActive;
volatile float gSceneMorph;
volatile u8 gSceneOn;
static float gScMorphSm;

static int sceneMorphsParam(int p) {
	switch (p) {
	case P_POS: case P_SCAN: case P_STIME: case P_FM: case P_WAVE: case P_WDEC:
	case P_TUNE: case P_DROP: case P_PTIME: case P_SHAPE: case P_BODY: case P_DECAY: case P_CLICK: case P_DRIVE:
	case P_NOISE: case P_NDEC: case P_COLOR: case P_RES: case P_FILTER: case P_CRUSH:
	case P_LEVEL: case P_PAN: case P_SEND: case P_VEL: case P_XY:
	case P_SYR: case P_PENV: case P_PDEC: case P_SDEC: case P_STONE: case P_SDRV:
	case P_BASS: case P_BCUT: case P_BRES: case P_BENV: case P_BDEC: case P_BACC: case P_GLIDE:
	case P_O2: case P_O2POS: case P_O2FINE: case P_O2SCAN: case P_O2STIME: case P_O2DEC: case P_O2FM:
	case P_TICK: case P_TTONE: case P_TDEC:
	case P_FCUT: case P_FRES: case P_FGAIN: case P_FENV: case P_FATK: case P_FDEC: case P_FKEY:
	case P_MAMT: case P_MATK: case P_MDEC: case P_MDEL: case P_MAMT2:
	case P_SGLIDE: case P_M1: case P_M2: case P_M3: case P_M4: case P_M5: case P_M6: case P_M7: case P_M8:
	case P_AATK: case P_ADEC: case P_AREL: case P_ACURV: case P_ACLIP:
	case P_V1A: case P_V2A: case P_P1A: case P_P2A:
		return 1;
	default:
		return 0;
	}
}
static inline float scenePVal(int t, int p) {
	if (!gSceneOn || ((gSong.caExcl >> t) & 1) || !sceneMorphsParam(p)) return gSong.p[t][p];
	float a = (gSong.sceneMask & 1) ? gSong.sceneP[0][t][p] : gSong.p[t][p];
	float b = (gSong.sceneMask & 2) ? gSong.sceneP[1][t][p] : gSong.p[t][p];
	return clampf(a + (b - a) * gScMorphSm, 0.f, 1.f);
}
static inline float scenePDiff(int t, int p) {
	if (!gSceneOn || ((gSong.caExcl >> t) & 1) || !sceneMorphsParam(p)) return 0.f;
	float a = (gSong.sceneMask & 1) ? gSong.sceneP[0][t][p] : gSong.p[t][p];
	float b = (gSong.sceneMask & 2) ? gSong.sceneP[1][t][p] : gSong.p[t][p];
	return b - a;
}
static inline float sceneFxVal(int k) {
	if (!gSceneOn || k < 0 || k >= NFX) return gSong.fx[k];
	if (k == FX_E1T || k == FX_E2T || k == FX_INBUS || k == FX_INLV) return gSong.fx[k];
	float a = (gSong.sceneMask & 1) ? gSong.sceneFx[0][k] : gSong.fx[k];
	float b = (gSong.sceneMask & 2) ? gSong.sceneFx[1][k] : gSong.fx[k];
	return clampf(a + (b - a) * gScMorphSm, 0.f, 1.f);
}
static inline float sceneMVal(int k) {
	if (!gSceneOn || (k != M_DLY && k != M_DFB && k != M_VERB && k != M_VSIZE)) return gSong.m[k];
	float a = (gSong.sceneMask & 1) ? gSong.sceneM[0][k] : gSong.m[k];
	float b = (gSong.sceneMask & 2) ? gSong.sceneM[1][k] : gSong.m[k];
	return clampf(a + (b - a) * gScMorphSm, 0.f, 1.f);
}
static inline float sceneDrvVal(int k) {
	float live = k == 0 ? gSong.mDrive : k == 1 ? gSong.mBlend : gSong.fxDuck;
	if (!gSceneOn) return live;
	float a = (gSong.sceneMask & 1) ? gSong.sceneDrv[0][k] : live;
	float b = (gSong.sceneMask & 2) ? gSong.sceneDrv[1][k] : live;
	return clampf(a + (b - a) * gScMorphSm, 0.f, 1.f);
}
void engSceneCapture(int slot) {
	int s = slot & 1;
	mm_cpy(gSong.sceneP[s], gSong.p, sizeof(gSong.sceneP[s]));
	mm_cpy(gSong.sceneFx[s], gSong.fx, sizeof(gSong.sceneFx[s]));
	mm_cpy(gSong.sceneM[s], gSong.m, sizeof(gSong.sceneM[s]));
	gSong.sceneDrv[s][0] = gSong.mDrive;
	gSong.sceneDrv[s][1] = gSong.mBlend;
	gSong.sceneDrv[s][2] = gSong.fxDuck;
	gSong.sceneMask |= (u8)(1u << s);
	__sync_synchronize();
}
void engSceneRecall(int slot) {
	int s = slot & 1;
	if (!((gSong.sceneMask >> s) & 1)) return;
	for (int t = 0; t < NTRK; t++) {
		if ((gSong.caExcl >> t) & 1) continue;
		for (int p = 0; p < NP; p++) {
			if (sceneMorphsParam(p)) gSong.p[t][p] = gSong.sceneP[s][t][p];
		}
	}
	for (int k = 0; k < NFX; k++) {
		if (k != FX_E1T && k != FX_E2T && k != FX_INBUS && k != FX_INLV) gSong.fx[k] = gSong.sceneFx[s][k];
	}
	gSong.m[M_DLY] = gSong.sceneM[s][M_DLY];
	gSong.m[M_DFB] = gSong.sceneM[s][M_DFB];
	gSong.m[M_VERB] = gSong.sceneM[s][M_VERB];
	gSong.m[M_VSIZE] = gSong.sceneM[s][M_VSIZE];
	gSong.mDrive = gSong.sceneDrv[s][0];
	gSong.mBlend = gSong.sceneDrv[s][1];
	gSong.fxDuck = gSong.sceneDrv[s][2];
	__sync_synchronize();
}
void engSceneSwap(void) {
	for (int t = 0; t < NTRK; t++) {
		for (int p = 0; p < NP; p++) {
			float tmp = gSong.sceneP[0][t][p];
			gSong.sceneP[0][t][p] = gSong.sceneP[1][t][p];
			gSong.sceneP[1][t][p] = tmp;
		}
	}
	for (int k = 0; k < NFX; k++) {
		float tmp = gSong.sceneFx[0][k];
		gSong.sceneFx[0][k] = gSong.sceneFx[1][k];
		gSong.sceneFx[1][k] = tmp;
	}
	for (int k = 0; k < NM; k++) {
		float tmp = gSong.sceneM[0][k];
		gSong.sceneM[0][k] = gSong.sceneM[1][k];
		gSong.sceneM[1][k] = tmp;
	}
	for (int k = 0; k < 3; k++) {
		float tmp = gSong.sceneDrv[0][k];
		gSong.sceneDrv[0][k] = gSong.sceneDrv[1][k];
		gSong.sceneDrv[1][k] = tmp;
	}
	u8 a = gSong.sceneMask & 1, b = (gSong.sceneMask >> 1) & 1;
	gSong.sceneMask = (u8)((a << 1) | b);
	__sync_synchronize();
}
void engSceneClear(void) {
	gSong.sceneMask = 0;
	gSceneOn = 0;
	gSceneMorph = 0.f;
	__sync_synchronize();
}
int engSceneDiffTrack(int t) {
	if (t < 0 || t >= NTRK) return 0;
	if ((gSong.sceneMask & 3) == 0) return 0;
	for (int p = 0; p < NP; p++) {
		if (!sceneMorphsParam(p)) continue;
		float a = (gSong.sceneMask & 1) ? gSong.sceneP[0][t][p] : gSong.p[t][p];
		float b = (gSong.sceneMask & 2) ? gSong.sceneP[1][t][p] : gSong.p[t][p];
		if (fabsf_(b - a) > 0.005f) return 1;
	}
	return 0;
}
void engPunchClear(int pat) {
	if (pat < 0 || pat >= NPAT) return;
	mm_set(gSong.punchLane[pat], 0, NSTEP);
	__sync_synchronize();
}
int engPunchLen(void) {
	int mx = 16;
	for (int t = 0; t < NTRK; t++) {
		int l = engPlayLen(t);
		if (l > mx) mx = l;
	}
	if (mx > NSTEP) mx = NSTEP;
	return mx;
}

// MOTION SMOOTH: a track's locked knobs glide from this step's lock to the next locked step's, instead of jumping
#define NSMP 14
static const int SMP[NSMP] = {P_POS, P_TUNE, P_FCUT, P_FRES, P_DRIVE, P_M1, P_M2, P_M3, P_M4, P_M5, P_M6, P_M7, P_M8, P_BCUT};
static struct { int n, step; s8 k[NSMP]; float d[NSMP]; double t0, t1; } gSm[NTRK];   // per track: the glides (param index, total change) over t0..t1 (16ths)
static int smLock(int pat, int t, int si, int par, float* v) {   // the step's lock on par (the pool, or the POS / TUNE lanes)
	const Step* st = &gSong.pat[pat].s[t][si];
	if (par == P_POS && st->lock[L_POS]) { *v = (float)(st->lock[L_POS] - 1) / 254.f; return 1; }
	if (par == P_TUNE && st->lock[L_TUNE]) { *v = (float)(st->lock[L_TUNE] - 1) / 254.f; return 1; }
	Lock* L = engLockFind(pat, t, si, par); if (L) { *v = (float)L->val / 255.f; return 1; }
	return 0;
}
static void smoothPlan(int t, long relJ, long absJ, float rm, int len, int pat) {   // a new step on a SMOOTH track: plan the glides to the next locks
	if (pat < 0 || len < 2) { gSm[t].n = 0; return; }
	int si = engStepIdx(t, relJ, len), any = 0;
	for (int p = 0; p < NSMP && !any; p++) { float a; any = smLock(pat, t, si, SMP[p], &a); }
	if (!any) { if ((double)absJ * rm >= gSm[t].t1) gSm[t].n = 0; return; }   // no locks here: the glide under way carries on to its lock
	gSm[t].n = 0;
	for (int p = 0; p < NSMP; p++) {
		float a, b; if (!smLock(pat, t, si, SMP[p], &a)) continue;
		for (int k = 1; k < len; k++) {
			int sk = engStepIdx(t, relJ + k, len);
			if (smLock(pat, t, sk, SMP[p], &b)) { if (gSm[t].n == 0) { gSm[t].t0 = (double)absJ * rm; gSm[t].t1 = (double)(absJ + k) * rm; }
				if ((double)(absJ + k) * rm == gSm[t].t1) { gSm[t].k[gSm[t].n] = (s8)p; gSm[t].d[gSm[t].n] = b - a; gSm[t].n++; } break; }
		}
	}
}
static float gClrLast[NTRK];   // each track's last COLOR value: a new hit starts its smoother from there (no step in the tone)
static float gClrK = 0.3f;     // 1 - exp(-CTRL / (1.5 ms * SR)): a 1.5 ms one-pole per control block (set in engInit)
static void voiceCtrl(Voice* v) {
	// the live mod offsets: the mod envelope (LOOP: it cycles, an LFO), and pressure while the note sounds
	float* lo = v->lo; for (int k = 0; k < NLT; k++) lo[k] = 0;
	v->bs.cutMod = 0.f;
	if (v->mdest >= 0 || v->mdest2 >= 0) {
		if (v->t >= v->mDelSamp) {
			float me = envStep(&v->me, &v->mStage, v->mAtkInc, v->mDecC);
			if (v->mLoop && v->mStage == 1 && v->me < 0.02f) v->mStage = 0;   // LOOP: up again
			if (v->mdest >= 0) lo[v->mdest] += me * v->mamt;
			if (v->mdest2 >= 0) lo[v->mdest2] += me * v->mamt2;
		}
	}
	{
		float pr = gPress[v->trk], py = gPressXY[v->trk] ? gPressY[v->trk] : pr;   // an XY pad: X drives P1, Y drives P2 (both signed)
		v->prSlew += (pr - v->prSlew) * v->prK;
		v->prSlewY += (py - v->prSlewY) * v->prK;
		lo[0] += gBend[v->trk] * (1.f / 48.f);   // a 4D NOTE pad's slide: semitones (lo[0] is +-48 semitones)
		if (v->prSlew > 0.001f || v->prSlew < -0.001f) {
			if (v->pDst[0] >= 0) lo[v->pDst[0]] += v->prSlew * v->pAmt[0];
			else if (gPressXY[v->trk]) smartAxis(v, lo, 0, v->prSlew, 1.f);   // an XY pad with P1 unset: X does what SMART does
		}
		if (v->prSlewY > 0.001f || v->prSlewY < -0.001f) {
			if (v->pDst[1] >= 0) lo[v->pDst[1]] += v->prSlewY * v->pAmt[1];
			else if (gPressXY[v->trk]) smartAxis(v, lo, 1, v->prSlewY, 1.f);
		}
	}
	{   // TangiMap SMART XY: live context-aware Circle Pad / XY pad modulation on sounding notes
		float xy = gSong.p[v->trk][P_XY];
		if (xy > 0.005f) {
			for (int a = 0; a < 2; a++) {
				if ((gSong.xyTarget[a] % NXYT) != XYT_SMART) continue;
				float ax = a ? gXYy : gXYx;
				if (ax > -0.001f && ax < 0.001f) continue;
				smartAxis(v, lo, a, ax, xy);
			}
		}
	}
	if (gSm[v->trk].n && gPlaying && ((gSong.smoothMask >> v->trk) & 1)) {   // MOTION SMOOTH: part of the way to the next lock
		double span = gSm[v->trk].t1 - gSm[v->trk].t0; float f = span > 0 ? (float)((gPos16 - gSm[v->trk].t0) / span) : 0.f; f = f < 0 ? 0 : f > 1 ? 1 : f;
		for (int i = 0; i < gSm[v->trk].n; i++) {
			int p = SMP[(int)gSm[v->trk].k[i]]; float d = gSm[v->trk].d[i] * f;
			if (p == P_POS) lo[1] += d;
			else if (p == P_TUNE) lo[0] += d * (72.f / 48.f);
			else if (p == P_FCUT) lo[5] += d * (9.966f / 8.f);
			else if (p == P_FRES) lo[10] += d;
			else if (p == P_DRIVE) lo[14] += d;
			else if (p == P_BCUT) v->bs.cutMod += d;
			else lo[18 + (p - P_M1)] += d;
		}
	}
	if (gSceneOn && !((gSong.caExcl >> v->trk) & 1)) {   // MOLD: live Scene A/B crossfade on ringing notes
		float dm = gScMorphSm - v->scMorph0;
		if (dm > 0.0005f || dm < -0.0005f) {
			int t = v->trk;
			lo[1]  += scenePDiff(t, P_POS) * dm;
			lo[0]  += scenePDiff(t, P_TUNE) * dm * (72.f / 48.f);
			lo[5]  += scenePDiff(t, P_FCUT) * dm * (9.966f / 8.f);
			lo[10] += scenePDiff(t, P_FRES) * dm;
			lo[14] += scenePDiff(t, P_DRIVE) * dm;
			lo[16] += scenePDiff(t, P_PAN) * dm;
			v->bs.cutMod += scenePDiff(t, P_BCUT) * dm;
			for (int k = 0; k < 8; k++) lo[18 + k] += scenePDiff(t, P_M1 + k) * dm;
		}
	}
	{   // COLOR: a one-pole (1.5 ms) toward this hit's live ^ step colour; a fixed macro on top of the knobs
		v->clr += (v->clrT - v->clr) * gClrK;
		gClrLast[v->trk] = v->clr;
		if (v->clr > 0.0005f) { lo[1] += 0.35f * v->clr; lo[14] += 0.65f * v->clr; }
	}
	if (v->glOff != 0) { v->glOff *= v->glC; if (v->glOff < 0.01f && v->glOff > -0.01f) v->glOff = 0; }
	float vp = 1.f;   // TAPE VariSpeed bends the whole output (tapeOut), not the voices
	float f = v->base * vp * mm_exp2((v->drop * v->ep + lo[0] * 48.f + v->glOff) * (1.f / 12.f));
	if (f > SR * 0.45f) f = SR * 0.45f;
	v->incB = f / SR; v->incW = f * v->woct / SR;
	if (v->incW > 0.5f) v->incW = 0.5f;
	v->fpos = clampf(v->pos + (v->scanB + lo[11] * 2.f) * scanOff(v, 0) + lo[1], 0.f, 1.f) * (TFR - 1);
	if (v->lO2 > 0 || v->stt) {
		float f2 = f * mm_exp2((v->semi2 + lo[3] * 48.f) * (1.f / 12.f)) / SR; v->incW2 = f2 > 0.5f ? 0.5f : f2;
		v->fpos2 = clampf(v->pos2 + (v->scan2B + lo[12] * 2.f) * scanOff(v, 1) + lo[2], 0.f, 1.f) * (TFR - 1);
	}
	v->fmMod = lo[4] * 1.5f;
	v->mW = clampf(1.f + lo[9], 0, 2); v->mN = clampf(1.f + lo[8], 0, 2); v->mO2 = clampf(1.f + lo[7], 0, 2);
	v->mT = clampf(1.f + lo[13] * 2.f, 0, 3); v->mB = clampf(1.f + lo[17], 0, 2); v->mL = clampf(1.f + lo[15], 0, 2);
	if (lo[6] != 0) { float fc = v->ncolor * mm_exp2(lo[6] * 4.f); if (fc > SR * 0.3f) fc = SR * 0.3f; v->nf = 2.f * sinT(fc / (4.f * SR)); }
	if (lo[14] != 0 || v->drv != v->drvB) {   // (back to the knob once a mod lets go)
		v->drv = clampf(v->drvB + lo[14], 0, 1);
		v->drvG = 1.f + v->drv * v->drv * 14.f;
		v->drvInv = 1.f / (1.f + v->drv * (v->dtype == 3 ? 0.8f : 0.6f));
	}
	{   // MIX: a fader / pan / send moved while the note sounds takes over (a step's lock holds until then); glide, no steps
		float lvNow = scenePVal(v->trk, P_LEVEL), pnNow = scenePVal(v->trk, P_PAN), snNow = scenePVal(v->trk, P_SEND);
		if (lvNow != v->levL) { v->levL = lvNow; v->levB = lvNow * lvNow * 1.3f; }
		if (pnNow != v->panL) { v->panL = pnNow; v->panB = pnNow; }
		if (snNow != v->sndL) { v->sndL = snNow; v->sendB = snNow * snNow; }
		float pan = clampf(v->panB + lo[16], 0, 1), tl = v->levB * sinT(0.25f * (1.f - pan)) * 1.414f, tr = v->levB * sinT(0.25f * pan) * 1.414f;
		v->dgl = (tl - v->gl) * (1.f / CTRL); v->dgr = (tr - v->gr) * (1.f / CTRL); v->dsend = (v->sendB - v->send) * (1.f / CTRL);
	}
	if (v->ftype) {   // the filter: cutoff from its knob, its envelope, key tracking and the mod envelope (in octaves)
		float fe = envStep(&v->fe, &v->fStage, v->fAtkInc, v->fDecC);
		float fc = 20.f * mm_exp2(v->fcut * 9.966f + fe * v->fenvAmt + v->fkey * v->keyNote * (1.f / 12.f) + lo[5] * 8.f);
		if (fc < 20.f) fc = 20.f;
		if (fc > SR * 0.45f) fc = SR * 0.45f;
		float g = tanTurns(fc / (2.f * SR)), k = 2.f - 1.96f * clampf(v->fres + lo[10], 0, 1);
		float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
		if (v->t) {   // glide there over the block: no zipper on fast sweeps
			const float r = 1.f / CTRL; v->fd[0] = (a1 - v->fa1) * r; v->fd[1] = (a2 - v->fa2) * r; v->fd[2] = (a3 - v->fa3) * r; v->fd[3] = (k - v->fk) * r;
		} else { v->fk = k; v->fa1 = a1; v->fa2 = a2; v->fa3 = a3; v->fd[0] = v->fd[1] = v->fd[2] = v->fd[3] = 0; }
	}
	if (v->stt) {
		for (int k = 0; k < 8; k++) v->mac[k] = lo[18 + k] != 0 ? clampf(v->macB[k] + lo[18 + k], 0, 1) : v->macB[k];
		float was[3][4];
		for (int j = 0; j < 3; j++) for (int q = 0; q < 4; q++) was[j][q] = v->sfa[j][q];
		v->stF = f * v->stOct; stCtrl(v);
		for (int j = 0; j < v->nSvf; j++) {
			if (v->t) {
				const float r = 1.f / CTRL;
				for (int q = 0; q < 4; q++) { v->sfad[j][q] = (v->sfa[j][q] - was[j][q]) * r; v->sfa[j][q] = was[j][q]; }
			} else {
				for (int q = 0; q < 4; q++) v->sfad[j][q] = 0.f;
			}
		}
	}
	v->tab = mipTab(v->tabI, v->stt ? v->sinc[0] : v->incW);   // the band-limited level for this pitch
	v->tab2 = mipTab(v->tab2I, v->stt ? v->sinc[1] : v->incW2);
	{
		float fp = clampf(v->fpos, 0.f, (float)(TFR - 1));
		int fi = (int)fp; int fi1 = fi + 1 < TFR ? fi + 1 : fi;
		v->w1A = v->tab[fi]; v->w1B = v->tab[fi1]; v->w1F = fp - (float)fi;
	}
	{
		float fp = clampf(v->fpos2, 0.f, (float)(TFR - 1));
		int fi = (int)fp; int fi1 = fi + 1 < TFR ? fi + 1 : fi;
		v->w2A = v->tab2[fi]; v->w2B = v->tab2[fi1]; v->w2F = fp - (float)fi;
	}
	if (v->stt == S_CHORD) {
		float baseP = v->fpos * (1.f / (float)(TFR - 1));
		for (int k = 0; k < 4; k++) {
			float fp = clampf(baseP + v->mac[6] * 0.2f * (float)k, 0.f, 1.f) * (float)(TFR - 1);
			int fi = (int)fp; int fi1 = fi + 1 < TFR ? fi + 1 : fi;
			v->chA[k] = v->tab[fi]; v->chB[k] = v->tab[fi1]; v->chF[k] = fp - (float)fi;
		}
	}
	v->ep *= v->pc16; v->es *= v->sc16;
	if (v->sy.on) syCtrl(v);
	if (v->bs.on) bassCtrl(v);
}

static int gStartAct, gStartArpDeg, gStartArpOct;   // chance action (1 OCT, 2 WT, bits 4..5 RM_OCT) + arpeggiator degree/octave offset
static float quantMidi(float m) {   // TUNE.Q: FREE, SEMI (to the semitone), SCALE (to the pads' scale and KEY)
	int q = TUNEQ(gSong.opt[OPT_VARIP]);
	if (q == 1) return (float)(int)(m + (m < 0 ? -0.5f : 0.5f));
	if (q == 2) {
		int sc = gSong.opt[OPT_SCALE] % NSCALE, key = gSong.opt[OPT_KEY] % 12;
		const u8* iv = SCALE_IV[sc];
		float best = m, bd = 1e9f;
		int base = (int)floorx((double)((m - (float)key) / 12.f)) * 12 + key;
		for (int o = -12; o <= 12; o += 12) for (int k = 0; k < 13; k++) {
			float c = (float)(base + o + iv[k]), d = c > m ? c - m : m - c;
			if (d < bd) { bd = d; best = c; }
			if (iv[k] == 12) break;
		}
		return best;
	}
	return m;
}
static float degShift(float m, int deg) {   // m moved deg notes along the pads' scale (from KEY), keeping any detune
	int sc = gSong.opt[OPT_SCALE] % NSCALE, key = gSong.opt[OPT_KEY] % 12;
	const u8* iv = SCALE_IV[sc]; int n = 0; while (iv[n + 1] != 12) n++; n++;
	float r = m - (float)key; int o = (int)floorx((double)(r / 12.f)); float w = r - (float)(o * 12);
	int bi = 0; float bd = 1e9f;
	for (int i = 0; i <= n; i++) { float d = w - (float)(i < n ? iv[i] : 12); d = d < 0 ? -d : d; if (d < bd) { bd = d; bi = i; } }
	if (bi == n) { bi = 0; o++; }
	float detune = r - (float)(o * 12 + iv[bi]);
	int ni = bi + deg, oo = o + (ni >= 0 ? ni / n : -((-ni + n - 1) / n)); ni = ((ni % n) + n) % n;
	return (float)(key + oo * 12 + iv[ni]) + detune;
}
static void voiceKill(int t) {   // a KILL step: what the track plays lets go now (8 ms)
	for (int k = 0; k < 2; k++) { Voice* v = &gV[t][k]; if (!v->on) continue; if (!v->dying || v->fadeC < coef60(0.008f, 1)) { v->dying = 1; v->fadeC = coef60(0.008f, 1); } v->bs.gate = 1; v->bs.held = 0; }
}
static void voiceStart(int t, float vel, const Step* st, int si, int pat) {
	if (!st && (gSong.opt[OPT_MUTE] & 1) && engSilent(t)) return;   // SND mute mode: pads / MIDI stay silent while muted
	int cp = (pat >= 0 && pat < NPAT) ? pat : (gSong.curPat % NPAT);
	float Pl[NP];
	if (gSceneOn && !((gSong.caExcl >> t) & 1)) {
		for (int k = 0; k < NP; k++) Pl[k] = scenePVal(t, k);
	} else {
		for (int k = 0; k < NP; k++) Pl[k] = gSong.p[t][k];
	}
	if (si >= 0) {   // this step's parameter locks
		const Lock* L = gSong.locks[cp]; int nl = gSong.nlocks[cp];
		for (int k = 0; k < nl; k++) if (L[k].trk == t && L[k].step == si && L[k].par < NP) Pl[L[k].par] = (float)L[k].val / 255.f;
	}
	if (si < 0 && !st && gOvrPar[t] >= 0 && gOvrPar[t] < NP) Pl[gOvrPar[t]] = gOvrVal[t];   // a held 16-LEVELS pad
	{   // XY (touch page or circle pad): explicit targets apply at note-on; SMART modulates live in voiceCtrl()
		float xy = Pl[P_XY];
		for (int a = 0; a < 2; a++) {
			float ax = a ? gXYy : gXYx;
			int tg = gSong.xyTarget[a] % NXYT;
			if (tg == XYT_SMART) continue;
			float span = tg == XYT_TUNE ? 0.17f : 0.5f;
			int p = XYT_P[tg];
			if (p >= 0) Pl[p] = clampf(Pl[p] + ax * span * xy, 0, 1);
		}
	}
	{   // MOD: velocity (two targets, with V.THRS threshold) and pressure at the hit (two targets; live ones move in voiceCtrl)
		static const int VS[4][2] = {{P_V1D, P_V1A}, {P_V2D, P_V2A}, {P_P1D, P_P1A}, {P_P2D, P_P2A}};
		float vthr = Pl[P_VTHRS];
		float velMod = vthr > 0.01f ? (vel > vthr ? (vel - vthr) / (1.f - vthr) : 0.f) : vel;
		for (int k = 0; k < 4; k++) {
			int d = pstep(Pl[VS[k][0]], NMT); if (!d) continue;
			float amt = (Pl[VS[k][1]] - 0.5f) * 2.f, src = k < 2 ? velMod : (k == 3 && gPressXY[t]) ? gPressY[t] : gPress[t];
			if (k >= 2 && d <= NLT) continue;   // pressure on a live target: voiceCtrl moves it
			int p = MT_P[d]; float span = p == P_TUNE ? 1.f / 6.f : p == P_O2SEMI ? 0.25f : 1.f;
			Pl[p] = clampf(Pl[p] + amt * src * span, 0, 1);
		}
	}
	float* P = Pl;
	// the note: the step's (CyDrums-style), or the pad's / MIDI's; 60 = as tuned (+ track TRANSPOSE on steps)
	int note = st ? st->note : gAudNote[t], slide = st ? st->slide : gAudSlide[t];
	int tr = (st && P[P_TRINIT] > 0.5f) ? (pstep(P[P_TRANSP], 49) - 24) : 0;
	float semis = (note ? (float)(note - 60) : 0) + (float)tr;
	Voice* old = &gV[t][0];
	if (old->on) {
		gV[t][1] = *old;
		gV[t][1].ks = gKs[t][1];
		if (old->stt == S_STRING || old->stt == S_CLAPR) mm_cpy(gKs[t][1], gKs[t][0], KSLEN * (int)sizeof(float));
		gV[t][1].dying = 1; gV[t][1].fadeC = coef60(0.004f, 1);
	}   // the last hit fades out under the new one (no click)
	Voice* v = &gV[t][0]; mm_set(v, 0, sizeof(*v)); v->ks = gKs[t][0];
	float pos = P[P_POS], tune = P[P_TUNE], dec = P[P_DECAY], fm = P[P_FM];
	if (st) {
		if (st->lock[L_POS]) pos = (float)(st->lock[L_POS] - 1) / 254.f;
		if (st->lock[L_TUNE]) tune = (float)(st->lock[L_TUNE] - 1) / 254.f;
		if (st->lock[L_DEC]) dec = (float)(st->lock[L_DEC] - 1) / 254.f;
		if (st->lock[L_FM]) fm = (float)(st->lock[L_FM] - 1) / 254.f;
	}
	if (st) {   // BRAIN (the pattern's transpose, in scale degrees), RMP+ / RMP- (a degree a pass), and ARP
		int deg = ((gSong.brainMask >> t) & 1) ? gSong.brainRoot[cp] : 0, rd = (gStartAct >> 8) & 15;
		deg += rd >= 8 ? rd - 16 : rd;
		deg += gStartArpDeg;
		if (deg) semis = degShift(tuneMidi(tune) + semis, deg) - tuneMidi(tune);
		if (gStartArpOct) semis += 12.f * (float)gStartArpOct;
	}
	if ((gStartAct & 3) == 1) semis += 12.f;   // OCT?: up an octave this time
	{ int octB = (gStartAct >> 4) & 3; if (octB) semis += 12.f * (float)octB; }   // RM_OCT: octave-climbing roll
	if ((gStartAct & 3) == 2) pos = (float)(hash2((u32)gClock, (u32)t * 977u + 5u) & 0xFFFF) / 65535.f;   // WT?: somewhere else in the table
	if (TUNEQ(gSong.opt[OPT_VARIP])) semis = quantMidi(tuneMidi(tune) + semis) - tuneMidi(tune);   // TUNE.Q
	v->on = 1; v->fade = 1; v->vel = 1.f - P[P_VEL] + P[P_VEL] * vel;
	v->tabI = pstep(P[P_TABLE], NTAB); v->tab = (const float (*)[TLEN])gTables[v->tabI];
	v->pos = pos; v->scan = (P[P_SCAN] - 0.5f) * 2.f; v->es = 1; v->sc16 = coef60(tScan(P[P_STIME]), CTRL) ;
	v->base = tuneHz(tuneMidi(tune) + semis); v->drop = P[P_DROP] * 48.f; v->ep = 1; v->pc16 = coef60(tPitch(P[P_PTIME]), CTRL);
	v->woct = mm_exp2((float)(pstep(P[P_WOCT], 5) - 2));
	float relM = mm_exp2((clampf(gPerfRel, 0.f, 1.f) - 0.5f) * 4.f);
	float td = tDecay(dec) * relM;
	v->aB = 1; v->cB = coef60(td, 1);
	v->aW = 1; v->cW = coef60(td * 0.05f * mm_exp2(P[P_WDEC] * 5.32f), 1);
	v->aN = 1; v->cN = coef60(tNoise(P[P_NDEC]) * relM, 1);
	v->burst = pstep(P[P_BURST], 5); v->burstLeft = v->burst; v->burstGap = (unsigned)(0.0105f * SR); v->burstAt = v->burstGap;
	v->cNb = coef60(0.012f, 1);
	v->aC = P[P_CLICK] > 0.001f ? 1.f : 0; v->cC = coef60(0.006f, 1);
	v->fm = fm * fm * 1.5f;
	v->lW = P[P_WAVE] * P[P_WAVE]; v->lB = P[P_BODY] * P[P_BODY]; v->lN = P[P_NOISE] * P[P_NOISE]; v->lC = P[P_CLICK] * 0.8f;
	v->shape = P[P_SHAPE];
	v->drv = P[P_DRIVE]; v->drvG = 1.f + v->drv * v->drv * 14.f;
	v->dtype = pstep(gSong.dtype[t], 4);
	v->drvInv = 1.f / (1.f + v->drv * (v->dtype == 3 ? 0.8f : 0.6f));
	if (v->dtype == 1) odGains(0.3f + v->drv * 0.7f, &v->odPre, &v->odPost);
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
	{   // Phase 1: OSC 2, scan modes, noise colour, tick, filter, mod envelope
		v->sm1 = pstep(P[P_O1SMODE], NSMODE); v->st1 = tScan(P[P_STIME]) * 4.f; v->rIdx[0] = v->rIdx[1] = -1;
		v->lO2 = P[P_O2] * P[P_O2];
		v->tab2I = pstep(P[P_O2TAB], NTAB); v->tab2 = (const float (*)[TLEN])gTables[v->tab2I]; v->pos2 = P[P_O2POS]; v->scan2 = (P[P_O2SCAN] - 0.5f) * 2.f;
		v->st2 = tScan(P[P_O2STIME]) * 4.f; v->sm2 = pstep(P[P_O2SMODE], NSMODE); v->semi2 = (float)(pstep(P[P_O2SEMI], 49) - 24) + (P[P_O2FINE] - 0.5f);
		v->aO2 = 1; v->cO2 = coef60(tDecay(P[P_O2DEC]) * relM, 1); v->fm2 = P[P_O2FM] * P[P_O2FM] * 1.5f; v->phW2 = 0.25f;
		v->ntype = pstep(P[P_NTYPE], NNTYPE); v->ncolor = colorHz(P[P_COLOR]);
		{ float ci = 0.004f * mm_exp2(P[P_COLOR] * 7.965f); v->nInc = ci > 1.f ? 1.f : ci; v->nPhase = 1.f; v->nHold = 0; }   // CLK8: the first sample takes a value
		v->lT = P[P_TICK] * 0.9f; v->aT = 1; v->cT = coef60(0.0005f * mm_exp2(P[P_TDEC] * 6.f), 1); v->incT = tickHz(P[P_TTONE]) / SR; v->phT = 0; v->ttype = pstep(P[P_TTYPE], NTTYPE);
		v->ftype = pstep(P[P_FTYPE], NFTYPE); v->fcut = P[P_FCUT]; v->fres = P[P_FRES]; v->fenvAmt = (P[P_FENV] - 0.5f) * 16.f; v->fkey = P[P_FKEY];
		v->fA = mm_exp2((P[P_FGAIN] - 0.5f) * 36.f / 6.0206f); v->fk = 2.f - 1.96f * v->fres;
		v->fe = 0; v->fStage = 0; v->fAtkInc = (float)CTRL / (envAtk(P[P_FATK]) * SR); v->fDecC = coef60(envDec(P[P_FDEC]), CTRL);
		v->mamt = (P[P_MAMT] - 0.5f) * 2.f; v->mdest = (v->mamt > 0.01f || v->mamt < -0.01f) ? pstep(P[P_MDEST], NMDEST) : -1;
		v->mamt2 = (P[P_MAMT2] - 0.5f) * 2.f;
		{ int md2 = pstep(P[P_MDEST2], NMDEST + 1); v->mdest2 = (md2 > 0 && (v->mamt2 > 0.01f || v->mamt2 < -0.01f)) ? (md2 - 1) : -1; }
		v->mDelSamp = P[P_MDEL] > 0.01f ? (unsigned)(0.002f * mm_exp2(P[P_MDEL] * 10.f) * SR) : 0u;
		v->me = 0; v->mStage = 0; v->mAtkInc = (float)CTRL / (envAtk(P[P_MATK]) * SR); v->mDecC = coef60(envDec(P[P_MDEC]), CTRL);
		v->wtFree = pstep(P[P_WTFREE], 2);
		v->freeT0 = (float)(gClock & 0xFFFFFFu) / SR;
		v->prSlew = 0.f; v->prSlewY = 0.f;
		v->prK = P[P_ASPD] > 0.01f ? (1.f - sexp(-(float)CTRL / (0.01f * mm_exp2(P[P_ASPD] * 6.9f) * SR))) : 1.f;
		v->mW = v->mN = v->mO2 = 1; v->keyNote = tuneMidi(tune) + semis - 60.f;
	}
	{   // MOLA: the live-mod bases, pressure's live targets, the Sound Structure and its AMP envelope
		v->trk = t; v->mT = v->mB = v->mL = 1.f; v->mLoop = pstep(P[P_MLOOP], 2);
		v->clrT = (pstep(gSong.p[t][P_CLR], 2) ^ (st && (st->gate & STEP_CLR) ? 1 : 0)) ? 1.f : 0.f; v->clr = gClrLast[t];
		v->panB = P[P_PAN]; v->levB = P[P_LEVEL] * P[P_LEVEL] * 1.3f;
		v->levL = scenePVal(t, P_LEVEL); v->panL = scenePVal(t, P_PAN); v->sndL = scenePVal(t, P_SEND); v->sendB = v->send; v->dgl = v->dgr = v->dsend = 0; v->drvB = v->drv; v->scanB = v->scan; v->scan2B = v->scan2;
		v->scMorph0 = gScMorphSm;
		for (int k = 0; k < 2; k++) { int d = pstep(P[k ? P_P2D : P_P1D], NMT); v->pDst[k] = d >= 1 && d <= NLT ? d - 1 : -1; v->pAmt[k] = (P[k ? P_P2A : P_P1A] - 0.5f) * 2.f; }
		v->relT = 0.03f * mm_exp2(P[P_AREL] * 7.4f) * relM; v->clip = P[P_ACLIP]; v->clipInv = 1.f / (1.f + v->clip * 1.5f);
		v->stt = pstep(P[P_STRUCT], NSTRUCT);
		if (v->stt) {
			for (int k = 0; k < 8; k++) v->mac[k] = v->macB[k] = P[P_M1 + k];
			v->stOct = mm_exp2(STR[v->stt].oct); v->lW = v->lB = v->lN = v->lC = v->lO2 = 0; v->burst = v->burstLeft = 0;
			v->hitVel = vel; stStart(v, P);
			// LEGATO (or a SLIDE step): carry on from the note before, no new attack; GLIDE slides the pitch there
			Voice* o = &gV[t][1]; int leg = (pstep(P[P_LEGATO], 2) || slide) && o->on && o->stt == v->stt && o->fade > 0.5f && o->aE > 0.001f;
			float gt = P[P_SGLIDE] > 0.005f ? 0.005f + P[P_SGLIDE] * P[P_SGLIDE] * 0.8f : slide ? 0.06f : 0;
			int g808 = v->stt == S_808 && o->on && o->stt == S_808 && o->aE > 0.01f;   // 808 SUB: slides whenever the last note still sounds
			if (g808) gt = 0.005f + v->macB[1] * v->macB[1] * 0.6f;
			if ((leg || g808 || pstep(P[P_LEGATO], 2)) && o->on && o->stt && gt > 0) { float r = o->stF / (v->base * v->stOct); if (r > 0.01f) { v->glOff = 12.f * mm_log2(r) + o->glOff * 0; v->glC = coefA(gt, CTRL); } }
			if (leg) {
				for (int k = 0; k < 8; k++) { v->sph[k] = o->sph[k]; v->sz[k] = o->sz[k]; }
				v->aE = o->aE; v->aSt = 1; v->aSh = v->aShP = o->aSh;
				if (v->stt == S_STRING || v->stt == S_CLAPR) mm_cpy(v->ks, o->ks, KSLEN * (int)sizeof(float));
				v->ksW = o->ksW; v->ksLp = o->ksLp;
				for (int k = 0; k < 8; k++) v->se[k] = o->se[k];
				o->on = 0;   // no crossfade: the same note goes on
			}
		}
	}
	syStart(v, P, tuneMidi(tune) - 60.f + semis);
	{   // the 303 layer: held for half a step, or right up to the next one when that one slides; a pad holds it
		int gate, g = st && (st->gate & STEP_GATE) ? (st->gate & STEP_GATE) : pstep(P[P_GATE], 33);
		float rm = RATE_M[pstep(gSong.p[t][P_RATE], NRATE)];
		if (st && si >= 0) {
			int len = engClipLen(cp, t); const Step* nx = &gSong.pat[cp].s[t][(si + 1) % len];
			if (nx->on == STEP_TRIG && nx->slide) gate = (int)(1.04f * rm / stepsPerSample());   // tied into a slide
			else gate = (int)((g ? (float)g * 0.25f : 0.5f) * rm / stepsPerSample());
			if (g && !(nx->on == STEP_TRIG && nx->slide)) v->offAt = (unsigned)((float)g * 0.25f * rm / stepsPerSample()) + 1;   // GATE: drums let go too
		} else gate = gAudHold[t] ? -1 : (int)(0.18f * SR);
		Voice* from = gV[t][1].dying && gV[t][1].bs.on ? &gV[t][1] : (Voice*)0;
		bassStart(v, t, P, (float)(int)(tuneMidi(tune) + 0.5f) + semis, vel, from, slide, gate);
		if (from && slide && v->bs.on) gV[t][1].bs.on = 0;   // slid: the note carries on in the new voice only
	}
	voiceCtrl(v);
	// choke: same group cuts the others off
	int g = pstep(P[P_CHOKE], 4);
	if (g) for (int o = 0; o < NTRK; o++) if (o != t && pstep(gSong.p[o][P_CHOKE], 4) == g)
		for (int k = 0; k < 2; k++) if (gV[o][k].on && !gV[o][k].dying) { gV[o][k].dying = 1; gV[o][k].fadeC = coef60(0.012f, 1); }
	gHitFlash[t] = 255;
}

static float gBusL[CHUNK], gBusR[CHUNK], gSend[CHUNK];
static float gBus2L[2][CHUNK], gBus2R[2][CHUNK];   // what the tracks send to EFX 1 / 2
static float gDuckG[CHUNK], gKeyBuf[CHUNK];         // the sidechain: its gain, and what the key tracks play
static int gCurBus, gCurDuck; static float gCurKey, gCurDuckAmt = 1.f;   // the track being run: its BUS, ducked or not, its SC key & receive amount

static float gPkT;   // the loudest sample of the voice being run (for its track's meter)
static void voiceApplyLocks(int t, const Step* st, int si, int pat) {   // a LOCK step: its locks move the sounding note (no new attack)
	Voice* v = &gV[t][0];
	if (!v->on || v->dying) return;
	int cp = (pat >= 0 && pat < NPAT) ? pat : (gSong.curPat % NPAT);
	float Pl[NP]; u8 has[NP]; mm_set(has, 0, sizeof(has));
	for (int k = 0; k < NP; k++) Pl[k] = gSong.p[t][k];
	if (si >= 0) { const Lock* L = gSong.locks[cp]; int nl = gSong.nlocks[cp];
		for (int k = 0; k < nl && k < NLOCK; k++) if (L[k].trk == t && L[k].step == si && L[k].par < NP) { Pl[L[k].par] = (float)L[k].val / 255.f; has[L[k].par] = 1; } }
	if (st->lock[L_POS]) { Pl[P_POS] = (float)(st->lock[L_POS] - 1) / 254.f; has[P_POS] = 1; }
	if (st->lock[L_TUNE]) { Pl[P_TUNE] = (float)(st->lock[L_TUNE] - 1) / 254.f; has[P_TUNE] = 1; }
	if (has[P_POS]) v->pos = Pl[P_POS];
	if (has[P_TUNE] || st->note) {   // the pitch moves (through TUNE.Q, and it holds on the tail)
		int tr = Pl[P_TRINIT] > 0.5f ? (pstep(Pl[P_TRANSP], 49) - 24) : 0;
		float m = tuneMidi(Pl[P_TUNE]) + (st->note ? (float)(st->note - 60) : 0) + (float)tr;
		if (TUNEQ(gSong.opt[OPT_VARIP])) m = quantMidi(m);
		v->base = tuneHz(m); v->keyNote = m - 60.f;
	}
	if (has[P_FCUT]) v->fcut = Pl[P_FCUT];
	if (has[P_FRES]) v->fres = Pl[P_FRES];
	if (has[P_DRIVE]) v->drvB = Pl[P_DRIVE];
	if (has[P_BCUT]) v->bs.cut = Pl[P_BCUT];
	for (int k = 0; k < 8; k++) if (has[P_M1 + k]) v->macB[k] = Pl[P_M1 + k];
	v->clrT = (pstep(gSong.p[t][P_CLR], 2) ^ ((st->gate & STEP_CLR) ? 1 : 0)) ? 1.f : 0.f;
	voiceCtrl(v);
}
static void voiceRun(Voice* v, int off, int n) {
	int needNz = v->stt || v->lN > 0 || v->lC > 0 || v->lT > 0;
	int needB = !v->stt && (v->lB > 0 || v->fm > 0 || v->fm2 > 0 || v->fmMod != 0);
	for (int i = off; i < off + n; i++) {
		if ((v->t & (CTRL - 1)) == 0 && v->t) {
			voiceCtrl(v);
			needB = !v->stt && (v->lB > 0 || v->fm > 0 || v->fm2 > 0 || v->fmMod != 0);
		}
		float nz = needNz ? noise1() : 0.f, y;
		if (v->stt) {
			for (int j = 0; j < v->nSvf; j++) {
				v->sfa[j][0] += v->sfad[j][0]; v->sfa[j][1] += v->sfad[j][1];
				v->sfa[j][2] += v->sfad[j][2]; v->sfa[j][3] += v->sfad[j][3];
			}
			y = stRun(v, nz, gInBuf[i]);
		}   // a Sound Structure instead of the layers
		else {
		// synth body: sine > triangle > square (skipped if body & FM are silent)
		float b = 0.f;
		if (needB) {
			float pb = v->phB, s = sinT(pb);
			if (v->shape < 0.5f) { float tri = pb < 0.25f ? 4.f * pb : pb < 0.75f ? 2.f - 4.f * pb : 4.f * pb - 4.f; b = s + (tri - s) * v->shape * 2.f; }
			else { float tri = pb < 0.25f ? 4.f * pb : pb < 0.75f ? 2.f - 4.f * pb : 4.f * pb - 4.f; float q = pulseB(pb, v->incB, 0.5f); b = tri + (q - tri) * (v->shape - 0.5f) * 2.f; }
			v->phB += v->incB; if (v->phB >= 1.f) v->phB -= 1.f;
		}
		// wavetable, phase bent by the body (FM)
		float w = 0.f;
		if (v->lW > 0) {
			float pw = v->phW + b * (v->fm + v->fmMod); pw -= (float)mfloor(pw);
			float x = pw * TLEN; int ix = (int)x; float fx = x - (float)ix; int ix1 = (ix + 1) & (TLEN - 1); ix &= TLEN - 1;
			float wa = v->w1A[ix] + (v->w1A[ix1] - v->w1A[ix]) * fx;
			float wb = v->w1B[ix] + (v->w1B[ix1] - v->w1B[ix]) * fx;
			w = wa + (wb - wa) * v->w1F;
			v->phW += v->incW; if (v->phW >= 1.f) v->phW -= 1.f;
		}
		float w2 = 0.f;
		if (v->lO2 > 0) {   // OSC 2
			float p2 = v->phW2 + b * v->fm2; p2 -= (float)mfloor(p2);
			float x2 = p2 * TLEN; int j = (int)x2; float fj = x2 - (float)j; int j1 = (j + 1) & (TLEN - 1); j &= TLEN - 1;
			float a2 = v->w2A[j] + (v->w2A[j1] - v->w2A[j]) * fj;
			float b2 = v->w2B[j] + (v->w2B[j1] - v->w2B[j]) * fj;
			w2 = (a2 + (b2 - a2) * v->w2F) * v->aO2;
			v->phW2 += v->incW2; if (v->phW2 >= 1.f) v->phW2 -= 1.f; v->aO2 *= v->cO2;
		}
		// noise through its filter (skipped completely when NOISE level is 0)
		float nOut = 0.f;
		if (v->lN > 0) {
		if (v->nmode == 3 || v->nmode == 4) {   // chip noise: a 15-bit LFSR (GB7: the short 7-bit loop, metallic), clocked by COLOR
			v->lph += v->linc;
			while (v->lph >= 1.f) { v->lph -= 1.f; u32 bt = (v->lfsr ^ (v->lfsr >> 1)) & 1; v->lfsr = (v->lfsr >> 1) | (bt << 14); if (v->nmode == 4) v->lfsr = (v->lfsr & ~0x40u) | (bt << 6); }
			nOut = (v->lfsr & 1) ? 0.6f : -0.6f;
		} else {
			float hi = 0;
			float src = nz;
			switch (v->ntype) {   // NOISE COLOUR
			case 1: v->pk0 = 0.99765f * v->pk0 + nz * 0.099046f; v->pk1 = 0.963f * v->pk1 + nz * 0.2965164f; v->pk2 = 0.57f * v->pk2 + nz * 1.0526913f; src = (v->pk0 + v->pk1 + v->pk2 + nz * 0.1848f) * 0.3f; break;   // PINK
			case 2: v->brown = (v->brown + 0.02f * nz) * (1.f / 1.02f); src = v->brown * 3.5f; break;   // BROWN
			case 3: src = (nz - v->prevN) * 0.5f; v->prevN = nz; break;   // PURPLE
			case 4: { float rf = v->nf > 0.9f ? 0.9f : v->nf, hh = nz + DENORM - v->rlo - 0.06f * v->rbd; v->rbd += rf * hh; v->rlo += rf * v->rbd; src = v->rbd * 0.35f; break; }   // RES: rings at COLOR
			case 5: v->nPhase += v->nInc; if (v->nPhase >= 1.f) { v->nPhase -= 1.f; v->nHold = (float)(int)(nz * 127.f) * (1.f / 127.f); } src = v->nHold; break;   // CLK8: held 8-bit steps
			}
			if (v->nmode >= 5) {   // squares at clangy, unrelated frequencies: the 808's metal
				src = 0; int nk = v->nmode == 5 ? 6 : 2;
				for (int k = 0; k < nk; k++) { v->mph[k] += v->minc[k]; if (v->mph[k] >= 1.f) v->mph[k] -= 1.f; src += v->mph[k] < 0.5f ? 1.f : -1.f; }
				src *= v->nmode == 5 ? 0.33f : 0.6f;
			}
			for (int o = 0; o < 2; o++) { hi = src + DENORM - v->nlo - v->nq * v->nbd; v->nbd += v->nf * hi; v->nlo += v->nf * v->nbd; }   // 2x oversampled: stays stable up top
			if (v->nbd > 8.f) v->nbd = 8.f; else if (v->nbd < -8.f) v->nbd = -8.f;
			nOut = v->nmode == 0 ? v->nlo : v->nmode == 1 || v->nmode == 6 ? v->nbd * 0.8f : hi;
		}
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
		y = (w * v->lW * aW * v->mW + b * v->lB * aB * v->mB + w2 * v->lO2 * v->mO2) * att + nOut * v->lN * aN * v->mN + nz * v->lC * v->aC;
		}
		if (v->lT > 0 && v->aT > 0.0001f) {   // TICK: 10 shapes (SINE..CRACK)
			float tk;
			switch (v->ttype) {
			case 1: tk = v->phT < 0.5f ? 1.f : -1.f; break;
			case 2: tk = v->phT < 0.5f ? v->phT * 4.f - 1.f : 0.f; break;
			case 3: tk = nz; break;
			case 4: tk = sinT(frac1(v->phT * 3.f)); break;
			case 5: {   // SNAP: tight rim/slap double transient
				float e2 = v->t < 12 ? 1.f : (v->t >= 48 && v->t < 72) ? 0.85f : 0.35f;
				tk = (sinT(frac1(v->phT * 2.2f)) * 0.6f + nz * 0.5f) * e2;
				break;
			}
			case 6:   // METAL: inharmonic FM clang transient
				tk = 0.55f * sinT(frac1(v->phT + 0.35f * sinT(frac1(v->phT * 2.756f)))) + 0.45f * sinT(frac1(v->phT * 1.414f));
				break;
			case 7:   // WOOD: dual-mode resonant marimba/clave knock
				tk = 0.65f * sinT(v->phT) + 0.35f * sinT(frac1(v->phT * 2.76f)) * v->aT;
				break;
			case 8:   // ZAP: fast downward pitch-sweep electro chirp
				tk = sinT(v->phT);
				break;
			case 9: {   // CRACK: crunchy 3-bit quantized burst
				float raw = sinT(v->phT) * 0.5f + nz * 0.6f;
				tk = (float)(int)(raw * 3.f) * (1.f / 3.f);
				break;
			}
			default: tk = sinT(v->phT) + (v->t == 0 ? 0.6f : 0); break;
			}
			y += tk * v->aT * v->lT * v->mT;
			float tinc = v->ttype == 8 ? v->incT * (1.f + 3.5f * v->aT * v->aT) : v->incT;
			v->phT = frac1(v->phT + tinc);
			v->aT *= v->cT;
		}
		if (v->sy.on) y += syRun(v) * v->sy.lS;
		if (v->bs.on) y += bassRun(v);
		if (v->ftype) {   // FILTER: a state variable (Zavalishin's TPT), its outputs mixed for each type
			float v3 = y + DENORM - v->fic2, v1 = v->fa1 * v->fic1 + v->fa2 * v3, v2 = v->fic2 + v->fa2 * v->fic1 + v->fa3 * v3;
			v->fic1 = 2.f * v1 - v->fic1; v->fic2 = 2.f * v2 - v->fic2;
			float lp = v2, bp = v1, hp = y - v->fk * v1 - v2;
			v->fa1 += v->fd[0]; v->fa2 += v->fd[1]; v->fa3 += v->fd[2]; v->fk += v->fd[3];
			switch (v->ftype) {
			case 1: y = lp; break; case 2: y = hp; break; case 3: y = bp * (0.35f + 0.65f * v->fk); break;
			case 4: y = y + (v->fA - 1.f) * lp; break; case 5: y = y + (v->fA - 1.f) * hp; break;
			case 7: y = lp + hp; break;   // NOTCH
			default: y = y + (v->fA - 1.f) * v->fk * bp;
			}
		}
		if (v->filt) for (int o = 0; o < 2; o++) { float h2 = y + DENORM - v->flo - 1.1f * v->fbd; v->fbd += v->ff * h2; v->flo += v->ff * v->fbd; }
		if (v->filt) y = v->flo;
		switch (v->dtype) {   // DRIVE: SOFT (tanh), OD (DaisySP overdrive), FOLD (DaisySP wavefolder), TAPE (Airwindows saturation)
		case 1: y = odRunA(y, v->odPre, v->odPost, &v->adx) * 0.7f; break;
		case 2: y = foldProcessA(y, 1.f + v->drv * 5.f, &v->adx) * 0.85f; break;
		case 3: y = tapeSat(y * (1.f + v->drv * 3.f)) * v->drvInv; break;
		default: if (v->drv > 0.001f || y > 0.65f || y < -0.65f) y = mtanh(y * v->drvG) * v->drvInv;
		}
		if (v->crushL > 0) y = (float)mfloor(y * v->crushL + 0.5f) / v->crushL;
		if (!(y == y) || y > 64.f || y < -64.f) { y = 0; v->fade = 0; v->dying = 1; }   // never let a voice poison the mix
		if (v->clip > 0.005f) { float g = 1.f + v->clip * 9.f, c = y * g; c = c > 1.f ? 1.f : c < -1.f ? -1.f : c * (1.5f - 0.5f * c * c); y = c * v->clipInv; }   // AMP: CLIP, after everything
		y *= v->vel * v->fade * v->mL;
		if (v->offAt && v->t == v->offAt && !v->dying) { v->dying = 1; v->fadeC = coef60(v->relT, 1); v->bs.gate = 1; }   // GATE: the note lets go (AMP: A.REL)
		if (v->dying) { v->fade *= v->fadeC; }
		if (gCurKey > 0) gKeyBuf[i] += fabsf_(y) * gCurKey;   // a sidechain key
		if (gCurDuck && gCurDuckAmt > 0.005f) y *= 1.f + (gDuckG[i] - 1.f) * gCurDuckAmt;   // ducked by the keys (scaled by track SC.RCV)
		{ float a = y * v->gl, b = y * v->gr; a = a < 0 ? -a : a; b = b < 0 ? -b : b; if (a > gPkT) gPkT = a; if (b > gPkT) gPkT = b; }
		float yl = y, yr = y; if (v->stt) { float sd = v->sSide * v->vel * v->fade * v->mL; yl += sd; yr -= sd; }   // a structure's stereo (SPREAD, PAN ..)
		if (gCurBus) { gBus2L[gCurBus - 1][i] += yl * v->gl; gBus2R[gCurBus - 1][i] += yr * v->gr; } else { gBusL[i] += yl * v->gl; gBusR[i] += yr * v->gr; }
		if (!(gSong.opt[OPT_EFXRT] == EFXRT_SPLIT && gCurBus == 2) && gMuteBus != 3 && gMuteBus != 4) gSend[i] += y * v->send;
		v->gl += v->dgl; v->gr += v->dgr; v->send += v->dsend;
		v->t++;
	}
	float lvl = v->stt ? (v->aSt ? v->aE : 1.f) + v->aT * v->lT : v->aW * v->lW + v->aB * v->lB + v->aN * v->lN + v->aC * v->lC + v->aO2 * v->lO2 + v->aT * v->lT;
	if ((v->t > 64 && lvl * v->fade < 0.00005f && !v->burstLeft && !v->sy.on && !v->bs.on) || v->fade < 0.0001f) v->on = 0;
}


// ---------------------------------------------------------------- EFX 1 / EFX 2 (CyDrums' effect buses)
// Tracks pick their output (BUS): straight to the mix, or through EFX 1 or EFX 2. Each slot is one of
// CHORUS FLANGER PHASER RING CRUSH ISOLATE VINYL WOW COMP AUTOPAN, with three knobs that follow the type.
const char* EFX_NAMES[NEFX] = {"OFF", "CHORUS", "FLANGER", "PHASER", "RING", "CRUSH", "ISOLATE", "VINYL", "WOW", "COMP", "AUTOPAN",
	"OVERDRIVE", "FUZZ", "EQ", "DELAY", "PING PONG", "LOW PASS", "HIGH PASS", "COMB", "ROOM", "TREMOLO", "AUTOWAH", "DECIMATE"};
static const char* EFX_K[NEFX][3] = {{"A", "B", "C"}, {"RATE", "DEPTH", "MIX"}, {"RATE", "DEPTH", "FDBK"}, {"RATE", "DEPTH", "FDBK"},
	{"FREQ", "WOBBL", "MIX"}, {"BITS", "RATE", "MIX"}, {"LOW", "MID", "HIGH"}, {"CRACK", "HISS", "WEAR"}, {"WOW", "FLUTR", "SPEED"},
	{"AMT", "REL", "MIX"}, {"RATE", "DEPTH", "SHAPE"},
	{"DRIVE", "TONE", "LEVEL"}, {"GAIN", "BIAS", "TONE"}, {"LOW", "MID", "HIGH"}, {"TIME", "FDBK", "MIX"}, {"TIME", "FDBK", "MIX"},
	{"CUT", "RES", "DRIVE"}, {"CUT", "RES", "DRIVE"}, {"PITCH", "FDBK", "MIX"}, {"SIZE", "DAMP", "MIX"}, {"RATE", "DEPTH", "SHAPE"},
	{"SENS", "RANGE", "MIX"}, {"RATE", "JITTR", "MIX"}};
#define EFXD 4096
#define EFXL 32768   // delay / room memory per channel (1 s at 32 kHz)
typedef struct {
	float dl[2][EFXD]; int w;
	float ph, ph2, ap[2][4], fb[2], hold[2]; int hc;
	float lo1[2], lo2[2], hi1[2], lpw[2], hpw[2], env, crk; u32 rng;
	float adx[2]; float big[2][EFXL]; int bw; int cbp[4][2]; int app[2][2]; int lastType; float bT, sv[2][2], tone[2], cb[8][2], cbl[2], ap2[4];   // the delays, the room's combs + allpasses
} Efx;
static inline float tptLp1(float* s, float x, float G) { float v = (x - *s) * G; float y = v + *s; *s = y + v; return y; }
static Efx gEfx[2];
static inline float efxRead2(const float* d, float back, int w) {
	float rp = (float)w - back;
	int a = mfloor(rp);
	float f = rp - (float)a;
	int m = EFXL - 1;
	return herm4(d[(a - 1) & m], d[a & m], d[(a + 1) & m], d[(a + 2) & m], f);
}
static inline float efxRead(const float* d, float back, int w) {
	float rp = (float)w - back;
	int a = mfloor(rp);
	float f = rp - (float)a;
	int m = EFXD - 1;
	return herm4(d[(a - 1) & m], d[a & m], d[(a + 1) & m], d[(a + 2) & m], f);
}
static void efxRun(Efx* e, int type, float A, float B, float C, float* L, float* R, int n, float sps) {
	if (e->lastType != type) {
		e->lastType = type;
		e->fb[0] = e->fb[1] = e->adx[0] = e->adx[1] = 0;
		e->lo1[0] = e->lo1[1] = e->lo2[0] = e->lo2[1] = e->hi1[0] = e->hi1[1] = 0;
		e->lpw[0] = e->lpw[1] = e->hpw[0] = e->hpw[1] = e->tone[0] = e->tone[1] = 0;
		e->sv[0][0] = e->sv[0][1] = e->sv[1][0] = e->sv[1][1] = 0;
		e->cbl[0] = e->cbl[1] = 0; e->ap2[0] = e->ap2[1] = e->ap2[2] = e->ap2[3] = 0;
		e->env = e->crk = 0;
		for (int k = 0; k < 4; k++) { e->ap[0][k] = e->ap[1][k] = 0; }
		for (int k = 0; k < 8; k++) { e->cb[k][0] = e->cb[k][1] = 0; }
	}
	float ms = SR * 0.001f;
	switch (type) {
	case 1: case 2: {   // CHORUS: two voices round 12 ms; FLANGER: 1..5 ms with feedback
		float rate = 0.05f * mm_exp2(A * 6.6f), fl = type == 2;
		for (int i = 0; i < n; i++) {
			e->ph += rate / SR; if (e->ph >= 1) e->ph -= 1;
			float mL = sinT(e->ph), mR = sinT(frc(e->ph + 0.25f));
			float bL = fl ? (1.f + B * 4.f) * 0.5f * (1.f + mL) * ms + 0.3f * ms : (12.f + B * 8.f * mL) * ms;
			float bR = fl ? (1.f + B * 4.f) * 0.5f * (1.f + mR) * ms + 0.3f * ms : (12.f + B * 8.f * mR) * ms;
			float dL = efxRead(e->dl[0], bL, e->w), dR = efxRead(e->dl[1], bR, e->w);
			float fbk = fl ? C * 0.92f : 0;
			e->dl[0][e->w] = L[i] + mtanh(dL * fbk) + DENORM; e->dl[1][e->w] = R[i] + mtanh(dR * fbk) + DENORM; if (++e->w >= EFXD) e->w = 0;
			float mix = fl ? 0.5f : C;
			L[i] = L[i] * (1.f - mix * 0.5f) + dL * mix; R[i] = R[i] * (1.f - mix * 0.5f) + dR * mix;
		}
		break; }
	case 3: {   // PHASER: four allpasses swept by an LFO, with feedback (per-sample ramped a)
		float rate = 0.05f * mm_exp2(A * 6.f);
		e->ph += rate * (float)n / SR; if (e->ph >= 1) e->ph -= 1;
		float invN = n > 0 ? 1.f / (float)n : 1.f;
		for (int c = 0; c < 2; c++) {
			float lfo = 0.5f + 0.5f * sinT(frc(e->ph + (c ? 0.25f : 0))), fc = 200.f * mm_exp2(lfo * B * 5.f + 0.5f), t = tanTurns(fc / (2.f * SR)), aTgt = (1.f - t) / (1.f + t);
			float a = e->cbl[c] == 0.f ? aTgt : e->cbl[c];
			float da = (aTgt - a) * invN;
			float* X = c ? R : L;
			for (int i = 0; i < n; i++) {
				float x = X[i] + mtanh(e->fb[c] * C * 0.85f) + DENORM, y = x;
				for (int k = 0; k < 4; k++) { float o = -a * y + e->ap[c][k]; e->ap[c][k] = y + a * o; y = o; }
				e->fb[c] = y; X[i] = (X[i] + y) * 0.6f;
				a += da;
			}
			e->cbl[c] = aTgt;
		}
		break; }
	case 4: {   // RING: a sine carrier, wobbling
		float f0 = 30.f * mm_exp2(A * 6.6f);
		for (int i = 0; i < n; i++) {
			e->ph2 += 2.f / SR; if (e->ph2 >= 1) e->ph2 -= 1;
			float f = f0 * mm_exp2(B * sinT(e->ph2)); e->ph += f / SR; if (e->ph >= 1) e->ph -= 1;
			float c = sinT(e->ph); L[i] += (L[i] * c - L[i]) * C; R[i] += (R[i] * c - R[i]) * C;
		}
		break; }
	case 5: {   // CRUSH: fewer bits, a lower rate
		float lv = mm_exp2(15.f - A * 14.f); int hold = 1 + (int)(B * B * 63.f);
		for (int i = 0; i < n; i++) {
			if (--e->hc <= 0) { e->hc = hold; e->hold[0] = (float)mfloor(L[i] * lv + 0.5f) / lv; e->hold[1] = (float)mfloor(R[i] * lv + 0.5f) / lv; }
			L[i] += (e->hold[0] - L[i]) * C; R[i] += (e->hold[1] - R[i]) * C;
		}
		break; }
	case 6: {   // ISOLATE: phase-aligned 3-band Linkwitz-Riley (LR2) DJ kill EQ (centre = 0.00 dB flat, down = true kill, up = +6 dB)
		float gLo = tanTurns(250.f / (2.f * SR)), GLo = gLo / (1.f + gLo);
		float gHi = tanTurns(3000.f / (2.f * SR)), GHi = gHi / (1.f + gHi);
		float gl = A < 0.5f ? (A * 2.f) * (A * 2.f) : 1.f + (A - 0.5f) * 2.f;
		float gm = B < 0.5f ? (B * 2.f) * (B * 2.f) : 1.f + (B - 0.5f) * 2.f;
		float gh = C < 0.5f ? (C * 2.f) * (C * 2.f) : 1.f + (C - 0.5f) * 2.f;
		for (int c = 0; c < 2; c++) {
			float* X = c ? R : L;
			for (int i = 0; i < n; i++) {
				float x = X[i] + DENORM;
				float lp1 = tptLp1(&e->lo1[c], x, GLo);
				float lo = tptLp1(&e->lo2[c], lp1, GLo);
				float hpA = x - lp1;
				float mh = -(hpA - tptLp1(&e->hi1[c], hpA, GLo));   // LR2 HP inverted: lo + mh is exact 1st-order allpass
				float m1 = tptLp1(&e->lpw[c], mh, GHi);
				float mid = tptLp1(&e->hpw[c], m1, GHi);
				float hiA = mh - m1;
				float hi = -(hiA - tptLp1(&e->sv[c][0], hiA, GHi));
				float loAl = 2.f * tptLp1(&e->sv[c][1], lo, GHi) - lo;   // phase-align low band with 3 kHz split
				X[i] = loAl * gl + mid * gm + hi * gh;
			}
		}
		break; }
	case 7: {   // VINYL: crackle, hiss, and wear (a narrower, duller band)
		float kl = hzK(14000.f - C * 10500.f), kh = hzK(20.f + C * 230.f);
		for (int i = 0; i < n; i++) {
			e->rng = e->rng * 1664525u + 1013904223u; float r = (float)(e->rng >> 9) / 8388608.f - 1.f;
			e->rng = e->rng * 1664525u + 1013904223u;
			if ((e->rng >> 16) < (u32)(A * A * 60.f)) e->crk = r * 0.7f;   // a pop
			float pop = e->crk; e->crk *= 0.82f;
			float mono = (L[i] + R[i]) * 0.5f;
			for (int c = 0; c < 2; c++) { float* X = c ? R : L; float x = X[i] + (mono - X[i]) * C * 0.5f + pop * A + r * B * 0.03f;
				e->lpw[c] += (x - e->lpw[c]) * kl; e->hpw[c] += (e->lpw[c] - e->hpw[c]) * kh; X[i] = e->lpw[c] - e->hpw[c]; }
		}
		break; }
	case 8: {   // WOW: a slow pitch drift and a quick flutter (a moving delay)
		float sp = 0.25f + C * 1.5f;
		for (int i = 0; i < n; i++) {
			e->ph += 0.55f * sp / SR; if (e->ph >= 1) e->ph -= 1; e->ph2 += 9.f * sp / SR; if (e->ph2 >= 1) e->ph2 -= 1;
			float back = (6.f + A * 5.f * (1.f + sinT(e->ph)) + B * 0.5f * (1.f + sinT(e->ph2))) * ms;
			e->dl[0][e->w] = L[i]; e->dl[1][e->w] = R[i]; L[i] = efxRead(e->dl[0], back, e->w); R[i] = efxRead(e->dl[1], back, e->w); if (++e->w >= EFXD) e->w = 0;
		}
		break; }
	case 9: {   // COMP: fast-attack punch compressor (0.3 ms attack, bounded makeup, soft safety ceiling), parallel MIX
		float thr = mm_exp2(-A * 5.f), rel = sexp(-1.f / ((0.03f + B * 0.6f) * SR)), atk = sexp(-1.f / (0.0003f * SR));
		float mk = 1.f / (0.35f + 0.65f * (thr + (1.f - thr) * 0.25f));
		for (int i = 0; i < n; i++) {
			float pk = fabsf_(L[i]) > fabsf_(R[i]) ? fabsf_(L[i]) : fabsf_(R[i]);
			e->env = pk > e->env ? pk + (e->env - pk) * atk : pk + (e->env - pk) * rel;
			float g = e->env > thr ? (thr + (e->env - thr) * 0.25f) / e->env : 1.f;
			g *= mk;
			float cL = mtanh(L[i] * g * 0.85f) * (1.f / 0.85f);
			float cR = mtanh(R[i] * g * 0.85f) * (1.f / 0.85f);
			L[i] += (cL - L[i]) * C; R[i] += (cR - R[i]) * C;
		}
		break; }
	case 11: case 12: {   // OVERDRIVE (DaisySP ADAA), FUZZ (asymmetric, gated by BIAS + 20 Hz DC blocker)
		float kt = hzK(800.f * mm_exp2((type == 11 ? B : C) * 4.5f));
		float pre = 1.f, post = 1.f; if (type == 11) odGains(0.25f + A * 0.75f, &pre, &post);
		float odOut = 0.25f + C * 0.9f;
		float fzG = 1.f + A * 40.f, fzBias = (B - 0.5f) * 0.6f;
		for (int c = 0; c < 2; c++) { float* X = c ? R : L;
			for (int i = 0; i < n; i++) { float x = X[i], y;
				if (type == 11) {
					y = odRunA(x, pre, post, &e->adx[c]) * odOut;
				} else {
					float u = x * fzG + fzBias;
					y = u > 0 ? 1.f - sexp(-u) : -(1.f - sexp(u * 1.6f)) * 0.8f;
					y *= 0.5f;
					float ydc = y - e->lpw[c] + 0.996f * e->hpw[c] + DENORM;
					e->lpw[c] = y; e->hpw[c] = ydc;
					y = ydc;
				}
				e->tone[c] += (y + DENORM - e->tone[c]) * kt; X[i] = e->tone[c]; } }
		break; }
	case 13: {   // EQ: low shelf 200 Hz, a mid bell at 1.2 kHz, a high shelf 5 kHz, each +-12 dB
		float kl = hzK(200.f), kh = hzK(5000.f), km1 = hzK(700.f), km2 = hzK(2000.f);
		float gl = mm_exp2((A - 0.5f) * 4.f), gm = mm_exp2((B - 0.5f) * 4.f), gh = mm_exp2((C - 0.5f) * 4.f);
		for (int c = 0; c < 2; c++) { float* X = c ? R : L;
			for (int i = 0; i < n; i++) {
				float x = X[i] + DENORM; e->lo1[c] += (x - e->lo1[c]) * kl; e->hi1[c] += (x - e->hi1[c]) * kh;
				e->lpw[c] += (x - e->lpw[c]) * km2; e->hpw[c] += (e->lpw[c] - e->hpw[c]) * km1; float mid = e->lpw[c] - e->hpw[c];
				X[i] = x + e->lo1[c] * (gl - 1.f) + (x - e->hi1[c]) * (gh - 1.f) + mid * (gm - 1.f);
			} }
		break; }
	case 14: case 15: {   // DELAY, PING PONG: in time (1/16 .. 1/2, dotted / triplet), darker repeats
		static const float DT[8] = {1, 1.5f, 2, 3, 4, 6, 8, 4.f / 3.f};
		float want = DT[pstep(A, 8)] / sps; if (want > EFXL - 4) want = EFXL - 4; if (e->bT <= 0) e->bT = want;
		float fb = B * 0.95f, kd = hzK(4500.f), gl = 1.f - mm_exp2(-1.f / (0.05f * SR));
		for (int i = 0; i < n; i++) {
			e->bT += (want - e->bT) * gl;
			float rp = (float)e->bw - e->bT; while (rp < 0) rp += EFXL; int a0 = (int)rp; if (a0 >= EFXL) a0 -= EFXL; float fr = rp - (float)a0; int a1 = a0 + 1 >= EFXL ? 0 : a0 + 1;
			float dL = e->big[0][a0] + (e->big[0][a1] - e->big[0][a0]) * fr, dR = e->big[1][a0] + (e->big[1][a1] - e->big[1][a0]) * fr;
			e->tone[0] += (dL - e->tone[0]) * kd; e->tone[1] += (dR - e->tone[1]) * kd;
			if (type == 14) { e->big[0][e->bw] = L[i] + mtanh(e->tone[0] * fb) + DENORM; e->big[1][e->bw] = R[i] + mtanh(e->tone[1] * fb) + DENORM; }
			else { e->big[0][e->bw] = (L[i] + R[i]) * 0.5f + mtanh(e->tone[1] * fb) + DENORM; e->big[1][e->bw] = mtanh(e->tone[0] * fb) + DENORM; }
			if (++e->bw >= EFXL) e->bw = 0;
			L[i] += dL * C; R[i] += dR * C;
		}
		break; }
	case 16: case 17: {   // LOW PASS, HIGH PASS: resonant TPT SVF with drive + per-sample coefficient ramp (no zipper)
		float fc = 30.f * mm_exp2(A * 9.4f); if (fc > SR * 0.45f) fc = SR * 0.45f;
		float g = tanTurns(fc / (2.f * SR)), kT = 2.f - 1.9f * B, a1T = 1.f / (1.f + g * (g + kT)), a2T = g * a1T, a3T = g * a2T;
		float dg = 1.f + C * 6.f, invC = 1.f / (1.f + C);
		float a1 = e->ap2[0] > 0.f ? e->ap2[0] : a1T, a2 = e->ap2[0] > 0.f ? e->ap2[1] : a2T;
		float a3 = e->ap2[0] > 0.f ? e->ap2[2] : a3T, k = e->ap2[0] > 0.f ? e->ap2[3] : kT;
		float invN = n > 0 ? 1.f / (float)n : 1.f;
		float da1 = (a1T - a1) * invN, da2 = (a2T - a2) * invN, da3 = (a3T - a3) * invN, dk = (kT - k) * invN;
		for (int i = 0; i < n; i++) {
			for (int c = 0; c < 2; c++) {
				float* X = c ? R : L; float* ic = e->sv[c];
				float x = C > 0.01f ? mtanh(X[i] * dg) * invC : X[i];
				float v3 = x + DENORM - ic[1], v1 = a1 * ic[0] + a2 * v3, v2 = ic[1] + a2 * ic[0] + a3 * v3;
				ic[0] = 2.f * v1 - ic[0]; ic[1] = 2.f * v2 - ic[1];
				X[i] = type == 16 ? v2 : x - k * v1 - v2;
			}
			a1 += da1; a2 += da2; a3 += da3; k += dk;
		}
		e->ap2[0] = a1T; e->ap2[1] = a2T; e->ap2[2] = a3T; e->ap2[3] = kT;
		break; }
	case 18: {   // COMB: a tuned resonator (PITCH C1 .. C7), damped soft-limited feedback
		float hz = 32.7f * mm_exp2(A * 6.f), back = SR / hz, fb = (B - 0.5f) * 1.9f; if (back > EFXL - 4) back = EFXL - 4;
		float kd = hzK(9000.f);
		for (int i = 0; i < n; i++) {
			float dL = efxRead2(e->big[0], back, e->bw), dR = efxRead2(e->big[1], back, e->bw);
			e->tone[0] += (dL - e->tone[0]) * kd; e->tone[1] += (dR - e->tone[1]) * kd;
			e->big[0][e->bw] = L[i] + mtanh(e->tone[0] * fb) + DENORM; e->big[1][e->bw] = R[i] + mtanh(e->tone[1] * fb) + DENORM; if (++e->bw >= EFXL) e->bw = 0;
			L[i] += dL * C; R[i] += dR * C;
		}
		break; }
	case 19: {   // ROOM: 4 stereo combs + 2 series Schroeder allpass diffusers (0 divides, 0 extra RAM)
		static const int CL[4] = {1116, 1188, 1277, 1356};
		static const int AL[2] = {225, 556};
		float sz = 0.35f + A * 0.6f, sc = SR / 44100.f * (0.5f + A * 0.5f), damp = 0.1f + B * 0.7f, idamp = 1.f - damp;
		float asc = SR / 44100.f;
		int lens[4][2], alens[2][2];
		for (int k = 0; k < 4; k++) for (int c = 0; c < 2; c++) {
			int len = (int)(CL[k] * sc) + (c ? 23 : 0);
			if (len < 32) len = 32;
			if (len > 4095) len = 4095;
			lens[k][c] = len;
			if (e->cbp[k][c] >= len) e->cbp[k][c] = 0;
		}
		for (int k = 0; k < 2; k++) for (int c = 0; c < 2; c++) {
			int len = (int)(AL[k] * asc) + (c ? 23 : 0);
			if (len < 16) len = 16;
			if (len > 4095) len = 4095;
			alens[k][c] = len;
			if (e->app[k][c] >= len) e->app[k][c] = 0;
		}
		for (int i = 0; i < n; i++) {
			float in = (L[i] + R[i]) * 0.3f, oL = 0, oR = 0;
			for (int k = 0; k < 4; k++) {
				int p0 = e->cbp[k][0], ix0 = (k << 12) + p0;
				float d0 = e->big[0][ix0]; e->cb[k][0] += (d0 - e->cb[k][0]) * idamp; e->big[0][ix0] = in + e->cb[k][0] * sz + DENORM;
				if (++p0 >= lens[k][0]) p0 = 0;
				e->cbp[k][0] = p0;
				oL += d0;
				int p1 = e->cbp[k][1], ix1 = (k << 12) + p1;
				float d1 = e->big[1][ix1]; e->cb[k][1] += (d1 - e->cb[k][1]) * idamp; e->big[1][ix1] = in + e->cb[k][1] * sz + DENORM;
				if (++p1 >= lens[k][1]) p1 = 0;
				e->cbp[k][1] = p1;
				oR += d1;
			}
			// 2 series Schroeder allpasses per channel in unused lanes 4 & 5 of e->big
			for (int k = 0; k < 2; k++) {
				int base = (4 + k) << 12;
				int p0 = e->app[k][0], ix0 = base + p0;
				float b0 = e->big[0][ix0], y0 = -oL + b0;
				e->big[0][ix0] = oL + b0 * 0.5f + DENORM;
				if (++p0 >= alens[k][0]) p0 = 0;
				e->app[k][0] = p0;
				oL = y0;
				int p1 = e->app[k][1], ix1 = base + p1;
				float b1 = e->big[1][ix1], y1 = -oR + b1;
				e->big[1][ix1] = oR + b1 * 0.5f + DENORM;
				if (++p1 >= alens[k][1]) p1 = 0;
				e->app[k][1] = p1;
				oR = y1;
			}
			L[i] += oL * 0.25f * C; R[i] += oR * 0.25f * C;
		}
		break; }
	case 20: {   // TREMOLO: in time, sine to square
		static const float BEATS[6] = {0.5f, 1, 2, 4, 8, 16}; float inc = sps / BEATS[pstep(A, 6)];
		for (int i = 0; i < n; i++) {
			e->ph += inc; if (e->ph >= 1) e->ph -= 1;
			float s = sinT(e->ph); s = s + (s * 4.f / (1.f + fabsf_(s * 4.f)) * 1.25f - s) * C; s = clampf(s, -1, 1);
			float g = 1.f - B * (0.5f - 0.5f * s); L[i] *= g; R[i] *= g;
		}
		break; }
	case 21: {   // AUTOWAH: an envelope follower opens a resonant band-pass
		float atk = sexp(-1.f / (0.004f * SR)), rel = sexp(-1.f / (0.12f * SR));
		const float k = 0.35f;
		float a1 = 1.f, a2 = 0.f, a3 = 0.f;
		for (int i = 0; i < n; i++) {
			float pk = fabsf_(L[i]) + fabsf_(R[i]); e->env = pk > e->env ? pk + (e->env - pk) * atk : pk + (e->env - pk) * rel;
			if ((i & 15) == 0) {
				float fc = 250.f * mm_exp2(clampf(e->env * (1.f + A * 8.f), 0, 1) * (1.f + B * 4.f)); if (fc > SR * 0.4f) fc = SR * 0.4f;
				float g = tanTurns(fc / (2.f * SR)); a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
			}
			for (int c = 0; c < 2; c++) { float* X = c ? R : L; float* ic = e->sv[c]; float x = X[i];
				float v3 = x + DENORM - ic[1], v1 = a1 * ic[0] + a2 * v3, v2 = ic[1] + a2 * ic[0] + a3 * v3; ic[0] = 2.f * v1 - ic[0]; ic[1] = 2.f * v2 - ic[1];
				X[i] = x + (v1 * k * 2.5f - x) * C; }
		}
		break; }
	case 22: {   // DECIMATE: a lower sample rate (no bit loss), with a wandering clock
		float hold = 1.f + A * A * 40.f;
		for (int i = 0; i < n; i++) {
			e->ph += 1.f; if (e->ph >= hold) { e->rng = e->rng * 1664525u + 1013904223u; e->ph -= hold * (1.f + B * ((float)(e->rng >> 9) / 8388608.f - 1.f) * 0.5f); if (e->ph < 0) e->ph = 0; e->hold[0] = L[i]; e->hold[1] = R[i]; }
			L[i] += (e->hold[0] - L[i]) * C; R[i] += (e->hold[1] - R[i]) * C;
		}
		break; }
	case 10: {   // AUTOPAN: in time (1/16 .. 2 bars), sine to square
		static const float BEATS[6] = {1, 2, 4, 8, 16, 32}; float steps = BEATS[pstep(A, 6)], inc = sps / steps;
		for (int i = 0; i < n; i++) {
			e->ph += inc; if (e->ph >= 1) e->ph -= 1;
			float s = sinT(e->ph); s = s + (s * 4.f / (1.f + fabsf_(s * 4.f)) * 1.25f - s) * C; s = clampf(s, -1, 1);
			float p = s * B; L[i] *= 1.f - (p > 0 ? p : 0); R[i] *= 1.f + (p < 0 ? p : 0);
		}
		break; }
	}
}
void engFxName(int i, char* o) {
	static const char* N[NFX] = {"EFX 1", "", "", "", "EFX 2", "", "", "", "DUCK", "REL", "FILT", "RES", "INPUT", "IN BUS", "COMP", "IN SND"};
	if (i == FX_E1A || i == FX_E1B || i == FX_E1C || i == FX_E2A || i == FX_E2B || i == FX_E2C) { int slot = i >= FX_E2T, k = i - (slot ? FX_E2A : FX_E1A); mm_str(o, 8, EFX_K[pstep(gSong.fx[slot ? FX_E2T : FX_E1T], NEFX)][k], 0, 0); return; }
	mm_str(o, 8, i < NFX ? N[i] : i == FX_MDRV ? "M.DRV" : i == FX_MBLD ? "M.BLD" : i == FX_FXDCK ? "FX.DCK" : "", 0, 0);
}
void engFmtFx(int i, float v, char* o) {
	if (i == FX_E1T || i == FX_E2T) { static const char* SH[NEFX] = {"OFF", "CHRUS", "FLANG", "PHASE", "RING", "CRUSH", "ISOL", "VINYL", "WOW", "COMP", "PAN", "DRIVE", "FUZZ", "EQ", "DELAY", "PING", "LP", "HP", "COMB", "ROOM", "TREM", "WAH", "DECIM"}; mm_str(o, 12, SH[pstep(v, NEFX)], 0, 0); return; }
	if (i == FX_SCD) { int d = (int)(v * 24.f + 0.5f), k = 0; if (d) o[k++] = '-'; k += mm_itoa(d, o + k); o[k++] = 'D'; o[k++] = 'B'; o[k] = 0; return; }
	if (i == FX_SCR) { fmtMs(0.03f + v * v * 0.8f, o); return; }
	if (i == FX_MDRV || i == FX_MBLD || i == FX_FXDCK) { if (v < 0.005f) { mm_str(o, 12, "OFF", 0, 0); return; } fmtPct(v, o); return; }
	if (i == FX_INLV || i == FX_INSEND) { if (v < 0.005f) { mm_str(o, 12, "OFF", 0, 0); return; } fmtPct(v, o); return; }
	if (i == FX_INBUS) { static const char* B[6] = {"DRY", "EFX 1", "EFX 2", "DRY 12", "E1 12", "E2 12"}; mm_str(o, 12, B[pstep(v, 6)], 0, 0); return; }
	if (i == FX_MCOMP) { if (v < 0.01f) { mm_str(o, 12, "GLUE", 0, 0); return; } fmtPct(v, o); return; }
	if (i == FX_MFILT) {   // L341, H3.4K
		if (v > 0.48f && v < 0.52f) { mm_str(o, 12, "OFF", 0, 0); return; }
		float hz = v < 0.5f ? 20000.f * mm_exp2(-(0.48f - v) / 0.48f * 9.f) : 20.f * mm_exp2((v - 0.52f) / 0.48f * 9.f); int k = 0; o[k++] = v < 0.5f ? 'L' : 'H';
		if (hz < 1000.f) k += mm_itoa((int)(hz + 0.5f), o + k); else { int d = (int)(hz / 100.f + 0.5f); k += mm_itoa(d / 10, o + k); if (d < 100) { o[k++] = '.'; k += mm_itoa(d % 10, o + k); } o[k++] = 'K'; }
		o[k] = 0; return; }
	int slot = i >= FX_E2T && i <= FX_E2C, ty = pstep(gSong.fx[slot ? FX_E2T : FX_E1T], NEFX), k = i - (slot ? FX_E2A : FX_E1A);
	if (ty == 6 && k >= 0 && k < 3) { if (v < 0.02f) { mm_str(o, 12, "KILL", 0, 0); return; } fmtBip(v, o); return; }
	if ((ty == 14 || ty == 15) && k == 0) { static const char* D[8] = {"1/16", "1/16D", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/8T"}; mm_str(o, 12, D[pstep(v, 8)], 0, 0); return; }
	if (ty == 20 && k == 0) { static const char* R[6] = {"1/32", "1/16", "1/8", "1/4", "1/2", "1 BAR"}; mm_str(o, 12, R[pstep(v, 6)], 0, 0); return; }
	if (ty == 13 && k >= 0 && k < 3) { int d = (int)((v - 0.5f) * 24.f + (v >= 0.5f ? 0.5f : -0.5f)), q = 0; if (d > 0) o[q++] = '+'; q += mm_itoa(d, o + q); o[q++] = 'D'; o[q++] = 'B'; o[q] = 0; return; }
	if ((ty == 16 || ty == 17) && k == 0) { fmtHz(30.f * mm_exp2(v * 9.4f), o); return; }
	if (ty == 18 && k == 0) { char nn[8]; engNoteName(24 + (int)(v * 72.f + 0.5f), nn); mm_str(o, 12, nn, 0, 0); return; }
	if (ty == 18 && k == 1) { fmtBip(v, o); return; }
	if (ty == 10 && k == 0) { static const char* R[6] = {"1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS"}; mm_str(o, 12, R[pstep(v, 6)], 0, 0); return; }
	fmtPct(v, o);
}
// the master filter (MFX): one knob, low-pass to the left of centre, high-pass to the right
static float gMfIc[2][2];
static float gSmDly = -1, gSmFbk, gSmVerb, gSmVol = -1, gMmG = 1.f;   // gMmG: MASTER MUTE's gain   // the master levels, glided (~20 ms) so live moves never zipper
static float gMfC = 0.f, gMfRes = -1.f;   // the master filter's smoothed control (-0.5 LP .. 0 off .. +0.5 HP) and resonance
static float gKSm20, gKSm4, gKMf25, gKGlide60, gKDlHp, gKDkRel, gKDkAtt, gKCompRel, gKCompAtt, gKEnsLp;
static void mfxFilter(float* L, float* R, int n) {
	float v = sceneFxVal(FX_MFILT); { float pf = gPerfFilt; if (pf > 0.06f || pf < -0.06f) v = pf > 0 ? 0.52f + (pf - 0.06f) / 0.94f * 0.4f : 0.48f + (pf + 0.06f) / 0.94f * 0.42f; }   // the circle pad wins while it's pushed
	float tc = v - 0.5f, tres = sceneFxVal(FX_MRES);
	if (gMfRes < 0) gMfRes = tres;
	if (tc > -0.02f && tc < 0.02f && gMfC > -0.0005f && gMfC < 0.0005f) { gMfC = 0; gMfIc[0][0] = gMfIc[0][1] = gMfIc[1][0] = gMfIc[1][1] = 0; return; }   // off, and settled
	// glide the control (~25 ms) so a sweep never steps; through the centre it fades to dry, so LP <-> HP never clicks
	float sk = gKMf25;
	float g = 0, k = 2, a1 = 1, a2 = 0, a3 = 0, wet = 0; int hp = 0;
	for (int i = 0; i < n; i++) {
		if ((i & 7) == 0) {   // the coefficients, every 8 samples
			for (int s8 = 0; s8 < 8; s8++) { gMfC += (tc - gMfC) * sk; gMfRes += (tres - gMfRes) * sk; }
			float c = gMfC; hp = c > 0; float a = c < 0 ? -c : c;
			wet = a >= 0.02f ? 1.f : a * 50.f;
			float vv = c + 0.5f;
			float fc = hp ? 20.f * mm_exp2((vv - 0.52f) / 0.48f * 9.f) : 20000.f * mm_exp2(-(0.48f - vv) / 0.48f * 9.f);
			if (a < 0.02f) fc = hp ? 20.f : 20000.f;
			if (fc > SR * 0.45f) fc = SR * 0.45f;
			g = tanTurns(fc / (2.f * SR)); k = 2.f - 1.9f * gMfRes; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
		}
		for (int c = 0; c < 2; c++) { float* X = c ? R : L; float* ic = gMfIc[c];
			float x = X[i], v3 = x + DENORM - ic[1], v1 = a1 * ic[0] + a2 * v3, v2 = ic[1] + a2 * ic[0] + a3 * v3; ic[0] = 2.f * v1 - ic[0]; ic[1] = 2.f * v2 - ic[1];
			float y = hp ? x - k * v1 - v2 : v2; X[i] = x + (y - x) * wet; }
	}
}
// the sidechain compressor: tracks with an SC key duck everything else
static float gScEnv;

// ---------------------------------------------------------------- effects
// DELAY: a tape-style ping-pong. TIME glides (no clicks), the repeats lose lows and highs (D.TONE) and saturate
// instead of clipping, with a slow wow. REVERB: Mutable Instruments' Rings / Elements reverb (fx3p.c) after a short
// pre-delay. COLOR: Rings' ensemble on everything above the kick, Airwindows DeRez and TapeHack2. Then the returns
// duck a little under the drums, a glue compressor and a soft clipper.
#define DLMAX 106000
static float gDlL[DLMAX], gDlR[DLMAX]; static int gDlW, gDlValid; static float gDlT = -1, gDlLp[2], gDlHp[2], gWow;
static Adaa gDlAdaa[2], gMDrvAdaa[2], gLimAdaa[2];
static int gRevDrain, gRevSleep, gDlySleep;
static float gPreBuf[4800]; static int gPreW, gPreValid;   // reverb pre-delay (up to ~0.1 s at 48 kHz)
static float gDuck, gComp = 1.f, gDcX[2], gDcY[2], gEnsLp[2], gRevHp, gRevOutG = 1.f, gPatVolSm = 1.f;

#define SNIPMAX 196608   // 1-bar stereo s16 audio ring (~6.0 s at 32.728 kHz, ~768 KB for Old 2DS)
static short gSnipL[SNIPMAX], gSnipR[SNIPMAX];
static int gSnipW, gSnipCapW, gSnipPos, gSnipWas;
static float gSnipEnv;
volatile int gSnipOn, gSnipDiv = 5;   // default 5 = 1/16
volatile float gSnipDepth = 1.f, gSnipBal = 1.f;
static const float SNIP_STEPS[NSNIP] = {16.f, 8.f, 4.f, 2.f, 4.f / 3.f, 1.f, 2.f / 3.f, 0.5f, 1.f / 3.f, 0.25f, 0.125f};

// MOLD: OP-XY / KO-II Punch-In Performance FX (pre-allocated 64 KB stereo ring, zero malloc, O(1) panic)
#define PUNCHMAX 16384
static short gPunchL[PUNCHMAX], gPunchR[PUNCHMAX];
static int gPunchW, gPunchCapW, gPunchRevPos, gPunchHalfPos, gPunchHoldN;
static double gPunchTapePos;
static float gPunchTapeSpd = 1.f, gPunchTapeEnv, gPunchHalfEnv, gPunchRevEnv;
static float gPunchHpfEnv, gPunchLpfEnv, gPunchCrEnv, gPunchScatEnv, gPunchWashEnv, gPunchWashTail;
static float gPunchHpfIc[2][2], gPunchLpfIc[2][2], gPunchHoldL, gPunchHoldR;
static u8 gPunchPrev;

static void fxInit(void) {
	gKSm20 = 1.f - mm_exp2(-1.4427f / (0.02f * SR));
	gKSm4 = 1.f - mm_exp2(-1.4427f / (0.004f * SR));
	gKMf25 = 1.f - mm_exp2(-1.4427f / (0.025f * SR));
	gKGlide60 = 1.f - mm_exp2(-1.f / (0.06f * SR));
	gKDlHp = 1.f - mm_exp2(-6.283f * 140.f / SR * 1.4427f);
	gKDkRel = mm_exp2(-1.4427f / (0.12f * SR));
	gKDkAtt = mm_exp2(-1.4427f / (0.004f * SR));
	gKCompRel = mm_exp2(-1.4427f / (0.15f * SR));
	gKCompAtt = mm_exp2(-1.4427f / (0.001f * SR));   // 1 ms glue attack catches hot drum transients cleanly
	gKEnsLp = 1.f - mm_exp2(-6.283f * 220.f / SR * 1.4427f);
	mm_set(gDlL, 0, sizeof(gDlL)); mm_set(gDlR, 0, sizeof(gDlR)); gDlW = 0; gDlValid = 0; gDlT = -1;
	mm_set(gPreBuf, 0, sizeof(gPreBuf)); gPreW = 0; gPreValid = 0;
	mm_set(gSnipL, 0, sizeof(gSnipL)); mm_set(gSnipR, 0, sizeof(gSnipR)); gSnipW = gSnipCapW = gSnipPos = gSnipWas = 0; gSnipEnv = 0;
	mm_set(gPunchL, 0, sizeof(gPunchL)); mm_set(gPunchR, 0, sizeof(gPunchR));
	gPunchW = gPunchCapW = gPunchRevPos = gPunchHalfPos = gPunchHoldN = 0; gPunchTapePos = 0.0;
	gPunchTapeSpd = 1.f; gPunchTapeEnv = gPunchHalfEnv = gPunchRevEnv = 0.f;
	gPunchHpfEnv = gPunchLpfEnv = gPunchCrEnv = gPunchScatEnv = gPunchWashEnv = gPunchWashTail = 0.f;
	mm_set(gPunchHpfIc, 0, sizeof(gPunchHpfIc)); mm_set(gPunchLpfIc, 0, sizeof(gPunchLpfIc));
	gPunchHoldL = gPunchHoldR = 0.f; gPunchPrev = 0; gScMorphSm = 0.f;
	mrvInit(SR); ensInit(SR); fx3pReset();
	gRevDrain = 0; gRevSleep = 0; gDlySleep = 0;
	gComp = 1.f; gDuck = 0; gDcX[0] = gDcX[1] = gDcY[0] = gDcY[1] = 0; gEnsLp[0] = gEnsLp[1] = 0; gDlLp[0] = gDlLp[1] = gDlHp[0] = gDlHp[1] = 0; gRevHp = 0; gRevOutG = 1.f; gPatVolSm = 1.f;
	mm_set(gDlAdaa, 0, sizeof(gDlAdaa)); mm_set(gMDrvAdaa, 0, sizeof(gMDrvAdaa)); mm_set(gLimAdaa, 0, sizeof(gLimAdaa));
	mm_set(gEfx, 0, sizeof(gEfx)); gMfIc[0][0] = gMfIc[0][1] = gMfIc[1][0] = gMfIc[1][1] = 0; gMfC = 0; gMfRes = -1.f; gSmDly = -1; gSmVol = -1; gScEnv = 0;
}
static void fxPanic(void) {   // O(1) RT-safe panic: instant silence without zeroing ~2.6 MB on the audio thread
	gDlValid = 0; gPreValid = 0; gDlT = -1; gDlLp[0] = gDlLp[1] = gDlHp[0] = gDlHp[1] = 0;
	mm_set(gDlAdaa, 0, sizeof(gDlAdaa)); mm_set(gMDrvAdaa, 0, sizeof(gMDrvAdaa)); mm_set(gLimAdaa, 0, sizeof(gLimAdaa));
	gSnipWas = 0; gSnipEnv = 0; gRevHp = 0; gRevDrain = 0; gRevSleep = 0; gDlySleep = 0;
	gPunchTapeSpd = 1.f; gPunchTapeEnv = gPunchHalfEnv = gPunchRevEnv = 0.f;
	gPunchHpfEnv = gPunchLpfEnv = gPunchCrEnv = gPunchScatEnv = gPunchWashEnv = gPunchWashTail = 0.f;
	mm_set(gPunchHpfIc, 0, sizeof(gPunchHpfIc)); mm_set(gPunchLpfIc, 0, sizeof(gPunchLpfIc));
	gPunchHoldL = gPunchHoldR = 0.f; gPunchHoldN = 0; gPunchPrev = 0;
	mrvPanic(); fx3pReset();
	gComp = 1.f; gDuck = 0; gScEnv = 0;
	gDcX[0] = gDcX[1] = gDcY[0] = gDcY[1] = 0; gEnsLp[0] = gEnsLp[1] = 0;
	gMfIc[0][0] = gMfIc[0][1] = gMfIc[1][0] = gMfIc[1][1] = 0; gMfC = 0;
	for (int b = 0; b < 2; b++) {
		Efx* e = &gEfx[b];
		e->fb[0] = e->fb[1] = e->hold[0] = e->hold[1] = e->adx[0] = e->adx[1] = 0;
		e->lo1[0] = e->lo1[1] = e->lo2[0] = e->lo2[1] = e->hi1[0] = e->hi1[1] = 0;
		e->lpw[0] = e->lpw[1] = e->hpw[0] = e->hpw[1] = e->tone[0] = e->tone[1] = 0;
		e->sv[0][0] = e->sv[0][1] = e->sv[1][0] = e->sv[1][1] = 0;
		e->env = e->crk = 0;
		for (int k = 0; k < 4; k++) { e->ap[0][k] = e->ap[1][k] = 0; }
		for (int k = 0; k < 8; k++) { e->cb[k][0] = e->cb[k][1] = 0; }
	}
}

static void snipRun(float* l, float* r, int n, float sps16) {
	int div = gSnipDiv;
	if (div < 0) div = 0;
	if (div >= NSNIP) div = NSNIP - 1;
	float sp = sps16 > 1e-6f ? sps16 : (engBpm() * 4.f / 60.f / SR);
	int sliceLen = (int)(SNIP_STEPS[div] / sp + 0.5f);
	if (sliceLen < 64) sliceLen = 64;
	if (sliceLen > SNIPMAX - 64) sliceLen = SNIPMAX - 64;
	int on = gSnipOn != 0;
	if (on && !gSnipWas) { gSnipCapW = gSnipW; gSnipPos = 0; gSnipWas = 1; }
	else if (!on && gSnipWas) gSnipWas = 0;
	float depth = clampf(gSnipDepth, 0.f, 1.f);
	float bal = clampf(gSnipBal, 0.f, 1.f);
	float ramp = 1.f / (0.004f * SR);
	int xf = sliceLen / 4;
	if (xf > 48) xf = 48;
	if (xf < 4) xf = 4;
	int gated = depth < 0.995f;
	int gLen = gated ? (int)((float)sliceLen * (0.08f + 0.92f * depth)) : sliceLen;
	if (gLen < 16) gLen = 16;
	int start = gSnipCapW - sliceLen;
	if (start < 0) start += SNIPMAX;
	for (int i = 0; i < n; i++) {
		if (!on) {
			// Store at 0.25x (+12 dB internal headroom) so dense hot mixes never hard-clip inside the s16 Snip buffer
			float sl = l[i] * 8191.f, sr = r[i] * 8191.f;
			gSnipL[gSnipW] = (short)(sl > 32767.f ? 32767 : sl < -32768.f ? -32768 : sl);
			gSnipR[gSnipW] = (short)(sr > 32767.f ? 32767 : sr < -32768.f ? -32768 : sr);
			if (++gSnipW >= SNIPMAX) gSnipW = 0;
		}
		if (on) {
			gSnipEnv += ramp;
			if (gSnipEnv > 1.f) gSnipEnv = 1.f;
		} else {
			gSnipEnv -= ramp;
			if (gSnipEnv < 0.f) gSnipEnv = 0.f;
		}
		if (gSnipEnv > 0.0001f) {
			if (gSnipPos >= sliceLen) gSnipPos %= sliceLen;
			int idx = start + gSnipPos;
			if (idx >= SNIPMAX) idx -= SNIPMAX;
			float wl = (float)gSnipL[idx] * (1.f / 8192.f);
			float wr = (float)gSnipR[idx] * (1.f / 8192.f);
			int rem = sliceLen - gSnipPos;
			if (!gated && rem <= xf) {   // seamless wrap crossfade into sample just before slice start
				int prev = start - rem;
				if (prev < 0) prev += SNIPMAX;
				float a = (float)(xf - rem) / (float)xf;
				wl += ((float)gSnipL[prev] * (1.f / 8192.f) - wl) * a;
				wr += ((float)gSnipR[prev] * (1.f / 8192.f) - wr) * a;
			}
			if (gated) {
				float g = 1.f;
				if (gSnipPos >= gLen) g = 0.f;
				else if (gSnipPos < 24) g = (float)gSnipPos / 24.f;
				else if (gLen - gSnipPos < 48) g = (float)(gLen - gSnipPos) / 48.f;
				wl *= g; wr *= g;
			}
			float wet = gSnipEnv * bal;
			l[i] = l[i] * (1.f - wet) + wl * wet;
			r[i] = r[i] * (1.f - wet) + wr * wet;
			gSnipPos++;
			if (gSnipPos >= sliceLen) gSnipPos = 0;
		}
	}
}

static void punchRun(float* l, float* r, int n, float sps16, u8 mask, double pos16) {
	float sp = sps16 > 1e-6f ? sps16 : (engBpm() * 4.f / 60.f / SR);
	int tapeOn = (mask >> PFX_TAPE) & 1;
	int halfOn = (mask >> PFX_HALF) & 1;
	int revOn  = (mask >> PFX_REV) & 1;
	int hpfOn  = (mask >> PFX_HPF) & 1;
	int lpfOn  = (mask >> PFX_LPF) & 1;
	int crOn   = (mask >> PFX_CRUSH) & 1;
	int scatOn = (mask >> PFX_SCAT) & 1;
	if (tapeOn && !((gPunchPrev >> PFX_TAPE) & 1)) {
		gPunchTapePos = (double)((gPunchW - 2 + PUNCHMAX) & (PUNCHMAX - 1));
		if (gPunchTapeSpd < 0.2f) gPunchTapeSpd = 1.f;
	}
	if (halfOn && !((gPunchPrev >> PFX_HALF) & 1)) { gPunchCapW = gPunchW; gPunchHalfPos = 0; }
	if (revOn  && !((gPunchPrev >> PFX_REV) & 1))  { gPunchCapW = gPunchW; gPunchRevPos = 0; }
	gPunchPrev = mask;

	int halfSlice = (int)(4.0f / sp + 0.5f);
	if (halfSlice < 256) halfSlice = 256;
	if (halfSlice > PUNCHMAX - 128) halfSlice = PUNCHMAX - 128;
	int revSlice = (int)(2.0f / sp + 0.5f);
	if (revSlice < 256) revSlice = 256;
	if (revSlice > PUNCHMAX - 128) revSlice = PUNCHMAX - 128;

	float ramp4 = 1.f / (0.004f * SR);
	float tapeDec = mm_exp2(-1.4427f / (0.14f * SR));
	float tapeInc = 1.f / (0.18f * SR);
	float swpUp = 1.f / (0.32f * SR);
	float swpDn = 1.f / (0.035f * SR);
	int activeTime = tapeOn || halfOn || revOn || gPunchTapeEnv > 0.0005f || gPunchHalfEnv > 0.0005f || gPunchRevEnv > 0.0005f;
	int activeFlt  = hpfOn || lpfOn || gPunchHpfEnv > 0.0005f || gPunchLpfEnv > 0.0005f;
	int activeFx   = crOn || scatOn || gPunchCrEnv > 0.0005f || gPunchScatEnv > 0.0005f;

	float hA1 = 1.f, hA2 = 0.f, hA3 = 0.f, hK = 0.55f;
	float lA1 = 1.f, lA2 = 0.f, lA3 = 0.f, lK = 0.60f;

	for (int i = 0; i < n; i++) {
		float L = l[i], R = r[i];
		if (!tapeOn) {
			float sl = L * 8191.f, sr = R * 8191.f;
			gPunchL[gPunchW] = (short)(sl > 32767.f ? 32767 : sl < -32768.f ? -32768 : sl);
			gPunchR[gPunchW] = (short)(sr > 32767.f ? 32767 : sr < -32768.f ? -32768 : sr);
			gPunchW = (gPunchW + 1) & (PUNCHMAX - 1);
		}
		if (!activeTime && !activeFlt && !activeFx) continue;

		// 1. TAPE STOP (vinyl brake down to silence, smooth spin-up on release)
		if (tapeOn) {
			gPunchTapeEnv += ramp4;
			if (gPunchTapeEnv > 1.f) gPunchTapeEnv = 1.f;
			gPunchTapeSpd *= tapeDec;
			if (gPunchTapeSpd < 0.001f) gPunchTapeSpd = 0.f;
		} else if (gPunchTapeEnv > 0.f) {
			gPunchTapeSpd += tapeInc;
			if (gPunchTapeSpd >= 1.f) {
				gPunchTapeSpd = 1.f;
				gPunchTapeEnv -= ramp4;
				if (gPunchTapeEnv < 0.f) gPunchTapeEnv = 0.f;
			}
		}
		if (gPunchTapeEnv > 0.0005f) {
			int i0 = ((int)gPunchTapePos) & (PUNCHMAX - 1);
			int i1 = (i0 + 1) & (PUNCHMAX - 1);
			float fr = (float)(gPunchTapePos - (double)(int)gPunchTapePos);
			float tl = ((float)gPunchL[i0] + ((float)gPunchL[i1] - (float)gPunchL[i0]) * fr) * (1.f / 8192.f);
			float tr = ((float)gPunchR[i0] + ((float)gPunchR[i1] - (float)gPunchR[i0]) * fr) * (1.f / 8192.f);
			float mg = gPunchTapeSpd < 0.04f ? gPunchTapeSpd * 25.f : 1.f;
			L = L * (1.f - gPunchTapeEnv) + tl * mg * gPunchTapeEnv;
			R = R * (1.f - gPunchTapeEnv) + tr * mg * gPunchTapeEnv;
			gPunchTapePos += (double)gPunchTapeSpd;
			if (gPunchTapePos >= (double)PUNCHMAX) gPunchTapePos -= (double)PUNCHMAX;
		}

		// 2. HALF-TIME (0.5x pitch/speed granular loop)
		if (halfOn) { gPunchHalfEnv += ramp4; if (gPunchHalfEnv > 1.f) gPunchHalfEnv = 1.f; }
		else if (gPunchHalfEnv > 0.f) { gPunchHalfEnv -= ramp4; if (gPunchHalfEnv < 0.f) gPunchHalfEnv = 0.f; }
		if (gPunchHalfEnv > 0.0005f) {
			int start = (gPunchCapW - halfSlice + PUNCHMAX) & (PUNCHMAX - 1);
			int h2 = halfSlice * 2;
			if (gPunchHalfPos >= h2) gPunchHalfPos %= h2;
			int off = gPunchHalfPos >> 1;
			int i0 = (start + off) & (PUNCHMAX - 1);
			int i1 = (i0 + 1) & (PUNCHMAX - 1);
			float fr = (gPunchHalfPos & 1) ? 0.5f : 0.f;
			float hl = ((float)gPunchL[i0] + ((float)gPunchL[i1] - (float)gPunchL[i0]) * fr) * (1.f / 8192.f);
			float hr = ((float)gPunchR[i0] + ((float)gPunchR[i1] - (float)gPunchR[i0]) * fr) * (1.f / 8192.f);
			float win = 1.f;
			if (gPunchHalfPos < 64) win = (float)gPunchHalfPos * (1.f / 64.f);
			else if (h2 - gPunchHalfPos < 64) win = (float)(h2 - gPunchHalfPos) * (1.f / 64.f);
			L = L * (1.f - gPunchHalfEnv) + hl * win * gPunchHalfEnv;
			R = R * (1.f - gPunchHalfEnv) + hr * win * gPunchHalfEnv;
			gPunchHalfPos++;
			if (gPunchHalfPos >= h2) { gPunchHalfPos = 0; gPunchCapW = gPunchW; }
		}

		// 3. REVERSE GRAIN (beat-synced backward read with soft edge window)
		if (revOn) { gPunchRevEnv += ramp4; if (gPunchRevEnv > 1.f) gPunchRevEnv = 1.f; }
		else if (gPunchRevEnv > 0.f) { gPunchRevEnv -= ramp4; if (gPunchRevEnv < 0.f) gPunchRevEnv = 0.f; }
		if (gPunchRevEnv > 0.0005f) {
			if (gPunchRevPos >= revSlice) gPunchRevPos %= revSlice;
			int idx = (gPunchCapW - 1 - gPunchRevPos + PUNCHMAX) & (PUNCHMAX - 1);
			float rl = (float)gPunchL[idx] * (1.f / 8192.f);
			float rr = (float)gPunchR[idx] * (1.f / 8192.f);
			float win = 1.f;
			if (gPunchRevPos < 48) win = (float)gPunchRevPos * (1.f / 48.f);
			else if (revSlice - gPunchRevPos < 48) win = (float)(revSlice - gPunchRevPos) * (1.f / 48.f);
			L = L * (1.f - gPunchRevEnv) + rl * win * gPunchRevEnv;
			R = R * (1.f - gPunchRevEnv) + rr * win * gPunchRevEnv;
			gPunchRevPos++;
			if (gPunchRevPos >= revSlice) { gPunchRevPos = 0; gPunchCapW = gPunchW; }
		}

		// 4 & 5. HP SWEEP + LP DIVE (resonant 2-pole SVFs, coeffs updated every 8 samples)
		if (hpfOn) { gPunchHpfEnv += swpUp; if (gPunchHpfEnv > 1.f) gPunchHpfEnv = 1.f; }
		else if (gPunchHpfEnv > 0.f) { gPunchHpfEnv -= swpDn; if (gPunchHpfEnv < 0.f) gPunchHpfEnv = 0.f; }
		if (lpfOn) { gPunchLpfEnv += swpUp; if (gPunchLpfEnv > 1.f) gPunchLpfEnv = 1.f; }
		else if (gPunchLpfEnv > 0.f) { gPunchLpfEnv -= swpDn; if (gPunchLpfEnv < 0.f) gPunchLpfEnv = 0.f; }
		if ((i & 7) == 0) {
			if (gPunchHpfEnv > 0.0005f) {
				float fc = 120.f * mm_exp2(gPunchHpfEnv * 5.32f);
				if (fc > SR * 0.42f) fc = SR * 0.42f;
				float g = tanTurns(fc / (2.f * SR));
				hA1 = 1.f / (1.f + g * (g + hK)); hA2 = g * hA1; hA3 = g * hA2;
			}
			if (gPunchLpfEnv > 0.0005f) {
				float fc = 12000.f * mm_exp2(-gPunchLpfEnv * 5.77f);
				if (fc < 80.f) fc = 80.f;
				float g = tanTurns(fc / (2.f * SR));
				lA1 = 1.f / (1.f + g * (g + lK)); lA2 = g * lA1; lA3 = g * lA2;
			}
		}
		if (gPunchHpfEnv > 0.0005f) {
			float wet = gPunchHpfEnv * 8.f;
			if (wet > 1.f) wet = 1.f;
			float v3l = L + DENORM - gPunchHpfIc[0][1], v1l = hA1 * gPunchHpfIc[0][0] + hA2 * v3l, v2l = gPunchHpfIc[0][1] + hA2 * gPunchHpfIc[0][0] + hA3 * v3l;
			gPunchHpfIc[0][0] = 2.f * v1l - gPunchHpfIc[0][0]; gPunchHpfIc[0][1] = 2.f * v2l - gPunchHpfIc[0][1];
			float v3r = R + DENORM - gPunchHpfIc[1][1], v1r = hA1 * gPunchHpfIc[1][0] + hA2 * v3r, v2r = gPunchHpfIc[1][1] + hA2 * gPunchHpfIc[1][0] + hA3 * v3r;
			gPunchHpfIc[1][0] = 2.f * v1r - gPunchHpfIc[1][0]; gPunchHpfIc[1][1] = 2.f * v2r - gPunchHpfIc[1][1];
			L += ((L - hK * v1l - v2l) - L) * wet;
			R += ((R - hK * v1r - v2r) - R) * wet;
		}
		if (gPunchLpfEnv > 0.0005f) {
			float wet = gPunchLpfEnv * 8.f;
			if (wet > 1.f) wet = 1.f;
			float v3l = L + DENORM - gPunchLpfIc[0][1], v1l = lA1 * gPunchLpfIc[0][0] + lA2 * v3l, v2l = gPunchLpfIc[0][1] + lA2 * gPunchLpfIc[0][0] + lA3 * v3l;
			gPunchLpfIc[0][0] = 2.f * v1l - gPunchLpfIc[0][0]; gPunchLpfIc[0][1] = 2.f * v2l - gPunchLpfIc[0][1];
			float v3r = R + DENORM - gPunchLpfIc[1][1], v1r = lA1 * gPunchLpfIc[1][0] + lA2 * v3r, v2r = gPunchLpfIc[1][1] + lA2 * gPunchLpfIc[1][0] + lA3 * v3r;
			gPunchLpfIc[1][0] = 2.f * v1r - gPunchLpfIc[1][0]; gPunchLpfIc[1][1] = 2.f * v2r - gPunchLpfIc[1][1];
			L += (v2l - L) * wet;
			R += (v2r - R) * wet;
		}

		// 6. BIT CRUSH / DECIMATE
		if (crOn) { gPunchCrEnv += ramp4; if (gPunchCrEnv > 1.f) gPunchCrEnv = 1.f; }
		else if (gPunchCrEnv > 0.f) { gPunchCrEnv -= ramp4; if (gPunchCrEnv < 0.f) gPunchCrEnv = 0.f; }
		if (gPunchCrEnv > 0.0005f) {
			if (++gPunchHoldN >= 5) {
				gPunchHoldN = 0;
				gPunchHoldL = (float)mfloor(L * 8.f + 0.5f) * 0.125f;
				gPunchHoldR = (float)mfloor(R * 8.f + 0.5f) * 0.125f;
			}
			L += (gPunchHoldL - L) * gPunchCrEnv;
			R += (gPunchHoldR - R) * gPunchCrEnv;
		}

		// 7. SCATTER (clock-synced 1/32 rhythmic chopper + L/R bounce)
		if (scatOn) { gPunchScatEnv += ramp4; if (gPunchScatEnv > 1.f) gPunchScatEnv = 1.f; }
		else if (gPunchScatEnv > 0.f) { gPunchScatEnv -= ramp4; if (gPunchScatEnv < 0.f) gPunchScatEnv = 0.f; }
		if (gPunchScatEnv > 0.0005f) {
			double st32 = (pos16 + (double)i * (double)sp) * 2.0;
			long idx32 = (long)st32;
			float ph = (float)(st32 - (double)idx32);
			float gt = ph < 0.48f ? 1.f : ph < 0.54f ? (0.54f - ph) * (1.f / 0.06f) : 0.f;
			float gl = (idx32 & 1) ? gt * 0.35f : gt;
			float gr = (idx32 & 1) ? gt : gt * 0.35f;
			L = L * (1.f - gPunchScatEnv) + L * gl * gPunchScatEnv;
			R = R * (1.f - gPunchScatEnv) + R * gr * gPunchScatEnv;
		}
		l[i] = L; r[i] = R;
	}
}

// SPACE: the tape delay, the reverb and their returns (ducked under the dry mix). Then Snip Loop and the click, then fxMaster.
static void fxRun(float* l, float* r, int n, float sps) {
	if (gSmDly < 0) { gSmDly = sceneMVal(M_DLY); gSmFbk = sceneMVal(M_DFB) * 1.05f; gSmVerb = sceneMVal(M_VERB); }
	float tDly = sceneMVal(M_DLY), tFbk = sceneMVal(M_DFB) * 1.05f, tVerb = sceneMVal(M_VERB), size = sceneMVal(M_VSIZE);
	if (gPunchWashTail > 0.001f) {
		float wd = 0.62f * gPunchWashTail, wf = 0.86f * gPunchWashTail, wv = 0.68f * gPunchWashTail, ws = 0.68f * gPunchWashTail;
		if (wd > tDly) tDly = wd;
		if (wf > tFbk) tFbk = wf;
		if (wv > tVerb) tVerb = wv;
		if (ws > size) size = ws;
	}
	float smk = gKSm20;
	float dly = gSmDly, fbk = gSmFbk, verb = gSmVerb;
	int dlyWant = dly > 0.0005f || tDly > 0.0005f;
	int revWant = verb > 0.0005f || tVerb > 0.0005f;
	if (dlyWant) gDlySleep = 0;
	if (revWant) { gRevSleep = 0; gRevDrain = 0; }
	// If both delay and reverb are off and already drained to zero, skip all per-sample space DSP cleanly!
	if (!dlyWant && !revWant && gDlySleep && gRevSleep) {
		for (int i = 0; i < n; i++) {
			dly += (tDly - dly) * smk; fbk += (tFbk - fbk) * smk; verb += (tVerb - verb) * smk;
		}
		gSmDly = dly; gSmFbk = fbk; gSmVerb = verb;
		return;
	}
	float want = (float)DTIME_S[pstep(gSong.m[M_DTIME], 6)] * sps;
	if (want > DLMAX - 8) want = DLMAX - 8;
	if (want < 4) want = 4;
	if (gDlT < 0) gDlT = want;
	const float* X = gSong.x;
	if (revWant) mrvSet(0.1f + size * 0.86f, 0.45f + X[X_VDIFF] * 0.3f, 0.25f + X[X_VTONE] * 0.6f);
	else mrvSet(0.f, 0.f, 0.8f);   // draining off: zero feedback so tank clears cleanly in ~0.35 s, then sleeps
	int pre = (int)((0.002f + size * 0.04f) * SR);
	if (pre > 4799) pre = 4799;
	float rvlc = (float)gSong.opt[OPT_RVLC] / 100.f;
	float rvk = rvlc > 0.01f ? hzK(40.f * mm_exp2(rvlc * 5.f)) : 0.f;   // reverb LO CUT: 40 Hz .. 1.28 kHz
	float glide = gKGlide60;
	float lpk = 1.f - mm_exp2(-6.283f * (1500.f * mm_exp2(X[X_DTONE] * 2.6f)) / SR * 1.4427f), hpk = gKDlHp;
	float rel = gKDkRel, att = gKDkAtt;
	gWow += (float)n * 0.5f / SR;
	if (gWow > 1.f) gWow -= 1.f;
	float wow = mm_sin(gWow * 6.2832f) * 0.0012f;
	float rvTgt = ((gSong.opt[OPT_MUTE] & 2) && (gMuteBus == 3 || gMuteBus == 4)) ? 0.f : 1.f;
	int drainLim = (int)(SR * 0.45f);
	for (int i = 0; i < n; i++) {
		float in = gSend[i];
		dly += (tDly - dly) * smk; fbk += (tFbk - fbk) * smk; verb += (tVerb - verb) * smk;
		float dL = 0.f, dR = 0.f;
		// ---- tape delay (skipped once off & drained)
		if (dlyWant || !gDlySleep) {
			gDlT += (want * (1.f + wow) - gDlT) * glide;
			if (gDlValid > (int)gDlT + 3) {
				float rp = (float)gDlW - gDlT; while (rp < 0) rp += DLMAX;
				int r0 = (int)rp; float fr = rp - (float)r0; if (r0 >= DLMAX) r0 -= DLMAX;
				int rm1 = r0 == 0 ? DLMAX - 1 : r0 - 1;
				int r1 = r0 + 1 >= DLMAX ? 0 : r0 + 1;
				int r2 = r1 + 1 >= DLMAX ? 0 : r1 + 1;
				dL = herm4(gDlL[rm1], gDlL[r0], gDlL[r1], gDlL[r2], fr);
				dR = herm4(gDlR[rm1], gDlR[r0], gDlR[r1], gDlR[r2], fr);
			}
			for (int c = 0; c < 2; c++) { float x = c ? dL : dR; gDlLp[c] += (x - gDlLp[c]) * lpk; gDlHp[c] += (gDlLp[c] - gDlHp[c]) * hpk; }
			float fL = dlyWant ? adaaSoft(&gDlAdaa[0], (gDlLp[0] - gDlHp[0]) * fbk * 1.1f) * 0.92f : 0.f;
			float fR = dlyWant ? adaaSoft(&gDlAdaa[1], (gDlLp[1] - gDlHp[1]) * fbk * 1.1f) * 0.92f : 0.f;
			gDlL[gDlW] = (dlyWant ? in : 0.f) + fL + DENORM; gDlR[gDlW] = fR + DENORM;
			if (++gDlW >= DLMAX) gDlW = 0;
			if (gDlValid < DLMAX) gDlValid++;
		}
		// ---- reverb (Mutable Instruments), after a short pre-delay + optional LO CUT (sleeps once off & drained)
		float oL = 0.f, oR = 0.f;
		if (revWant || !gRevSleep) {
			gPreBuf[gPreW] = revWant ? (in + (dL + dR) * 0.2f * dly) : 0.f;
			int pr = gPreW - pre;
			if (pr < 0) pr += 4800;
			if (++gPreW >= 4800) gPreW = 0;
			float rin = gPreValid > pre ? gPreBuf[pr] : 0.f;
			if (gPreValid < 4800) gPreValid++;
			if (rvk > 0.f) { gRevHp += (rin + DENORM - gRevHp) * rvk; rin -= gRevHp; }
			mrvProcess(rin, &oL, &oR);
			gRevOutG += (rvTgt - gRevOutG) * 0.02f;
			oL *= gRevOutG;
			oR *= gRevOutG;
			if (!revWant) {
				if (++gRevDrain > drainLim) { gRevSleep = 1; gPreValid = 0; gRevHp = 0; }
			}
		}
		// ---- the returns duck a little under the drums
		if (dlyWant || revWant) {
			float dry = fabsf_(l[i]) + fabsf_(r[i]);
			gDuck = dry > gDuck ? dry + (gDuck - dry) * att : dry + (gDuck - dry) * rel;
			float dk = 1.f / (1.f + gDuck * 0.6f);
			float fd = sceneDrvVal(2);
			if (fd > 0.005f) dk *= 1.f + (gDuckG[i] - 1.f) * fd;   // FX.DCK: the sidechain keys duck the returns too
			l[i] += (dL * dly + oL * 1.4f * verb) * dk; r[i] += (dR * dly + oR * 1.4f * verb) * dk;
		}
	}
	if (!dlyWant) { gDlValid = 0; gDlySleep = 1; gDlLp[0] = gDlLp[1] = gDlHp[0] = gDlHp[1] = 0; mm_set(gDlAdaa, 0, sizeof(gDlAdaa)); }
	gSmDly = dly; gSmFbk = fbk; gSmVerb = verb;
}
// Transparent soft-knee master ceiling with 1st-order ADAA above 0.65 (linear below 0.65: 0 distortion, 0 sqrt; anti-aliased into [-1, 1])
static inline float masterClipA(Adaa* a, float x) {
	if (fabsf_(x) <= 0.65f && fabsf_(a->x1) < 1e-4f) return x;
	float ex = x > 0.65f ? x - 0.65f : (x < -0.65f ? x + 0.65f : 0.f);
	float y = (x - ex) + 0.35f * adaaSoft(a, ex * (1.f / 0.35f));
	return clampf(y, -1.f, 1.f);
}
static float gMDrv, gMBld;   // M.DRV / M.BLD, smoothed
// MASTER: COLOR (ensemble, DeRez, tape), DC blocker, glue compressor, parallel drive, soft clip, volume. Last in the chain.
static void fxMaster(float* l, float* r, int n) {
	const float* X = gSong.x;
	float crel = gKCompRel, catt = gKCompAtt, ensk = gKEnsLp;
	int ens = X[X_ENS] > 0.005f, lofi = X[X_BITS] > 0.005f || X[X_RATE] > 0.005f;
	float cv = sceneFxVal(FX_MCOMP), cthr = 0.5f * mm_exp2(-cv * 4.f), cslope = 0.4f * (1.f - cv * 0.75f), cmk = 1.f + cv * 1.5f;
	float tVol = gSong.m[M_VOL], smk = gKSm20; if (gSmVol < 0.f) gSmVol = tVol;
	float patVolTgt = engPatVol(gSong.curPat);
	float mmT = gMasterMute ? 0.f : 1.f, mmk = gKSm4;   // MASTER MUTE: ~10 ms to silence
	float drT = sceneDrvVal(0), blT = sceneDrvVal(1);   // M.DRV / M.BLD: parallel soft-clip drive after the glue compressor
	int drOn = (drT > 0.001f && blT > 0.001f) || gMDrv > 0.0005f || gMBld > 0.0005f;
	if (ens || lofi) {
		for (int i = 0; i < n; i++) {
			float L = l[i], R = r[i];
			if (ens) {
				gEnsLp[0] += (L + DENORM - gEnsLp[0]) * ensk; gEnsLp[1] += (R + DENORM - gEnsLp[1]) * ensk;
				float hl = L - gEnsLp[0], hr = R - gEnsLp[1];
				ensProcess(&hl, &hr, X[X_ENS], 0.15f + X[X_EDEPTH] * 0.85f);
				L = gEnsLp[0] + hl; R = gEnsLp[1] + hr;
			}
			if (lofi) derezProcess(&L, &R, X[X_RATE], X[X_BITS]);
			l[i] = L; r[i] = R;
		}
	}
	tapeProcessBlock(l, r, n, X[X_TAPE]);
	for (int i = 0; i < n; i++) {
		float L = l[i], R = r[i];
		// ---- master: DC blocker, glue compressor, transparent soft-knee ceiling
		float yl = L - gDcX[0] + 0.9985f * gDcY[0] + DENORM; gDcX[0] = L; gDcY[0] = yl;
		float yr = R - gDcX[1] + 0.9985f * gDcY[1] + DENORM; gDcX[1] = R; gDcY[1] = yr;
		float pk = fabsf_(yl) > fabsf_(yr) ? fabsf_(yl) : fabsf_(yr);
		float g = pk > cthr ? cthr / pk + (1.f - cthr / pk) * cslope : 1.f;   // 2.5:1 over -6 dB (MFX COMP: lower, harder, louder)
		g *= cmk;
		gComp = g < gComp ? g + (gComp - g) * catt : g + (gComp - g) * crel;
		gPatVolSm += (patVolTgt - gPatVolSm) * 0.005f;
		gSmVol += (tVol - gSmVol) * smk;
		gMmG += (mmT - gMmG) * mmk; if (gMmG < 1e-5f && mmT == 0.f) gMmG = 0.f;
		float tv = gSmVol * gPatVolSm * gMmG;
		float cl = yl * gComp, cr = yr * gComp;
		if (drOn) {   // gain, 1st-order ADAA algebraic soft-clip (zero libc, anti-aliased), trim, then wet / dry
			gMDrv += (drT - gMDrv) * smk; gMBld += (blT - gMBld) * smk;
			float gain = 1.f + gMDrv * 7.f, trim = 1.f / (1.f + gMDrv * 0.45f);
			float wl = adaaSoft(&gMDrvAdaa[0], cl * gain) * trim;
			float wr = adaaSoft(&gMDrvAdaa[1], cr * gain) * trim;
			cl += (wl - cl) * gMBld; cr += (wr - cr) * gMBld;
		} else {
			gMDrvAdaa[0].x1 = 0.f; gMDrvAdaa[0].f1 = 0.f;
			gMDrvAdaa[1].x1 = 0.f; gMDrvAdaa[1].f1 = 0.f;
		}
		l[i] = masterClipA(&gLimAdaa[0], cl) * tv; r[i] = masterClipA(&gLimAdaa[1], cr) * tv;
		{ float a = fabsf_(l[i]), b = fabsf_(r[i]); if (a > gMeterL) gMeterL = a; if (b > gMeterR) gMeterR = b; }
	}
}

// ---------------------------------------------------------------- clock and sequencer
typedef struct { int off, t, si, pat, act; s8 arpDeg, arpOct; float vel; const Step* st; double at; } Ev;   // act: chance actions + RM_OCT; arpDeg/Oct: arpeggiator offset
static const Step gChaosStep = {STEP_TRIG, 80, 0, 1, 100, {0, 0, 0, 0}, 0, 0, 0};
static const double ARP_R16[NARPR] = {1.0, 2.0, 0.5, 2.0 / 3.0, 4.0 / 3.0};
static void arpTone(int span, int mode, int k, u32 seed, s8* degOut, s8* octOut) {
	static const s8 D_TRI[3] = {0, 2, 4}, O_TRI[3] = {0, 0, 0};
	static const s8 D_7TH[4] = {0, 2, 4, 6}, O_7TH[4] = {0, 0, 0, 0};
	static const s8 D_OCT[3] = {0, 0, 0}, O_OCT[3] = {0, 1, 2};
	static const s8 D_2O[6]  = {0, 2, 4, 0, 2, 4}, O_2O[6] = {0, 0, 0, 1, 1, 1};
	static const s8 D_5TH[4] = {0, 4, 0, 4}, O_5TH[4] = {0, 0, 1, 1};
	const s8* D = D_TRI; const s8* O = O_TRI; int n = 3;
	switch (span % NARPS) {
	case ARPS_7TH:  D = D_7TH; O = O_7TH; n = 4; break;
	case ARPS_OCT:  D = D_OCT; O = O_OCT; n = 3; break;
	case ARPS_2OCT: D = D_2O;  O = O_2O;  n = 6; break;
	case ARPS_5TH:  D = D_5TH; O = O_5TH; n = 4; break;
	default: break;
	}
	int idx = 0;
	switch (mode % NARP) {
	case ARP_UP: case ARP_CHRD: idx = k % n; break;
	case ARP_DN: idx = (n - 1) - (k % n); break;
	case ARP_UD: { int p = n > 1 ? 2 * n - 2 : 1; int m = k % p; idx = m < n ? m : p - m; break; }
	case ARP_RND: idx = (int)(hash2(seed, (u32)k * 2654435761u + 19u) % (u32)n); break;
	default: idx = 0; break;
	}
	*degOut = D[idx]; *octOut = O[idx];
}

static float stepsPerSample(void) { float v = (gSong.opt[OPT_VARIP] & 1) ? 1.f : gVari; v = v < 0.5f ? 0.5f : v > 2.f ? 2.f : v; return engBpm() * v * 4.f / 60.f / SR; }   // TAPE: tapeOut speeds the clock

// does step j of track t play this time round? probability, or a trig condition (Elektron's set)
volatile int gSongIdx, gSongRep, gPerfRand, gMuteBus, gMasterMute; volatile float gStutLen, gVari = 1.f, gPerfRel = 0.5f, gPerfLen = 1.f;
volatile float gPressY[NTRK], gBend[NTRK]; volatile u8 gPressXY[NTRK];
volatile float gPress[NTRK], gCpuLoad, gPerfFilt, gScGR = 1.f;
float gScope[256]; volatile int gScopeW;
volatile int gStutStep[NTRK] = {-1, -1, -1, -1, -1, -1, -1, -1};
int engStepIdx(int t, long j, int len) {   // FWD, REV, PING-PONG, RANDOM (in RND STEP blocks; the same each time round), STUT
	if (len < 1) return 0;
	int d = gPerfRand ? DIR_RND : pstep(gSong.p[t][P_DIR], NDIR);
	if (j < 0) j = 0;
	switch (d) {
	case DIR_REV: return len - 1 - (int)(j % len);
	case DIR_PING: { if (len < 2) return 0; long P = 2L * len - 2, k = j % P; return (int)(k < len ? k : P - k); }
	case DIR_PING2: { long P = 2L * len, k = j % P; return (int)(k < len ? k : P - 1 - k); }   // the ends twice: 16 steps lock to 32
	case DIR_RND: { int b = pstep(gSong.p[t][P_RNDSTP], 16) + 1; long blk = j / b; u32 h = (u32)blk * 2654435761u ^ (u32)(t + 1) * 40503u ^ (u32)gRunSeed * 2246822519u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
		int nb = (len + b - 1) / b; return (int)(((h % (u32)nb) * (u32)b + (u32)(j % b)) % (u32)len); }
	case DIR_STUT: { int s = gStutStep[t]; if (s >= 0 && s < len) return s; return (int)(j % len); }   // a held step repeats
	case DIR_DRUNK: { u32 h = hash2((u32)j * 2654435761u + 11u, (u32)(t + 1) * 40503u ^ (u32)gRunSeed * 2246822519u); long k = j + (long)(h % 3u) - 1; return (int)(((k % len) + len) % len); }   // a step back, still or on
	case DIR_SKIP: { int k = (int)(j % len), half = (len + 1) / 2; return k < half ? 2 * k : 2 * (k - half) + 1; }   // 0 2 4 .. then 1 3 5 ..
	case DIR_CONV: { int k = (int)(j % len); return (k & 1) ? len - 1 - k / 2 : k / 2; }   // 0, last, 1, last-1 .. (outside in)
	default: return (int)(j % len);
	}
}
static int diceOk(int t, long j) {   // DICE: each hit plays this often (the same roll for the same count)
	float d = gSong.p[t][P_DICE]; if (d >= 0.995f) return 1;
	u32 h = (u32)j * 374761393u ^ (u32)(t + 7) * 668265263u ^ (u32)gRunSeed * 2654435761u; h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
	return (float)(h & 0xFFFF) / 65536.f < 0.25f + 0.75f * d;
}
static void songStart(void) {   // PLAY in SONG mode: from the first entry
	gSongIdx = 0; gSongRep = 0;
	if (gSong.songOn && gSong.chainN) { gSong.curPat = gSong.chainPat[0] % NPAT; gQueuedPat = -1; }
}
static void songBar(void) {   // a bar went by: the next entry when this one has had its bars
	if (!gSong.songOn || !gSong.chainN) return;
	int i = gSongIdx;
	if (++gSongRep > gSong.chainRep[i % NCHAIN]) { gSongRep = 0; i++; if (i >= gSong.chainN) { if (gSong.chainLoop) i = 0; else { gPlaying = 0; i = 0; } } gSongIdx = i; }
	gSong.curPat = gSong.chainPat[gSongIdx % NCHAIN] % NPAT; gQueuedPat = -1;
}
static double gEvAt;   // when the hit being decided lands (16ths): AUTO FILL goes by the bar it lands in
static int autoFillAt(double pos16) { static const int AFN[5] = {0, 2, 4, 8, 16}; int af = gSong.autoFill; return gPlaying && af >= 1 && af <= 4 && ((long)(pos16 / 16.0) % AFN[af]) == AFN[af] - 1; }
static int stepPlays(int t, long j, int len, const Pattern* pat, int depth) {
	const Step* st = &pat->s[t][engStepIdx(t, j, len)]; int c = st->chance;
	if (c == 100) return 1;
	if (c < 100) return (int)(hash2((u32)j, (u32)t * 131u + gRunSeed) % 100u) < c;
	c -= 101; long loop = j / len;
	switch (c) {
	case COND_1_2: return loop % 2 == 0; case COND_2_2: return loop % 2 == 1;
	case COND_1_3: return loop % 3 == 0; case COND_2_3: return loop % 3 == 1; case COND_3_3: return loop % 3 == 2;
	case COND_1_4: return loop % 4 == 0; case COND_2_4: return loop % 4 == 1; case COND_3_4: return loop % 4 == 2; case COND_4_4: return loop % 4 == 3;
	case COND_1ST: return loop == 0; case COND_NOT1ST: return loop != 0;
	case COND_FILL: return gFill || autoFillAt(gEvAt); case COND_NOTFILL: return !(gFill || autoFillAt(gEvAt));
	case COND_PRE: case COND_NOTPRE: {   // the last conditional step before this one on the track
		int r = 1;
		if (depth < 4) for (long k = j - 1; k >= 0 && k > j - len; k--) {
			const Step* p = &pat->s[t][engStepIdx(t, k, len)];
			if (p->on && p->chance != 100) { r = stepPlays(t, k, len, pat, depth + 1); break; }
		}
		return c == COND_PRE ? r : !r; }
	case COND_OCT: case COND_WT: case COND_VEL: case COND_RAMP_U: case COND_RAMP_D: case COND_LK12: return 1;   // actions and components: the step plays
	}
	return 1;
}

const char* GROOVE_NAMES[NGROOVE] = {"OFF", "MPC54", "MPC62", "DILLA", "DRUNK", "PUSH", "PULL"};
static const float GROOVE_T[NGROOVE][4] = {   // each 16th's offset in a 4-step cycle, in steps
	{0, 0, 0, 0}, {0, 0.08f, 0, 0.08f}, {0, 0.24f, 0, 0.24f}, {0, 0.17f, -0.04f, 0.12f},
	{0.03f, -0.05f, 0.07f, -0.02f}, {-0.06f, -0.06f, -0.06f, -0.06f}, {0.06f, 0.06f, 0.06f, 0.06f}
};
volatile int gPaused;
static long patResetJ(long j, float rm) {   // M.RST: the pattern's master reset puts every track back to step 1 every 16 / 32 / 48 / 64 master 16ths
	int r = gSong.patReset[gSong.curPat % NPAT];
	if (r <= 0 || r > 4) return j;
	double R = (double)r * 16.0, o = floorx((double)j * (double)rm / R) * R;
	long oj = (long)(o / (double)rm); if ((double)oj * (double)rm < o - 1e-6) oj++;   // the first step at or after the reset
	return j - oj;
}
static int gatherEvents2(double from, double p0, double p1, float sps16, Ev* ev, int maxEv) {
	int ne = 0;
	if (!gPlaying) return 0;
	for (int t = 0; t < NTRK; t++) {
		int cp = engActivePat(t);
		if (cp < 0) continue;   // clip-stopped track
		float ts = gSong.p[t][P_TSWING], swing = ts < 0.02f ? gSong.m[M_SWING] * 0.5f : (ts - 0.02f) / 0.98f * 0.5f;   // the track's own, or the FX page's
		float rm = RATE_M[pstep(gSong.p[t][P_RATE], NRATE)]; int len = engPlayLen(t);
		float qt = gSong.p[t][P_QTIZE];
		float chaos = gSong.p[t][P_CHAOS];
		int arpM = gSong.arpMode[t] % NARP;
		long origJ = gClipMode ? (long)floorx(gClipOrig[t] / rm + 0.5) : 0;
		long j0 = (long)(from / rm) - (arpM ? 18 : 2), j1 = (long)(p1 / rm) + 2;
		if (j0 < 0) j0 = 0;
		for (long j = j0; j <= j1; j++) {
			long relJ = gClipMode ? j - origJ : patResetJ(j, rm);   // (clips keep their own starts)
			if (relJ < 0) continue;
			if (gClipMode && gClipOneShot[t] && relJ >= len) {
				int prev = gClipPrev[t];
				gClipPlay[t] = (s8)prev;
				gClipOneShot[t] = 0;
				gClipOrig[t] = (double)j * rm;
				cp = prev;
				if (cp < 0) { engNoteOff(t); break; }
				len = engPlayLen(t);
				origJ = j;
				relJ = 0;
			}
			const Pattern* pat = &gSong.pat[cp];
			int si = engStepIdx(t, relJ, len); const Step* st = &pat->s[t][si];
			if (!st->on) {
				if (chaos > 0.01f && !engSilent(t)) {
					u32 hc = hash2((u32)j * 1664525u + 1013904223u, (u32)(t + 11) * 2246822519u ^ gRunSeed);
					float pGhost = (float)(hc & 0xFFFF) / 65535.f;
					if (pGhost < chaos * 0.45f) {
						double tm = (double)j * rm + ((j & 1) ? swing * rm : 0);
						int g = gSong.groove[t] % NGROOVE;
						if (g) { tm += (double)GROOVE_T[g][j & 3] * rm; if (tm < 0) tm = 0; }
						if (tm >= from && tm < p1 && diceOk(t, j) && ne < maxEv) {
							float gv = (0.25f + 0.50f * (float)((hc >> 16) & 0xFF) / 255.f) * (0.5f + 0.5f * chaos);
							ev[ne].off = (int)floorx((tm - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = clampf(gv, 0.12f, 0.9f);
							ev[ne].st = &gChaosStep; ev[ne].at = tm; ev[ne].si = -1; ev[ne].pat = cp; ev[ne].act = 0;
							ev[ne].arpDeg = ((gSong.brainMask >> t) & 1) ? (s8)(((hc >> 24) % 5u) - 2) : 0;
							ev[ne].arpOct = 0;
							ne++;
						}
					}
				}
				continue;
			}
			double tm = (double)j * rm + ((j & 1) ? swing * rm : 0) + (double)st->nudge * (1.0 - (double)qt) / 133.3 * rm;
			{ int g = gSong.groove[t] % NGROOVE; if (g) { tm += (double)GROOVE_T[g][j & 3] * rm; if (tm < 0) tm = 0; } }   // the track's groove table
			float dr = gSong.p[t][P_DRIFT];
			if (dr > 0.01f) { u32 h = hash2((u32)t * 7919u + 17u, (u32)j ^ (gRunSeed << 20)); tm += ((double)(h & 0xFFFF) / 65535.0 - 0.5) * 0.5 * dr * rm; }   // DRIFT: timing
			int trig = st->on == STEP_TRIG, rc = st->ratchet & RATCH_CNT, rmode = RATCH_MODE(st->ratchet);
			int R = !trig ? 1 : rc < 1 ? 1 : rc > 8 ? 8 : rc;   // a LOCK / KILL step happens once
			int act = 0; float actVel = -1.f;
			if (trig && st->chance >= 101 + COND_OCT && st->chance <= 101 + COND_VEL) {   // a chance action: a fair, repeatable coin
				u32 h = hash2((u32)j * 2246822519u + 7u, (u32)t * 3266489917u ^ gRunSeed);
				if (h & 0x10000u) { int c = st->chance - 101; if (c == COND_OCT) act = 1; else if (c == COND_WT) act = 2; else actVel = 0.35f + 0.65f * (float)(h & 0xFFFF) / 65535.f; }
			}
			if (trig && st->chance >= 101 + COND_RAMP_U && st->chance <= 101 + COND_LK12) {   // step components: which pass this is
				long loop = len > 0 ? relJ / len : 0; int c = st->chance - 101;
				if (c == COND_RAMP_U) act |= (int)((loop % 8) & 15) << 8;
				if (c == COND_RAMP_D) act |= (int)((-(loop % 8)) & 15) << 8;
				if (c == COND_LK12 && (loop & 1)) act |= 4;   // locks only on the even passes
			}
			if (trig && arpM != ARP_OFF && R == 1) {   // MOLD: scale & BRAIN-synced arpeggiator
				int graw = (st->gate & STEP_GATE) ? (st->gate & STEP_GATE) : pstep(gSong.p[t][P_GATE], 33);
				double span16;
				if (graw > 0) {
					span16 = (double)graw * 0.25 * (double)rm;
				} else {
					int dist = 1;
					int lim = len < 16 ? len : 16;
					for (int k = 1; k < lim; k++) {
						int nk = engStepIdx(t, relJ + k, len);
						u8 non = pat->s[t][nk].on & 3;
						if (non == STEP_TRIG || non == STEP_KILL) break;
						dist++;
					}
					span16 = (double)dist * (double)rm;
				}
				double aStep = arpM == ARP_CHRD ? (0.018 * (double)SR * (double)sps16) : ARP_R16[gSong.arpRate[t] % NARPR];
				if (aStep < 0.05) aStep = 0.05;
				int maxK = arpM == ARP_CHRD ? (gSong.arpSpan[t] == ARPS_2OCT ? 6 : (gSong.arpSpan[t] == ARPS_7TH || gSong.arpSpan[t] == ARPS_5TH) ? 4 : 3) : (int)(span16 / aStep + 0.0001);
				if (maxK < 1) maxK = 1;
				if (maxK > 32) maxK = 32;
				u32 aSeed = (u32)j * 374761393u ^ (u32)(t + 3) * 668265263u ^ gRunSeed;
				int checked = 0;
				for (int k = 0; k < maxK; k++) {
					double e = tm + (double)k * aStep;
					if (e < from || e >= p1) continue;
					if (!checked) {
						gEvAt = tm;
						if (st->chance != 100 && !stepPlays(t, relJ, len, pat, 0)) break;
						if (!diceOk(t, j)) break;
						checked = 1;
					}
					if (engSilent(t)) continue;
					float vel = actVel >= 0 ? actVel : (float)st->vel / 127.f;
					if (k > 0) vel *= 0.92f;
					s8 ad = 0, ao = 0;
					arpTone(gSong.arpSpan[t], arpM, k, aSeed, &ad, &ao);
					if (ne < maxEv) {
						ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = vel;
						ev[ne].st = st; ev[ne].at = e; ev[ne].si = si; ev[ne].pat = cp; ev[ne].act = act;
						ev[ne].arpDeg = ad; ev[ne].arpOct = ao;
						ne++;
					}
				}
				continue;
			}
			if (trig && rmode == RM_FLAM && R >= 1) {   // FLAM: a grace hit 22 ms before, softer
				double e = tm - 0.022 * (double)SR * (double)sps16; if (e < 0) e = 0;
				gEvAt = tm;
				if (e >= from && e < p1 && (st->chance == 100 || stepPlays(t, relJ, len, pat, 0)) && diceOk(t, j) && !engSilent(t) && ne < maxEv) {
					ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = (actVel >= 0 ? actVel : (float)st->vel / 127.f) * 0.55f; ev[ne].st = st; ev[ne].at = e; ev[ne].si = si; ev[ne].pat = cp; ev[ne].act = act; ev[ne].arpDeg = 0; ev[ne].arpOct = 0; ne++; }
			}
			for (int r = 0; r < R; r++) {
				double e;
				if (R > 1 && rmode == RM_ACCEL) {
					double u = (double)r / (double)R;
					e = tm + (1.0 - (1.0 - u) * (1.0 - u)) * (double)rm;
				} else if (R > 1 && rmode == RM_DECEL) {
					double u = (double)r / (double)R;
					e = tm + (u * u) * (double)rm;
				} else {
					e = tm + (double)r * rm / R;
				}
				if (e < from || e >= p1) continue;
				gEvAt = tm;
				if (st->chance != 100 && !stepPlays(t, relJ, len, pat, 0)) break;
				if (!r && !diceOk(t, j)) break;
				if (engSilent(t) && trig) continue;
				float v0 = actVel >= 0 ? actVel : (float)st->vel / 127.f, f = R > 1 ? (float)r / (float)(R - 1) : 0.f;
				float vel = rmode == RM_UP && R > 1 ? v0 * (0.35f + 0.65f * f) : rmode == RM_DN && R > 1 ? v0 * (1.f - 0.7f * f) : v0 * (r && rmode != RM_FLAM ? 0.85f : 1.f);
				if (dr > 0.01f) { u32 hv = hash2((u32)t * 4999u + (u32)r * 131u + 97u, (u32)j ^ (gRunSeed << 20)); vel = clampf(vel + ((float)(hv & 0xFFFF) / 65535.f - 0.5f) * 0.55f * dr, 0.08f, 1.f); }   // DRIFT: velocity
				if (chaos > 0.01f) { u32 hc = hash2((u32)j * 7919u + (u32)r * 31u, (u32)t * 131u ^ gRunSeed); vel = clampf(vel + ((float)(hc & 0xFFFF) / 65535.f - 0.5f) * 0.50f * chaos, 0.10f, 1.f); }
				int rAct = act;
				if (R > 1 && rmode == RM_OCT) rAct |= ((r % 3) << 4);
				if (ne < maxEv) { ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = vel; ev[ne].st = st; ev[ne].at = e; ev[ne].si = si; ev[ne].pat = cp; ev[ne].act = rAct; ev[ne].arpDeg = 0; ev[ne].arpOct = 0; ne++; }
			}
			if (trig && chaos > 0.01f && R == 1 && !engSilent(t)) {   // CHAOS subtle 2x ghost echo on active steps
				u32 hc = hash2((u32)j * 2246822519u + 99u, (u32)t * 40503u ^ gRunSeed);
				if ((float)(hc & 0xFFFF) / 65535.f < chaos * 0.18f) {
					double e = tm + 0.5 * (double)rm;
					gEvAt = tm;
					if (e >= from && e < p1 && (st->chance == 100 || stepPlays(t, relJ, len, pat, 0)) && diceOk(t, j) && ne < maxEv) {
						float vel = (actVel >= 0 ? actVel : (float)st->vel / 127.f) * 0.52f;
						ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = vel; ev[ne].st = st; ev[ne].at = e; ev[ne].si = si; ev[ne].pat = cp; ev[ne].act = act; ev[ne].arpDeg = 0; ev[ne].arpOct = 0; ne++;
					}
				}
			}
		}
	}
	// NOTE REPEAT: held tracks on the TC grid, from just after the press
	if (gRptMask) for (int t = 0; t < NTRK; t++) if ((gRptMask >> t) & 1) {
		double g = gRptG16 > 0.1f ? gRptG16 : 1.0, st = from > gRptFrom[t] ? from : gRptFrom[t];
		long k0 = (long)(st / g); if ((double)k0 * g < st) k0++;
		for (long k = k0; (double)k * g < p1; k++) {
			double e = (double)k * g;
			if (engSilent(t)) continue;
			if (ne < maxEv) { ev[ne].off = (int)floorx((e - p0) / sps16 + 0.5); ev[ne].t = t; ev[ne].vel = gRptVel[t]; ev[ne].st = 0; ev[ne].at = e; ev[ne].si = -1; ev[ne].pat = engActivePat(t); ev[ne].act = 0; ev[ne].arpDeg = 0; ev[ne].arpOct = 0; ne++;
				RptHit* h = &gRptLog[gRptW & 63]; h->t = t; h->at = e; __sync_synchronize(); gRptW++; }
		}
	}
	// sort by offset
	for (int i = 1; i < ne; i++) { Ev k = ev[i]; int j = i - 1; while (j >= 0 && ev[j].off > k.off) { ev[j + 1] = ev[j]; j--; } ev[j + 1] = k; }
	return ne;
}

// ---------------------------------------------------------------- MIDI (Syrup's way: GM drums on channel 10)
// IN: notes play tracks (General MIDI drum notes, or a row from C1), program change queues a pattern, a few CCs
// move sounds, and MIDI clock can drive the transport (the same follow rule as SYRUP LINK). OUT: the sequencer's
// hits as GM notes, and MIDI clock. Both pass through rings: the platform's network / IR / Web MIDI on one side,
// the audio thread on the other, every message placed on its sample.
const u8 GM_NOTE[NTRK] = {36, 38, 39, 42, 46, 45, 37, 49};   // KICK SNARE CLAP CHAT OHAT TOM PERC (rim) FX (crash)
#define MIQ 256
static u8 gMiq[MIQ][3]; static volatile int gMiqW, gMiqR;
static struct { unsigned long long at; u8 st, a, b; } gMoq[MIQ]; static volatile int gMoqW, gMoqR;
volatile int gMidiAct, gMidiLogW, gMidiDirty, gRecOn;
MidiHit gMidiLog[64];
void engMidiIn(u8 st, u8 a, u8 b) { int n = (gMiqW + 1) % MIQ; if (n == gMiqR) return; gMiq[gMiqW][0] = st; gMiq[gMiqW][1] = a; gMiq[gMiqW][2] = b; __sync_synchronize(); gMiqW = n; }
int engMidiOut(u8* st, u8* a, u8* b, unsigned long long* at) {
	if (gMoqR == gMoqW) return 0;
	int r = gMoqR; *st = gMoq[r].st; *a = gMoq[r].a; *b = gMoq[r].b; *at = gMoq[r].at; __sync_synchronize(); gMoqR = (r + 1) % MIQ; return 1;
}
static void moPush(unsigned long long at, u8 st, u8 a, u8 b) { int n = (gMoqW + 1) % MIQ; if (n == gMoqR) return; gMoq[gMoqW].at = at; gMoq[gMoqW].st = st; gMoq[gMoqW].a = a; gMoq[gMoqW].b = b; __sync_synchronize(); gMoqW = n; gMidiAct |= 2; }
int engMidiTrackOf(int nt) {
	for (int t = 0; t < NTRK; t++) {
		int cm = pstep(gSong.p[t][P_MNOTE], 129);
		if (cm > 0 && cm - 1 == nt) return t;
	}
	if (gSong.opt[OPT_MAP] == 1) return nt >= 36 && nt < 36 + NTRK ? nt - 36 : -1;
	switch (nt) {
	case 35: case 36: return 0;
	case 38: case 40: return 1;
	case 39: return 2;
	case 42: case 44: return 3;
	case 46: return 4;
	case 41: case 43: case 45: case 47: case 48: case 50: return 5;
	case 37: case 54: case 56: case 58: case 60: case 61: case 62: case 63: case 64: case 69: case 70: case 75: case 76: case 77: return 6;
	case 49: case 51: case 52: case 53: case 55: case 57: case 59: return 7;
	}
	return -1;
}
static u8 outNote(int t) {
	int cm = pstep(gSong.p[t][P_MNOTE], 129);
	if (cm > 0) return (u8)(cm - 1);
	return gSong.opt[OPT_MAP] == 1 ? (u8)(36 + t) : GM_NOTE[t];
}
static unsigned long long gMoOff[NTRK];   // each track's note-off is due here (0 = none)
static u8 gMoNote[NTRK], gMoCh[NTRK];
static void midiOutHit(int t, float vel, int off, const Step* st) {   // a sequencer hit to MIDI OUT
	int ch = gSong.opt[OPT_MOUT];
	if (ch > 15) return;
	int map = gSong.opt[OPT_MAP];
	u8 outCh = map == 2 ? (u8)t : (u8)ch;
	int tr = gSong.p[t][P_TRINIT] > 0.5f ? (pstep(gSong.p[t][P_TRANSP], 49) - 24) : 0;
	int mnt = (st && st->note ? st->note : 60) + tr;
	if (mnt < 0) mnt = 0;
	if (mnt > 127) mnt = 127;
	u8 nt = map == 2 ? (u8)mnt : outNote(t);
	unsigned long long at = gClock + (unsigned long long)off;
	if (gMoOff[t]) { moPush(at, (u8)(0x80 | gMoCh[t]), gMoNote[t], 0); gMoOff[t] = 0; }   // the same note again: end the last one first
	int v = (int)(vel * 127.f + 0.5f); v = v < 1 ? 1 : v > 127 ? 127 : v;
	moPush(at, (u8)(0x90 | outCh), nt, (u8)v); gMoNote[t] = nt; gMoCh[t] = outCh; gMoOff[t] = at + (unsigned long long)(SR * 0.06f);
}
// MIDI clock in: 24 a beat (6 a step). START, the first tick is the downbeat; the tempo from the last beat's ticks.
static int gCkArm, gCkOn; static long gCkTick; static unsigned long long gCkT[25]; static int gCkN; static int gCkBpm;
static void midiClockIn(u8 st) {
	if (gSong.opt[OPT_CLK] != 2) return;
	if (st == 0xFA) { gCkArm = 1; gCkTick = 0; return; }
	if (st == 0xFB) { gCkArm = 1; return; }
	if (st == 0xFC) { gCkArm = gCkOn = 0; engLinkFollow(-1, 256, gCkBpm ? gCkBpm : (int)engBpm(), 0); return; }
	if (st != 0xF8) return;
	gCkT[gCkN % 25] = gClock; gCkN++;
	if (gCkN > 25) { unsigned long long d = gClock - gCkT[gCkN % 25]; if (d > 0) { float b = 60.f * SR / (float)d; int bi = (int)(b + 0.5f); if (bi >= 40 && bi <= 240) gCkBpm = bi; } }
	int bpm = gCkBpm ? gCkBpm : (int)engBpm();
	if (gCkArm) { gCkArm = 0; gCkOn = 1; engLinkFollow((int)((gCkTick / 6) & 255), 256, bpm, (double)(gCkTick % 6) / 6.0); gCkTick++; return; }
	if (!gCkOn) return;
	if (gCkTick % 6 == 0) engLinkFollow((int)((gCkTick / 6) & 255), 256, bpm, 0);
	gCkTick++;
}
static void midiDrain(void) {
	while (gMiqR != gMiqW) {
		int r = gMiqR; u8 st = gMiq[r][0], a = gMiq[r][1], b = gMiq[r][2]; __sync_synchronize(); gMiqR = (r + 1) % MIQ;
		gMidiAct |= 1;
		if (st >= 0xF8 || st == 0xF2) { if (st == 0xF2) gCkTick = ((long)a | (long)b << 7) * 6; else midiClockIn(st); continue; }
		int inCh = gSong.opt[OPT_MIN];
		if (inCh > 16) continue;
		int map = gSong.opt[OPT_MAP];
		if (map == 2) {   // CH 1-8: MIDI channels 1..8 play tracks 1..8 chromatically
			int ch = st & 15;
			if (ch >= NTRK) continue;
			switch (st & 0xF0) {
			case 0x90:
				if (b) {
					engAuditionNote(ch, (float)b / 127.f, a, 0);
					MidiHit* h = &gMidiLog[gMidiLogW & 63]; h->t = ch; h->at = gPlaying ? gPos16 : -1; h->vel = (float)b / 127.f; __sync_synchronize(); gMidiLogW++;
				} else engNoteOff(ch);
				break;
			case 0x80: engNoteOff(ch); break;
			case 0xA0: gPress[ch] = (float)b / 127.f; break;
			case 0xD0: gPress[ch] = (float)a / 127.f; break;
			case 0xC0: engPatternQueue(a % NPAT); break;
			case 0xB0: {
				float v = (float)b / 127.f;
				if (a == 7) gSong.m[M_VOL] = v;
				else if (a >= 16 && a < 24) gSong.p[a - 16][P_LEVEL] = v;
				else if (a >= 24 && a < 32) gSong.p[a - 24][P_TUNE] = v;
				else if (a >= 70 && a < 78) {
					if (pstep(gSong.p[ch][P_STRUCT], NSTRUCT) > 0) gSong.p[ch][P_M1 + (a - 70)] = v;
					else if (a == 74) gSong.p[ch][P_FCUT] = v;
					else if (a == 71) gSong.p[ch][P_FRES] = v;
					else break;
				}
				else if (a >= 102 && a < 110) gSong.p[a - 102][P_DECAY] = v;
				else if (a >= 110 && a < 118) gSong.p[a - 110][P_SYR] = v;
				else break;
				gMidiDirty = 1; break; }
			}
			continue;
		}
		if (inCh < 16 && (st & 15) != inCh) continue;
		switch (st & 0xF0) {
		case 0x90: if (b) { int t = engMidiTrackOf(a); if (t >= 0) { voiceStart(t, (float)b / 127.f, 0, -1, engActivePat(t));
				MidiHit* h = &gMidiLog[gMidiLogW & 63]; h->t = t; h->at = gPlaying ? gPos16 : -1; h->vel = (float)b / 127.f; __sync_synchronize(); gMidiLogW++; } } break;
		case 0xA0: { int t = engMidiTrackOf(a); if (t >= 0) gPress[t] = (float)b / 127.f; break; }   // poly aftertouch: that note's track
		case 0xD0: for (int t = 0; t < NTRK; t++) gPress[t] = (float)a / 127.f; break;   // channel pressure: every track
		case 0xC0: engPatternQueue(a % NPAT); break;
		case 0xB0: {   // CC 7 master volume; 16-23 LEVEL, 24-31 TUNE, 71 M.RES, 74 M.FILT, 102-109 DECAY, 110-117 DRUM
			float v = (float)b / 127.f;
			if (a == 7) gSong.m[M_VOL] = v;
			else if (a >= 16 && a < 24) gSong.p[a - 16][P_LEVEL] = v;
			else if (a >= 24 && a < 32) gSong.p[a - 24][P_TUNE] = v;
			else if (a == 71) gSong.fx[FX_MRES] = v;
			else if (a == 74) gSong.fx[FX_MFILT] = v;
			else if (a >= 102 && a < 110) gSong.p[a - 102][P_DECAY] = v;
			else if (a >= 110 && a < 118) gSong.p[a - 110][P_SYR] = v;
			else break;
			gMidiDirty = 1; break; }
		}
	}
}
static void midiNoteOffs(int n) {   // note-offs that fall due in this chunk
	for (int t = 0; t < NTRK; t++) {
		if (gMoOff[t] && gMoOff[t] < gClock + (unsigned long long)n) {
			if (gSong.opt[OPT_MOUT] <= 15) moPush(gMoOff[t], (u8)(0x80 | gMoCh[t]), gMoNote[t], 0);
			gMoOff[t] = 0;
		}
	}
}

// ---------------------------------------------------------------- the click and count-in
static volatile int gCountReq;   // >0: count in that many bars; -1: cancel
static int gCounting; static double gCountPos;   // the count-in runs from -16 * bars up to 0, then PLAY
static float gClkEnv, gClkPh, gClkInc, gClkC;
void engCountIn(int bars) { gCountReq = bars < 1 ? 1 : bars > 4 ? 4 : bars; }
int engCountBeat(void) { return gCounting ? (int)((-gCountPos + 3.999) / 4.0) : 0; }
static void clickRun(float* l, float* r, int n, double c0, float sps16, int on) {   // a tick on every beat, higher on the bar
	if (on) {
		double c1 = c0 + (double)sps16 * n; long q = (long)floorx(c0 / 4.0); if ((double)q * 4.0 < c0) q++;
		for (; (double)q * 4.0 < c1; q++) {
			int off = (int)((q * 4.0 - c0) / sps16); if (off < 0) off = 0; if (off >= n) break;
			// render up to the tick, then start it
			for (int i = 0; i < off; i++) if (gClkEnv > 0.0005f) { float y = sinT(gClkPh) * gClkEnv * 0.32f; gClkPh += gClkInc; if (gClkPh >= 1) gClkPh -= 1; gClkEnv *= gClkC; l[i] += y; r[i] += y; }
			l += off; r += off; n -= off; c0 += (double)sps16 * off;
			int bar = ((q % 4) + 4) % 4 == 0; gClkEnv = 1.f; gClkPh = 0; gClkInc = (bar ? 1760.f : 1175.f) / SR; gClkC = coef60(0.05f, 1);
		}
	}
	for (int i = 0; i < n; i++) if (gClkEnv > 0.0005f) { float y = sinT(gClkPh) * gClkEnv * 0.32f; gClkPh += gClkInc; if (gClkPh >= 1) gClkPh -= 1; gClkEnv *= gClkC; l[i] += y; r[i] += y; }
}

// ---------------------------------------------------------------- the audio input (3DS microphone, the browser's input)
// The platform pushes 16-bit mono at the engine's rate. INPUT on the MFX page: its level, where it goes (DRY, EFX 1,
// EFX 2; 12-BIT ones crush it like an SP-1200), its send to the delay and reverb. The sidechain ducks it too, and the
// master filter, compressor and VARI's... the master bus has it like any track. USER wavetables are sampled from it.
#define INQ 16384
static short gInQ[INQ]; static volatile int gInW, gInR;
#define RECN 32768   // a second at 32 kHz
static short gRecBuf[RECN]; static volatile int gRecN = -1, gRecTab;   // sampling into a USER table
static int userFromPcm(int k, const short* pcm, int n, int sound); static volatile int gRecDone, gRecPending;
void engInput(const short* x, int n) {   // lock-free: one writer (the platform's input poll), one reader (inputPull on the audio thread)
	for (int i = 0; i < n; i++) { int w = (gInW + 1) % INQ; if (w == gInR) break; gInQ[gInW] = x[i]; __sync_synchronize(); gInW = w; }   // the sample lands before the index moves
}
int engInputOn(void) { return gSong.fx[FX_INLV] > 0.005f || gRecN >= 0 || engStructUsesInput(); }
static float gInPk; volatile float gInMeter;
static void inputPull(int n) {
	for (int i = 0; i < n; i++) {
		float x = 0; if (gInR != gInW) { __sync_synchronize(); x = (float)gInQ[gInR] * (1.f / 32768.f); gInR = (gInR + 1) % INQ; }
		gInBuf[i] = x;
		if (gRecN >= 0) {
			gRecBuf[gRecN++] = (short)(x * 32767.f);
			if (gRecN >= RECN) { gRecN = -1; __sync_synchronize(); gRecPending = 1; }
		}
	}
}
static int anyKeyTrack(void) { for (int t = 0; t < NTRK; t++) if (gSong.p[t][P_SCK] > 0.01f) return 1; return 0; }
static void inputRun(int n, int ducked) {
	float lv = gSong.fx[FX_INLV]; int on = lv > 0.005f, mode = pstep(gSong.fx[FX_INBUS], 6), bus = mode % 3, bits = mode >= 3;
	float g = lv * lv * 2.f, snd = gSong.fx[FX_INSEND] * gSong.fx[FX_INSEND];
	for (int i = 0; i < n; i++) {
		float x = gInBuf[i];
		{ float a = fabsf_(x); gInPk = a > gInPk ? a : gInPk * 0.9995f; }
		if (!on) continue;
		x *= g; if (bits) x = (float)mfloor(x * 2048.f + 0.5f) * (1.f / 2048.f);
		if (ducked) x *= gDuckG[i];
		if (bus) { gBus2L[bus - 1][i] += x; gBus2R[bus - 1][i] += x; } else { gBusL[i] += x; gBusR[i] += x; }
		gSend[i] += x * snd;
	}
	gInMeter = gInPk;
}
static volatile int gPanicReq;
static void renderChunk(float* l, float* r, int n) {
	if (gPanicReq) {
		gPanicReq = 0;
		for (int t = 0; t < NTRK; t++) {
			gV[t][0].on = 0; gV[t][1].on = 0;
			gAud[t] = 0;
			gAudHold[t] = 0;
			gNoteOff[t] = 0;
			gPress[t] = 0; gPressY[t] = 0; gPressXY[t] = 0; gBend[t] = 0;
		}
		gClkEnv = 0;
		fxPanic();
	}
	mm_set(gBusL, 0, sizeof(float) * n); mm_set(gBusR, 0, sizeof(float) * n); mm_set(gSend, 0, sizeof(float) * n);
	for (int b = 0; b < 2; b++) { mm_set(gBus2L[b], 0, sizeof(float) * n); mm_set(gBus2R[b], 0, sizeof(float) * n); }
	mm_set(gKeyBuf, 0, sizeof(float) * n);
	inputPull(n);
	midiDrain();
	for (int t = 0; t < NTRK; t++) {
		if (gAud[t] > 0) { voiceStart(t, gAud[t], 0, -1, engActivePat(t)); gAud[t] = 0; gAudNote[t] = 0; gAudSlide[t] = 0; }
		if (gNoteOff[t]) { gNoteOff[t] = 0; gAudHold[t] = 0; for (int k = 0; k < 2; k++) { Voice* v = &gV[t][k]; v->bs.held = 0;
			if (v->on && v->stt && !v->dying && (v->stt == 21 || pstep(gSong.p[t][P_LEGATO], 2))) { v->dying = 1; v->fadeC = coef60(v->relT, 1); } } }   // a held synth lets go (A.REL)
	}
	if (gLkCmd) {
		int c = gLkCmd; double v = gLkPos; gLkCmd = 0;
		if (c == 1) { gPos16 = v < 0 ? 0 : v; gDoneTo = gPos16; gRunSeed++; if (gQueuedPat >= 0) { gSong.curPat = gQueuedPat; gQueuedPat = -1; } songStart(); gPlaying = 1; }
		else if (c == 2) gPlaying = 0;
		else if (c == 3 && gPlaying) { gPos16 += v; if (gPos16 < 0) gPos16 = 0; }
	}
	float sps16 = stepsPerSample();
	{   // NOTE REPEAT / ROLL with the transport stopped: free-running at the tempo, from the press (the press itself was the first hit)
		static u32 was; static double cnt[NTRK];
		u32 m = gPlaying || gCounting ? 0 : gRptMask;
		for (int t = 0; t < NTRK; t++) {
			if (!((m >> t) & 1)) continue;
			double g = gRptG16 > 0.1f ? gRptG16 : 1.0;
			if (!((was >> t) & 1)) cnt[t] = g;   // just pressed: the next hit is one roll step away
			cnt[t] -= (double)sps16 * n;
			if (cnt[t] <= 0) { if (!engSilent(t)) { voiceStart(t, gRptVel[t], 0, -1, engActivePat(t)); gRptFreeN++; } cnt[t] += g; if (cnt[t] <= 0) cnt[t] = g; }
		}
		was = m;
	}
	// count-in: clicks from -16 x bars; PLAY starts on the sample it reaches 0 (the chunk runs from below 0)
	if (gCountReq) { int c = gCountReq; gCountReq = 0; if (c < 0) gCounting = 0; else if (!gPlaying) { gCounting = 1; gCountPos = -16.0 * c; } }
	double ck0 = gPlaying ? gPos16 : gCountPos; int clickOn = gCounting;
	if (gCounting) {
		double c1 = gCountPos + (double)sps16 * n;
		if (c1 > 0) { gCounting = 0; gPos16 = gCountPos; gDoneTo = gPos16; gRunSeed++; if (gQueuedPat >= 0) { gSong.curPat = gQueuedPat; gQueuedPat = -1; } songStart(); gPlaying = 1; }
		else gCountPos = c1;
	}
	{ int cm = gSong.opt[OPT_CLICK]; if (gPlaying && (cm == 2 || (cm == 1 && gRecOn))) clickOn = 1; }
	// MIDI OUT: START / STOP with the transport, the clock (6 a step), note-offs
	{ static int was; if (gPlaying != was) { was = gPlaying; if (gSong.opt[OPT_CLK] == 1) moPush(gClock, gPlaying ? 0xFA : 0xFC, 0, 0); } }
	midiNoteOffs(n);
	// PERFORMANCE: STUTTER loops the last 1/4 .. 1/32 while it's held; the song carries on underneath and comes back in time
	static int stOn; static double stA, stL, stReal;
	if (gPlaying && gStutLen > 0.01f) {
		if (!stOn || stL != (double)gStutLen) { double L = gStutLen; if (!stOn) stReal = gPos16; stOn = 1; stL = L; stA = floorx((stOn ? stReal : gPos16) / L) * L; if (gPos16 < stA || gPos16 >= stA + L) { gPos16 = stA; gDoneTo = stA; } }
	} else if (stOn) { stOn = 0; if (gPlaying) { gPos16 = stReal; gDoneTo = gPos16; } }
	double p0 = gPos16, p1 = gPos16 + (double)sps16 * n;
	if (gPlaying && !stOn && gClipMode) {
		double q = CLQ_G[gClipQuant % NCLQ];
		int fire = (q <= 0.5) || ((long)(p1 / q) > (long)(p0 / q));
		if (fire) {
			double boundary = q <= 0.5 ? p0 : (double)(long)(p1 / q) * q;
			int tm = gClipTrig;
			for (int t = 0; t < NTRK; t++) {
				int qp = gClipQueue[t];
				if (qp != -2) clipApplyTrack(t, qp, boundary, tm);
			}
			gClipSceneQ = -1;
		}
	} else if (gPlaying && !stOn && (long)(p1 / 16.0) > (long)(p0 / 16.0)) {   // a bar line: the queued pattern, or SONG's next
		if (gSong.songOn && gSong.chainN) songBar();
		else if (gQueuedPat >= 0) { gSong.curPat = gQueuedPat; gQueuedPat = -1; }
	}
	gAutoFillOn = autoFillAt(p0);   // AUTO FILL: FILL holds itself through the last bar of every N (shown; each hit checks its own bar)
	{   // MOLD: smooth Scene A/B crossfader once per chunk (~12 ms)
		float smT = clampf(gSceneMorph, 0.f, 1.f);
		float tk = 1.f - mm_exp2(-1.4427f * (float)n / (0.012f * SR));
		gScMorphSm += (smT - gScMorphSm) * tk;
	}
	if (gDoneTo < p0 - 0.5 || gDoneTo > p1 + 2.0 || !gPlaying) gDoneTo = p0;   // a real jump: start clean from here
	Ev ev[64]; int ne = gatherEvents2(gDoneTo < p0 ? gDoneTo : p0, p0, p1, sps16, ev, 64), keep = 0;
	for (int e = 0; e < ne; e++) {   // drop what already played; what a forward nudge stepped over plays now
		if (ev[e].at < gDoneTo) continue;
		if (ev[e].off < 0) ev[e].off = 0;
		ev[keep++] = ev[e];
	}
	ne = keep; if (p1 > gDoneTo) gDoneTo = p1;
	int at = 0;
	for (int e = 0; e <= ne; e++) {
		int upto = e < ne ? ev[e].off : n; if (upto > n) upto = n; if (upto < at) upto = at;
		if (upto > at) {
			float dep = sceneFxVal(FX_SCD); int anyKey = 0;
			for (int pass = 0; pass < 2; pass++) {   // the sidechain keys first, then the rest, ducked by them
				if (pass == 1) {
					gCurDuck = anyKey && dep > 0.005f;
					if (gCurDuck) { float rel = sexp(-1.f / ((0.03f + sceneFxVal(FX_SCR) * sceneFxVal(FX_SCR) * 0.8f) * SR));
						for (int i = at; i < upto; i++) { float k = gKeyBuf[i]; gScEnv = k > gScEnv ? k : gScEnv * rel; float tg = gScEnv * 1.6f; tg = tg > 1 ? 1 : tg; gDuckG[i] = 1.f - dep * 0.94f * tg; } gScGR = gDuckG[upto - 1]; }
					else { for (int i = at; i < upto; i++) { gScEnv *= 0.999f; gDuckG[i] = 1.f; } gScGR = 1.f; }   // (FX.DCK reads it too)
				}
				for (int t = 0; t < NTRK; t++) {
					float key = gSong.p[t][P_SCK]; int isKey = key > 0.01f; if (isKey) anyKey = 1;
					if ((pass == 0) != isKey) continue;
					gCurBus = pstep(gSong.p[t][P_BUS], 3); gCurKey = isKey ? key : 0; int duck = gCurDuck;
					gCurDuckAmt = (gSong.p[t][P_EXINIT] > 0.5f) ? gSong.p[t][P_SCDUCK] : 1.f;
					if (pass == 0) gCurDuck = 0;
					gPkT = 0; for (int k = 0; k < 2; k++) if (gV[t][k].on) voiceRun(&gV[t][k], at, upto - at); if (gPkT > gMeter[t]) gMeter[t] = gPkT;
					gCurDuck = duck;
				}
			}
			gCurDuck = 0; gCurKey = 0; gCurBus = 0;
		}
		at = upto;
		if (e < ne) {
#ifdef MOL_TEST
			if (gHitN < 256) { gHitVel[gHitN] = ev[e].vel; gHitLog[gHitN++] = (long)gClock + at; }
#endif
			const Step* es = ev[e].st;
			if (es && es->on == STEP_LOCK) voiceApplyLocks(ev[e].t, es, ev[e].si, ev[e].pat);   // trigless: no new note, no MIDI
			else if (es && es->on == STEP_KILL) voiceKill(ev[e].t);
			else {
				gStartAct = ev[e].act;
				gStartArpDeg = ev[e].arpDeg;
				gStartArpOct = ev[e].arpOct;
				int si = ev[e].si; Step noLk;
				if (es && (ev[e].act & 4)) { noLk = *es; mm_set(noLk.lock, 0, NL); es = &noLk; si = -1; }   // LK12 on an odd pass: no locks
				voiceStart(ev[e].t, ev[e].vel, es, si, ev[e].pat);
				gStartAct = 0; gStartArpDeg = 0; gStartArpOct = 0;
				if (es && si >= 0) midiOutHit(ev[e].t, ev[e].vel, at, es);
			}
		}
	}
	if (gPlaying && gSong.opt[OPT_CLK] == 1) {   // MIDI clock out: 24 a beat
		long k = (long)floorx(p0 * 6.0); if ((double)k / 6.0 < p0) k++;
		for (; (double)k / 6.0 < p1; k++) { int off = (int)(((double)k / 6.0 - p0) / sps16); moPush(gClock + (unsigned long long)(off < 0 ? 0 : off), 0xF8, 0, 0); }
	}
	if (gPlaying) {
		gPos16 = p1;
		if (stOn) { stReal += p1 - p0; if (gPos16 >= stA + stL) { gPos16 -= stL; gDoneTo -= stL; } }   // round the stutter loop
		for (int t = 0; t < NTRK; t++) {
			float rm = RATE_M[pstep(gSong.p[t][P_RATE], NRATE)];
			int len = engPlayLen(t);
			long origJ = gClipMode ? (long)floorx(gClipOrig[t] / rm + 0.5) : 0;
			long relJ = gClipMode ? (long)(gPos16 / rm) - origJ : patResetJ((long)(gPos16 / rm), rm);
			gPlayStep[t] = engStepIdx(t, relJ < 0 ? 0 : relJ, len);
			if ((gSong.smoothMask >> t) & 1) { long aj = (long)(gPos16 / rm); if (aj != gSm[t].step) { gSm[t].step = (int)aj; smoothPlan(t, relJ < 0 ? 0 : relJ, aj, rm, len, engActivePat(t)); } }
			else gSm[t].n = 0;
		}
	}
	inputRun(n, gSong.fx[FX_SCD] > 0.005f && anyKeyTrack());
	{
		int rt = gSong.opt[OPT_EFXRT] % NEFXRT;
		int t1 = pstep(gSong.fx[FX_E1T], NEFX), t2 = pstep(gSong.fx[FX_E2T], NEFX);
		if (gMuteBus == 1 || gMuteBus == 4) { mm_set(gBus2L[0], 0, (unsigned)n * sizeof(float)); mm_set(gBus2R[0], 0, (unsigned)n * sizeof(float)); }
		if (gMuteBus == 2 || gMuteBus == 4) { mm_set(gBus2L[1], 0, (unsigned)n * sizeof(float)); mm_set(gBus2R[1], 0, (unsigned)n * sizeof(float)); }
		static float ek[6]; static int ekOn;   // the insert knobs, glided (~30 ms) so a live twist never zippers
		{ const float tg[6] = {sceneFxVal(FX_E1A), sceneFxVal(FX_E1B), sceneFxVal(FX_E1C), sceneFxVal(FX_E2A), sceneFxVal(FX_E2B), sceneFxVal(FX_E2C)};
			float kk = 1.f - mm_exp2(-1.4427f * (float)n / (0.03f * SR));
			for (int q = 0; q < 6; q++) ek[q] = ekOn ? ek[q] + (tg[q] - ek[q]) * kk : tg[q];
			ekOn = 1; }
		if (t1) efxRun(&gEfx[0], t1, ek[0], ek[1], ek[2], gBus2L[0], gBus2R[0], n, sps16);
		if (rt == EFXRT_SER || rt == EFXRT_SER_M) {   // series: INS 1 feeds INS 2
			for (int i = 0; i < n; i++) { gBus2L[1][i] += gBus2L[0][i]; gBus2R[1][i] += gBus2R[0][i]; }
			if (t2) efxRun(&gEfx[1], t2, ek[3], ek[4], ek[5], gBus2L[1], gBus2R[1], n, sps16);
			for (int i = 0; i < n; i++) { l[i] = gBusL[i] + gBus2L[1][i]; r[i] = gBusR[i] + gBus2R[1][i]; }
		} else {   // parallel: INS 1 | INS 2
			if (t2) efxRun(&gEfx[1], t2, ek[3], ek[4], ek[5], gBus2L[1], gBus2R[1], n, sps16);
			for (int i = 0; i < n; i++) { l[i] = gBusL[i] + gBus2L[0][i] + gBus2L[1][i]; r[i] = gBusR[i] + gBus2R[0][i] + gBus2R[1][i]; }
		}
		u8 pAct = gPunchMask | gPunchLatch;
		if (gPlaying) {
			int plen = engPunchLen();
			int ps = (int)(((long)p0) % plen);
			if (ps < 0) ps = 0;
			pAct |= gSong.punchLane[gSong.curPat % NPAT][ps];
		}
		gPunchActive = pAct;
		{   // DUB WASH: momentary/automated send throw into delay + reverb; tail stays open ~2.5 s so dub echoes ring out cleanly on release
			int washOn = (pAct >> PFX_WASH) & 1;
			float rampW = 1.f / (0.006f * SR);
			float tailDec = mm_exp2(-1.4427f * (float)n / (1.8f * SR));
			if (washOn) gPunchWashTail = 1.f;
			else if (gPunchWashTail > 0.0005f) {
				gPunchWashTail *= tailDec;
				if (gPunchWashTail < 0.0005f) gPunchWashTail = 0.f;
			}
			if (washOn || gPunchWashEnv > 0.0005f) {
				for (int i = 0; i < n; i++) {
					if (washOn) { gPunchWashEnv += rampW; if (gPunchWashEnv > 1.f) gPunchWashEnv = 1.f; }
					else { gPunchWashEnv -= rampW; if (gPunchWashEnv < 0.f) gPunchWashEnv = 0.f; }
					gSend[i] += (l[i] + r[i]) * 0.55f * gPunchWashEnv;
				}
			}
		}
		int revPreMfx = rt == EFXRT_PAR || rt == EFXRT_SER;
		if (!revPreMfx) mfxFilter(l, r, n);
		fxRun(l, r, n, 1.f / sps16);
		if (revPreMfx) mfxFilter(l, r, n);
		snipRun(l, r, n, sps16);   // Snip Loop, Punch-In FX and the click go in before the master's compressor and soft clip
		punchRun(l, r, n, sps16, pAct, p0);
	}
	clickRun(l, r, n, ck0, sps16, clickOn);
	fxMaster(l, r, n);
	{ static int dec; for (int i = 0; i < n; i++) if (++dec >= 4) { dec = 0; gScope[gScopeW & 255] = (l[i] + r[i]) * 0.5f; gScopeW++; } }
	gClock += (unsigned long long)n;
}

// TAPE VariSpeed: the whole engine runs faster or slower and its output is resampled (cubic Hermite), so every voice,
// the delay, the reverb, Snip Loop and the clock bend together, like a tape machine. At 1x (or in TEMPO mode) the
// output passes straight through, sample for sample. Rendering at 2x costs twice the CPU while it's held there.
static float gTqL[CHUNK * 2 + 8], gTqR[CHUNK * 2 + 8];   // rendered, not yet played; gTqL[0] is the sample before the read point
static int gTqN; static double gTqPos; static float gTpRate = 1.f, gTpLastL, gTpLastR;
static void tapeOut(float* l, float* r, int frames) {
	float tgt = (gSong.opt[OPT_VARIP] & 1) ? clampf(gVari, 0.5f, 2.f) : 1.f;
	float k = 1.f - mm_exp2(-1.4427f / (0.03f * SR));
	int o = 0;
	while (o < frames) {
		if (gTqN == 0) {
			if (gTpRate == 1.f && tgt == 1.f) {   // straight through
				int n = frames - o < CHUNK ? frames - o : CHUNK; renderChunk(l + o, r + o, n);
				gTpLastL = l[o + n - 1]; gTpLastR = r[o + n - 1]; o += n; continue;
			}
			gTqL[0] = gTpLastL; gTqR[0] = gTpLastR; gTqN = 1; gTqPos = 1.0;   // start resampling from the last sample heard
		}
		int i0 = (int)gTqPos;
		if (gTpRate == 1.f && tgt == 1.f && gTqPos == (double)i0) {   // back at 1x on a whole sample: play out what's left, then straight through
			while (o < frames && i0 < gTqN) { l[o] = gTqL[i0]; r[o] = gTqR[i0]; gTpLastL = l[o]; gTpLastR = r[o]; o++; i0++; }
			gTqPos = (double)i0; if (i0 >= gTqN) gTqN = 0;
			continue;
		}
		if (i0 + 2 >= gTqN) {   // need more: drop what's behind, render a chunk on
			int d = i0 - 1; if (d > 0) { for (int q = 0; q + d < gTqN; q++) { gTqL[q] = gTqL[q + d]; gTqR[q] = gTqR[q + d]; } gTqN -= d; gTqPos -= d; }
			renderChunk(gTqL + gTqN, gTqR + gTqN, CHUNK); gTqN += CHUNK;
			continue;
		}
		float f = (float)(gTqPos - i0);
		const float* Q[2] = {gTqL, gTqR}; float* D[2] = {l, r};
		for (int c = 0; c < 2; c++) { const float* q = Q[c]; float x0 = q[i0 - 1], x1 = q[i0], x2 = q[i0 + 1], x3 = q[i0 + 2];
			float c1 = 0.5f * (x2 - x0), c2 = x0 - 2.5f * x1 + 2.f * x2 - 0.5f * x3, c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
			D[c][o] = ((c3 * f + c2) * f + c1) * f + x1; }
		gTpLastL = l[o]; gTpLastR = r[o]; o++;
		gTpRate += (tgt - gTpRate) * k;
		gTqPos += gTpRate;
		if (tgt == 1.f && gTpRate > 0.9999f && gTpRate < 1.0001f) { gTpRate = 1.f; gTqPos = (double)(long)(gTqPos + 0.5); }   // settle onto whole samples
	}
}
void engRenderF(float* l, float* r, int frames) { tapeOut(l, r, frames); }
void engRender(short* out, int frames) {
	float l[CHUNK], r[CHUNK];
	while (frames > 0) {
		int n = frames < CHUNK ? frames : CHUNK; tapeOut(l, r, n);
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
float engTrackRate(int t) { return RATE_M[pstep(gSong.p[t][P_RATE], NRATE)]; }
double engPos16(void) { return gPlaying ? gPos16 : -1.0; }
int engStepNow(void) { return gPlaying ? (int)((long)gPos16 & 255) : -1; }

void engAudition(int t, float vel) { if (t >= 0 && t < NTRK) gAud[t] = vel; }
void engAuditionNote(int t, float vel, int note, int slide) { if (t < 0 || t >= NTRK) return; gAudNote[t] = note; gAudSlide[t] = slide; gAudHold[t] = 1; gNoteOff[t] = 0; __sync_synchronize(); gAud[t] = vel; }
void engNoteOff(int t) { if (t >= 0 && t < NTRK) gNoteOff[t] = 1; }
void engTransport(int play) {
	gCountReq = -1;
	if (play == 2) { if (gPlaying) { gPlaying = 0; gPaused = 1; } return; }   // PAUSE: the playhead stays; tails ring out
	if (play == 1 && gPaused) { gPaused = 0; gDoneTo = gPos16; gPlaying = 1; return; }   // RESUME from where it paused
	gPaused = 0;
	for (int t = 0; t < NTRK; t++) { gSm[t].n = 0; gSm[t].step = -1; }   // MOTION SMOOTH plans afresh
	if (play) {
		gPos16 = 0; gDoneTo = 0; gRunSeed++;
		for (int t = 0; t < NTRK; t++) gClipOrig[t] = 0.0;
		if (gQueuedPat >= 0) { gSong.curPat = gQueuedPat; gQueuedPat = -1; }
		songStart();
		gPlaying = 1;
	} else {
		gPlaying = 0;
	}
}
void engPanic(void) {
	gCountReq = -1;
	gPlaying = 0;
	gSnipOn = 0;
	gPunchMask = 0;
	gPunchLatch = 0;
	gPunchActive = 0;
	gStutLen = 0;
	gRptMask = 0;
	gFill = 0;
	gPerfFilt = 0;
	gVari = 1.f;
	for (int t = 0; t < NTRK; t++) {
		gAud[t] = 0;
		gAudHold[t] = 0;
		gNoteOff[t] = 1;
		gPress[t] = 0; gPressY[t] = 0; gPressXY[t] = 0; gBend[t] = 0;
		gStutStep[t] = -1;
	}
	__sync_synchronize();
	gPanicReq = 1;
	__sync_synchronize();
}
void engPatternQueue(int p) { if (p < 0 || p >= NPAT) return; if (gPlaying) gQueuedPat = p; else gSong.curPat = p; }

// ---------------------------------------------------------------- kit and default song
// presets: TABLE POS SCAN S.TIME FM WAVE W.OCT W.DEC | TUNE DROP P.TIME SHAPE BODY DECAY CLICK DRIVE |
//          NOISE N.DEC COLOR RES N.MODE BURST FILTER CRUSH | LEVEL PAN SEND CHOKE VEL LEN RATE XY
static const float KIT[8][NP5] = {
	/* KICK  */ {0.00f, 0.05f, 0.80f, 0.30f, 0.10f, 0.45f, 0.50f, 0.35f,  0.10f, 0.62f, 0.42f, 0.00f, 0.95f, 0.66f, 0.55f, 0.30f,  0.00f, 0.20f, 0.50f, 0.00f, 0.0000f, 0.00f, 1.00f, 0.00f,  0.86f, 0.50f, 0.04f, 0.00f, 0.50f, 15.f / 31, 0.50f, 0.25f},
	/* SNARE */ {0.43f, 0.20f, 0.70f, 0.20f, 0.25f, 0.45f, 0.50f, 0.30f,  0.40f, 0.30f, 0.25f, 0.20f, 0.55f, 0.38f, 0.25f, 0.25f,  0.85f, 0.58f, 0.68f, 0.30f, 0.1667f, 0.00f, 1.00f, 0.00f,  0.74f, 0.48f, 0.40f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.40f},
	/* CLAP  */ {0.00f, 0.00f, 0.50f, 0.20f, 0.00f, 0.00f, 0.50f, 0.30f,  0.50f, 0.00f, 0.20f, 0.00f, 0.00f, 0.20f, 0.10f, 0.20f,  1.00f, 0.45f, 0.66f, 0.45f, 0.1667f, 0.75f, 1.00f, 0.00f,  0.80f, 0.55f, 0.50f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.30f},
	/* CL HAT*/ {0.14f, 0.40f, 0.85f, 0.15f, 0.30f, 0.55f, 0.75f, 0.70f,  0.62f, 0.05f, 0.10f, 0.80f, 0.00f, 0.30f, 0.10f, 0.10f,  0.80f, 0.33f, 0.88f, 0.20f, 0.3333f, 0.00f, 1.00f, 0.00f,  0.70f, 0.58f, 0.25f, 1.f / 3, 0.70f, 15.f / 31, 0.50f, 0.50f},
	/* OP HAT*/ {0.14f, 0.55f, 0.80f, 0.40f, 0.30f, 0.55f, 0.75f, 0.80f,  0.62f, 0.05f, 0.10f, 0.80f, 0.00f, 0.58f, 0.10f, 0.10f,  0.75f, 0.62f, 0.90f, 0.20f, 0.3333f, 0.00f, 1.00f, 0.00f,  0.65f, 0.42f, 0.38f, 1.f / 3, 0.60f, 15.f / 31, 0.50f, 0.50f},
	/* TOM   */ {0.57f, 0.30f, 0.75f, 0.30f, 0.15f, 0.40f, 0.50f, 0.50f,  0.33f, 0.30f, 0.45f, 0.10f, 0.85f, 0.55f, 0.25f, 0.30f,  0.10f, 0.10f, 0.40f, 0.00f, 0.0000f, 0.00f, 1.00f, 0.00f,  0.70f, 0.35f, 0.38f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.40f},
	/* PERC  */ {0.28f, 0.50f, 0.80f, 0.25f, 0.45f, 0.75f, 0.75f, 0.55f,  0.55f, 0.15f, 0.15f, 0.50f, 0.30f, 0.30f, 0.30f, 0.20f,  0.00f, 0.10f, 0.50f, 0.00f, 0.0000f, 0.00f, 1.00f, 0.00f,  0.70f, 0.68f, 0.45f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.60f},
	/* ZAP   */ {0.71f, 0.60f, 0.90f, 0.55f, 0.50f, 0.80f, 0.50f, 0.80f,  0.45f, 0.85f, 0.55f, 0.70f, 0.50f, 0.50f, 0.00f, 0.40f,  0.00f, 0.10f, 0.50f, 0.00f, 0.0000f, 0.00f, 0.75f, 0.30f,  0.75f, 0.50f, 0.50f, 0.00f, 0.60f, 15.f / 31, 0.50f, 0.70f},
};
static const char* KITN[8] = {"KICK", "SNARE", "CLAP", "CHAT", "OHAT", "SUB8", "PLUCK", "CHORD"};

static void colorDefault(float* x, float* dtype) {   // the COLOR page as a MOL3 song had it: everything off, the old tones
	for (int i = 0; i < NX; i++) x[i] = 0;
	for (int t = 0; t < NTRK; t++) dtype[t] = 0;
	x[X_EDEPTH] = 0.4f; x[X_VTONE] = 0.6f; x[X_VDIFF] = 0.6f; x[X_DTONE] = 0.6f;
}
static void engColorDefault(Song* s) { colorDefault(s->x, s->dtype); }
static void fxDefault(Song* s) {   // EFX off (their knobs centred), no sidechain, the master filter open
	mm_set(s->fx, 0, sizeof(s->fx)); s->fxSet = 1;
	for (int k = 0; k < 3; k++) { s->fx[FX_E1A + k] = 0.5f; s->fx[FX_E2A + k] = 0.5f; }
	s->fx[FX_SCD] = 0.5f; s->fx[FX_SCR] = 0.4f; s->fx[FX_MFILT] = 0.5f; s->fx[FX_MRES] = 0.3f;
}
static void optDefault(Song* s) {   // MIDI in and out on channel 10 (GM drums), no clock; click while recording, a bar's count-in
	mm_set(s->opt, 0, sizeof(s->opt)); s->opt[OPT_SET] = 1; s->opt[OPT_MIN] = 9; s->opt[OPT_MOUT] = 9; s->opt[OPT_MAP] = 0; s->opt[OPT_CLK] = 0;
	s->opt[OPT_CLICK] = 1; s->opt[OPT_COUNT] = 1; s->opt[OPT_OCT] = 5;
}
static const int ROLE_SND[NTRK] = {0, 1, 4, 2, 3, 6, 8, 9};   // the DRUM row's SOUND for each track role (KICK SNARE CLAP CHAT OHAT TOM PERC FX)
static void bassRowDefault(float* p) {   // 303 off; SQUELCH as Syrup has it
	p[P_BASS] = 0; p[P_BWAVE] = 0; p[P_BCUT] = 0.45f; p[P_BRES] = 0.55f; p[P_BENV] = 0.45f; p[P_BDEC] = 0.431f; p[P_BACC] = 0.5f; p[P_GLIDE] = 0.35f;
}
int engParamBipolar(int p) {
	switch (p) { case P_PAN: case P_SCAN: case P_O2SCAN: case P_FENV: case P_MAMT: case P_MAMT2: case P_V1A: case P_V2A: case P_P1A: case P_P2A: case P_O2SEMI: case P_O2FINE: case P_FKEY: case P_FGAIN: case P_TRANSP: return 1; }
	return 0;
}
static void structRowDefault(float* p) {   // no structure (the layers), its macros centred; AMP as before; no velocity / pressure mods
	for (int k = P_STRUCT; k < NP; k++) p[k] = 0;
	for (int k = 0; k < 8; k++) p[P_M1 + k] = 0.5f;
	p[P_ADEC] = 0.5f; p[P_V1A] = p[P_V2A] = p[P_P1A] = p[P_P2A] = 0.5f;
}
static void p1RowDefault(float* p) {   // OSC 2 off, scans as before, white noise, no tick, filter OFF, mod envelope at 0
	for (int k = P_SEQ8; k <= P_SEQ15; k++) p[k] = 0;
	p[P_O2] = 0; p[P_O2TAB] = 0; p[P_O2POS] = 0; p[P_O2SEMI] = 0.5f; p[P_O2FINE] = 0.5f; p[P_O2SCAN] = 0.5f; p[P_O2STIME] = 0.5f; p[P_O2SMODE] = 0;
	p[P_O1SMODE] = 0; p[P_O2DEC] = 0.5f; p[P_O2FM] = 0; p[P_NTYPE] = 0; p[P_TICK] = 0; p[P_TTONE] = 0.6f; p[P_TDEC] = 0.4f; p[P_OSC7] = 0;
	p[P_FTYPE] = 0; p[P_FCUT] = 0.8f; p[P_FRES] = 0.2f; p[P_FGAIN] = 0.5f; p[P_FENV] = 0.5f; p[P_FATK] = 0; p[P_FDEC] = 0.4f; p[P_FKEY] = 0;
	p[P_MDEST] = 0; p[P_MAMT] = 0.5f; p[P_MATK] = 0; p[P_MDEC] = 0.4f; p[P_MLOOP] = 0; p[P_MDEL] = 0; p[P_MDEST2] = 0; p[P_MAMT2] = 0.5f;
	structRowDefault(p);
}
static void seqRowDefault(float* p) {   // forward, random in single steps, the global swing, every hit, AUTO gate
	p[P_DIR] = 0; p[P_RNDSTP] = 0; p[P_TSWING] = 0; p[P_DICE] = 1.f; p[P_GATE] = 0; p[P_SEQ5] = 0; p[P_QTIZE] = 0; p[P_TRANSP] = 0.5f;
	p1RowDefault(p);
	p[P_TRINIT] = 1.f;
	p[P_SCDUCK] = 1.f;
	p[P_PATVOL] = 0.75f;
	p[P_MNOTE] = 0.f;
	p[P_EXINIT] = 1.f;
}
static void drumRowDefault(float* p, int t) {   // DRUM layer off, the kit's drum for this track, the SOUND knobs centred
	p[P_SYR] = 0; p[P_SKIT] = 0; p[P_SSND] = (float)ROLE_SND[t & 7] / (NSSND - 1);
	p[P_PENV] = 0.5f; p[P_PDEC] = 0.5402f; p[P_SDEC] = 0.5f; p[P_STONE] = 0.5f; p[P_SDRV] = 0;
	bassRowDefault(p); seqRowDefault(p);
}
static void setMac(float* q, int st, const float m[8], float adec) {
	q[P_STRUCT] = (float)st / (float)(NSTRUCT - 1);
	for (int k = 0; k < 8; k++) q[P_M1 + k] = m[k];
	q[P_ADEC] = adec;
}
void engKitPreset(Song* s, int t, int kind) {
	for (int k = 0; k < NP5; k++) s->p[t][k] = KIT[kind][k];
	drumRowDefault(s->p[t], kind);
	float* q = s->p[t];
	{ static const int R5[5] = {9, 8, 7, 6, 5};   // this table keeps the old LEN (of 32) and RATE (of 5)
	  q[P_LEN] = (float)pstep(q[P_LEN], NSTEP7) / (float)(NSTEP - 1); q[P_RATE] = (float)R5[pstep(q[P_RATE], 5)] / (float)(NRATE - 1);
	  q[P_TABLE] = (float)pstep(q[P_TABLE], NTAB8) / (float)(NTAB - 1); }
	// Butter default kit: modern dual-WT, Tick shapes, Sound Structures, WT FREE & 4D vel/pressure mods
	switch (kind & 7) {
	case 0:   // KICK: layered punch + OSC 2 FM harmonics + PULSE tick + LPF env + V.THRS drive
		q[P_O2] = 0.28f; q[P_O2TAB] = 52.f / (NTAB - 1); q[P_O2POS] = 0.35f; q[P_O2DEC] = 0.22f; q[P_O2SMODE] = 14.f / 15.f;
		q[P_TICK] = 0.28f; q[P_TTYPE] = 1.f / (float)(NTTYPE - 1); q[P_TTONE] = 0.45f; q[P_TDEC] = 0.18f;
		q[P_FTYPE] = 1.f / 7.f; q[P_FCUT] = 0.68f; q[P_FRES] = 0.22f; q[P_FENV] = 0.72f; q[P_FDEC] = 0.24f;
		q[P_VTHRS] = 0.45f; q[P_V1D] = 15.f / 65.f; q[P_V1A] = 0.76f;
		break;
	case 1:   // SNARE: layered body + OSC 2 FD DUAL crack + PINK noise + BURST tick + PEQ presence + 4D mods
		q[P_NTYPE] = 1.f / (float)(NNTYPE - 1);   // PINK
		q[P_O2] = 0.40f; q[P_O2TAB] = 19.f / (NTAB - 1); q[P_O2POS] = 0.35f; q[P_O2SEMI] = (24.f + 7.f) / 48.f; q[P_O2DEC] = 0.22f;
		q[P_TICK] = 0.34f; q[P_TTYPE] = 3.f / (float)(NTTYPE - 1); q[P_TTONE] = 0.62f; q[P_TDEC] = 0.16f;
		q[P_FTYPE] = 6.f / 7.f; q[P_FCUT] = 0.65f; q[P_FRES] = 0.30f; q[P_FGAIN] = 0.72f; q[P_FENV] = 0.68f; q[P_FDEC] = 0.25f;
		q[P_V1D] = 6.f / 65.f; q[P_V1A] = 0.74f; q[P_P1D] = 11.f / 65.f; q[P_P1A] = 0.76f; q[P_ASPD] = 0.25f;
		break;
	case 2: { // CLAP: stereo CLAP BURST + V.THRS spread
		static const float m[8] = {0.50f, 0.25f, 0.58f, 0.48f, 0.42f, 0.44f, 0.14f, 0.64f};
		setMac(q, S_CLAP, m, 0.66f);
		q[P_TUNE] = (48.f - 24.f) / 72.f; q[P_LEVEL] = 0.78f;
		q[P_VTHRS] = 0.40f; q[P_V1D] = 26.f / 65.f; q[P_V1A] = 0.75f;
		break; }
	case 3: { // CHAT: FM HAT w/ FREE scan + subtle DRIFT + vel->HPF
		static const float m[8] = {0.64f, 0.72f, 0.14f, 0.78f, 0.34f, 0.10f, 0.42f, 0.60f};
		setMac(q, S_FMHAT, m, 0.50f);
		q[P_TUNE] = (64.f - 24.f) / 72.f; q[P_LEVEL] = 0.62f; q[P_WTFREE] = 1.f; q[P_DRIFT] = 0.10f;
		q[P_V1D] = 22.f / 65.f; q[P_V1A] = 0.70f;
		break; }
	case 4: { // OHAT: 6-square CYMBAL 6 w/ FREE scan + choke A + pressure->sizzle
		static const float m[8] = {0.70f, 0.64f, 0.76f, 0.36f, 0.28f, 0.46f, 0.34f, 0.14f};
		setMac(q, S_CYMB6, m, 0.62f);
		q[P_TUNE] = (64.f - 24.f) / 72.f; q[P_LEVEL] = 0.58f; q[P_WTFREE] = 1.f;
		q[P_P1D] = 25.f / 65.f; q[P_P1A] = 0.80f; q[P_ASPD] = 0.30f;
		break; }
	case 5: { // SUB8: gliding 808 SUB + vel->sat + pressure->LPF cut
		static const float m[8] = {0.42f, 0.25f, 0.30f, 0.16f, 0.22f, 0.40f, 0.56f, 0.20f};
		setMac(q, S_808, m, 0.48f);
		q[P_TUNE] = (36.f - 24.f) / 72.f; q[P_LEVEL] = 0.76f; q[P_SEND] = 0.06f; q[P_ACURV] = 0.40f; q[P_ACLIP] = 0.22f;
		q[P_V1D] = 21.f / 65.f; q[P_V1A] = 0.76f; q[P_P1D] = 25.f / 65.f; q[P_P1A] = 0.82f; q[P_ASPD] = 0.35f;
		break; }
	case 6: { // PLUCK: WT PLUCK (HARMONIC) w/ FREE scan + DRIFT + vel->cut + pressure->scan
		static const float m[8] = {0.32f, 0.30f, 0.52f, 0.28f, 0.66f, 0.56f, 0.45f, 0.35f};
		setMac(q, S_WPLUCK, m, 0.50f);
		q[P_TABLE] = 3.f / (NTAB - 1); q[P_TUNE] = (60.f - 24.f) / 72.f; q[P_LEVEL] = 0.64f; q[P_WTFREE] = 1.f; q[P_DRIFT] = 0.12f;
		q[P_V1D] = 23.f / 65.f; q[P_V1A] = 0.74f; q[P_P1D] = 20.f / 65.f; q[P_P1A] = 0.82f; q[P_ASPD] = 0.28f;
		break; }
	case 7: { // CHORD: warm Min7 POLY CHORD (MO TRI-SIN) + delayed 2nd mod target + pressure->cutoff
		static const float m[8] = {0.42f, 0.38f, 0.62f, 0.20f, 0.04f, 0.38f, 0.28f, 0.52f};
		setMac(q, S_CHORD, m, 0.54f);
		q[P_TABLE] = 43.f / (NTAB - 1); q[P_TUNE] = (48.f - 24.f) / 72.f; q[P_LEVEL] = 0.58f; q[P_SEND] = 0.52f;
		q[P_MDEL] = 0.22f; q[P_MDEST2] = 2.f / (float)NMDEST; q[P_MAMT2] = 0.72f; q[P_MDEC] = 0.48f;
		q[P_V1D] = 21.f / 65.f; q[P_V1A] = 0.72f; q[P_P1D] = 21.f / 65.f; q[P_P1A] = 0.86f; q[P_ASPD] = 0.40f;
		break; }
	}
	mm_str(s->name[t], 8, KITN[kind], 0, 0);
}

static void put(Pattern* p, int t, int st, int vel) { Step* s = &p->s[t][st]; s->on = 1; s->vel = (u8)vel; s->ratchet = 1; s->chance = 100; }
void engSongDefault(Song* s) {
	mm_set(s->title, 0, sizeof(s->title)); s->slot = 0;
	mm_set(s, 0, sizeof(*s)); s->magic = SONG_MAGIC;
	for (int t = 0; t < NTRK; t++) engKitPreset(s, t, t);
	for (int p = 0; p < NPAT; p++) for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) { Step* st = &s->pat[p].s[t][i]; st->vel = 100; st->ratchet = 1; st->chance = 100; }
	s->m[M_BPM] = (92.f - 40.f) / 200.f; s->m[M_SWING] = 0.20f; s->m[M_DLY] = 0.30f; s->m[M_DTIME] = 0.4f; s->m[M_DFB] = 0.42f;
	s->m[M_VERB] = 0.48f; s->m[M_VSIZE] = 0.52f; s->m[M_VOL] = 0.85f;
	engColorDefault(s); optDefault(s); fxDefault(s); s->opt[OPT_RVLC] = 25;
	s->x[X_TAPE] = 0.22f; s->xyTarget[0] = XYT_SMART; s->xyTarget[1] = XYT_SMART; s->tc = TC_16; s->tcStrength = 100;
	// pattern 1: Butter starting groove with sliding 808 sub, evolving hats, polymetric pluck & poly chords
	Pattern* p = &s->pat[0];
	put(p, 0, 0, 122); put(p, 0, 7, 92); put(p, 0, 10, 114);
	put(p, 1, 4, 118); put(p, 1, 12, 120); put(p, 1, 15, 58);
	put(p, 2, 12, 102);
	for (int i = 0; i < 16; i += 2) put(p, 3, i, i % 4 ? 72 : 106);
	put(p, 3, 6, 92); p->s[3][6].ratchet = 3;
	put(p, 3, 13, 56); p->s[3][13].nudge = 12;
	put(p, 4, 14, 90);
	put(p, 5, 0, 105); p->s[5][0].note = 60;
	put(p, 5, 7, 94); p->s[5][7].note = 63;
	put(p, 5, 10, 108); p->s[5][10].note = 65;
	put(p, 5, 14, 92); p->s[5][14].note = 63; p->s[5][14].slide = 1;
	put(p, 6, 3, 82); put(p, 6, 6, 64); p->s[6][6].chance = 50;
	put(p, 6, 9, 76); p->s[6][9].lock[L_POS] = 230;
	put(p, 6, 11, 80); p->s[6][11].note = 67;
	put(p, 7, 0, 92); p->s[7][0].note = 60;
	put(p, 7, 10, 84); p->s[7][10].note = 65;
}

static void demoHit(Song* s, int pat, int trk, int st, int vel, int note, int slide, int ratchet, int chance, int nudge, int gate) {
	Step* d = &s->pat[pat].s[trk][st];
	d->on = 1; d->vel = (u8)vel; d->note = (u8)note; d->slide = (u8)slide;
	d->ratchet = (u8)(ratchet > 0 ? ratchet : 1); d->chance = (u8)chance; d->nudge = (s8)nudge; d->gate = (u8)gate;
}
static void demoLock(Song* s, int pat, int trk, int step, int par, float v) {
	if (s->nlocks[pat] >= NLOCK) return;
	int iv = (int)(v * 255.f + 0.5f);
	if (iv < 0) iv = 0;
	if (iv > 255) iv = 255;
	Lock* l = &s->locks[pat][s->nlocks[pat]++];
	l->trk = (u8)trk; l->step = (u8)step; l->par = (u8)par; l->val = (u8)iv;
}
void engSongDemo(Song* s) {   // Built-in 96 BPM C-minor dub-electro 14-bar demo session ("DUB BUTTER")
	engSongDefault(s);
	for (int p = 0; p < NPAT; p++) {
		s->nlocks[p] = 0; s->patMute[p] = 0;
		for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) {
			Step* d = &s->pat[p].s[t][i];
			mm_set(d, 0, sizeof(*d)); d->vel = 100; d->ratchet = 1; d->chance = 100;
		}
	}
	mm_str(s->title, 16, "DUB BUTTER", 0, 0);
	s->slot = 0;
	s->m[M_BPM] = (96.f - 40.f) / 200.f; s->m[M_SWING] = 0.24f;
	s->m[M_DLY] = 0.34f; s->m[M_DTIME] = 0.40f; s->m[M_DFB] = 0.48f;
	s->m[M_VERB] = 0.44f; s->m[M_VSIZE] = 0.56f; s->m[M_VOL] = 0.85f;
	s->x[X_TAPE] = 0.26f; s->x[X_VTONE] = 0.62f; s->x[X_VDIFF] = 0.68f; s->x[X_DTONE] = 0.58f;
	s->xyTarget[0] = XYT_SMART; s->xyTarget[1] = XYT_SMART;
	s->opt[OPT_RVLC] = 32; s->opt[OPT_SCALE] = 2; s->opt[OPT_KEY] = 0; s->opt[OPT_OCT] = 4; s->opt[OPT_EFXRT] = EFXRT_PAR;
	s->fxSet = 1;
	s->fx[FX_E1T] = 19.f / (float)(NEFX - 1); s->fx[FX_E1A] = 0.46f; s->fx[FX_E1B] = 0.55f; s->fx[FX_E1C] = 0.30f;   // ROOM
	s->fx[FX_E2T] = 15.f / (float)(NEFX - 1); s->fx[FX_E2A] = 0.38f; s->fx[FX_E2B] = 0.48f; s->fx[FX_E2C] = 0.36f;   // PING PONG
	s->fx[FX_SCD] = 0.50f; s->fx[FX_SCR] = 0.36f; s->fx[FX_MFILT] = 0.50f; s->fx[FX_MRES] = 0.25f; s->fx[FX_MCOMP] = 0.28f;
	// Track routing & 303+808 bass layer
	s->p[0][P_LEVEL] = 0.88f; s->p[0][P_DRIVE] = 0.24f; s->p[0][P_BUS] = 0.f; s->p[0][P_SCK] = 0.55f; s->p[0][P_SCDUCK] = 0.f;
	s->p[1][P_LEVEL] = 0.82f; s->p[1][P_SEND] = 0.22f; s->p[1][P_BUS] = 0.5f; s->p[1][P_SCDUCK] = 0.f;
	s->p[2][P_LEVEL] = 0.72f; s->p[2][P_SEND] = 0.58f; s->p[2][P_BUS] = 0.5f; s->p[2][P_SCDUCK] = 0.f;
	s->p[3][P_LEVEL] = 0.62f; s->p[3][P_PAN] = 0.44f; s->p[3][P_SEND] = 0.14f; s->p[3][P_SCDUCK] = 0.f;
	s->p[4][P_LEVEL] = 0.56f; s->p[4][P_PAN] = 0.58f; s->p[4][P_SEND] = 0.28f; s->p[4][P_SCDUCK] = 0.f;
	mm_str(s->name[5], 8, "303SUB", 0, 0);
	s->p[5][P_LEVEL] = 0.76f; s->p[5][P_TUNE] = (36.f - 24.f) / 72.f; s->p[5][P_SEND] = 0.06f; s->p[5][P_SCDUCK] = 0.65f;
	s->p[5][P_BASS] = 0.54f; s->p[5][P_BWAVE] = 0.50f; s->p[5][P_BCUT] = 0.34f; s->p[5][P_BRES] = 0.64f;
	s->p[5][P_BENV] = 0.58f; s->p[5][P_BDEC] = 0.40f; s->p[5][P_BACC] = 0.62f; s->p[5][P_GLIDE] = 0.38f; s->p[5][P_GATE] = 0.45f;
	s->p[6][P_LEVEL] = 0.58f; s->p[6][P_PAN] = 0.60f; s->p[6][P_SEND] = 0.42f; s->p[6][P_BUS] = 1.f; s->p[6][P_SCDUCK] = 0.45f;
	s->p[7][P_LEVEL] = 0.56f; s->p[7][P_PAN] = 0.42f; s->p[7][P_SEND] = 0.62f; s->p[7][P_BUS] = 1.f; s->p[7][P_SCDUCK] = 0.85f; s->p[7][P_M3] = 0.54f;
	static const int EUC5[5] = {0, 3, 6, 9, 12};
	static const int PA[5] = {60, 63, 67, 70, 62}, PB[5] = {67, 70, 72, 74, 70}, PC[5] = {72, 75, 79, 70, 74};
	// P1: INTRO
	demoHit(s, 0, 0, 0, 108, 0, 0, 1, 100, 0, 0); demoLock(s, 0, 0, 0, P_FCUT, 0.38f);
	demoHit(s, 0, 2, 12, 86, 0, 0, 1, 100, 0, 0);
	for (int i = 0; i < 16; i += 2) demoHit(s, 0, 3, i, (i % 4 == 0) ? 90 : 58, 0, 0, 1, 100, 0, 0);
	demoHit(s, 0, 4, 14, 72, 0, 0, 1, 100, 0, 0);
	demoHit(s, 0, 5, 0, 96, 60, 0, 1, 100, 0, 12); demoLock(s, 0, 5, 0, P_BCUT, 0.22f);
	demoHit(s, 0, 5, 10, 84, 65, 0, 1, 100, 0, 8); demoLock(s, 0, 5, 10, P_BCUT, 0.25f);
	for (int k = 0; k < 5; k++) { demoHit(s, 0, 6, EUC5[k], 72 + (k & 1) * 14, PA[k], 0, 1, 100, 0, 0); demoLock(s, 0, 6, EUC5[k], P_M5, 0.45f + 0.06f * (float)k); }
	demoHit(s, 0, 7, 0, 88, 60, 0, 1, 100, 0, 0); demoLock(s, 0, 7, 0, P_M3, 0.42f);
	demoHit(s, 0, 7, 10, 76, 65, 0, 1, 100, 0, 0); demoLock(s, 0, 7, 10, P_M3, 0.48f);
	// P2: GROOVE A
	demoHit(s, 1, 0, 0, 124, 0, 0, 1, 100, 0, 0); demoHit(s, 1, 0, 7, 98, 0, 0, 1, 100, 0, 0); demoHit(s, 1, 0, 10, 118, 0, 0, 1, 100, 0, 0);
	demoHit(s, 1, 1, 4, 118, 0, 0, 1, 100, 0, 0); demoHit(s, 1, 1, 12, 122, 0, 0, 1, 100, 0, 0); demoHit(s, 1, 1, 15, 62, 0, 0, 1, 75, 10, 0);
	demoHit(s, 1, 2, 12, 104, 0, 0, 1, 100, 0, 0);
	for (int i = 0; i < 16; i += 2) demoHit(s, 1, 3, i, (i % 4 == 0) ? 106 : 68, 0, 0, 1, 100, 0, 0);
	demoHit(s, 1, 3, 6, 94, 0, 0, 3, 100, 0, 0); demoHit(s, 1, 3, 13, 56, 0, 0, 1, 80, 14, 0);
	demoHit(s, 1, 4, 14, 90, 0, 0, 1, 100, 0, 0);
	demoHit(s, 1, 5, 0, 112, 60, 0, 1, 100, 0, 10); demoLock(s, 1, 5, 0, P_BCUT, 0.34f);
	demoHit(s, 1, 5, 7, 96, 63, 0, 1, 100, 0, 6); demoLock(s, 1, 5, 7, P_BCUT, 0.42f);
	demoHit(s, 1, 5, 10, 118, 65, 0, 1, 100, 0, 8); demoLock(s, 1, 5, 10, P_BCUT, 0.54f);
	demoHit(s, 1, 5, 14, 92, 63, 1, 1, 100, 0, 6); demoLock(s, 1, 5, 14, P_BCUT, 0.40f);
	for (int k = 0; k < 5; k++) { demoHit(s, 1, 6, EUC5[k], 76 + (k & 1) * 16, PA[k], 0, 1, 100, 0, 0); demoLock(s, 1, 6, EUC5[k], P_M2, 0.20f + 0.14f * (float)k); }
	demoHit(s, 1, 7, 0, 94, 60, 0, 1, 100, 0, 0); demoLock(s, 1, 7, 0, P_M3, 0.54f);
	demoHit(s, 1, 7, 10, 84, 65, 0, 1, 100, 0, 0); demoLock(s, 1, 7, 10, P_M3, 0.62f);
	// P3: GROOVE B (turnaround + bar-2 snare fill)
	demoHit(s, 2, 0, 0, 124, 0, 0, 1, 100, 0, 0); demoHit(s, 2, 0, 7, 98, 0, 0, 1, 100, 0, 0);
	demoHit(s, 2, 0, 10, 118, 0, 0, 1, 100, 0, 0); demoHit(s, 2, 0, 14, 86, 0, 0, 1, 101 + COND_2_2, 0, 0);
	demoHit(s, 2, 1, 4, 118, 0, 0, 1, 100, 0, 0); demoHit(s, 2, 1, 12, 122, 0, 0, 1, 100, 0, 0);
	demoHit(s, 2, 1, 14, 72, 0, 0, 1, 101 + COND_2_2, 0, 0); demoHit(s, 2, 1, 15, 96, 0, 0, 2, 101 + COND_2_2, 0, 0);
	demoHit(s, 2, 2, 12, 106, 0, 0, 1, 100, 0, 0);
	for (int i = 0; i < 16; i += 2) demoHit(s, 2, 3, i, (i % 4 == 0) ? 108 : 72, 0, 0, 1, 100, 0, 0);
	demoHit(s, 2, 3, 2, 84, 0, 0, 2, 101 + COND_2_2, 0, 0); demoHit(s, 2, 3, 6, 94, 0, 0, 3, 100, 0, 0);
	demoHit(s, 2, 4, 14, 94, 0, 0, 1, 100, 0, 0);
	demoHit(s, 2, 5, 0, 114, 60, 0, 1, 100, 0, 10); demoLock(s, 2, 5, 0, P_BCUT, 0.36f);
	demoHit(s, 2, 5, 7, 98, 63, 0, 1, 100, 0, 6); demoLock(s, 2, 5, 7, P_BCUT, 0.46f);
	demoHit(s, 2, 5, 10, 120, 55, 0, 1, 100, 0, 8); demoLock(s, 2, 5, 10, P_BCUT, 0.58f);
	demoHit(s, 2, 5, 14, 100, 58, 1, 1, 100, 0, 6); demoLock(s, 2, 5, 14, P_BCUT, 0.48f);
	for (int k = 0; k < 5; k++) { demoHit(s, 2, 6, EUC5[k], 80 + (k & 1) * 14, PB[k], 0, 1, 100, 0, 0); demoLock(s, 2, 6, EUC5[k], P_M5, 0.58f + 0.06f * (float)k); }
	demoHit(s, 2, 7, 0, 96, 60, 0, 1, 100, 0, 0); demoLock(s, 2, 7, 0, P_M3, 0.58f);
	demoHit(s, 2, 7, 10, 90, 67, 0, 1, 100, 0, 0); demoLock(s, 2, 7, 10, P_M3, 0.68f);
	// P4: ACID DROP
	demoHit(s, 3, 0, 0, 127, 0, 0, 1, 100, 0, 0); demoHit(s, 3, 0, 6, 94, 0, 0, 1, 100, 0, 0);
	demoHit(s, 3, 0, 10, 122, 0, 0, 1, 100, 0, 0); demoHit(s, 3, 0, 13, 88, 0, 0, 1, 100, 0, 0);
	demoHit(s, 3, 1, 4, 124, 0, 0, 1, 100, 0, 0); demoHit(s, 3, 1, 12, 126, 0, 0, 1, 100, 0, 0); demoHit(s, 3, 1, 15, 74, 0, 0, 1, 100, 8, 0);
	demoHit(s, 3, 2, 4, 88, 0, 0, 1, 100, 0, 0); demoHit(s, 3, 2, 12, 114, 0, 0, 1, 100, 0, 0);
	for (int i = 0; i < 16; i++) demoHit(s, 3, 3, i, (i % 4 == 0) ? 112 : (i % 2 == 0) ? 78 : 50, 0, 0, 1, 100, 0, 0);
	demoHit(s, 3, 3, 6, 102, 0, 0, 3, 100, 0, 0); demoHit(s, 3, 3, 14, 96, 0, 0, 2, 100, 0, 0);
	demoHit(s, 3, 4, 8, 82, 0, 0, 1, 100, 0, 0); demoHit(s, 3, 4, 14, 98, 0, 0, 1, 100, 0, 0);
	demoHit(s, 3, 5, 0, 124, 60, 0, 1, 100, 0, 6); demoLock(s, 3, 5, 0, P_BCUT, 0.44f);
	demoHit(s, 3, 5, 3, 108, 72, 1, 1, 100, 0, 4); demoLock(s, 3, 5, 3, P_BCUT, 0.72f);
	demoHit(s, 3, 5, 6, 102, 63, 0, 1, 100, 0, 6); demoLock(s, 3, 5, 6, P_BCUT, 0.56f);
	demoHit(s, 3, 5, 10, 126, 65, 0, 1, 100, 0, 6); demoLock(s, 3, 5, 10, P_BCUT, 0.78f);
	demoHit(s, 3, 5, 12, 112, 67, 1, 1, 100, 0, 4); demoLock(s, 3, 5, 12, P_BCUT, 0.68f);
	demoHit(s, 3, 5, 14, 118, 63, 1, 1, 100, 0, 6); demoLock(s, 3, 5, 14, P_BCUT, 0.60f);
	for (int k = 0; k < 5; k++) { demoHit(s, 3, 6, EUC5[k], 86 + (k & 1) * 14, PC[k], 0, 1, 100, 0, 0); demoLock(s, 3, 6, EUC5[k], P_M5, 0.74f); }
	demoHit(s, 3, 7, 0, 102, 60, 0, 1, 100, 0, 0); demoLock(s, 3, 7, 0, P_M3, 0.72f);
	demoHit(s, 3, 7, 6, 82, 63, 0, 1, 100, 0, 0); demoLock(s, 3, 7, 6, P_M3, 0.66f);
	demoHit(s, 3, 7, 10, 96, 65, 0, 1, 100, 0, 0); demoLock(s, 3, 7, 10, P_M3, 0.76f);
	// P5: DUB BREAKDOWN
	demoHit(s, 4, 0, 0, 110, 0, 0, 1, 100, 0, 0); demoLock(s, 4, 0, 0, P_FCUT, 0.42f);
	demoHit(s, 4, 2, 8, 116, 0, 0, 1, 100, 0, 0); demoLock(s, 4, 2, 8, P_SEND, 0.92f);
	demoHit(s, 4, 3, 0, 82, 0, 0, 1, 100, 0, 0); demoHit(s, 4, 3, 4, 62, 0, 0, 1, 100, 0, 0);
	demoHit(s, 4, 3, 8, 86, 0, 0, 1, 100, 0, 0); demoHit(s, 4, 3, 12, 70, 0, 0, 2, 100, 0, 0);
	demoHit(s, 4, 4, 14, 78, 0, 0, 1, 100, 0, 0);
	demoHit(s, 4, 5, 0, 104, 60, 0, 1, 100, 0, 16); demoLock(s, 4, 5, 0, P_BCUT, 0.24f);
	demoHit(s, 4, 5, 8, 94, 56, 0, 1, 100, 0, 12); demoLock(s, 4, 5, 8, P_BCUT, 0.28f);
	demoHit(s, 4, 6, 3, 88, 67, 0, 1, 100, 0, 0); demoLock(s, 4, 6, 3, P_SEND, 0.78f);
	demoHit(s, 4, 6, 9, 82, 70, 0, 1, 100, 0, 0); demoLock(s, 4, 6, 9, P_SEND, 0.82f);
	demoHit(s, 4, 6, 13, 76, 63, 0, 1, 100, 0, 0); demoLock(s, 4, 6, 13, P_M5, 0.50f);
	demoHit(s, 4, 7, 0, 96, 60, 0, 1, 100, 0, 0); demoLock(s, 4, 7, 0, P_M3, 0.48f); demoLock(s, 4, 7, 0, P_SEND, 0.85f);
	demoHit(s, 4, 7, 8, 92, 65, 0, 1, 100, 0, 0); demoLock(s, 4, 7, 8, P_M3, 0.64f); demoLock(s, 4, 7, 8, P_SEND, 0.88f);
	// P6: CLIMAX + TURNAROUND FILL
	demoHit(s, 5, 0, 0, 126, 0, 0, 1, 100, 0, 0); demoHit(s, 5, 0, 7, 100, 0, 0, 1, 100, 0, 0); demoHit(s, 5, 0, 10, 120, 0, 0, 1, 100, 0, 0);
	demoHit(s, 5, 1, 4, 120, 0, 0, 1, 100, 0, 0); demoHit(s, 5, 1, 12, 122, 0, 0, 1, 100, 0, 0);
	demoHit(s, 5, 1, 13, 76, 0, 0, 1, 101 + COND_2_2, 0, 0); demoHit(s, 5, 1, 14, 96, 0, 0, 2, 101 + COND_2_2, 0, 0);
	demoHit(s, 5, 1, 15, 120, 0, 0, 3, 101 + COND_2_2, 0, 0);
	demoHit(s, 5, 2, 12, 112, 0, 0, 1, 100, 0, 0);
	for (int i = 0; i < 16; i += 2) demoHit(s, 5, 3, i, (i % 4 == 0) ? 110 : 74, 0, 0, 1, 100, 0, 0);
	demoHit(s, 5, 3, 6, 98, 0, 0, 3, 100, 0, 0); demoHit(s, 5, 4, 10, 88, 0, 0, 1, 100, 0, 0);
	demoHit(s, 5, 5, 0, 118, 60, 0, 1, 100, 0, 8); demoLock(s, 5, 5, 0, P_BCUT, 0.48f);
	demoHit(s, 5, 5, 7, 106, 63, 0, 1, 100, 0, 6); demoLock(s, 5, 5, 7, P_BCUT, 0.56f);
	demoHit(s, 5, 5, 10, 122, 65, 0, 1, 100, 0, 6); demoLock(s, 5, 5, 10, P_BCUT, 0.64f);
	demoHit(s, 5, 5, 14, 114, 67, 1, 1, 100, 0, 4); demoLock(s, 5, 5, 14, P_BCUT, 0.72f);
	for (int k = 0; k < 5; k++) { demoHit(s, 5, 6, EUC5[k], 84 + (k & 1) * 14, PC[k], 0, 1, 100, 0, 0); demoLock(s, 5, 6, EUC5[k], P_M5, 0.68f); }
	demoHit(s, 5, 7, 0, 98, 60, 0, 1, 100, 0, 0); demoLock(s, 5, 7, 0, P_M3, 0.68f);
	demoHit(s, 5, 7, 10, 94, 67, 0, 1, 100, 0, 0); demoLock(s, 5, 7, 10, P_M3, 0.74f);
	// Song Mode arrangement: 7 sections x 2 bars = 14 bars
	static const u8 CP[7] = {0, 1, 2, 3, 4, 1, 5};
	s->chainN = 7; s->chainLoop = 1; s->songOn = 1; s->curPat = 0;
	for (int i = 0; i < 7; i++) { s->chainPat[i] = CP[i]; s->chainRep[i] = 1; }
}

static void patWiden6(Pattern* d, const Pattern6* o) {   // a MOL6 pattern: 32 steps without a note
	mm_set(d, 0, sizeof(*d));
	for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) {
		Step* b = &d->s[t][i]; b->vel = 100; b->ratchet = 1; b->chance = 100;
		if (i >= NSTEP7) continue;
		const Step6* a = &o->s[t][i];
		b->on = a->on; b->vel = a->vel; b->nudge = a->nudge; b->ratchet = a->ratchet; b->chance = a->chance; mm_cpy(b->lock, a->lock, sizeof(b->lock));
	}
}
static void patWiden7(Pattern* d, const Pattern7* o) {   // a MOL7 pattern: 32 steps, no gate
	mm_set(d, 0, sizeof(*d));
	for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) {
		Step* b = &d->s[t][i]; b->vel = 100; b->ratchet = 1; b->chance = 100;
		if (i >= NSTEP7) continue;
		const Step7* a = &o->s[t][i];
		b->on = a->on; b->vel = a->vel; b->nudge = a->nudge; b->ratchet = a->ratchet; b->chance = a->chance; mm_cpy(b->lock, a->lock, sizeof(b->lock)); b->note = a->note; b->slide = a->slide;
	}
}
static void seqFix(Song* s, const u8* dir) {   // a song from before MOL8: LEN was out of 32, RATE had 5 positions; the SEQ row
	static const int R5[5] = {9, 8, 7, 6, 5};   // 1/32 1/16T 1/16 1/8T 1/8
	for (int t = 0; t < NTRK; t++) {
		float* p = s->p[t]; int len = pstep(p[P_LEN], NSTEP7) + 1; p[P_LEN] = (float)(len - 1) / (float)(NSTEP - 1);
		p[P_RATE] = (float)R5[pstep(p[P_RATE], 5)] / (float)(NRATE - 1);
		seqRowDefault(p); if (dir) p[P_DIR] = (float)(dir[t] % 4) / (float)(NDIR_A - 1);   // MOLA scale: engSongFix brings it to MOLB
	}
}
static void tableFix(Song* s) {   // before MOL9 there were 8 tables
	for (int t = 0; t < NTRK; t++) s->p[t][P_TABLE] = (float)pstep(s->p[t][P_TABLE], NTAB8) / (float)(NTAB - 1);
}
static void patCopy(Pattern* d, const Pattern* o) { *d = *o; }
#define UPGRADE(o, NPX, W) do { Song* s = &gSong; mm_set(s, 0, sizeof(*s)); s->magic = SONG_MAGIC; mm_cpy(s->name, o.name, sizeof(o.name)); \
	for (int t = 0; t < NTRK; t++) { if (NPX <= NP5) drumRowDefault(s->p[t], t); else if (NPX <= NP6) { bassRowDefault(s->p[t]); seqRowDefault(s->p[t]); } else if (NPX <= NP7) seqRowDefault(s->p[t]); else p1RowDefault(s->p[t]); for (int k = 0; k < NPX; k++) s->p[t][k] = o.p[t][k]; } \
	mm_cpy(s->m, o.m, sizeof(o.m)); for (int q = 0; q < NPAT; q++) W(&s->pat[q], &o.pat[q]); s->curPat = o.curPat; s->mute = o.mute; \
	mm_cpy(s->x, o.x, sizeof(o.x)); mm_cpy(s->dtype, o.dtype, sizeof(o.dtype)); mm_cpy(s->locks, o.locks, sizeof(o.locks)); mm_cpy(s->nlocks, o.nlocks, sizeof(o.nlocks)); \
	s->xyTarget[0] = o.xyTarget[0]; s->xyTarget[1] = o.xyTarget[1]; s->tc = o.tc; s->tcStrength = o.tcStrength; } while (0)
// ---------------------------------------------------------------- USER wavetables
static void userTableLoad(int k) {   // the song's 8-bit table into gTables (never sampled: a sine)
	int any = 0; for (int f = 0; f < TFR && !any; f++) for (int i = 0; i < TLEN; i++) if (gSong.utab[k][f][i]) { any = 1; break; }
	for (int f = 0; f < TFR; f++) for (int i = 0; i < TLEN; i++) gTables[NTAB9 + k][f][i] = any ? (float)gSong.utab[k][f][i] / 127.f : mm_sin(2.f * PI * (float)i / TLEN);
	mipBuild(NTAB9 + k);
}
static void userFrame(int k, int f, const float* x) {   // one frame: no DC, peak 1, into the song (8-bit) and the table
	float m = 0, pk = 0; for (int i = 0; i < TLEN; i++) m += x[i]; m /= TLEN;
	for (int i = 0; i < TLEN; i++) { float a = fabsf_(x[i] - m); if (a > pk) pk = a; }
	float g = pk > 1e-5f ? 1.f / pk : 0;
	for (int i = 0; i < TLEN; i++) { float y = (x[i] - m) * g; int q = (int)(y * 127.f + (y >= 0 ? 0.5f : -0.5f)); gSong.utab[k][f][i] = (s8)(q > 127 ? 127 : q < -127 ? -127 : q); gTables[NTAB9 + k][f][i] = (float)gSong.utab[k][f][i] / 127.f; }
}
static int userFromPcm(int k, const short* pcm, int n, int sound) {
	if (k < 0 || k >= NUTAB || n < TLEN) return 0;
	float fr[TLEN]; int cyc = sound ? 0 : n % 2048 == 0 ? 2048 : n % TLEN == 0 ? TLEN : 0;
	for (int f = 0; f < TFR; f++) {
		if (cyc) {   // a wavetable file: whole cycles, 16 picked evenly, each resampled to 256
			int nc = n / cyc, c = nc > 1 ? f * (nc - 1) / (TFR - 1) : 0; const short* s = pcm + c * cyc;
			for (int i = 0; i < TLEN; i++) { float p = (float)i * (float)cyc / TLEN; int a = (int)p; float u = p - (float)a; int b = a + 1 < cyc ? a + 1 : 0; fr[i] = ((float)s[a] + ((float)s[b] - (float)s[a]) * u) * (1.f / 32768.f); }
		} else {   // any sound: 16 grains through it, each made loopable (its end crossfades into its start)
			int span = 2 * TLEN, st = n > span ? (int)((long)f * (n - span) / (TFR - 1)) : 0;
			for (int i = 0; i < TLEN; i++) { float w = (float)i / TLEN; int a = st + TLEN + i, b = st + i; if (a >= n) a = n - 1; if (b >= n) b = n - 1; fr[i] = ((float)pcm[a] * (1.f - w) + (float)pcm[b] * w) * (1.f / 32768.f); }
		}
		userFrame(k, f, fr);
	}
	mipBuild(NTAB9 + k);
	return 1;
}
int engUserTableFromPcm(int k, const short* pcm, int n) { return userFromPcm(k, pcm, n, 0); }
static unsigned rd16(const u8* p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static u32 rd32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static void wr16(u8* p, unsigned v) { p[0] = (u8)(v & 255); p[1] = (u8)((v >> 8) & 255); }
static void wr32(u8* p, u32 v) { p[0] = (u8)(v & 255); p[1] = (u8)((v >> 8) & 255); p[2] = (u8)((v >> 16) & 255); p[3] = (u8)((v >> 24) & 255); }
static int eq4(const u8* p, const char* s) { return p[0] == (u8)s[0] && p[1] == (u8)s[1] && p[2] == (u8)s[2] && p[3] == (u8)s[3]; }
static short gWavPcm[65536];
static float wavSample(const u8* p, unsigned fmt, unsigned bits) {
	if (fmt == 1 && bits == 16) {
		int s = (int)(short)rd16(p);
		return (float)s * (1.f / 32768.f);
	}
	if (fmt == 1 && bits == 24) {
		int s = (int)p[0] | ((int)p[1] << 8) | ((int)(s8)p[2] << 16);
		return (float)s * (1.f / 8388608.f);
	}
	if (fmt == 1 && bits == 8) return ((float)p[0] - 128.f) * (1.f / 128.f);
	if (fmt == 3 && bits == 32) {
		union { u32 u; float f; } u;
		u.u = rd32(p);
		if (!(u.f == u.f)) return 0.f;
		return clampf(u.f, -1.f, 1.f);
	}
	return 0.f;
}
int engUserTableFromWav(int k, const void* data, int len) {
	if (k < 0 || k >= NUTAB || !data || len < 44) return 0;
	const u8* b = (const u8*)data;
	if (!eq4(b, "RIFF") || !eq4(b + 8, "WAVE")) return 0;
	unsigned fmt = 0, ch = 0, bits = 0;
	const u8* pcm = 0; int pcmBytes = 0;
	int pos = 12;
	while (pos + 8 <= len) {
		u32 sz = rd32(b + pos + 4);
		int avail = len - (pos + 8);
		int csz = sz > (u32)avail ? avail : (int)sz;
		if (eq4(b + pos, "fmt ") && csz >= 16) {
			fmt = rd16(b + pos + 8);
			ch = rd16(b + pos + 10);
			bits = rd16(b + pos + 22);
		} else if (eq4(b + pos, "data")) {
			pcm = b + pos + 8;
			pcmBytes = csz;
		}
		int step = 8 + csz + (csz & 1);
		if (step <= 8 || pos > len - step) break;
		pos += step;
	}
	if (!pcm || pcmBytes <= 0 || ch < 1 || ch > 8) return 0;
	if (!((fmt == 1 && (bits == 8 || bits == 16 || bits == 24)) || (fmt == 3 && bits == 32))) return 0;
	int bps = (int)(bits / 8), frameBytes = bps * (int)ch;
	if (frameBytes <= 0) return 0;
	int n = pcmBytes / frameBytes;
	if (n > 65536) n = 65536;
	if (n < TLEN) return 0;
	int mixCh = ch > 2 ? 2 : (int)ch;
	for (int i = 0; i < n; i++) {
		const u8* fr = pcm + i * frameBytes;
		float v = wavSample(fr, fmt, bits);
		if (mixCh == 2) v = (v + wavSample(fr + bps, fmt, bits)) * 0.5f;
		float q = v * 32767.f;
		gWavPcm[i] = (short)(q > 32767.f ? 32767 : q < -32768.f ? -32768 : q);
	}
	return userFromPcm(k, gWavPcm, n, 0);
}
int engResampleUserTable(int k) {
	if (k < 0 || k >= NUTAB) return 0;
	int n = 32768;
	if (n > SNIPMAX) n = SNIPMAX;
	int start = gSnipW - n;
	if (start < 0) start += SNIPMAX;
	int pk = 0;
	for (int i = 0; i < n; i++) {
		int idx = start + i;
		if (idx >= SNIPMAX) idx -= SNIPMAX;
		int m = (((int)gSnipL[idx] + (int)gSnipR[idx]) / 2) * 4;
		if (m > 32767) m = 32767;
		if (m < -32768) m = -32768;
		int a = m < 0 ? -m : m;
		if (a > pk) pk = a;
		gWavPcm[i] = (short)m;
	}
	if (pk < 16) return 0;   // silent buffer
	return userFromPcm(k, gWavPcm, n, 1);
}
int engExportWav(int bars, int soloTrk, int (*writeFn)(const void*, int, void*), void* ctx) {
	if (!writeFn || bars < 1 || bars > 8) return 0;
	int wasPlay = gPlaying, wasSnip = gSnipOn, wasSongOn = gSong.songOn, wasPat = gSong.curPat;
	u8 wasSolo = gSolo, wasClick = gSong.opt[OPT_CLICK], wasCount = gSong.opt[OPT_COUNT], wasPunch = gPunchMask, wasPunchL = gPunchLatch;
	float wasStut = gStutLen, wasVari = gVari;
	double wasPos = gPos16, wasDone = gDoneTo;
	float bpm = engBpm();
	int totalFrames = (int)((double)bars * 4.0 * 60.0 * (double)SR / (double)bpm + 0.5);
	if (totalFrames < CHUNK) totalFrames = CHUNK;
	u32 sr = (u32)(SR + 0.5f);
	u32 dataBytes = (u32)totalFrames * 4u;
	u8 hdr[44];
	hdr[0] = 'R'; hdr[1] = 'I'; hdr[2] = 'F'; hdr[3] = 'F'; wr32(hdr + 4, 36u + dataBytes);
	hdr[8] = 'W'; hdr[9] = 'A'; hdr[10] = 'V'; hdr[11] = 'E';
	hdr[12] = 'f'; hdr[13] = 'm'; hdr[14] = 't'; hdr[15] = ' '; wr32(hdr + 16, 16u);
	wr16(hdr + 20, 1u); wr16(hdr + 22, 2u); wr32(hdr + 24, sr); wr32(hdr + 28, sr * 4u); wr16(hdr + 32, 4u); wr16(hdr + 34, 16u);
	hdr[36] = 'd'; hdr[37] = 'a'; hdr[38] = 't'; hdr[39] = 'a'; wr32(hdr + 40, dataBytes);
	int ok = writeFn(hdr, 44, ctx);
	gSong.opt[OPT_CLICK] = 0; gSong.opt[OPT_COUNT] = 0; gSong.songOn = 0;
	gSnipOn = 0; gPunchMask = 0; gPunchLatch = 0; gStutLen = 0; gVari = 1.f;
	gSolo = (soloTrk >= 0 && soloTrk < NTRK) ? (u8)(1 << soloTrk) : 0;
	mm_set(gV, 0, sizeof(gV));
	engTransport(1);
	short pcm[CHUNK * 2];
	int left = totalFrames;
	while (ok && left > 0) {
		int k = left < CHUNK ? left : CHUNK;
		engRender(pcm, k);
		ok = writeFn(pcm, k * 4, ctx);
		left -= k;
	}
	engTransport(0);
	gSong.opt[OPT_CLICK] = wasClick; gSong.opt[OPT_COUNT] = wasCount;
	gSong.songOn = wasSongOn; gSong.curPat = wasPat;
	gSolo = wasSolo; gSnipOn = wasSnip; gPunchMask = wasPunch; gPunchLatch = wasPunchL; gStutLen = wasStut; gVari = wasVari;
	if (wasPlay) { gPos16 = wasPos; gDoneTo = wasDone; gPlaying = 1; }
	return ok;
}
void engSampleTable(int k) { if (k >= 0 && k < NUTAB) { gRecPending = 0; gRecDone = 0; gRecTab = k; __sync_synchronize(); gRecN = 0; } }
int engSampleState(void) {
	if (gRecPending) {
		gRecPending = 0;
		__sync_synchronize();
		userFromPcm(gRecTab, gRecBuf, RECN, 1);   // build user table + FFT mipmaps on UI thread (never on audio thread)
		return 100;
	}
	if (gRecDone) { gRecDone = 0; return 100; }
	return gRecN < 0 ? -1 : gRecN * 100 / RECN;
}
void engInit(float sampleRate) {
	SR = sampleRate;
	gClrK = 1.f - sexp(-(float)CTRL / (0.0015f * SR));
	for (int i = 0; i <= SINN; i++) gSin[i] = mm_sin(2.f * PI * (float)i / SINN);
	genTables(); fxInit();
	mm_set(gV, 0, sizeof(gV));
	engSongFix();
	engClipInit();
}
int engSongValid(const void* buf, int len) {   // a save engSongFix can bring up to date (older ones are shorter)
	if (len < 4) return 0;
	u32 m = *(const u32*)buf;
	return ((m == SONG_MAGIC || m == SONG_MAGIC_MOLC || m == SONG_MAGIC_MOLB || m == SONG_MAGIC_MOLA) && len >= SONG_SIZE_MOLA) || (m == SONG_MAGIC_MOL9 && len >= SONG_SIZE_MOL9) || (m == SONG_MAGIC_MOL8 && len >= SONG_SIZE_MOL8) || (m == SONG_MAGIC_MOL7 && len >= SONG_SIZE_MOL7)
		|| (m == SONG_MAGIC_MOL6 && len >= SONG_SIZE_MOL6A) || ((m == SONG_MAGIC_OLD || m == SONG_MAGIC_MOL3) && len >= SONG_SIZE_MOL3) || (m == SONG_MAGIC_MOL4 && len >= SONG_SIZE_MOL4) || (m == SONG_MAGIC_MOL5 && len >= SONG_SIZE_MOL5);
}
static inline int bad01(float x) {
	union { float f; u32 u; } v; v.f = x;
	if ((v.u & 0x7F800000u) == 0x7F800000u) return 1;   // NaN or Inf (safe even under -ffast-math)
	return x < 0.f || x > 1.f;
}
static void molcTailOff(Song* s) { s->fxDuck = 0; s->caExcl = 0; s->autoFill = 0; s->smoothMask = 0; mm_set(s->groove, 0, sizeof(s->groove)); s->brainMask = 0; mm_set(s->brainRoot, 0, sizeof(s->brainRoot)); }
static void moldTailOff(Song* s) {
	mm_set(s->arpMode, 0, sizeof(s->arpMode));
	mm_set(s->arpRate, 0, sizeof(s->arpRate));
	mm_set(s->arpSpan, 0, sizeof(s->arpSpan));
	mm_set(s->eucPulses, 0, sizeof(s->eucPulses));
	mm_set(s->eucRot, 0, sizeof(s->eucRot));
	s->sceneMask = 0;
	mm_set(s->punchLane, 0, sizeof(s->punchLane));
	mm_set(s->sceneP, 0, sizeof(s->sceneP));
	mm_set(s->sceneFx, 0, sizeof(s->sceneFx));
	mm_set(s->sceneM, 0, sizeof(s->sceneM));
	mm_set(s->sceneDrv, 0, sizeof(s->sceneDrv));
}
static void legacyP(float* p) {   // one track's knobs from before MOLB: DIR gained PP2 (after PING), N.TYPE gained CLK8 (at the end)
	static const int DMAP[NDIR_A] = {DIR_FWD, DIR_REV, DIR_PING, DIR_RND, DIR_STUT};
	p[P_DIR] = (float)DMAP[pstep(p[P_DIR], NDIR_A)] / (float)(NDIR - 1);
	p[P_NTYPE] = (float)pstep(p[P_NTYPE], NNTYPE_A) / (float)(NNTYPE - 1);
}
static void legacyLock(Lock* L) {   // a lock on N.TYPE from before MOLB (DIR can't be locked)
	if (L->par == P_NTYPE) L->val = (u8)((float)pstep((float)L->val / 255.f, NNTYPE_A) / (float)(NNTYPE - 1) * 255.f + 0.5f);
}
void engSongFix(void) {   // a song just loaded: bring an older one up to date, fill in what's missing
	u32 m0 = gSong.magic;
	if (m0 == SONG_MAGIC_MOLA) { gSong.magic = SONG_MAGIC; gSong.mDrive = 0; gSong.mBlend = 0; mm_set(gSong.patReset, 0, sizeof(gSong.patReset)); molcTailOff(&gSong); moldTailOff(&gSong); }   // MOLA: MOLB/MOLC/MOLD tails start off
	if (m0 == SONG_MAGIC_MOLB) {   // MOLB: MOLC/MOLD tails start off; DIR keeps its place (3 orders added at the end)
		gSong.magic = SONG_MAGIC; molcTailOff(&gSong); moldTailOff(&gSong);
		for (int t = 0; t < NTRK; t++) gSong.p[t][P_DIR] = (float)pstep(gSong.p[t][P_DIR], NDIR_B) / (float)(NDIR - 1);
	}
	if (m0 == SONG_MAGIC_MOLC) { gSong.magic = SONG_MAGIC; moldTailOff(&gSong); }   // MOLC: the MOLD tail starts off
	if (gSong.magic == SONG_MAGIC_OLD || gSong.magic == SONG_MAGIC_MOL3 || gSong.magic == SONG_MAGIC_MOL4 || gSong.magic == SONG_MAGIC_MOL5) {
		static Song5 o; mm_cpy(&o, &gSong, sizeof(o));   // the old layout (four rows of knobs), brought up to MOL5, then widened
		if (o.magic == SONG_MAGIC_OLD) {   // MOL2: N.MODE had 5 positions (LP BP HP GB GB7); now 7
			for (int t = 0; t < NTRK; t++) o.p[t][P_NMODE] = (float)pstep(o.p[t][P_NMODE], 5) / 6.f;
			o.magic = SONG_MAGIC_MOL3;
		}
		if (o.magic == SONG_MAGIC_MOL3) { colorDefault(o.x, o.dtype); o.magic = SONG_MAGIC_MOL4; }   // MOL3: no COLOR page yet
		if (o.magic == SONG_MAGIC_MOL4) {   // MOL4: no lock pool or XY targets yet
			mm_set(o.locks, 0, sizeof(o.locks)); mm_set(o.nlocks, 0, sizeof(o.nlocks));
			o.xyTarget[0] = XYT_POS; o.xyTarget[1] = XYT_TUNE; o.tc = TC_16; o.tcStrength = 100;
		}
		UPGRADE(o, NP5, patWiden6); seqFix(&gSong, 0); tableFix(&gSong);   // > MOL8: the DRUM and 303 rows off, no notes
	} else if (gSong.magic == SONG_MAGIC_MOL6) {
		static Song6 o; mm_cpy(&o, &gSong, sizeof(o));
		UPGRADE(o, NP6, patWiden6); seqFix(&gSong, 0); tableFix(&gSong); mm_cpy(gSong.opt, o.opt, sizeof(o.opt));   // > MOL8: the 303 row off, no notes
	} else if (gSong.magic == SONG_MAGIC_MOL7) {
		static Song7 o; mm_cpy(&o, &gSong, sizeof(o));
		UPGRADE(o, NP7, patWiden7); seqFix(&gSong, o.dir); tableFix(&gSong); mm_cpy(gSong.opt, o.opt, sizeof(o.opt));   // > MOL8: 128 steps, the SEQ row
		mm_cpy(gSong.chainPat, o.chainPat, sizeof(o.chainPat)); mm_cpy(gSong.chainRep, o.chainRep, sizeof(o.chainRep)); gSong.chainN = o.chainN; gSong.chainLoop = o.chainLoop; gSong.songOn = o.songOn;
	} else if (gSong.magic == SONG_MAGIC_MOL9) {
		static Song9 o; mm_cpy(&o, &gSong, sizeof(o));
		UPGRADE(o, NP9, patCopy); mm_cpy(gSong.opt, o.opt, sizeof(o.opt));   // > MOLA: no structures, the mod envelope's 10 destinations spread over 26
		for (int t = 0; t < NTRK; t++) { float* q = gSong.p[t]; q[P_MDEST] = (float)pstep(o.p[t][P_MDEST], NMDEST9) / (float)(NMDEST - 1);
			q[P_TABLE] = (float)pstep(q[P_TABLE], NTAB9) / (float)(NTAB - 1); q[P_O2TAB] = (float)pstep(q[P_O2TAB], NTAB9) / (float)(NTAB - 1); q[P_FTYPE] = (float)pstep(q[P_FTYPE], NFTYPE9) / (float)(NFTYPE - 1); }
		for (int pt = 0; pt < NPAT; pt++) for (int k = 0; k < gSong.nlocks[pt] && k < NLOCK; k++) { Lock* L = &gSong.locks[pt][k]; int n0 = 0, n1 = 0;   // locks on those knobs too
			if (L->par == P_TABLE || L->par == P_O2TAB) { n0 = NTAB9; n1 = NTAB; } else if (L->par == P_FTYPE) { n0 = NFTYPE9; n1 = NFTYPE; } else if (L->par == P_MDEST) { n0 = NMDEST9; n1 = NMDEST; }
			if (n0) L->val = (u8)((float)pstep((float)L->val / 255.f, n0) / (float)(n1 - 1) * 255.f + 0.5f); }
		mm_cpy(gSong.chainPat, o.chainPat, sizeof(o.chainPat)); mm_cpy(gSong.chainRep, o.chainRep, sizeof(o.chainRep)); gSong.chainN = o.chainN; gSong.chainLoop = o.chainLoop; gSong.songOn = o.songOn;
		gSong.fxSet = o.fxSet; mm_cpy(gSong.fx, o.fx, sizeof(o.fx)); mm_cpy(gSong.title, o.title, sizeof(o.title)); gSong.slot = o.slot;
	} else if (gSong.magic == SONG_MAGIC_MOL8) {
		static Song8 o; mm_cpy(&o, &gSong, sizeof(o));
		UPGRADE(o, NP8, patCopy); tableFix(&gSong); mm_cpy(gSong.opt, o.opt, sizeof(o.opt));   // > MOL9: OSC 2, the filter and mod envelope off
		mm_cpy(gSong.chainPat, o.chainPat, sizeof(o.chainPat)); mm_cpy(gSong.chainRep, o.chainRep, sizeof(o.chainRep)); gSong.chainN = o.chainN; gSong.chainLoop = o.chainLoop; gSong.songOn = o.songOn;
	}
	if (gSong.magic == SONG_MAGIC && !gSong.opt[OPT_SET]) optDefault(&gSong);
	if (gSong.magic == SONG_MAGIC && !gSong.fxSet) fxDefault(&gSong);   // the effects: not set yet
	gSong.title[sizeof(gSong.title) - 1] = 0; if (gSong.slot > NSESS) gSong.slot = 0;
	if (gSong.opt[OPT_OCT] < 3 || gSong.opt[OPT_OCT] > 7) gSong.opt[OPT_OCT] = 5;   // the pads' octave (a MOL6 song had none)
	if (gSong.opt[OPT_SCALE] >= NSCALE) gSong.opt[OPT_SCALE] = 0;
	if (gSong.tc >= NTC || (gSong.tc == 0 && gSong.tcStrength == 0)) { gSong.tc = TC_16; gSong.tcStrength = 100;   // a MOL5 save from before TC
	}
	if (m0 != SONG_MAGIC && m0 != SONG_MAGIC_MOLC && m0 != SONG_MAGIC_MOLB && gSong.magic == SONG_MAGIC) {   // converted from MOLA or older: DIR and N.TYPE to their new positions
		for (int t = 0; t < NTRK; t++) legacyP(gSong.p[t]);
		for (int pt = 0; pt < NPAT; pt++) for (int k = 0; k < gSong.nlocks[pt] && k < NLOCK; k++) legacyLock(&gSong.locks[pt][k]);
	}
	if (gSong.magic != SONG_MAGIC) engSongDefault(&gSong);
	if (bad01(gSong.mDrive)) gSong.mDrive = 0;   // a damaged file (or NaN, checked via IEEE-754 bits)
	if (bad01(gSong.mBlend)) gSong.mBlend = 0;
	for (int pt = 0; pt < NPAT; pt++) { if (gSong.patReset[pt] > 4) gSong.patReset[pt] = 0; if (gSong.brainRoot[pt] < -12 || gSong.brainRoot[pt] > 12) gSong.brainRoot[pt] = 0; }
	if (bad01(gSong.fxDuck)) gSong.fxDuck = 0;
	if (gSong.autoFill > 4) gSong.autoFill = 0;
	for (int t = 0; t < NTRK; t++) {
		if (gSong.groove[t] >= NGROOVE) gSong.groove[t] = 0;
		if (gSong.arpMode[t] >= NARP) gSong.arpMode[t] = 0;
		if (gSong.arpRate[t] >= NARPR) gSong.arpRate[t] = 0;
		if (gSong.arpSpan[t] >= NARPS) gSong.arpSpan[t] = 0;
		if (gSong.eucPulses[t] > NSTEP) gSong.eucPulses[t] = 0;
		if (gSong.eucRot[t] >= NSTEP) gSong.eucRot[t] = 0;
	}
	gSong.sceneMask &= 3;
	for (int s = 0; s < 2; s++) {
		for (int t = 0; t < NTRK; t++) for (int p = 0; p < NP; p++) if (bad01(gSong.sceneP[s][t][p])) gSong.sceneP[s][t][p] = gSong.p[t][p];
		for (int k = 0; k < NFX; k++) if (bad01(gSong.sceneFx[s][k])) gSong.sceneFx[s][k] = gSong.fx[k];
		for (int k = 0; k < NM; k++) if (bad01(gSong.sceneM[s][k])) gSong.sceneM[s][k] = gSong.m[k];
		for (int k = 0; k < 3; k++) if (bad01(gSong.sceneDrv[s][k])) gSong.sceneDrv[s][k] = 0.f;
	}
	// Reset live performance overlays so loading a session/demo/new song never leaks stale morph or latched FX
	gSceneOn = 0; gSceneMorph = 0.f; gScMorphSm = 0.f;
	gPunchMask = 0; gPunchLatch = 0; gPunchActive = 0;
	for (int t = 0; t < NTRK; t++) {
		if (gSong.p[t][P_TRINIT] < 0.5f) { gSong.p[t][P_TRANSP] = 0.5f; gSong.p[t][P_TRINIT] = 1.f; }
		if (gSong.p[t][P_MDEST2] < 0.01f && gSong.p[t][P_MAMT2] < 0.001f) gSong.p[t][P_MAMT2] = 0.5f;
	}
	for (int pt = 0; pt < NPAT; pt++) {   // a damaged file: drop any lock that points outside the song
		const Lock* L = gSong.locks[pt]; int n = gSong.nlocks[pt] < NLOCK ? gSong.nlocks[pt] : NLOCK, k = 0;
		for (int i = 0; i < n; i++) if (L[i].trk < NTRK && L[i].step < NSTEP && L[i].par < NP) gSong.locks[pt][k++] = L[i];
		gSong.nlocks[pt] = (u8)k;
	}
	for (int t = 0; t < NTRK; t++) {
		if (gSong.p[t][P_EXINIT] < 0.5f) {
			gSong.p[t][P_SCDUCK] = 1.f;
			gSong.p[t][P_PATVOL] = 0.75f;
			gSong.p[t][P_EXINIT] = 1.f;
		}
	}
	for (int k = 0; k < NUTAB; k++) userTableLoad(k);
}

// ---------------------------------------------------------------- SD Library: Patches (tagged), Kits, Patterns, EFX Chains
const char* PTAG_NAMES[NPTAG] = {"KICK", "SNARE", "CLAP", "HAT", "BASS", "PERC", "SYNTH", "FX"};
const char* PTAG_SHORT[NPTAG] = {"KCK", "SNR", "CLP", "HAT", "BAS", "PRC", "SYN", "FX"};
const char* LIB_NAMES[NLIB]   = {"PATCH", "KIT", "PAT", "EFX"};
static const u32 LIB_MAGIC[NLIB] = {0x50544348u, 0x4B495431u, 0x50415431u, 0x45465831u};

typedef struct {
	u32  magic;
	u8   ver, tag, flags, pad;
	char name[16];
} LibHdr;

typedef struct {
	LibHdr h;
	char   trkName[8];
	float  p[NP];
	float  dtype;
} LibPatch;

typedef struct {
	LibHdr h;
	char   trkName[NTRK][8];
	float  p[NTRK][NP];
	float  dtype[NTRK];
} LibKit;

typedef struct {
	LibHdr  h;
	u8      patMute, nlocks, pad[2];
	float   patVol;
	float   seqP[NTRK][11];
	Pattern pat;
	Lock    locks[NLOCK];
} LibPat;

typedef struct {
	LibHdr h;
	u8     efxRt, rvlc, rvMute, varip;
	float  fx[NFX];
	float  x[NX];
	float  mFx[5];
	float  send[NTRK];
	float  bus[NTRK];
	float  sck[NTRK];
	float  scduck[NTRK];
	float  dtype[NTRK];
} LibEfx;

static const int LIB_SEQ_PARS[11] = {
	P_LEN, P_RATE, P_DIR, P_RNDSTP, P_TSWING, P_DICE, P_GATE, P_DRIFT, P_QTIZE, P_TRANSP, P_TRINIT
};

static int libIsSeqOrPatPar(int p) {
	if (p == P_LEN || p == P_RATE || p == P_PATVOL || p == P_EXINIT) return 1;
	if (p >= P_DIR && p <= P_TRANSP) return 1;
	if (p == P_TRINIT) return 1;
	return 0;
}

static void libInitHdr(LibHdr* h, int kind, const char* name, int tag) {
	mm_set(h, 0, sizeof(*h));
	h->magic = LIB_MAGIC[kind];
	h->ver = 3;   // 3 = MOLC knob positions (DIR has 9); 2 = MOLB (N.TYPE has CLK8); 1 and 2 still load
	h->tag = (u8)(kind == LIB_PATCH && tag >= 0 && tag < NPTAG ? tag : 0);
	if (name && name[0]) mm_str(h->name, 16, name, 0, 0);
}

int engLibPeek(int kind, const void* buf, int len, char* name16, int* tagOut) {
	if (kind < 0 || kind >= NLIB || !buf || len < (int)sizeof(LibHdr)) return 0;
	LibHdr h;
	mm_cpy(&h, buf, sizeof(h));
	if (h.magic != LIB_MAGIC[kind] || h.ver < 1 || h.ver > 3) return 0;
	h.name[15] = 0;
	if (name16) mm_str(name16, 16, h.name, 0, 0);
	if (tagOut) *tagOut = h.tag < NPTAG ? (int)h.tag : 0;
	return 1;
}

int engLibPack(int kind, int idx, const char* name, int tag, void* buf, int max) {
	if (kind < 0 || kind >= NLIB || !buf) return 0;
	if (kind == LIB_PATCH) {
		if (idx < 0 || idx >= NTRK || max < (int)sizeof(LibPatch)) return 0;
		LibPatch d;
		mm_set(&d, 0, sizeof(d));
		libInitHdr(&d.h, kind, name && name[0] ? name : gSong.name[idx], tag);
		mm_cpy(d.trkName, gSong.name[idx], 8);
		d.trkName[7] = 0;
		mm_cpy(d.p, gSong.p[idx], sizeof(d.p));
		d.dtype = gSong.dtype[idx];
		mm_cpy(buf, &d, sizeof(d));
		return (int)sizeof(d);
	}
	if (kind == LIB_KIT) {
		if (max < (int)sizeof(LibKit)) return 0;
		static LibKit d;
		mm_set(&d, 0, sizeof(d));
		libInitHdr(&d.h, kind, name && name[0] ? name : "KIT", 0);
		mm_cpy(d.trkName, gSong.name, sizeof(d.trkName));
		mm_cpy(d.p, gSong.p, sizeof(d.p));
		mm_cpy(d.dtype, gSong.dtype, sizeof(d.dtype));
		mm_cpy(buf, &d, sizeof(d));
		return (int)sizeof(d);
	}
	if (kind == LIB_PAT) {
		if (idx < 0 || idx >= NPAT || max < (int)sizeof(LibPat)) return 0;
		static LibPat d;
		mm_set(&d, 0, sizeof(d));
		libInitHdr(&d.h, kind, name && name[0] ? name : "PATTERN", 0);
		d.patMute = gSong.patMute[idx];
		d.nlocks = gSong.nlocks[idx] <= NLOCK ? gSong.nlocks[idx] : NLOCK;
		d.patVol = gSong.p[idx][P_EXINIT] > 0.5f ? gSong.p[idx][P_PATVOL] : 0.75f;
		for (int t = 0; t < NTRK; t++) {
			for (int k = 0; k < 11; k++) d.seqP[t][k] = gSong.p[t][LIB_SEQ_PARS[k]];
		}
		mm_cpy(&d.pat, &gSong.pat[idx], sizeof(Pattern));
		mm_cpy(d.locks, gSong.locks[idx], sizeof(d.locks));
		mm_cpy(buf, &d, sizeof(d));
		return (int)sizeof(d);
	}
	if (kind == LIB_EFX) {
		if (max < (int)sizeof(LibEfx)) return 0;
		LibEfx d;
		mm_set(&d, 0, sizeof(d));
		libInitHdr(&d.h, kind, name && name[0] ? name : "EFX CHAIN", 0);
		d.efxRt = gSong.opt[OPT_EFXRT];
		d.rvlc = gSong.opt[OPT_RVLC];
		d.rvMute = (u8)((gSong.opt[OPT_MUTE] >> 1) & 1u);
		d.varip = (u8)(gSong.opt[OPT_VARIP] & 1u);
		mm_cpy(d.fx, gSong.fx, sizeof(d.fx));
		mm_cpy(d.x, gSong.x, sizeof(d.x));
		d.mFx[0] = gSong.m[M_DLY];
		d.mFx[1] = gSong.m[M_DTIME];
		d.mFx[2] = gSong.m[M_DFB];
		d.mFx[3] = gSong.m[M_VERB];
		d.mFx[4] = gSong.m[M_VSIZE];
		for (int t = 0; t < NTRK; t++) {
			d.send[t] = gSong.p[t][P_SEND];
			d.bus[t] = gSong.p[t][P_BUS];
			d.sck[t] = gSong.p[t][P_SCK];
			d.scduck[t] = gSong.p[t][P_EXINIT] > 0.5f ? gSong.p[t][P_SCDUCK] : 1.f;
			d.dtype[t] = gSong.dtype[t];
		}
		mm_cpy(buf, &d, sizeof(d));
		return (int)sizeof(d);
	}
	return 0;
}

int engLibApply(int kind, int idx, const void* buf, int len) {
	if (kind < 0 || kind >= NLIB || !buf) return 0;
	if (kind == LIB_PATCH) {
		if (idx < 0 || idx >= NTRK || len < (int)sizeof(LibPatch)) return 0;
		LibPatch d;
		mm_cpy(&d, buf, sizeof(d));
		if (d.h.magic != LIB_MAGIC[LIB_PATCH] || d.h.ver < 1 || d.h.ver > 3) return 0;
		for (int p = 0; p < NP; p++) {
			if (!libIsSeqOrPatPar(p)) gSong.p[idx][p] = clampf(d.p[p], 0.f, 1.f);
		}
		if (d.h.ver < 2) gSong.p[idx][P_NTYPE] = (float)pstep(gSong.p[idx][P_NTYPE], NNTYPE_A) / (float)(NNTYPE - 1);   // a MOLA-era patch
		gSong.dtype[idx] = clampf(d.dtype, 0.f, 1.f);
		d.trkName[7] = 0;
		if (d.trkName[0]) mm_str(gSong.name[idx], 8, d.trkName, 0, 0);
		__sync_synchronize();
		return 1;
	}
	if (kind == LIB_KIT) {
		if (len < (int)sizeof(LibKit)) return 0;
		static LibKit d;
		mm_cpy(&d, buf, sizeof(d));
		if (d.h.magic != LIB_MAGIC[LIB_KIT] || d.h.ver < 1 || d.h.ver > 3) return 0;
		for (int t = 0; t < NTRK; t++) {
			for (int p = 0; p < NP; p++) {
				if (!libIsSeqOrPatPar(p)) gSong.p[t][p] = clampf(d.p[t][p], 0.f, 1.f);
			}
			if (d.h.ver < 2) gSong.p[t][P_NTYPE] = (float)pstep(gSong.p[t][P_NTYPE], NNTYPE_A) / (float)(NNTYPE - 1);
			gSong.dtype[t] = clampf(d.dtype[t], 0.f, 1.f);
			d.trkName[t][7] = 0;
			if (d.trkName[t][0]) mm_str(gSong.name[t], 8, d.trkName[t], 0, 0);
		}
		__sync_synchronize();
		return 1;
	}
	if (kind == LIB_PAT) {
		if (idx < 0 || idx >= NPAT || len < (int)sizeof(LibPat)) return 0;
		static LibPat d;
		mm_cpy(&d, buf, sizeof(d));
		if (d.h.magic != LIB_MAGIC[LIB_PAT] || d.h.ver < 1 || d.h.ver > 3) return 0;
		mm_cpy(&gSong.pat[idx], &d.pat, sizeof(Pattern));
		gSong.patMute[idx] = d.patMute;
		engSetPatVol(idx, d.patVol);
		for (int t = 0; t < NTRK; t++) {
			for (int k = 0; k < 11; k++) gSong.p[t][LIB_SEQ_PARS[k]] = clampf(d.seqP[t][k], 0.f, 1.f);
			if (d.h.ver < 2) { static const int DM[NDIR_A] = {DIR_FWD, DIR_REV, DIR_PING, DIR_RND, DIR_STUT}; gSong.p[t][P_DIR] = (float)DM[pstep(gSong.p[t][P_DIR], NDIR_A)] / (float)(NDIR - 1); }   // a MOLA-era pattern
			else if (d.h.ver == 2) gSong.p[t][P_DIR] = (float)pstep(gSong.p[t][P_DIR], NDIR_B) / (float)(NDIR - 1);   // a MOLB-era pattern
			if (gSong.p[t][P_TRINIT] < 0.5f) {
				gSong.p[t][P_TRANSP] = 0.5f;
				gSong.p[t][P_TRINIT] = 1.f;
			}
		}
		int n = d.nlocks < NLOCK ? d.nlocks : NLOCK;
		int k = 0;
		for (int i = 0; i < n; i++) {
			if (d.locks[i].trk < NTRK && d.locks[i].step < NSTEP && d.locks[i].par < NP) {
				gSong.locks[idx][k] = d.locks[i];
				if (d.h.ver < 2) legacyLock(&gSong.locks[idx][k]);
				k++;
			}
		}
		gSong.nlocks[idx] = (u8)k;
		__sync_synchronize();
		return 1;
	}
	if (kind == LIB_EFX) {
		if (len < (int)sizeof(LibEfx)) return 0;
		LibEfx d;
		mm_cpy(&d, buf, sizeof(d));
		if (d.h.magic != LIB_MAGIC[LIB_EFX] || d.h.ver < 1 || d.h.ver > 3) return 0;
		for (int i = 0; i < NFX; i++) gSong.fx[i] = clampf(d.fx[i], 0.f, 1.f);
		for (int i = 0; i < NX; i++) gSong.x[i] = clampf(d.x[i], 0.f, 1.f);
		gSong.fxSet = 1;
		gSong.m[M_DLY] = clampf(d.mFx[0], 0.f, 1.f);
		gSong.m[M_DTIME] = clampf(d.mFx[1], 0.f, 1.f);
		gSong.m[M_DFB] = clampf(d.mFx[2], 0.f, 1.f);
		gSong.m[M_VERB] = clampf(d.mFx[3], 0.f, 1.f);
		gSong.m[M_VSIZE] = clampf(d.mFx[4], 0.f, 1.f);
		gSong.opt[OPT_EFXRT] = (u8)(d.efxRt % NEFXRT);
		gSong.opt[OPT_RVLC] = d.rvlc <= 100 ? d.rvlc : 100;
		if (d.rvMute & 1u) gSong.opt[OPT_MUTE] |= 2u;
		else gSong.opt[OPT_MUTE] &= (u8)~2u;
		gSong.opt[OPT_VARIP] = (u8)((gSong.opt[OPT_VARIP] & ~1u) | (d.varip & 1u));   // (bits 1..2: TUNE.Q stays)
		for (int t = 0; t < NTRK; t++) {
			gSong.p[t][P_SEND] = clampf(d.send[t], 0.f, 1.f);
			gSong.p[t][P_BUS] = clampf(d.bus[t], 0.f, 1.f);
			gSong.p[t][P_SCK] = clampf(d.sck[t], 0.f, 1.f);
			if (gSong.p[t][P_EXINIT] < 0.5f) {
				gSong.p[t][P_PATVOL] = 0.75f;
				gSong.p[t][P_EXINIT] = 1.f;
			}
			gSong.p[t][P_SCDUCK] = clampf(d.scduck[t], 0.f, 1.f);
			gSong.dtype[t] = clampf(d.dtype[t], 0.f, 1.f);
		}
		__sync_synchronize();
		return 1;
	}
	return 0;
}
