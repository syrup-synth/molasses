// ---------------------------------------------------------------- SND: Sound Structures (included by engine.c)
// CyDrums builds every sound from one of its structures: a fixed routing of its oscillators, noise and envelopes
// for a family of drums, with eight macros whose meaning follows the structure. STR-01 .. STR-22 are Matt's spec
// (docs/STRUCTURES.md): A dual-osc / bass / synth, B 2-op FM, C ring and cross mod, D burst / noise / wavetable /
// external. STR-23 .. are extras. WT1 is the TONE page's wavetable (TABLE / POS / SCAN), WT2 the OSC 2 page's.
// TUNE (and the note) set the pitch; PITCH macros move it +-2 octaves; metal sits up an octave or more. After a
// structure: the TICK layer, Syrup's DRUM and the 303 if they're up, the FILTER page, DRIVE / CRUSH, the AMP clip.
// A structure's amp is the AMP page's ADR envelope; a DECAY-type macro sets its length (A.DEC scales it, centre = as is).
typedef struct {
	const char* name; const char* sh; const char* diag; const char* m[8]; float d[8];
	float dec;    // A.DEC for a structure without a decay macro
	float oct;    // octaves above TUNE
	signed char decM; float decLo, decHi;   // the macro that sets the amp decay (-1 none), its range in seconds
	signed char xyX, xyY, velM, prsM;       // TangiMap context-aware defaults: XY pad X/Y macros, Velocity/Pressure macros
} StructDef;
#define NOD -1, 0, 0
static const StructDef STR[NSTRUCT] = {
	{"OFF", "OFF", "", {"", "", "", "", "", "", "", ""}, {0}, 0.5f, 0, NOD, -1, -1, -1, -1},
	// A: dual-wavetable subtractive, bass and synth
	{"PUNCH KICK", "PUNCH", "[WT1+WT2] > [PTCH ENV] > [FOLD] > [LPF] > [AMP]", {"PTCH DEC", "PTCH AMT", "OSC BAL", "FOLD AMT", "SUB TUN", "TOP TUN", "TICK MIX", "TAIL DEC"}, {0.25f, 0.70f, 0.35f, 0.20f, 0.50f, 0.50f, 0.30f, 0.35f}, 0.5f, 0, 7, 0.08f, 2.5f, 3, 1, 3, 6},
	{"808 SUB", "808SUB", "[WT1+WT2] > [GLIDE/SAT] > [LPF] > [AMP ADR]", {"808 DEC", "SLIDE TIM", "SAT DRIV", "WT2 MIX", "WT2 POS", "SUB BOUN", "LPF CUT", "REL TAIL"}, {0.65f, 0.15f, 0.30f, 0.15f, 0.20f, 0.45f, 0.55f, 0.20f}, 0.5f, 0, 0, 0.04f, 2.5f, 6, 2, 2, 6},
	{"WT STAB", "STAB", "[WT1<>WT2] > [FLT ENV] > [STEREO] > [AMP]", {"SCAN SPD", "DETUNE", "ENV AMT", "FLT DEC", "WT1 POS", "WT2 POS", "UNISON", "AMP DEC"}, {0.30f, 0.25f, 0.60f, 0.35f, 0.10f, 0.50f, 0.40f, 0.40f}, 0.5f, 1, 7, 0.05f, 3.f, 4, 2, 2, 5},
	{"POLY CHORD", "CHORD", "[4V WT1+2] > [CHORD/SPRD] > [LPF] > [AMP]", {"CHORD", "SPREAD", "CUTOFF", "RESO", "ATK TIME", "REL TIME", "WT MORPH", "VEL>FLT"}, {0.25f, 0.35f, 0.70f, 0.15f, 0.05f, 0.45f, 0.25f, 0.50f}, 0.75f, 1, NOD, 2, 6, 2, 3},
	// B: 2-op FM / phase mod percussion
	{"FM HAT", "FMHAT", "[WT2 FM] > [WT1 CARR] > [HPF] > [AMP]", {"FM RATIO", "FM IDX", "FM DEC", "HPF CUT", "NOISE MX", "CHKE DEC", "WT1 POS", "WT2 POS"}, {0.62f, 0.75f, 0.15f, 0.75f, 0.35f, 0.12f, 0.40f, 0.60f}, 0.5f, 3, 5, 0.015f, 1.5f, 3, 1, 3, 5},
	{"FM SNARE", "FMSNR", "[WT2 FM > WT1] + [NOISE] > [BAND/HPF] > [AMP]", {"BODY PTCH", "FM SNAP", "SNAP DEC", "NOISE LVL", "WIRE FRQ", "WIRE DEC", "RATIO", "CRISP"}, {0.45f, 0.65f, 0.10f, 0.65f, 0.65f, 0.30f, 0.55f, 0.50f}, 0.45f, 1, NOD, 4, 1, 1, 7},
	{"FM COWBELL", "COWBL", "[WT2 FM] > [WT1 DUAL] > [BPF] > [AMP]", {"BELL PTCH", "INTERVAL", "FM DEPTH", "BPF FRQ", "BPF Q", "DECAY", "TICK ATK", "DAMP"}, {0.55f, 0.33f, 0.80f, 0.60f, 0.55f, 0.35f, 0.25f, 0.30f}, 0.5f, 2, 5, 0.02f, 1.5f, 3, 2, 2, 4},
	{"FM ZAP", "ZAP", "[WT1/2 FM] > [FAST SWEEP] > [FOLD] > [AMP]", {"SWEEP SPD", "SWEEP AMT", "DIR", "FM AMT", "WT SCAN", "FOLD", "DECAY", "SUB MIX"}, {0.70f, 0.85f, 0.00f, 0.50f, 0.40f, 0.35f, 0.25f, 0.20f}, 0.5f, 1, 6, 0.02f, 1.5f, 5, 1, 5, 3},
	{"FM CHIME", "CHIME", "[WT2 FM ENV] > [WT1 CHIME] > [LPF] > [AMP]", {"CHIME PTCH", "HARM RATIO", "MOD DEC", "MOD AMT", "WT1 POS", "WT2 POS", "AMP DEC", "BRIGHT"}, {0.60f, 0.71f, 0.55f, 0.60f, 0.15f, 0.35f, 0.75f, 0.65f}, 0.5f, 2, 6, 0.05f, 4.f, 7, 3, 3, 7},
	{"FM TOM", "FMTOM", "[WT1 <> WT2] > [TOM ENV] > [LPF] > [AMP]", {"TOM PITCH", "PITCH ENV", "PTCH DEC", "X-MOD AMT", "X-MOD DEC", "HEAD RES", "TONE DEC", "TICK MIX"}, {0.40f, 0.55f, 0.20f, 0.35f, 0.15f, 0.40f, 0.45f, 0.20f}, 0.5f, 0, 6, 0.04f, 2.f, 3, 1, 3, 5},
	// C: ring mod and cross mod
	{"RING RIDE", "RIDE", "[WT1 * WT2] + [NOISE] > [HPF/BPF] > [AMP]", {"RING MIX", "WT2 RATIO", "HPF CUT", "SHIMMER", "BELL MIX", "DECAY", "WT1 SCAN", "WT2 SCAN"}, {0.75f, 0.68f, 0.70f, 0.45f, 0.30f, 0.65f, 0.25f, 0.50f}, 0.5f, 3, 5, 0.05f, 4.f, 2, 3, 4, 3},
	{"IND HIT", "INDHIT", "[WT1 * WT2] > [DIST/FOLD] > [FLT] > [AMP]", {"GRIT/DRV", "CLASH FRQ", "RING AMT", "FLT FRQ", "FLT TYPE", "PUNCH", "DECAY", "PAN SPRD"}, {0.65f, 0.60f, 0.80f, 0.65f, 0.50f, 0.60f, 0.45f, 0.50f}, 0.5f, 1, 6, 0.03f, 2.f, 3, 0, 0, 3},
	{"RING RIM", "RIM", "[WT1 * WT2] + [TICK] > [TIGHT BPF] > [AMP]", {"RIM PITCH", "RING CLNG", "TICK SNAP", "BPF Q", "DECAY", "WT1 POS", "WT2 POS", "DRIVE"}, {0.65f, 0.55f, 0.70f, 0.75f, 0.12f, 0.30f, 0.60f, 0.35f}, 0.5f, 1, 4, 0.01f, 0.6f, 1, 7, 7, 3},
	{"XMOD TOM", "XTOM", "[WT1 X WT2] > [PTCH ENV] > [LPF] > [AMP]", {"PITCH", "X-MOD", "PTCH ENV", "ENV DEC", "LPF CUT", "RESO", "AMP DEC", "WT MORPH"}, {0.35f, 0.45f, 0.50f, 0.20f, 0.60f, 0.35f, 0.45f, 0.30f}, 0.5f, 0, 6, 0.04f, 2.f, 4, 1, 4, 1},
	{"XMOD PERC", "XPERC", "[WT1 X WT2] + [NOISE/TCK] > [FLT] > [AMP]", {"PERC PTCH", "X-MOD AMT", "MOD DEC", "NOISE/TCK", "FLT CUT", "FLT RES", "DECAY", "WT POS"}, {0.55f, 0.50f, 0.20f, 0.40f, 0.65f, 0.40f, 0.25f, 0.40f}, 0.5f, 1, 6, 0.02f, 1.5f, 4, 1, 4, 5},
	// D: burst, noise, wavetable and external
	{"CLAP BURST", "CLAP", "[NOISE > BPF] > [BURST ENV] + [TAIL] > [AMP]", {"BURST CNT", "BURST GAP", "BPF FRQ", "BPF WIDTH", "TAIL DEC", "TAIL MIX", "WT BODY", "SPREAD"}, {0.50f, 0.25f, 0.60f, 0.50f, 0.45f, 0.40f, 0.15f, 0.60f}, 0.8f, 0, NOD, 2, 7, 7, 5},
	{"WIRE SNARE", "SNARE", "[WT1 BODY] + [NOISE SNAP] + [TICK] > [AMP]", {"BODY PTCH", "BODY DEC", "SNAP AMT", "SNAP DEC", "HPF CUT", "TICK CLK", "COMP/CRSH", "WT2 LAYER"}, {0.45f, 0.25f, 0.75f, 0.30f, 0.55f, 0.45f, 0.35f, 0.20f}, 0.75f, 0, NOD, 4, 6, 2, 6},
	{"SHAKER", "SHAKR", "[NOISE] * [SHAKER ENV] + [TICK] > [AMP]", {"SHK DEC", "HPF CUT", "BPF FRQ", "GRAIN DNS", "WT TICK", "SWING FL", "PAN", "LEVEL"}, {0.15f, 0.75f, 0.70f, 0.60f, 0.25f, 0.50f, 0.50f, 0.75f}, 0.5f, 2, 0, 0.02f, 1.f, 2, 3, 3, 2},
	{"TICK RIM", "TICK", "[TICK GEN] + [WT1 CLICK] > [BPF/HPF] > [AMP]", {"TICK TYPE", "TICK MS", "PITCH", "FILT FRQ", "FILT Q", "WT1 MIX", "WT1 POS", "DECAY"}, {0.25f, 0.20f, 0.65f, 0.70f, 0.50f, 0.40f, 0.30f, 0.10f}, 0.5f, 1, 7, 0.01f, 0.8f, 3, 6, 3, 4},
	{"NOISE RISER", "RISER", "[WT1/2 + NOISE] > [SWEPT FILTER] > [AMP]", {"START FRQ", "END FRQ", "SWEEP TIM", "NOISE MIX", "RESONANCE", "WT SCAN", "SHAPE", "TRIG MODE"}, {0.15f, 0.90f, 0.60f, 0.65f, 0.55f, 0.45f, 0.50f, 0.00f}, 0.45f, 0, NOD, 4, 3, 4, 5},
	{"WT PLUCK", "WPLCK", "[WT1/2 MICRO-SCAN] > [PLUCK ENV] > [FLT] > [AMP]", {"PLUCK DEC", "SCAN POS", "SCAN AMT", "GRAIN SZ", "FLT CUT", "FLT ENV", "STEREO", "DAMP"}, {0.30f, 0.25f, 0.45f, 0.30f, 0.70f, 0.55f, 0.40f, 0.40f}, 0.5f, 1, 0, 0.02f, 2.f, 4, 1, 4, 1},
	{"EXT GATE", "EXTIN", "[EXT IN] > [ENV/GATE] * [WT1+2] > [AMP]", {"EXT GAIN", "GATE THR", "CARR MIX", "WT1 PTCH", "WT2 PTCH", "ENV ATK", "ENV DEC", "FLT CUT"}, {0.60f, 0.25f, 0.50f, 0.50f, 0.62f, 0.05f, 0.25f, 0.80f}, 0.97f, 0, NOD, 7, 2, 7, 2},
	// extras
	{"KICK 808", "BD808", "[SINE+WT1] > [PTCH ENV] + [PUNCH] > [SAT] > [AMP]", {"SWEEP", "S.TIME", "PUNCH", "SAT", "WAVE", "SUB", "TONE", "NOISE"}, {0.2f, 0.4f, 0.4f, 0.15f, 0.0f, 0.0f, 0.5f, 0.05f}, 0.72f, 0, NOD, 6, 3, 3, 6},
	{"KICK FM", "BD FM", "[WT2 FM ENV] > [WT1] > [PTCH ENV] > [SAT] > [AMP]", {"SWEEP", "S.TIME", "FM AMT", "FM DEC", "RATIO", "FDBK", "CLICK", "SAT"}, {0.45f, 0.35f, 0.35f, 0.3f, 0.15f, 0.0f, 0.25f, 0.2f}, 0.58f, 0, NOD, 2, 7, 2, 5},
	{"KICK SUB", "BDSUB", "[SUB SINE] + [WT2 CLICK > PTCH ENV] > [SAT] > [AMP]", {"SUB", "SWEEP", "S.TIME", "C.PITCH", "C.DEC", "C.LVL", "C.NOISE", "SAT"}, {0.9f, 0.3f, 0.3f, 0.6f, 0.25f, 0.5f, 0.3f, 0.15f}, 0.62f, 0, NOD, 3, 7, 7, 5},
	{"SNARE RES", "SDRES", "[NOISE EXCITE] > [2 RESONATORS] + [WIRES] > [AMP]", {"TONE 2", "RING", "BODY", "NOISE", "N.DEC", "N.TONE", "EXCITE", "WAVE"}, {0.4f, 0.6f, 0.7f, 0.5f, 0.4f, 0.65f, 0.3f, 0.2f}, 0.5f, 0, NOD, 5, 1, 3, 1},
	{"CLAP ROOM", "CLAPR", "[NOISE > BPF] > [HUMAN BURSTS] > [ROOM COMB] > [AMP]", {"COUNT", "SPREAD", "RANDOM", "TONE", "Q", "TAIL", "ROOM", "BODY"}, {0.57f, 0.4f, 0.5f, 0.5f, 0.3f, 0.45f, 0.4f, 0.0f}, 0.55f, 0, NOD, 3, 6, 6, 4},
	{"CYMBAL 6", "CYMB6", "[6 SQUARES] + [RING] > [HPF] > [BPF] > [AMP]", {"SPREAD", "HP", "TONE", "NOISE", "RING", "PW", "SIZZLE", "DARK"}, {0.5f, 0.5f, 0.55f, 0.25f, 0.3f, 0.5f, 0.3f, 0.2f}, 0.75f, 2, NOD, 2, 6, 6, 5},
	{"MEMBRANE", "MEMBR", "[STRIKE] > [4 MODES] > [AMP]", {"STRIKE", "DAMP", "MODES", "BEND", "MATERL", "WAVE", "NOISE", "POS"}, {0.3f, 0.4f, 0.5f, 0.2f, 0.0f, 0.0f, 0.15f, 0.3f}, 0.6f, 0, NOD, 4, 2, 0, 3},
	{"STRING", "STRNG", "[NOISE/WT1 BURST] > [KARPLUS LOOP] > [AMP]", {"DECAY", "DAMP", "EXCITE", "BURST", "BRIGHT", "PICK", "DRIVE", "BODY"}, {0.7f, 0.4f, 0.3f, 0.3f, 0.6f, 0.3f, 0.1f, 0.0f}, 0.8f, 1, NOD, 4, 6, 4, 6},
};
enum { S_PUNCH = 1, S_808, S_STAB, S_CHORD, S_FMHAT, S_FMSNR, S_COWBL, S_ZAP, S_CHIME, S_FMTOM, S_RIDE, S_IND, S_RIM, S_XTOM, S_XPERC,
	S_CLAP, S_SNARE, S_SHAKER, S_TICK, S_RISER, S_WPLUCK, S_EXT, S_K808, S_KFM, S_KSUB, S_SDRES, S_CLAPR, S_CYMB6, S_MEMB, S_STRING };
const char* engStructName(int s) { return STR[s >= 0 && s < NSTRUCT ? s : 0].name; }
const char* engStructShort(int s) { return STR[s >= 0 && s < NSTRUCT ? s : 0].sh; }
const char* engStructDiagram(int s) { return STR[s >= 0 && s < NSTRUCT ? s : 0].diag; }
const char* engMacroName(int t, int k) { int s = pstep(gSong.p[t & 7][P_STRUCT], NSTRUCT); return s && k >= 0 && k < 8 ? STR[s].m[k] : ""; }
void engStructPick(int t, int s) {
	if (t < 0 || t >= NTRK) return;
	if (s < 0) s = 0;
	if (s >= NSTRUCT) s = NSTRUCT - 1;
	float* q = gSong.p[t];
	q[P_STRUCT] = (float)s / (float)(NSTRUCT - 1);
	if (s) {
		for (int k = 0; k < 8; k++) q[P_M1 + k] = STR[s].d[k];
		q[P_ADEC] = STR[s].decM >= 0 ? 0.5f : STR[s].dec;
		// TangiMap context-aware 4D auto-mapping: keep Vel/Press macro targets coherent with the newly picked structure
		int vd = pstep(q[P_V1D], NMT);
		if (STR[s].velM >= 0 && (vd == 0 || (vd >= 19 && vd <= 26))) {
			q[P_V1D] = (float)(19 + STR[s].velM) / (float)(NMT - 1);
			if (vd == 0) q[P_V1A] = 0.68f;
		}
		int pd = pstep(q[P_P1D], NMT);
		if (STR[s].prsM >= 0 && (pd == 0 || (pd >= 19 && pd <= 26))) {
			q[P_P1D] = (float)(19 + STR[s].prsM) / (float)(NMT - 1);
			if (pd == 0) q[P_P1A] = 0.72f;
		}
	}
}
int engStructUsesInput(void) { for (int t = 0; t < NTRK; t++) if (pstep(gSong.p[t][P_STRUCT], NSTRUCT) == S_EXT) return 1; return 0; }

static inline float msqrt(float x) {   // a fast square root (good to ~0.1%)
	if (x <= 0) return 0;
	union { float f; u32 i; } u; u.f = x; u.i = 0x1FBD1DF5 + (u.i >> 1); return 0.5f * (u.f + x / u.f);
}
static inline float stTime(float m) { return 0.005f * mm_exp2(m * 10.f); }   // 5 ms .. 5 s
static inline float rngT(float m, float lo, float hi) { return lo * mm_exp2(m * mm_log2(hi / lo)); }   // lo .. hi, exponentially
static inline float pmac(float m) { return mm_exp2((m - 0.5f) * 4.f); }   // a PITCH macro: +-2 octaves
static inline float wtRdFast(const float* A, const float* B, float ff, float ph) {
	ph -= (float)mfloor(ph); float x = ph * TLEN; int i = (int)x; float f = x - (float)i; int i1 = (i + 1) & (TLEN - 1); i &= TLEN - 1;
	float a = A[i] + (A[i1] - A[i]) * f, b = B[i] + (B[i1] - B[i]) * f; return a + (b - a) * ff;
}
static inline float wtRdUnit(const float* A, const float* B, float ff, float ph) {
	float x = ph * TLEN; int i = (int)x; float f = x - (float)i; int i1 = (i + 1) & (TLEN - 1); i &= TLEN - 1;
	float a = A[i] + (A[i1] - A[i]) * f, b = B[i] + (B[i1] - B[i]) * f; return a + (b - a) * ff;
}
#define WA(ph) wtRdFast(v->w1A, v->w1B, v->w1F, (ph))
#define WB(ph) wtRdFast(v->w2A, v->w2B, v->w2F, (ph))
static inline float sinP(float ph) { return sinT(frc(ph)); }
static inline float cpow2(float semis) { return mm_exp2(semis * (1.f / 12.f)); }
static const float LOCK8[8] = {0.5f, 1.f, 1.5f, 2.f, 2.756f, 3.5f, 4.2f, 5.404f};   // FM / bell ratio locks
static inline float lockR(const float* L, float m) { return L[pstep(m, 8)]; }
// a TPT state-variable filter: state in sz[i], sz[i + 1]; precomputed (a1, a2, a3, k) in sfa[(c-8)>>1] (0 divides/sample).
static inline void svfSet(Voice* v, int c, float hz, float q) {   // q 0..1
	if (hz < 20.f) hz = 20.f;
	if (hz > SR * 0.45f) hz = SR * 0.45f;
	int si = (c - 8) >> 1;
	float g = tanTurns(hz / (2.f * SR)), k = 2.f - 1.95f * clampf(q, 0, 1);
	float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
	v->sfa[si][0] = a1; v->sfa[si][1] = a2; v->sfa[si][2] = a3; v->sfa[si][3] = k;
	if (si + 1 > v->nSvf) v->nSvf = si + 1;
}
static inline float svf(Voice* v, int i, int c, float x, int mode) {   // 0 LP, 1 BP (unity at the peak), 2 HP
	const float* a = v->sfa[(c - 8) >> 1];
	float a1 = a[0], a2 = a[1], a3 = a[2], k = a[3];
	float v3 = x + DENORM - v->sz[i + 1], v1 = a1 * v->sz[i] + a2 * v3, v2 = v->sz[i + 1] + a2 * v->sz[i] + a3 * v3;
	v->sz[i] = 2.f * v1 - v->sz[i]; v->sz[i + 1] = 2.f * v2 - v->sz[i + 1];
	return mode == 0 ? v2 : mode == 1 ? v1 * k : x - k * v1 - v2;
}
static inline float hp1(float* z, float x, float k) { *z += (x - *z) * k; return x - *z; }   // one-pole high-pass, k = hzK
static inline float lp1(float* z, float x, float k) { *z += (x - *z) * k; return *z; }
static inline float sat(float x, float d) { return mtanh(x * (1.f + d * 6.f)) * (1.f / (1.f + d * 0.8f)); }
static const float MEMB[4] = {1.f, 1.594f, 2.136f, 2.653f}, BAR[4] = {1.f, 2.756f, 5.404f, 8.933f};
static const signed char CHORDS[6][4] = {{0, 12, 24, -12}, {0, 7, 12, 19}, {0, 3, 7, 10}, {0, 4, 7, 11}, {0, 2, 7, 12}, {0, 4, 10, 14}};   // OCT 5TH MIN7 MAJ7 SUS2 9TH

static void stStart(Voice* v, const float* P) {   // a hit: envelopes up, phases set
	float* m = v->mac; int s = v->stt;
	for (int k = 0; k < 8; k++) { v->sph[k] = (float)k * 0.137f; v->se[k] = 1.f; v->sz[k] = 0; }
	v->sph[0] = v->sph[1] = 0; v->pe = 1.f; v->peC = 1.f; v->lfo = 0; v->holdAmp = 0;
	v->sprev[0] = v->sprev[1] = 0; v->ksLp = 0; v->ksW = 0; v->sSide = 0; v->gz[0] = v->gz[1] = 0; v->nSvf = 0;
	if (s == S_STRING || s == S_CLAPR) mm_set(v->ks, 0, KSLEN * (int)sizeof(float));
	float at = envAtk(P[P_AATK]); if (s == S_CHORD) at += rngT(m[4], 0.001f, 2.f);
	if (s == S_SHAKER) at += m[5] * 0.03f;
	v->aInc = 1.f / (at * SR); if (v->aInc > 1.f / 24.f) v->aInc = 1.f / 24.f;
	float relM = mm_exp2((clampf(gPerfRel, 0.f, 1.f) - 0.5f) * 4.f);
	v->aE = 0; v->aSt = 0; v->aSh = v->aShP = 0; v->aDecC = coefA(envDec(P[P_ADEC]) * relM, 1); v->aCurv = P[P_ACURV];
	v->aDecMul = mm_exp2((P[P_ADEC] - 0.5f) * 4.f) * relM;
	v->sbAt = 0; v->sbRnd = 0;
	if (s == S_CLAP || s == S_CLAPR) { v->sbCnt = (s == S_CLAP ? 2 + pstep(m[0], 5) : 1 + pstep(m[0], 8)); v->sbLeft = v->sbCnt; }
}
static void stCtrl(Voice* v) {   // control rate: rates and coefficients from the (live) macros
	float* m = v->mac; int s = v->stt; float f = v->stF;
	float* se = v->se; float* sk = v->sk; float* inc = v->sinc; const StructDef* D = &STR[s];
	if (D->decM >= 0) v->aDecC = coefA(rngT(m[(int)D->decM], D->decLo, D->decHi) * v->aDecMul, 1);   // the decay macro
	if (v->aSt) { float e = v->aE, r = msqrt(e), c = v->aCurv * 2.f, sh = c <= 1.f ? e + (r - e) * c : r + (msqrt(r) - r) * (c - 1.f); v->aShP = v->aSh; v->aSh = sh; }
	float ph = v->pe; v->pe *= v->peC;   // the structure's own pitch envelope (control rate)
	#define LIM(x) ((x) > 0.45f ? 0.45f : (x))
	switch (s) {
	case S_PUNCH: {
		v->peC = coefA(0.005f + m[0] * 0.395f, CTRL);
		float fa = f * cpow2(m[1] * 48.f * ph); inc[0] = LIM(fa * cpow2((m[4] - 0.5f) * 24.f) / SR); inc[1] = LIM(fa * mm_exp2(m[5] * 3.f) / SR);
		sk[0] = coefA(0.003f, 1); sk[1] = hzK(7000.f);
		break; }
	case S_808: {
		v->relT = (0.02f + m[7] * m[7] * 3.f) * mm_exp2((clampf(gPerfRel, 0.f, 1.f) - 0.5f) * 4.f);
		float fa = f * cpow2(-m[5] * 12.f * ph); v->peC = coefA(0.03f, CTRL);
		inc[0] = LIM(fa / SR); inc[1] = LIM(fa * 2.f / SR); v->fpos2 = m[4] * (TFR - 1);
		svfSet(v, 8, 60.f * mm_exp2(m[6] * 7.f), 0.2f);
		break; }
	case S_STAB: {
		float d = m[1] * 0.012f; inc[0] = LIM(f * (1.f + d) / SR); inc[1] = LIM(f * (1.f - d) / SR); inc[2] = LIM(f * (1.f + d * 2.6f) / SR); inc[3] = LIM(f * (1.f - d * 2.3f) / SR);
		v->lfo += (0.1f * mm_exp2(m[0] * 7.6f)) * (float)CTRL / SR; if (v->lfo >= 1.f) v->lfo -= 1.f;
		float sw = 0.18f * sinT(v->lfo); v->fpos = clampf(m[4] + sw, 0, 1) * (TFR - 1); v->fpos2 = clampf(m[5] - sw, 0, 1) * (TFR - 1);
		float fe = se[1]; se[1] *= coefA(rngT(m[3], 0.02f, 2.f), CTRL);
		svfSet(v, 8, 150.f * mm_exp2(1.f + m[2] * 6.5f * fe + (1.f - m[2]) * 4.f), 0.35f);
		break; }
	case S_CHORD: {
		v->relT = rngT(m[5], 0.02f, 4.f) * mm_exp2((clampf(gPerfRel, 0.f, 1.f) - 0.5f) * 4.f);
		const signed char* C = CHORDS[pstep(m[0], 6)];
		for (int k = 0; k < 4; k++) inc[k] = LIM(f * cpow2((float)C[k] + (k & 1 ? 1.f : -1.f) * m[1] * 0.25f * (float)(k + 1) * 0.5f) / SR);
		svfSet(v, 8, 80.f * mm_exp2(m[2] * 8.f + m[7] * 2.f * (v->hitVel - 0.5f) * 2.f), m[3] * 0.92f);
		break; }
	case S_FMHAT: {
		inc[0] = LIM(f / SR); inc[1] = LIM(f * (1.f + m[0] * 15.f) / SR);
		sk[0] = coefA(rngT(m[2], 0.003f, 0.5f), 1); svfSet(v, 8, 1500.f * mm_exp2(m[3] * 3.3f), 0.15f);
		v->fpos = m[6] * (TFR - 1); v->fpos2 = m[7] * (TFR - 1);
		break; }
	case S_FMSNR: {
		v->peC = coefA(0.02f, CTRL); float fa = f * pmac(m[0]) * cpow2(10.f * ph);
		inc[0] = LIM(fa / SR); inc[1] = LIM(fa * (0.5f + m[6] * 3.5f) / SR);
		sk[0] = coefA(rngT(m[2], 0.003f, 0.3f), 1); sk[1] = coefA(rngT(m[5], 0.03f, 1.f), 1);
		svfSet(v, 8, 700.f * mm_exp2(m[4] * 4.f), 0.3f); sk[2] = hzK(3000.f);
		break; }
	case S_COWBL: {
		static const float IV[4] = {1.5f, 2.f, 1.414f, 2.52f};
		float fa = f * pmac(m[0]); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * IV[pstep(m[1], 4)] / SR); inc[2] = LIM(fa * 1.48f / SR);
		svfSet(v, 8, fa * (0.6f + m[3] * 2.4f), m[4] * 0.95f); sk[0] = coefA(0.003f, 1); sk[1] = hzK(20000.f * mm_exp2(-m[7] * 4.f));
		break; }
	case S_ZAP: {
		v->peC = coefA(rngT(1.f - m[0], 0.005f, 0.5f), CTRL);
		float e = m[2] < 0.5f ? ph : 1.f - ph;   // DIR: down (a zap) or up (a laser)
		float fa = f * mm_exp2(m[1] * 8.f * e); if (fa > SR * 0.45f) fa = SR * 0.45f;
		inc[0] = fa / SR; inc[1] = LIM(fa * 1.5f / SR); inc[2] = LIM(f * 0.5f / SR);
		v->fpos = clampf(v->fpos / (TFR - 1) + m[4] * e, 0, 1) * (TFR - 1);
		break; }
	case S_CHIME: {
		float fa = f * pmac(m[0]); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * lockR(LOCK8, m[1]) / SR);
		sk[0] = coefA(rngT(m[2], 0.01f, 3.f), 1); sk[1] = hzK(1500.f * mm_exp2(m[7] * 3.6f));
		v->fpos = m[4] * (TFR - 1); v->fpos2 = m[5] * (TFR - 1);
		break; }
	case S_FMTOM: case S_XTOM: {
		int tom = s == S_FMTOM; v->peC = coefA(rngT(tom ? m[2] : m[3], 0.01f, 0.5f), CTRL);
		float fa = f * pmac(m[0]) * cpow2((tom ? m[1] : m[2]) * 24.f * ph); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * 1.5f / SR);
		if (tom) { sk[0] = coefA(rngT(m[4], 0.005f, 0.6f), 1); svfSet(v, 8, fa * 4.f, m[5] * 0.9f); sk[1] = coefA(0.003f, 1); }
		else { svfSet(v, 8, 100.f * mm_exp2(m[4] * 7.f), m[5] * 0.9f); v->fpos = clampf(v->fpos / (TFR - 1) + m[7], 0, 1) * (TFR - 1); v->fpos2 = clampf(v->fpos2 / (TFR - 1) + m[7], 0, 1) * (TFR - 1); }
		break; }
	case S_RIDE: {
		inc[0] = LIM(f / SR); inc[1] = LIM(f * (1.f + m[1] * 4.4f) / SR);
		svfSet(v, 8, 1500.f * mm_exp2(m[2] * 3.3f), 0.15f); svfSet(v, 10, 4000.f, 0.4f); sk[0] = coefA(0.06f, 1);
		v->fpos = m[6] * (TFR - 1); v->fpos2 = m[7] * (TFR - 1);
		break; }
	case S_IND: {
		inc[0] = LIM(f / SR); inc[1] = LIM(f * (1.f + m[1] * 4.f) / SR);
		svfSet(v, 8, 150.f * mm_exp2(m[3] * 6.5f), 0.55f); sk[0] = coefA(0.012f, 1);
		break; }
	case S_RIM: {
		float fa = f * pmac(m[0]); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * 1.73f / SR);
		svfSet(v, 8, fa * 2.f, 0.5f + m[3] * 0.48f); sk[0] = coefA(0.002f, 1);
		v->fpos = m[5] * (TFR - 1); v->fpos2 = m[6] * (TFR - 1);
		break; }
	case S_XPERC: {
		float fa = f * pmac(m[0]); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * 1.41f / SR);
		sk[0] = coefA(rngT(m[2], 0.005f, 0.6f), 1); sk[1] = coefA(0.006f, 1); svfSet(v, 8, 200.f * mm_exp2(m[4] * 6.f), m[5] * 0.9f);
		v->fpos = m[7] * (TFR - 1); v->fpos2 = m[7] * (TFR - 1);
		break; }
	case S_CLAP: case S_CLAPR: {
		if (s == S_CLAP) { v->sbGap = rngT(m[1], 0.005f, 0.045f) * SR; svfSet(v, 8, 500.f * mm_exp2(m[2] * 3.4f), 0.95f - m[3] * 0.9f); sk[0] = coefA(0.008f, 1); sk[1] = coefA(rngT(m[4], 0.05f, 1.5f), 1); }
		else { v->sbGap = (0.003f + m[1] * 0.027f) * SR; svfSet(v, 8, 500.f * mm_exp2(m[3] * 3.4f), m[4] * 0.9f); sk[0] = coefA(0.008f, 1); sk[1] = coefA(0.05f + m[5] * 0.8f, 1); sk[6] = (0.007f + m[6] * 0.016f) * SR; }
		inc[0] = LIM(f * 2.f / SR); sk[2] = coefA(0.03f, 1);
		break; }
	case S_SNARE: {
		v->peC = coefA(0.015f, CTRL); float fa = f * pmac(m[0]) * cpow2(8.f * ph); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * 1.6f / SR);
		sk[0] = coefA(rngT(m[1], 0.02f, 0.6f), 1); sk[1] = coefA(rngT(m[3], 0.03f, 1.2f), 1); sk[2] = coefA(0.002f, 1);
		sk[3] = m[6] > 0.5f ? mm_exp2(12.f - (m[6] - 0.5f) * 16.f) : 0.f;
		sk[4] = sk[3] > 0.f ? 1.f / sk[3] : 0.f;
		svfSet(v, 8, 400.f * mm_exp2(m[4] * 5.f), 0.1f);
		break; }
	case S_SHAKER: {
		svfSet(v, 8, 1000.f * mm_exp2(m[1] * 3.8f), 0.1f); svfSet(v, 10, 2000.f * mm_exp2(m[2] * 2.8f), 0.4f);
		inc[0] = LIM(f * 8.f / SR); sk[0] = coefA(0.002f, 1);
		break; }
	case S_TICK: {
		float fa = f * pmac(m[2]); inc[0] = LIM(fa / SR); inc[1] = LIM(fa * 4.f / SR);
		sk[0] = coefA(0.001f + m[1] * 0.019f, 1); svfSet(v, 8, 300.f * mm_exp2(m[3] * 5.6f), m[4] * 0.95f); v->fpos = m[6] * (TFR - 1);
		break; }
	case S_RISER: {
		float T = rngT(m[2], 0.05f, 4.f), u = clampf((float)v->t / (T * SR), 0, 1), cu = u + (u * u * u - u) * m[6];
		float f0 = 40.f * mm_exp2(m[0] * 9.f), f1 = 40.f * mm_exp2(m[1] * 9.f), fc = f0 * mm_exp2(cu * mm_log2(f1 / f0));
		svfSet(v, 8, fc, 0.2f + m[4] * 0.75f); inc[0] = LIM(f / SR); inc[1] = LIM(f * 1.007f / SR);
		v->lfo += m[5] * 2.f * (float)CTRL / SR; v->fpos = frc(v->lfo) * (TFR - 1); v->fpos2 = (1.f - frc(v->lfo)) * (TFR - 1);
		v->holdAmp = u < 1.f || m[7] >= 0.5f;   // the amp holds through the sweep (GATED: until the note lets go)
		break; }
	case S_WPLUCK: {
		inc[0] = LIM(f / SR); inc[1] = LIM(f * 1.003f / SR);
		float g = rngT(m[3], 0.002f, 0.05f) * SR; if ((float)(v->t - v->sbAt) >= g) { v->sbAt = v->t; v->sbRnd = noise1() * m[2] * 0.25f; }
		float sc = m[1] + m[2] * (1.f - se[1]) + v->sbRnd; se[1] *= coefA(0.4f, CTRL);
		v->fpos = clampf(sc, 0, 1) * (TFR - 1); v->fpos2 = clampf(sc + 0.08f, 0, 1) * (TFR - 1);
		float fe = se[2]; se[2] *= coefA(rngT(1.f - m[7], 0.02f, 1.f), CTRL);
		svfSet(v, 8, 100.f * mm_exp2(m[4] * 7.f + m[5] * 3.f * fe), 0.25f);
		break; }
	case S_EXT: {
		inc[0] = LIM(f * pmac(m[3]) / SR); inc[1] = LIM(f * pmac(m[4]) / SR);
		sk[0] = coefA(rngT(m[5], 0.0005f, 0.2f), 1); sk[1] = coefA(rngT(m[6], 0.01f, 1.f), 1); svfSet(v, 8, 100.f * mm_exp2(m[7] * 7.6f), 0.2f);
		break; }
	// ---- extras
	case S_K808: case S_KFM: case S_KSUB: {
		int iSw = s == S_KSUB ? 1 : 0, iSt = s == S_KSUB ? 2 : 1;
		v->peC = coefA(stTime(m[iSt]) * 0.5f, CTRL);
		float fa = f * cpow2(m[iSw] * 48.f * ph); inc[0] = LIM(fa / SR);
		if (s == S_K808) { inc[1] = inc[0] * 0.5f; sk[0] = coefA(0.0012f, 1); sk[1] = coefA(0.02f, 1); sk[2] = hzK(200.f * mm_exp2(m[6] * 6.f)); }
		if (s == S_KFM) { inc[1] = LIM(inc[0] * lockR(LOCK8, m[4])); sk[0] = coefA(stTime(m[3]) * 0.4f, 1); sk[1] = coefA(0.004f, 1); }
		if (s == S_KSUB) { inc[1] = LIM(300.f * mm_exp2(m[3] * 4.f) * cpow2(ph * 24.f) / SR); sk[0] = coefA(0.001f + m[4] * 0.03f, 1); }
		break; }
	case S_SDRES: {
		inc[0] = LIM(f / SR); svfSet(v, 8, f, 0.9f + m[1] * 0.098f); svfSet(v, 10, f * (1.2f + m[0] * 1.3f), 0.9f + m[1] * 0.098f);
		sk[3] = coefA(stTime(m[4]) * 2.5f, 1); sk[6] = coefA(0.001f + m[6] * 0.02f, 1); sk[7] = coefA(0.25f, 1); svfSet(v, 12, 800.f * mm_exp2(m[5] * 4.f), 0.25f);
		break; }
	case S_CYMB6: {
		static const float C6[6] = {1.f, 1.4471f, 1.617f, 1.9265f, 2.5028f, 2.6637f};
		float sp = 0.5f + m[0];
		for (int k = 0; k < 6; k++) { inc[k] = LIM(f * (1.f + (C6[k] - 1.f) * sp) / SR); sk[k] = inc[k] > 1e-6f ? 1.f / inc[k] : 0.f; }
		svfSet(v, 8, 2000.f * mm_exp2(m[1] * 2.7f), 0.15f); svfSet(v, 10, 3500.f * mm_exp2(m[2] * 1.7f), 0.2f); sk[6] = hzK(18000.f * mm_exp2(-m[7] * 3.f));
		break; }
	case S_MEMB: {
		float bend = 1.f + m[3] * 0.6f * ph; v->peC = coefA(0.03f, CTRL);
		float dt = envDec(gSong.p[v->trk][P_ADEC]);
		for (int k = 0; k < 4; k++) { float r = MEMB[k] + (BAR[k] - MEMB[k]) * m[4]; inc[k] = LIM(f * r * bend / SR); sk[k] = coefA(dt / (1.f + m[1] * 4.f * (float)k), 1); }
		sk[4] = coefA(0.001f + m[0] * 0.02f, 1);
		break; }
	case S_STRING: {
		float L = SR / (f > 20.f ? f : 20.f); if (L > 2040.f) L = 2040.f; if (L < 2.f) L = 2.f; sk[0] = L;
		sk[1] = 0.9f + m[0] * 0.0995f; sk[2] = 1.f - m[1] * 0.9f; sk[3] = coefA(0.001f + m[3] * 0.02f, 1); sk[4] = hzK(300.f * mm_exp2(m[4] * 6.f));
		sk[5] = hzK(25.f);   // Karplus loop DC blocker (eliminates trapped noise-burst DC)
		inc[0] = LIM(f / SR);
		break; }
	}
	#undef LIM
}
static inline float stRun(Voice* v, float nz, float in) {   // one sample of the structure, with its amp envelope
	float* m = v->mac; float* ph = v->sph; float* inc = v->sinc; float* se = v->se; float* sk = v->sk; float y = 0, side = 0;
	int np = 2;
	switch (v->stt) {
	case S_PUNCH: {
		float a = WA(ph[0]), b = WB(ph[1]), s = a + (b - a) * m[2];
		s += (nz * 0.7f + (v->t < 8 ? 1.f : 0)) * se[0] * m[6] * 1.5f; se[0] *= sk[0];
		y = lp1(&v->sz[0], foldProcessA(s, 1.f + m[3] * 5.f, &v->sprev[1]) * (1.f - m[3] * 0.3f), sk[1]);
		break; }
	case S_808: {
		float a = WA(ph[0]), b = WB(ph[1]);
		y = svf(v, 0, 8, sat(a + b * m[3], m[2]), 0);
		break; }
	case S_STAB: {
		float a = WA(ph[0]), b = WB(ph[1]), a2 = WA(ph[2]) * m[6], b2 = WB(ph[3]) * m[6];
		float s = (a + b + a2 + b2) * (1.f / (2.f + m[6] * 2.f));
		y = svf(v, 0, 8, s, 0); side = (a - b + a2 - b2) * m[1] * 0.35f; np = 4;
		break; }
	case S_CHORD: {
		float s = 0, sp = m[1] * 0.5f;
		for (int k = 0; k < 4; k++) { float w = wtRdUnit(v->chA[k], v->chB[k], v->chF[k], ph[k]); s += w; side += (k & 1 ? w : -w) * sp; }
		y = svf(v, 0, 8, s * 0.33f, 0); side *= 0.33f; np = 4;
		break; }
	case S_FMHAT: {
		float b = WB(ph[1]), a = WA(ph[0] + b * m[1] * 5.f * (0.25f + 0.75f * se[0])); se[0] *= sk[0];
		y = svf(v, 0, 8, a + nz * m[4] * 1.4f, 2);
		break; }
	case S_FMSNR: {
		float b = WB(ph[1]), a = WA(ph[0] + b * m[1] * 3.f * se[0]); se[0] *= sk[0];
		float w = svf(v, 0, 8, nz, 1); float cr = hp1(&v->sz[4], w, sk[2]);
		float wn = (w + cr * m[7] * 1.5f) * se[1]; se[1] *= sk[1];
		y = a * 0.8f + wn * m[3] * 1.8f;
		break; }
	case S_COWBL: {
		float md = WB(ph[2]) * m[2] * 1.5f, a = WA(ph[0] + md) + WA(ph[1] + md) * 0.8f;
		y = svf(v, 0, 8, a * 0.6f, 1) * 1.6f + nz * se[0] * m[6] * 1.5f; se[0] *= sk[0];
		y = lp1(&v->sz[4], y, sk[1]); np = 3;
		break; }
	case S_ZAP: {
		float b = WB(ph[1]), a = WA(ph[0] + b * m[3] * 3.f);
		y = foldProcessA(a, 1.f + m[5] * 4.f, &v->sprev[1]) * (1.f - m[5] * 0.3f) + sinP(ph[2]) * m[7]; np = 3;
		break; }
	case S_CHIME: {
		float b = WB(ph[1]), a = WA(ph[0] + b * m[3] * 4.f * se[0]); se[0] *= sk[0];
		y = lp1(&v->sz[0], a, sk[1]);
		break; }
	case S_FMTOM: {
		float b = WB(ph[1] + v->sprev[0] * m[3] * 2.f * se[0]), a = WA(ph[0] + b * m[3] * 2.f * se[0]); se[0] *= sk[0]; v->sprev[0] = a;
		y = svf(v, 0, 8, a, 0) + nz * se[1] * m[7] * 1.4f; se[1] *= sk[1];
		break; }
	case S_XTOM: {
		float b = WB(ph[1] + v->sprev[0] * m[1] * 2.f), a = WA(ph[0] + b * m[1] * 2.f); v->sprev[0] = a;
		y = svf(v, 0, 8, a, 0);
		break; }
	case S_RIDE: {
		float a = WA(ph[0]), b = WB(ph[1]), r = a + (a * b * 1.6f - a) * m[0];
		float hp = svf(v, 0, 8, r + nz * m[3] * 0.9f, 2); y = hp * 0.7f + svf(v, 2, 10, hp, 1) * m[4] * 2.f * se[0]; se[0] *= sk[0];
		break; }
	case S_IND: {
		float a = WA(ph[0]), b = WB(ph[1]), r = a + (a * b * 1.8f - a) * m[2];
		float d = foldProcessA(r, 1.f + m[0] * 6.f, &v->sprev[1]) * (1.f - m[0] * 0.3f);
		float lp = svf(v, 0, 8, d, 0), bp = svf(v, 2, 8, d, 1), hp = svf(v, 4, 8, d, 2), t = m[4] * 2.f;   // FLT TYPE: LPF > BPF > HPF
		y = t < 1.f ? lp + (bp - lp) * t : bp + (hp - bp) * (t - 1.f);
		y *= 1.f + m[5] * 2.f * se[0]; se[0] *= sk[0];
		side = (a - b) * m[7] * 0.4f;
		break; }
	case S_RIM: {
		float a = WA(ph[0]), b = WB(ph[1]), r = a + (a * b * 1.8f - a) * m[1];
		float tk = (v->t < 6 ? 1.f : 0) + nz * se[0]; se[0] *= sk[0];
		y = sat(svf(v, 0, 8, r + tk * m[2] * 2.f, 1) * 1.5f, m[7]);
		break; }
	case S_XPERC: {
		float b = WB(ph[1] + v->sprev[0] * m[1] * 2.f * se[0]), a = WA(ph[0] + b * m[1] * 2.f * se[0]); se[0] *= sk[0]; v->sprev[0] = a;
		float tr = (nz * m[3] + (1.f - m[3]) * (v->t < 6 ? 1.f : 0)) * se[1]; se[1] *= sk[1];
		y = svf(v, 0, 8, a + tr * 1.5f, 1) * 1.5f;
		break; }
	case S_CLAP: case S_CLAPR: {
		int cl = v->stt == S_CLAP;
		if (v->sbLeft > 0 && (float)v->t >= (float)v->sbAt) {
			v->sbLeft--; se[0] = cl ? 1.f : 1.f - m[2] * 0.5f * (nz * 0.5f + 0.5f); v->sbRnd = (v->sbCnt - v->sbLeft) & 1 ? 1.f : -1.f;
			float g = v->sbGap; if (!cl) g *= 1.f + m[2] * nz * 0.8f;
			v->sbAt = v->t + (unsigned)(g > 8.f ? g : 8.f);
			if (!v->sbLeft) se[1] = cl ? m[5] * 1.2f : 0.7f;
		}
		float n = svf(v, 0, 8, nz, 1), e = se[0] + (v->sbLeft ? 0 : se[1]); se[0] *= sk[0]; if (!v->sbLeft) se[1] *= sk[1];
		float body = WA(ph[0]) * (cl ? m[6] : m[7]) * se[2]; se[2] *= sk[2];
		y = n * e * 1.4f + body;
		if (cl) side = n * se[0] * v->sbRnd * m[7] * 0.8f;   // SPREAD: the bursts alternate left and right
		else {   // a short room: a comb on the clap
			int L = (int)sk[6]; if (L > 2040) L = 2040;
			if (L < 4) L = 4;
			int r = v->ksW - L; if (r < 0) r += 2048;
			float d = v->ks[r]; v->ks[v->ksW] = y + d * (0.3f + m[6] * 0.55f) + DENORM; v->ksW = (v->ksW + 1) & 2047; y += d * m[6];
		}
		break; }
	case S_SNARE: {
		float body = (WA(ph[0]) + WB(ph[1]) * m[7]) * se[0]; se[0] *= sk[0];
		float sn = svf(v, 0, 8, nz, 2) * se[1] * m[2] * 1.6f; se[1] *= sk[1];
		float tk = ((v->t < 5 ? 1.f : 0) + nz * se[2]) * m[5]; se[2] *= sk[2];
		y = body * 0.8f + sn + tk;
		if (sk[3] > 0.f) y = (float)mfloor(y * sk[3] + 0.5f) * sk[4]; else y = sat(y, m[6] * 1.5f);   // COMP below centre, CRUSH above (hoisted)
		break; }
	case S_SHAKER: {
		v->gz[0] -= 1.f; if (v->gz[0] <= 0) { v->gz[0] = (1.f - m[3] * 0.95f) * 0.004f * SR * (0.5f + 0.5f * (nz * 0.5f + 0.5f)); v->gz[1] = 1.f; }   // grains
		v->gz[1] *= 0.995f;
		float g = svf(v, 2, 10, svf(v, 0, 8, nz, 2), 1) * (0.4f + 0.6f * v->gz[1]);
		float tk = WA(ph[0]) * se[0] * m[4]; se[0] *= sk[0];
		y = (g * 1.5f + tk) * (m[7] * 1.3f); side = y * (m[6] - 0.5f) * 1.6f; y *= 1.f - fabsf_(m[6] - 0.5f) * 0.6f;
		break; }
	case S_TICK: {
		int ty = pstep(m[0], 4); float tk;
		switch (ty) {
		case 0: tk = frc(ph[1]) < 0.5f ? 1.f : -1.f; break;                   // PULSE
		case 1: tk = frc(ph[1]) < 0.5f ? frc(ph[1]) * 4.f - 1.f : 0; break;   // HALF-SAW
		case 2: tk = nz; break;                                               // BURST
		default: tk = sinP(ph[1] * 3.f); break;                               // HF CLICK
		}
		tk *= se[0]; se[0] *= sk[0];
		y = svf(v, 0, 8, tk + WA(ph[0]) * m[5], 1) * 1.4f + tk * 0.3f;
		break; }
	case S_RISER: {
		float s = (WA(ph[0]) + WB(ph[1])) * 0.5f * (1.f - m[3]) + nz * m[3];
		y = svf(v, 0, 8, s, 1) * 1.3f;
		break; }
	case S_WPLUCK: {
		float a = WA(ph[0]), b = WB(ph[1]);
		y = svf(v, 0, 8, (a + b) * 0.5f, 0); side = (a - b) * m[6] * 0.4f;
		break; }
	case S_EXT: {   // the input, gated by its own envelope, and / or the wavetables played by that envelope
		float x = in * (m[0] * 4.f), ax = fabsf_(x);
		v->gz[0] = ax > v->gz[0] ? ax + (v->gz[0] - ax) * sk[0] : ax + (v->gz[0] - ax) * sk[1];
		float g = v->gz[0] > m[1] * 0.3f ? 1.f : 0.f; v->gz[1] += (g - v->gz[1]) * 0.01f;
		float car = (WA(ph[0]) + WB(ph[1])) * 0.5f * v->gz[0] * 2.f;
		y = svf(v, 0, 8, x * v->gz[1] * (1.f - m[2]) + car * m[2], 0);
		break; }
	// ---- extras
	case S_K808: {
		float a = sinP(ph[0]); a += (WA(ph[0]) - a) * m[4]; a += sinP(ph[1]) * m[5];
		float pu = (frc(ph[0]) < 0.5f ? 1.f : -1.f) * se[1] * m[2]; se[1] *= sk[0];
		float nn = nz * se[2] * m[7]; se[2] *= sk[1];
		float s = a + pu + nn; v->sz[0] += (s - v->sz[0]) * sk[2]; s = v->sz[0] + (s - v->sz[0]) * 0.15f;
		y = sat(s, m[3]);
		break; }
	case S_KFM: {
		float b = WB(ph[1] + v->sprev[0] * m[5] * 0.5f); v->sprev[0] = b;
		float a = WA(ph[0] + b * m[2] * 3.f * se[1]); se[1] *= sk[0];
		y = sat(a + nz * se[2] * m[6] * 1.5f, m[7]); se[2] *= sk[1];
		break; }
	case S_KSUB: {
		float c = (WB(ph[1]) * (1.f - m[6]) + nz * m[6]) * se[1] * m[5] * 1.5f; se[1] *= sk[0];
		y = sat(sinP(ph[0]) * m[0] + c, m[7]);
		break; }
	case S_SDRES: {
		float ex = nz * se[6] * (0.3f + m[6]); se[6] *= sk[6];
		float r = (svf(v, 0, 8, ex, 1) + svf(v, 2, 10, ex, 1) * 0.7f) * 3.f * m[2];
		float wn = svf(v, 4, 12, nz, 1) * se[3]; se[3] *= sk[3];
		y = r + wn * m[3] * 1.6f + WA(ph[0]) * m[7] * se[7]; se[7] *= sk[7];
		break; }
	case S_CYMB6: {
		float s = 0, w = 0.25f + m[5] * 0.5f, p[6];
		for (int k = 0; k < 6; k++) { p[k] = pulseBInv(ph[k], inc[k], sk[k], w); s += p[k]; }
		s = s * 0.22f + (p[0] * p[1] + p[2] * p[3] + p[4] * p[5]) * m[4] * 0.3f;
		s = s * (1.f - m[6] * 0.5f + m[6] * 0.5f * nz) + nz * m[3];
		float hp = svf(v, 0, 8, s, 2); y = svf(v, 2, 10, hp, 1) * 0.6f + hp * 0.4f;
		y = lp1(&v->sz[6], y, sk[6]); np = 6;
		break; }
	case S_MEMB: {
		float s = 0, up = 1.f;
		for (int k = 0; k < 4; k++) { float w = (k & 1 ? m[7] * 2.f : 2.f - m[7] * 2.f) * 0.5f * up; float o = k == 0 ? sinP(ph[0]) + (WA(ph[0]) - sinP(ph[0])) * m[5] : sinP(ph[k]); s += o * w * se[k]; se[k] *= sk[k]; up *= m[2] * 1.2f; }
		y = s * 0.7f + nz * se[4] * (m[0] * 0.8f + m[6]); se[4] *= sk[4]; np = 4;
		break; }
	case S_STRING: {
		float L = sk[0]; float rp = (float)v->ksW - L; if (rp < 0) rp += 2048.f;
		int r0 = (int)rp; float fr = rp - (float)r0; int r1 = (r0 + 1) & 2047; r0 &= 2047;   // (masked: never past the end)
		float d = v->ks[r0] + (v->ks[r1] - v->ks[r0]) * fr;
		float ex = (nz * (1.f - m[2]) + WA(ph[0]) * m[2]) * se[0]; se[0] *= sk[3];
		v->sz[2] += (ex - v->sz[2]) * sk[4]; ex = v->sz[2] - ex * m[5] * 0.5f;
		v->ksLp += (d - v->ksLp) * sk[2];
		float fb = hp1(&v->sz[0], v->ksLp, sk[5]) * sk[1];   // DC-blocked Karplus feedback loop
		if (m[6] > 0.01f) fb = mtanh(fb * (1.f + m[6] * 3.f)) * (1.f / (1.f + m[6] * 0.5f));
		v->ks[v->ksW] = ex + fb + DENORM; v->ksW = (v->ksW + 1) & 2047;
		y = hp1(&v->sz[1], d, sk[5]) * 1.2f + WA(ph[0]) * m[7] * 0.5f;
		break; }
	}
	for (int k = 0; k < np; k++) { ph[k] += inc[k]; if (ph[k] >= 1.f) ph[k] -= 1.f; }
	// the ADR envelope (release is the voice's fade, at A.REL)
	float amp;
	if (!v->aSt) { v->aE += v->aInc; if (v->aE >= 1.f) { v->aE = 1.f; v->aSt = 1; v->aSh = v->aShP = 1.f; } amp = v->aE; }
	else { if (!v->holdAmp) v->aE *= v->aDecC; float u = (float)(v->t & (CTRL - 1)) * (1.f / CTRL); amp = v->aShP + (v->aSh - v->aShP) * u; }
	v->sSide = side * amp;
	return y * amp;
}
