// ---------------------------------------------------------------- the COCKPIT (docs/UI.md): the main bottom screen
// Tabs CFG OSC SND FLT MOD AMP EFX MIX, each in sub-pages of 4 big dials; under them a 2x8 matrix: STEP (16 steps),
// MUTE (select / mute, Y + tap = solo) or 4D (8 tall pads: where you tap = velocity, sliding while held = pressure).
// The top screen follows the tab (wavetables, the structure's signal flow, the filter's curve, the mods, the envelope).
// Buttons (docs/UI.md): START play / stop, SELECT browser (hold: save), A play the track, B back / clear, X hold =
// SNIP LOOP (L + X: its length), Y = FUNC (copy, paste, clear, random, undo, redo, fill, tap; Y + D-pad: pattern /
// step page; hold Y alone: RELOAD), L hold = P-LOCK (L + tap a step, turn a dial), L / R tap = tabs, R hold = the
// matrix's mode, D-pad left / right = sub-page, up / down = track (holding a step: nudge / roll), circle pad =
// VARISPEED (x) and the master filter (y); L + circle pad = fine-tune the dial; ZL / ZR = track.
enum { CT_CFG, CT_OSC, CT_SND, CT_FLT, CT_MOD, CT_AMP, CT_EFX, CT_MIX, NCT };
static const char* CT_N[NCT] = {"CFG", "OSC", "SND", "FLT", "MOD", "AMP", "EFX", "MIX"};
enum { CK_T = 0, CK_M = 1, CK_L = 3, CK_LINK = 5, CK_X = 7, CK_D = 8, CK_F = 10, CK_SCK = 12, CK_ACT = 30, CK_OPT = 31, CK_PERF = 32, CK_NONE = -1 };
enum { A_MUTATE, A_MARK, A_RELOAD, A_SMP1, A_SMP2, A_SMP3, A_SMP4, A_RIFF, A_DBL, A_HALF, A_CLRLK, A_RSM1, A_RSM2, A_RSM3, A_RSM4, A_SD1, A_SD2, A_SD3, A_SD4 };
static const char* ACT_N[19] = {"MUTATE", "MARK", "RELOAD", "SMP 1", "SMP 2", "SMP 3", "SMP 4", "RIFF", "LEN x2", "LEN /2", "CLR LCK", "RSM 1", "RSM 2", "RSM 3", "RSM 4", "SD 1", "SD 2", "SD 3", "SD 4"};
static const char* ACT_H[19] = {"MUTATE: SHAKE UP THE TRACK'S STEPS AND SOUND (FUNC UNDO)", "MARK: REMEMBER EVERY KNOB AS IT IS", "RELOAD: BACK TO THE MARK (OR HOLD Y)",
	"SAMPLE THE INPUT (1 S) INTO USER 1", "SAMPLE THE INPUT (1 S) INTO USER 2", "SAMPLE THE INPUT (1 S) INTO USER 3", "SAMPLE THE INPUT (1 S) INTO USER 4", "RIFF: A 303 BASSLINE ON THE 303 TRACK",
	"DOUBLE LENGTH: COPIES STEPS + LOCKS", "HALVE TRACK LENGTH (STEPS STAY)", "CLEAR ALL P-LOCKS ON THIS TRACK",
	"RESAMPLE LIVE OUTPUT (1 S) INTO USER 1", "RESAMPLE LIVE OUTPUT (1 S) INTO USER 2", "RESAMPLE LIVE OUTPUT (1 S) INTO USER 3", "RESAMPLE LIVE OUTPUT (1 S) INTO USER 4",
	"LOAD SD .WAV INTO USER 1", "LOAD SD .WAV INTO USER 2", "LOAD SD .WAV INTO USER 3", "LOAD SD .WAV INTO USER 4"};
typedef struct { const char* nm; const char* full; signed char k[4]; short i[4]; } CSub;
#define T4(a, b, c, d) {CK_T, CK_T, CK_T, CK_T}, {a, b, c, d}
static const CSub CS_CFG[] = {
	{"SEQ", "SEQUENCE", T4(P_LEN, P_RATE, P_TSWING, P_CHOKE)},
	{"PLAY", "PLAY ORDER", T4(P_DIR, P_RNDSTP, P_GATE, P_DICE)},
	{"GEN", "GENERATIVE", {CK_T, CK_ACT, CK_ACT, CK_ACT}, {P_DRIFT, A_MUTATE, A_MARK, A_RELOAD}},
	{"EDIT", "SEQUENCE EDIT", {CK_ACT, CK_ACT, CK_ACT, CK_ACT}, {A_DBL, A_HALF, A_CLRLK, A_RIFF}},
	{"VOICE", "VOICE & PITCH", {CK_T, CK_T, CK_OPT, CK_OPT}, {P_LEGATO, P_SGLIDE, OPT_SCALE, OPT_KEY}},
	{"MIDI", "MIDI", {CK_LINK, CK_LINK, CK_LINK, CK_LINK}, {2, 3, 4, 5}},
	{"SYNC", "SYNC", {CK_LINK, CK_LINK, CK_LINK, CK_ACT}, {6, 0, 1, A_RIFF}},
	{"GROOVE", "TRANSPOSE, QUANTIZE, DRIFT, SWING", T4(P_TRANSP, P_QTIZE, P_DRIFT, P_TSWING)},
};
static const CSub CS_OSC[] = {
	{"OSC1", "OSC 1 (WT1)", T4(P_TABLE, P_POS, P_SCAN, P_STIME)},
	{"OSC1+", "OSC 1: SCAN MODE, OCTAVE, TUNE, FM", T4(P_O1SMODE, P_WOCT, P_TUNE, P_FM)},
	{"OSC2", "OSC 2 (WT2)", T4(P_O2TAB, P_O2POS, P_O2SCAN, P_O2STIME)},
	{"OSC2+", "OSC 2: LEVEL, PITCH, MODE", T4(P_O2, P_O2SEMI, P_O2FINE, P_O2SMODE)},
	{"NOISE", "NOISE", T4(P_NTYPE, P_NOISE, P_COLOR, P_NDEC)},
	{"TICK", "TICK", T4(P_TTYPE, P_TICK, P_TTONE, P_TDEC)},
	{"USER", "USER WAVETABLES: SAMPLE THE INPUT", {CK_ACT, CK_ACT, CK_ACT, CK_ACT}, {A_SMP1, A_SMP2, A_SMP3, A_SMP4}},
	{"RESMP", "RESAMPLE LIVE OUTPUT > USER 1-4", {CK_ACT, CK_ACT, CK_ACT, CK_ACT}, {A_RSM1, A_RSM2, A_RSM3, A_RSM4}},
	{"SD WT", "LOAD SD .WAV > USER 1-4", {CK_ACT, CK_ACT, CK_ACT, CK_ACT}, {A_SD1, A_SD2, A_SD3, A_SD4}},
};
static const CSub CS_SND[] = {
	{"STR", "SOUND STRUCTURE", T4(P_STRUCT, P_M1, P_M2, P_M3)},
	{"MAC", "MACROS 4-7", T4(P_M4, P_M5, P_M6, P_M7)},
	{"MAC+", "MACRO 8, LEGATO, GLIDE", {CK_T, CK_T, CK_T, CK_NONE}, {P_M8, P_LEGATO, P_SGLIDE, 0}},
	{"LYR", "LAYERS (STRUCTURE OFF)", T4(P_WAVE, P_BODY, P_SHAPE, P_DECAY)},
	{"LYR+", "LAYERS: PITCH, WAVE DECAY, CLAP BURST", T4(P_DROP, P_PTIME, P_WDEC, P_BURST)},
	{"NSE", "LAYERS: NOISE MODE, RES, LPF, CRUSH", T4(P_NMODE, P_RES, P_FILTER, P_CRUSH)},
	{"DRM", "SYRUP'S DRUMS", T4(P_SYR, P_SKIT, P_SSND, P_PENV)},
	{"DRM+", "SYRUP'S DRUMS: DECAY, TONE, DRIVE", T4(P_PDEC, P_SDEC, P_STONE, P_SDRV)},
	{"303", "303 / SQUELCH", T4(P_BASS, P_BWAVE, P_BCUT, P_BRES)},
	{"303+", "303: ENV, DECAY, ACCENT, GLIDE", T4(P_BENV, P_BDEC, P_BACC, P_GLIDE)},
};
static const CSub CS_FLT[] = {
	{"FILTER", "FILTER", T4(P_FTYPE, P_FCUT, P_FRES, P_FGAIN)},
	{"F.ENV", "FILTER ENVELOPE", T4(P_FATK, P_FDEC, P_FENV, P_FKEY)},
	{"DRIVE", "DRIVE AND CRUSH", {CK_T, CK_D, CK_T, CK_T}, {P_DRIVE, 0, P_CRUSH, P_FILTER}},
};
static const CSub CS_MOD[] = {
	{"VEL", "VELOCITY > 2 TARGETS", T4(P_V1D, P_V1A, P_V2D, P_V2A)},
	{"PRESS", "PRESSURE > 2 TARGETS", T4(P_P1D, P_P1A, P_P2D, P_P2A)},
	{"M.ENV", "MOD ENVELOPE / LFO", T4(P_MLOOP, P_MDEC, P_MDEST, P_MAMT)},
	{"M.ENV+", "MOD ENV: ATK, DELAY, TARGET 2", T4(P_MATK, P_MDEL, P_MDEST2, P_MAMT2)},
	{"4D+", "4D: VEL THRESH, PRESS SLEW, XY, WT FREE", T4(P_VTHRS, P_ASPD, P_XY, P_WTFREE)},
};
static const CSub CS_AMP[] = {
	{"ENV", "AMP ENVELOPE (ADR)", T4(P_AATK, P_ADEC, P_AREL, P_ACURV)},
	{"MIX", "LEVEL, PAN, SEND, INSERT BUS", T4(P_LEVEL, P_PAN, P_SEND, P_BUS)},
	{"CLIP", "CLIP, SIDECHAIN KEY, CHOKE, VELOCITY", T4(P_ACLIP, P_SCK, P_CHOKE, P_VEL)},
};
static const CSub CS_EFX[] = {
	{"INS 1", "INSERT 1", {CK_F, CK_F, CK_F, CK_F}, {FX_E1T, FX_E1A, FX_E1B, FX_E1C}},
	{"INS 2", "INSERT 2", {CK_F, CK_F, CK_F, CK_F}, {FX_E2T, FX_E2A, FX_E2B, FX_E2C}},
	{"REV", "REVERB AND DELAY", {CK_M, CK_M, CK_M, CK_M}, {M_VERB, M_VSIZE, M_DLY, M_DTIME}},
	{"DLY/SC", "DELAY FEEDBACK, SIDECHAIN", {CK_M, CK_F, CK_F, CK_SCK}, {M_DFB, FX_SCD, FX_SCR, 0}},
	{"EXT", "EXTERNAL IN (MIC / HEADSET)", {CK_F, CK_F, CK_F, CK_F}, {FX_INLV, FX_INBUS, FX_INSEND, FX_MCOMP}},
	{"COLOR", "COLOR (THE WHOLE MIX)", {CK_X, CK_X, CK_X, CK_X}, {X_ENS, X_TAPE, X_BITS, X_RATE}},
	{"COLOR+", "COLOR: DEPTH, TONES", {CK_X, CK_X, CK_X, CK_X}, {X_EDEPTH, X_VTONE, X_VDIFF, X_DTONE}},
	{"ROUTE", "EFX ROUTING & REVERB LO CUT", {CK_OPT, CK_OPT, CK_NONE, CK_NONE}, {OPT_EFXRT, OPT_RVLC, 0, 0}},
	{"SNIP", "AUDIO SNIP LOOP (1/1..1/128, HOLD X)", {CK_PERF, CK_PERF, CK_PERF, CK_PERF}, {3, 4, 5, 6}},
};
static const CSub CS_MIX[] = {
	{"FADERS", "MIXER: 8 TRACK FADERS", {CK_NONE, CK_NONE, CK_NONE, CK_NONE}, {0, 0, 0, 0}},
	{"MASTER", "MASTER: FILTER, RES, COMP, VOLUME", {CK_F, CK_F, CK_F, CK_M}, {FX_MFILT, FX_MRES, FX_MCOMP, M_VOL}},
	{"TEMPO", "TEMPO, SWING, MUTE MODE", {CK_M, CK_M, CK_OPT, CK_NONE}, {M_BPM, M_SWING, OPT_MUTE, 0}},
	{"PERF", "LIVE: RELEASE ALL, LENGTH ALL, MUTE BUS, VARI", {CK_PERF, CK_PERF, CK_PERF, CK_OPT}, {0, 1, 2, OPT_VARIP}},
};
static const CSub* CS[NCT] = {CS_CFG, CS_OSC, CS_SND, CS_FLT, CS_MOD, CS_AMP, CS_EFX, CS_MIX};
static const int CSN[NCT] = {8, 9, 10, 3, 5, 3, 9, 4};

static u32 gHeldKeys;
static int gCock = 1, gTab = CT_SND, gSub[NCT], gGrid, gCSel = -1;   // the cockpit, its tab, sub-pages, matrix mode, dial last touched
static int gBrowse, gBrowseSel; static float gSelT;
static int gSnipLatch;   // hands-free LOOP latch on EFX > SNIP (X button overrides while held)
static u8 gPadLatch;     // 4D pad latch bitmask (L + tap pad: hold voice + pressure)
// everything that's "being held right now": one struct, cleared whenever a modal opens or the screen changes, so
// nothing stays stuck (a held step, a hold timer, FUNC, P-LOCK, pressure, motion recording)
typedef struct { int lHeld, yHeld, holdStep, lUsed, rUsed, yUsed, recHold; float lT, rT, yT, recT; int mPar, mTrk, mCnt, mFull; float mBase; int padRoll; float padVel; } CockHeld;
static CockHeld CK = {0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0};
#define gLHeld CK.lHeld
#define gYHeld CK.yHeld
#define gHoldStep CK.holdStep
#define gLUsed CK.lUsed
#define gRUsed CK.rUsed
#define gYUsed CK.yUsed
#define gLT CK.lT
#define gRT CK.rT
#define gYT CK.yT
static float gOptV[4];   // option dials (scale, key) as 0..1
static int gPadY0[8];   // 4D pads: the touch's start
#define CT_H 22    // tabs 0..21
#define CP_Y 22    // sub-pages 22..45: [<] five pills [>], and which page of them
#define CP_H 24
#define CD_Y 46    // dials 46..133
#define CD_H 88
#define CM_Y 137   // the matrix: 137..236
#define CM_X 39
#define CM_W 35
#define CM_RH 52
#define CM_PH 48
static const char* GRID_N[3] = {"STEP", "MUTE", "4D"};

static Slot cSlot(int j) {
	Slot s = {0, "", "", 0, 0, 0, 0};
	if (gHoldStep >= 0 && gEdit >= 0 && !gLHeld) {   // holding a step: its velocity, nudge, roll, probability
		s.v = &gStepVal[j]; s.name = SK_N[j]; s.help = SK_H[j]; s.steps = j == 2 ? 8 : 0; s.kind = 2; s.idx = j; return s;
	}
	const CSub* c = &CS[gTab][gSub[gTab] % CSN[gTab]]; int k = c->k[j], i = c->i[j];
	switch (k) {
	case CK_T:
		if (gEdit >= 0 && gLHeld && i < NP && i != P_LEN && i != P_RATE) {   // P-LOCK: the dial sets this step's lock
			Lock* L = engLockFind(gSong.curPat, gTrk, gEdit, i); gLockVal[i] = L ? (float)L->val / 255.f : gSong.p[gTrk][i];
			s.v = &gLockVal[i]; s.name = PINFO[i].name; s.help = L ? "LOCKED ON THIS STEP (HOLD THE DIAL = UNLOCK)" : "TURN TO LOCK IT TO THIS STEP"; s.steps = PINFO[i].steps; s.kind = 9; s.idx = i; s.locked = L != 0;
		} else { s.v = &gSong.p[gTrk][i]; s.name = PINFO[i].name; s.help = PINFO[i].help; s.steps = PINFO[i].steps; s.kind = 0; s.idx = i; }
		if (i >= P_M1 && i <= P_M8 && engMacroName(gTrk, i - P_M1)[0]) { static char hb[4][40]; s.name = engMacroName(gTrk, i - P_M1); mm_str(hb[j], 40, s.name, ": A MACRO OF ", engStructName(pstep(gSong.p[gTrk][P_STRUCT], NSTRUCT))); s.help = hb[j]; }
		return s;
	case CK_M: s.v = &gSong.m[i]; s.name = MINFO[i].name; s.help = MINFO[i].help; s.steps = MINFO[i].steps; s.kind = 1; s.idx = i; return s;
	case CK_X: s.v = &gSong.x[i]; s.name = XINFO[i].name; s.help = XINFO[i].help; s.kind = 7; s.idx = i; return s;
	case CK_D: s.v = &gSong.dtype[gTrk]; s.name = "D.KIND"; s.help = "DRIVE KIND: SOFT, OD, FOLD, TAPE"; s.steps = 4; s.kind = 8; s.idx = gTrk; return s;
	case CK_F: { static char nm[4][8]; engFxName(i, nm[j]); s.v = &gSong.fx[i]; s.name = nm[j]; s.kind = 10; s.idx = i;
		s.steps = i == FX_E1T || i == FX_E2T ? NEFX : i == FX_INBUS ? 6 : 0;
		s.help = i == FX_E1T || i == FX_E2T ? "INSERT TYPE: 22 EFFECTS (TRACKS PICK IT WITH AMP > BUS)" : i == FX_INLV ? "INPUT LEVEL: THE MIC, OR A HEADSET MIC ON THE JACK" : i == FX_INBUS ? "INPUT BUS: DRY, EFX 1, EFX 2 (12 = 12-BIT)" : i == FX_INSEND ? "INPUT SEND: TO THE DELAY AND REVERB" : i == FX_MCOMP ? "MASTER COMPRESSOR: GLUE, OR HARDER AND LOUDER" : i == FX_SCD ? "SIDECHAIN DEPTH: HOW FAR THE KEYS DUCK THE REST" : i == FX_MFILT ? "MASTER FILTER: LEFT = LOW-PASS, RIGHT = HIGH-PASS" : "";
		return s; }
	case CK_SCK: s.v = &gSong.p[gTrk][P_SCK]; s.name = "SC KEY"; s.help = "SC KEY: THIS TRACK DUCKS EVERYTHING ELSE"; s.kind = 12; s.idx = gTrk; return s;
	case CK_L: s.v = &gSong.p[i][P_LEVEL]; s.name = gSong.name[i]; s.help = "LEVEL"; s.kind = 3; s.idx = i; return s;
	case CK_LINK: return slotP(PG_LINK, i);
	case CK_ACT: s.v = 0; s.name = ACT_N[i]; s.help = ACT_H[i]; s.kind = 30; s.idx = i; return s;
	case CK_OPT:
		if (i == OPT_EFXRT) {
			gOptV[j] = (float)(gSong.opt[i] % NEFXRT) / (float)(NEFXRT - 1);
			s.v = &gOptV[j]; s.name = "ROUTE"; s.help = "EFX BUS: PAR SER SER-M PAR-M SPLIT"; s.steps = NEFXRT; s.kind = 31; s.idx = i; return s;
		}
		if (i == OPT_RVLC) {
			gOptV[j] = (float)gSong.opt[i] / 100.f;
			s.v = &gOptV[j]; s.name = "RV.LO"; s.help = "REVERB LO CUT (KEEPS SUBS CLEAN)"; s.steps = 0; s.kind = 31; s.idx = i; return s;
		}
		if (i == OPT_MUTE) {
			gOptV[j] = (float)(gSong.opt[i] & 1);
			s.v = &gOptV[j]; s.name = "M.MODE"; s.help = "MUTE MODE: PTN (PADS PLAY) OR SND (ALL SILENT)"; s.steps = 2; s.kind = 31; s.idx = i; return s;
		}
		if (i == OPT_VARIP) {
			gOptV[j] = (float)(gSong.opt[i] & 1);
			s.v = &gOptV[j]; s.name = "VARI.P"; s.help = "VARISPEED: TEMPO ONLY OR TAPE (PITCH + TEMPO)"; s.steps = 2; s.kind = 31; s.idx = i; return s;
		}
		gOptV[j] = i == OPT_SCALE ? (float)(gSong.opt[i] % NSCALE) / (NSCALE - 1) : (float)(gSong.opt[i] % 12) / 11.f;
		s.v = &gOptV[j]; s.name = i == OPT_SCALE ? "SCALE" : "ROOT"; s.help = i == OPT_SCALE ? "SCALE: THE NOTES PADS PLAY" : "ROOT NOTE"; s.steps = i == OPT_SCALE ? NSCALE : 12; s.kind = 31; s.idx = i; return s;
	case CK_PERF:
		if (i == 0) { gOptV[j] = gPerfRel; s.v = &gOptV[j]; s.name = "REL.ALL"; s.help = "RELEASE ALL: SCALE ALL DECAY & RELEASE LIVE"; s.kind = 32; s.idx = 0; return s; }
		if (i == 1) { gOptV[j] = gPerfLen; s.v = &gOptV[j]; s.name = "LEN.ALL"; s.help = "LENGTH ALL: SHRINK ALL TRACK LENGTHS LIVE"; s.kind = 32; s.idx = 1; return s; }
		if (i == 2) { gOptV[j] = (float)(gMuteBus % 5) / 4.f; s.v = &gOptV[j]; s.name = "MUTE.B"; s.help = "MUTE BUS: CUT FX INPUT WHILE TAILS RING OUT"; s.steps = 5; s.kind = 32; s.idx = 2; return s; }
		if (i == 3) { gOptV[j] = (float)(gSnipDiv % NSNIP) / (float)(NSNIP - 1); s.v = &gOptV[j]; s.name = "LENGTH"; s.help = "SNIP LENGTH: 1/1..1/128 (HOLD X + D-PAD)"; s.steps = NSNIP; s.kind = 32; s.idx = 3; return s; }
		if (i == 4) { gOptV[j] = (float)(gSnipOn != 0); s.v = &gOptV[j]; s.name = "LOOP"; s.help = "SNIP LOOP: CAPTURE & REPEAT AUDIO (OR HOLD X)"; s.steps = 2; s.kind = 32; s.idx = 4; return s; }
		if (i == 5) { gOptV[j] = gSnipDepth; s.v = &gOptV[j]; s.name = "DEPTH"; s.help = "SNIP DEPTH: GATE AMOUNT INSIDE EACH SLICE"; s.kind = 32; s.idx = 5; return s; }
		gOptV[j] = gSnipBal;
		s.v = &gOptV[j]; s.name = "BAL"; s.help = "SNIP BALANCE: DRY (D63) TO WET (W63)"; s.kind = 32; s.idx = 6; return s;
	}
	return s;
}
static void cSlotSet(const Slot* s, float v) {
	if (s->kind == 32) {
		v = v < 0 ? 0 : v > 1 ? 1 : v;
		if (s->idx == 0) gPerfRel = v;
		else if (s->idx == 1) gPerfLen = v < 0.01f ? 0.01f : v;
		else if (s->idx == 2) gMuteBus = (int)(v * 4.f + 0.5f) % 5;
		else if (s->idx == 3) gSnipDiv = (int)(v * (float)(NSNIP - 1) + 0.5f) % NSNIP;
		else if (s->idx == 4) { gSnipLatch = v >= 0.5f ? 1 : 0; gSnipOn = gSnipLatch; }
		else if (s->idx == 5) gSnipDepth = v;
		else gSnipBal = v;
		return;
	}
	if (s->kind == 31) {
		v = v < 0 ? 0 : v > 1 ? 1 : v;
		if (s->idx == OPT_RVLC) { gSong.opt[s->idx] = (u8)(int)(v * 100.f + 0.5f); gChanged = 1; return; }
		int n = s->steps;
		gSong.opt[s->idx] = (u8)(int)(v * (float)(n - 1) + 0.5f);
		gChanged = 1; return;
	}
	if (s->kind == 0 && s->idx == P_STRUCT) {   // a new structure: its macros as designed
		int was = pstep(gSong.p[gTrk][P_STRUCT], NSTRUCT), now = pstep(v < 0 ? 0 : v > 1 ? 1 : v, NSTRUCT);
		if (now != was) { engStructPick(gTrk, now); gChanged = 1; if (gYHeld || !gPlaying) engAudition(gTrk, 0.85f); }
		return;
	}
	slotSet(s, v);
}
static void cFmt(const Slot* s, char* o) {
	if (s->kind == 31) {
		if (s->idx == OPT_EFXRT) { mm_str(o, 12, EFXRT_NAMES[gSong.opt[OPT_EFXRT] % NEFXRT], 0, 0); return; }
		if (s->idx == OPT_RVLC) {
			int lv = gSong.opt[OPT_RVLC];
			if (lv == 0) { mm_str(o, 12, "OFF", 0, 0); return; }
			float hz = 40.f * mm_exp2((float)lv / 100.f * 5.f);
			if (hz >= 1000.f) { int d = (int)(hz / 100.f + 0.5f), k = mm_itoa(d / 10, o); o[k++] = '.'; k += mm_itoa(d % 10, o + k); o[k++] = 'K'; o[k] = 0; }
			else { int k = mm_itoa((int)(hz + 0.5f), o); o[k++] = 'H'; o[k++] = 'Z'; o[k] = 0; }
			return;
		}
		if (s->idx == OPT_MUTE) { mm_str(o, 12, (gSong.opt[OPT_MUTE] & 1) ? "SND" : "PTN", 0, 0); return; }
		if (s->idx == OPT_VARIP) { mm_str(o, 12, (gSong.opt[OPT_VARIP] & 1) ? "TAPE" : "TEMPO", 0, 0); return; }
		static const char* KN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		mm_str(o, 12, s->idx == OPT_SCALE ? SCALE_NAMES[gSong.opt[s->idx] % NSCALE] : KN[gSong.opt[s->idx] % 12], 0, 0); return;
	}
	if (s->kind == 32) {
		if (s->idx == 0) {
			int p = (int)(mm_exp2((gPerfRel - 0.5f) * 4.f) * 100.f + 0.5f);
			int k = mm_itoa(p, o); o[k++] = '%'; o[k] = 0; return;
		}
		if (s->idx == 1) {
			int p = (int)(gPerfLen * 100.f + 0.5f);
			if (p < 1) p = 1;
			int k = mm_itoa(p, o); o[k++] = '%'; o[k] = 0; return;
		}
		if (s->idx == 2) {
			static const char* MB[5] = {"OFF", "IN 1", "IN 2", "SEND", "ALL"};
			mm_str(o, 12, MB[gMuteBus % 5], 0, 0); return;
		}
		if (s->idx == 3) { mm_str(o, 12, SNIP_NAMES[gSnipDiv % NSNIP], 0, 0); return; }
		if (s->idx == 4) { mm_str(o, 12, gSnipOn ? "ON" : "OFF", 0, 0); return; }
		if (s->idx == 5) { int k = mm_itoa((int)(gSnipDepth * 100.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
		int bi = (int)((gSnipBal - 0.5f) * 126.f + (gSnipBal >= 0.5f ? 0.5f : -0.5f));
		if (bi == 0) { mm_str(o, 12, "CTR", 0, 0); return; }
		o[0] = bi > 0 ? 'W' : 'D';
		mm_itoa(bi > 0 ? bi : -bi, o + 1);
		return;
	}
	if (s->kind == 30) { o[0] = 0; return; }
	slotFmt(s, o);
}
static void mutateTrack(float amt) { int m = gMutate; gMutate = 1; uiShake(amt); gMutate = m; }
static void cAction(int a) {
	switch (a) {
	case A_MUTATE: mutateTrack(0.6f); break;
	case A_MARK: markTake(); toast("MARKED: RELOAD (OR HOLD Y) COMES BACK HERE", 0); break;
	case A_RELOAD: markRevert(); break;
	case A_RIFF: riffGen(); break;
	case A_DBL: {
		int was = engTrackLen(gTrk), now = engTrackDouble(gSong.curPat, gTrk);
		if (now == was) toast("ALREADY 128 STEPS", 0);
		else { char nb[8]; mm_itoa(now, nb); gChanged = 1; toast("LEN x2 > ", nb); }
		break; }
	case A_HALF: {
		int was = engTrackLen(gTrk), now = was > 1 ? was / 2 : 1;
		gSong.p[gTrk][P_LEN] = (float)(now - 1) / (float)(NSTEP - 1); gChanged = 1;
		{ char nb[8]; mm_itoa(now, nb); toast("LEN /2 > ", nb); }
		break; }
	case A_CLRLK: {
		engLockClear(gSong.curPat, gTrk, -1, -1);
		Step* row = gSong.pat[gSong.curPat].s[gTrk]; for (int i = 0; i < NSTEP; i++) mm_set(row[i].lock, 0, NL);
		gChanged = 1; toast("TRACK LOCKS CLEARED", 0);
		break; }
	case A_RSM1: case A_RSM2: case A_RSM3: case A_RSM4:
		doResampleUser(a - A_RSM1); break;
	case A_SD1: case A_SD2: case A_SD3: case A_SD4:
		openWavPicker(a - A_SD1); break;
	default: {
		int k = a - A_SMP1;
		if (k < 0 || k > 3) break;
		if (gSong.fx[FX_INLV] < 0.005f && !engInputOn()) gSong.fx[FX_INLV] = 0.0f;
		engSampleTable(k); { char n[24]; mm_str(n, 24, "SAMPLING INTO USER ", k == 0 ? "1" : k == 1 ? "2" : k == 2 ? "3" : "4", " ..."); toast(n, 0); }
		gSong.p[gTrk][P_TABLE] = (float)(NTAB9 + k) / (NTAB - 1); gChanged = 1;
		break; }
	}
}

// ---- drawing
static void ring(int cx, int cy, int r0, int r1, float v, u32 on, u32 off, int bip) {   // a 270-degree ring, lit to v
	for (int j = -r1; j <= r1; j++) for (int i = -r1; i <= r1; i++) {
		int d2 = i * i + j * j; if (d2 > r1 * r1 || d2 < r0 * r0) continue;
		float ax = (float)(i < 0 ? -i : i), ay = (float)(j < 0 ? -j : j), a = ax > ay ? ay / (ax + 1e-6f) : ax / (ay + 1e-6f); a = a * (0.7854f + 0.273f * (1.f - a));
		if (ay > ax) a = 1.5708f - a;
		float ang = i >= 0 ? (j <= 0 ? 1.5708f - a : 1.5708f + a) : (j <= 0 ? -1.5708f + a : -1.5708f - a);
		float f = (ang + 2.3562f) / 4.7124f; if (f < 0 || f > 1) continue;
		int lit = bip ? (v >= 0.5f ? f >= 0.5f && f <= v : f <= 0.5f && f >= v) : f <= v;
		pset(cx + i, cy + j, lit ? on : off);
	}
}
static void drawDial(int j) {
	Slot s = cSlot(j); int x = j * 80, y = CD_Y, sel = gCSel == j;
	if (sel) rect(x + 1, y, 78, CD_H, 0x12161E);
	if (j > 0) rect(x, y + 4, 1, 80, C_LINE);
	if (s.kind == 30) {   // an action: a big button
		u32 bc = s.idx >= A_SMP1 && s.idx <= A_SMP4 && engSampleState() >= 0 && engSampleState() < 100 ? 0x5A1C1C : C_ELEV;
		rrect(x + 8, y + 18, 64, 52, bc); rframe(x + 8, y + 18, 64, 52, C_AMBER); text7C(x + 40, y + 40, s.name, C_WHITE);
		return;
	}
	if (!s.v) return;
	char val[16]; cFmt(&s, val);
	u32 col = s.kind == 1 ? C_AMBER : s.kind == 10 ? 0xB98CFF : s.kind == 7 ? 0xE08A5A : s.kind == 3 ? TCOL[s.idx] : s.kind == 2 ? C_GREEN : s.kind == 5 ? C_CYAN : gTab == CT_MOD ? C_GREEN : gTab == CT_SND || gTab == CT_AMP ? C_AMBER : TCOL[gTrk];
	if (s.kind == 9) col = s.locked ? C_WHITE : mix(C_BG, C_AMBER, 0.45f);
	if (s.kind == 0 && gTouchKind == 43 && CK.mPar == s.idx && gRec && gPlaying) col = C_REC;
	int bip = ((s.kind == 0 || s.kind == 9) && engParamBipolar(s.idx)) || (s.kind == 2 && s.idx == 1) || (s.kind == 10 && s.idx == FX_MFILT) || (s.kind == 5 && s.idx == 1) || (s.kind == 32 && (s.idx == 0 || s.idx == 6));
	char nm[12]; int k = 0; for (; s.name[k] && k < 10; k++) nm[k] = s.name[k]; nm[k] = 0;
	if (s.kind == 9 && s.locked) { rrect(x + 8, y + 4, 64, 11, C_WHITE); text7C(x + 40, y + 6, nm, C_DARK); }   // locked: inverted, like Elektron
	else text7C(x + 40, y + 6, nm, sel ? C_AMBER : C_DIM);
	if (s.kind == 0 && s.idx < NP && engParamHasLocks(gSong.curPat, gTrk, s.idx)) rect(x + 5, y + 7, 3, 3, C_AMBER);
	int cx = x + 40, cy = y + 43;
	ring(cx, cy, 20, 23, *s.v, col, 0x242C3A, bip);   // a thick 270-degree arc
	if (s.steps > 1 && s.steps <= 16) for (int q = 0; q < s.steps; q++) { float a = -2.3562f + 4.7124f * (float)q / (float)(s.steps - 1); pset(cx + (int)(mm_sin(a) * 26.f), cy - (int)(mm_sin(a + 1.5708f) * 26.f), C_LINE); }
	{ float a = -2.3562f + 4.7124f * *s.v, sx = mm_sin(a), sy = -mm_sin(a + 1.5708f);   // the needle
	  for (int q = 0; q <= 18; q++) { int px = cx + (int)(sx * (float)q), py = cy + (int)(sy * (float)q); rect(px, py, 2, 2, C_WHITE); } }
	rect(cx - 2, cy - 2, 5, 5, C_PANEL);   // the hub
	text(cx - slen(val) * 4, y + 73, val, C_WHITE);
}
static int isMixFaders(void) { return gTab == CT_MIX && (gSub[CT_MIX] % CSN[CT_MIX]) == 0 && gHoldStep < 0 && !gYHeld; }
static void drawMixFaders(void) {   // 8 thick vertical track faders right in the cockpit MIX tab
	for (int t = 0; t < NTRK; t++) {
		int x = t * 40, y = CD_Y, sel = t == gTrk, pmut = engMutedPat(t), gmut = engMutedGlob(t), mut = pmut || gmut, so = (gSolo >> t) & 1;
		int drag = gTouchKind == 48 && gTouchIdx == t;
		u32 tc = TCOL[t]; float v = gSong.p[t][P_LEVEL];
		if (sel) rect(x + 1, y, 38, CD_H, 0x12161E);
		if (t > 0) rect(x, y + 3, 1, CD_H - 6, C_LINE);
		char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 4; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		text7C(x + 20, y + 2, nm, sel ? C_WHITE : (mut && !so) ? C_LINE : tc);
		int tx = x + 8, ty = y + 13, tw = 24, th = 60;
		rect(tx, ty, tw, th, 0x0B0E13); frame(tx, ty, tw, th, drag ? C_WHITE : sel ? tc : C_LINE);
		for (int q = 1; q <= 3; q++) rect(tx + 2, ty + th * q / 4, tw - 4, 1, 0x161D28);
		int fh = (int)(v * (float)(th - 2));
		if (fh > 0) rect(tx + 1, ty + th - 1 - fh, tw - 6, fh, mix(C_BG, tc, (mut && !so) ? 0.25f : 0.65f));
		int mh = (int)(gLvl[t] * (float)(th - 2)); if (mh > th - 2) mh = th - 2;
		rect(tx + tw - 5, ty + 1, 4, th - 2, 0x10141C);
		if (mh > 0) rect(tx + tw - 5, ty + th - 1 - mh, 4, mh, engSilent(t) ? C_DIM : meterCol(gLvl[t], tc));
		int ky = ty + th - 4 - (int)(v * (float)(th - 8));
		rrect(x + 6, ky - 3, 28, 7, drag ? C_AMBER : C_WHITE);
		rect(x + 8, ky, 24, 1, C_DARK);
		char vl[6];
		if (so) mm_str(vl, 6, "SOLO", 0, 0);
		else if (gmut) mm_str(vl, 6, "GLOB", 0, 0);
		else if (pmut) mm_str(vl, 6, "MUTE", 0, 0);
		else mm_itoa((int)(v * 100.f + 0.5f), vl);
		text7C(x + 20, y + 76, vl, so ? C_SOLO : gmut ? C_AMBER : pmut ? C_DIM : C_TEXT);
	}
}
static void drawFuncBar(void) {   // Y held: FUNC
	static const char* F[8] = {"COPY", "PASTE", "CLEAR", "RANDOM", "UNDO", "REDO", "FILL", "TAP"};
	rect(0, CD_Y, BOTW, CD_H, C_BG);
	for (int b = 0; b < 8; b++) { int x = (b % 4) * 80 + 3, y = CD_Y + 1 + (b / 4) * 44, on = b == 6 && gFill;
		rrect(x, y, 74, 41, on ? C_CYAN : C_ELEV); rframe(x, y, 74, 41, C_CYAN); text7C(x + 37, y + 11, F[b], on ? C_DARK : C_WHITE);
		text7C(x + 37, y + 25, b < 2 ? (gHoldStep >= 0 ? "STEP" : "TRACK") : b == 2 ? "TRACK" : b == 3 ? "MUTATE" : b == 6 ? "HOLD" : "", C_DIM); }
}
static int stepPgShown(void) { int len = engTrackLen(gTrk), np = (len + 15) / 16; if (gStepPg >= np) gStepPg = 0; return gStepPg; }
static int stepPgView(void) { int pg = stepPgShown(); if (gPlaying && gHoldStep < 0 && gEdit < 0 && engTrackLen(gTrk) > 16) pg = gPlayStep[gTrk] / 16; return pg; }
static void drawMatrix(void) {
	rect(0, 134, BOTW, 1, C_LINE);
	{ u32 mc = gGrid == 2 ? C_PURPLE : gGrid == 1 ? C_CYAN : C_AMBER;   // the mode pill (tap = the next), REC under it
	  rrect(2, CM_Y, 34, CM_PH, C_ELEV); rframe(2, CM_Y, 34, CM_PH, mc); text7C(19, CM_Y + 14, GRID_N[gGrid], mc);
	  if (gGrid == 0) { int len = engTrackLen(gTrk), np = (len + 15) / 16; char p[6] = {(char)('1' + stepPgView()), '/', (char)('0' + np), 0}; text7C(19, CM_Y + 28, p, C_DIM); }
	  else text7C(19, CM_Y + 28, "PAD", C_DIM);
	  { float hp = gTouchKind == 45 && !CK.recHold ? CK.recT / 0.4f : 0; if (hp > 1) hp = 1;   // REC: hold it (a stray tap next to step 9 does nothing)
	    rrect(2, CM_Y + CM_RH, 34, CM_PH, gRec ? 0x3A1717 : C_PANEL); if (hp > 0) rect(3, CM_Y + CM_RH + CM_PH - 3, (int)(32.f * hp), 2, C_REC);
	    rframe(2, CM_Y + CM_RH, 34, CM_PH, gRec ? C_REC : C_LINE);
	    if (gRec) { rect(5, CM_Y + CM_RH + 15, 4, 4, C_REC); text7(11, CM_Y + CM_RH + 14, "REC", C_REC); }
	    else text7C(19, CM_Y + CM_RH + 14, "REC", C_DIM);
	    text7C(19, CM_Y + CM_RH + 28, "HOLD", mix(C_LINE, C_DIM, 0.7f)); }
	  rect(37, CM_Y - 1, 1, CM_RH + CM_PH + 2, C_LINE); }
	u32 c = TCOL[gTrk];
	if (gGrid == 0) {   // STEP: 16 steps of the track
		int len = engTrackLen(gTrk), pg = stepPgView(); const Step* st = gSong.pat[gSong.curPat].s[gTrk];
		for (int k = 0; k < 16; k++) {
			int i = pg * 16 + k, x = CM_X + (k % 8) * CM_W, y = CM_Y + (k / 8) * CM_RH, w = CM_W - 1;
			if (i >= len) { rrect(x, y, w, CM_PH, 0x0B0E13); continue; }
			int on = st[i].on, head = gPlaying && gPlayStep[gTrk] == i;
			int lk = 0; if (on) { lk = engStepHasLocks(gSong.curPat, gTrk, i); for (int q = 0; q < NL; q++) lk |= st[i].lock[q] != 0; }
			float vv = (float)st[i].vel / 127.f;
			rrect(x, y, w, CM_PH, on ? mix(C_PANEL, c, 0.4f + 0.6f * vv) : C_PANEL);
			rframe(x, y, w, CM_PH, head ? C_WHITE : lk ? C_AMBER : i == gEdit ? C_AMBER : C_LINE);
			char n[4]; mm_itoa(i + 1, n); text7(x + w - 4 - slen(n) * 7, y + CM_PH - 11, n, on ? C_DARK : C_DIM);
			if (lk) text7(x + 5, y + 4, "P", C_DARK);
		}
	} else if (gGrid == 1) {   // MUTE: select on top, ON / MUTE (ptn) / GLOB / SOLO below (hold or L: global, Y: solo)
		for (int t = 0; t < NTRK; t++) {
			int x = CM_X + t * CM_W, w = CM_W - 1, sel = t == gTrk; u32 tc = TCOL[t];
			int pmut = engMutedPat(t), gmut = engMutedGlob(t), so = (gSolo >> t) & 1;
			char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 4; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
			rrect(x, CM_Y, w, CM_PH, sel ? tc : mix(C_ELEV, tc, gFlash[t] * 0.4f)); rframe(x, CM_Y, w, CM_PH, sel ? C_WHITE : tc);
			text7C(x + w / 2, CM_Y + 20, nm, sel ? C_DARK : C_WHITE);
			rrect(x, CM_Y + CM_RH, w, CM_PH, so ? C_SOLO : gmut ? C_AMBER : pmut ? C_PANEL : tc);
			rframe(x, CM_Y + CM_RH, w, CM_PH, gmut ? C_WHITE : C_LINE);
			text7C(x + w / 2, CM_Y + CM_RH + 20, so ? "SOLO" : gmut ? "GLOB" : pmut ? "MUTE" : "ON", (so || gmut || !pmut) ? C_DARK : C_DIM);
		}
	} else {   // 4D: tall pads; where you tap = velocity (low = hard), sliding while held = pressure; L + tap = HOLD latch
		for (int t = 0; t < NTRK; t++) {
			int x = CM_X + t * CM_W, w = CM_W - 1, h = CM_RH + CM_PH, sel = t == gTrk; u32 tc = TCOL[t]; float pr = gPress[t];
			int lat = (gPadLatch >> t) & 1;
			rrect(x, CM_Y, w, h, mix(C_PANEL, tc, gFlash[t] * 0.35f)); rframe(x, CM_Y, w, h, lat ? C_CYAN : sel ? tc : C_LINE);
			rect(x + 2, CM_Y + 2, w - 4, 13, lat ? C_CYAN : tc);
			char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 4; k++) nm[k] = gSong.name[t][k]; nm[k] = 0; text7C(x + w / 2, CM_Y + 5, nm, C_DARK);
			int top = CM_Y + 18, ah = h - 22, fh = (int)(pr * (float)ah);
			if (fh > 0) { rect(x + 3, top + ah - fh, w - 6, fh, mix(C_PANEL, tc, 0.25f)); rect(x + 3, top + ah - fh, w - 6, 2, C_WHITE); }
			if (lat) text7C(x + w / 2, CM_Y + h - 12, "HOLD", C_CYAN);
		}
	}
}
static void drawBrowse(void);
static void drawCockpit(u32* bot) {
	FB = bot; FW = BOTW; rect(0, 0, BOTW, SCRH, C_BG);
	for (int t = 0; t < NCT; t++) {   // tabs: the active one solid amber
		int x = t * 40, on = t == gTab; rect(x, 0, 39, CT_H, on ? C_AMBER : C_PANEL);
		text7C(x + 20, 7, CT_N[t], on ? C_DARK : C_DIM);
	}
	{ int n = CSN[gTab], cur = gSub[gTab] % n, pg = cur / 5, first = pg * 5, npg = (n + 4) / 5;   // sub-pages: five at a time; [<] [>] step through them
	  rect(0, CP_Y + CP_H - 1, BOTW, 1, C_LINE);
	  for (int side = 0; side < 2; side++) { int x = side ? 296 : 1; rrect(x, CP_Y + 2, 23, 19, C_ELEV); rframe(x, CP_Y + 2, 23, 19, C_LINE); text7(x + 8, CP_Y + 8, side ? ">" : "<", C_TEXT); }
	  for (int k = first; k < first + 5 && k < n; k++) {
		int x = 26 + (k - first) * 54, on = k == cur;
		rrect(x + 1, CP_Y + 2, 52, 16, on ? (gTab == CT_MOD ? C_GREEN : C_AMBER) : C_PANEL);
		char nm[8]; int q = 0; for (; CS[gTab][k].nm[q] && q < 7; q++) nm[q] = CS[gTab][k].nm[q]; nm[q] = 0; text7C(x + 27, CP_Y + 6, nm, on ? C_DARK : C_DIM); }
	  if (npg > 1) for (int q = 0; q < npg; q++) rect(160 - npg * 5 + q * 10 + 2, CP_Y + 20, 6, 2, q == pg ? C_AMBER : C_LINE);   // page dots
	}
	if (gYHeld) drawFuncBar();
	else if (isMixFaders()) drawMixFaders();
	else for (int j = 0; j < 4; j++) drawDial(j);
	drawMatrix();
	if (gBrowse) drawBrowse();
}

// ---- the SELECT browser: the other screens, and the session / export menus
enum { BR_KITS, BR_SONG, BR_PADS, BR_XY, BR_LINK, BR_PROJ, BR_MIX, BR_WAV, NBR };
static const char* BR_N[NBR] = {"KITS & BEATS", "SONG & PERFORM", "PADS: NOTES, 16 LEVELS, REC", "XY PAD", "LINK & MIDI", "PROJECT (SESSIONS)", "MIXER (FADERS, M/S)", "WAV EXPORT & SD TABLES"};
static const int BR_PG[NBR] = {PG_KITS, PG_SONG, PG_PADS, PG_XY, PG_LINK, -1, PG_MASTER, -2};
#define BR_X 34
#define BR_Y 32
#define BR_W 252
#define BR_H 204
static void drawBrowse(void) {   // SELECT: a modal over the dimmed screen
	dimRect(0, 22, BOTW, SCRH - 22);
	rrect(BR_X, BR_Y, BR_W, BR_H, 0x131822); rframe(BR_X, BR_Y, BR_W, BR_H, C_AMBER); rframe(BR_X + 1, BR_Y + 1, BR_W - 2, BR_H - 2, C_AMBER);
	rect(BR_X + 2, BR_Y + 2, BR_W - 4, 20, C_ELEV); text7C(BR_X + BR_W / 2, BR_Y + 8, "SELECT: OPEN", C_AMBER);
	for (int i = 0; i < NBR; i++) { int y = BR_Y + 26 + i * 21, sel = i == gBrowseSel;
		if (sel) { rrect(BR_X + 6, y, BR_W - 12, 19, 0x3A2A12); rframe(BR_X + 6, y, BR_W - 12, 19, C_AMBER); }
		text7(BR_X + 12, y + 6, BR_N[i], sel ? C_WHITE : C_TEXT); }
	text7C(BR_X + BR_W / 2, BR_Y + BR_H - 10, "A: OPEN  B: CLOSE  HOLD SEL: SAVE", C_DIM);
}
static void cockReset(void) {   // a modal opened / the screen changed: let go of everything held
	if (CK.mPar >= 0 && CK.mCnt > 0) gSong.p[CK.mTrk][CK.mPar] = CK.mBase;
	if (CK.holdStep >= 0 || gEdit >= 0) closeStep();
	CK = (CockHeld){0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0}; gFill = 0; gStutLen = 0; gSnipOn = gSnipLatch; gRptMask = 0;
	for (int t = 0; t < NTRK; t++) gPress[t] = 0;
	gTouchKind = 0; gCSel = -1;
}
static void browseOpen(int i) {
	gBrowse = 0; cockReset();
	if (BR_PG[i] == -1) { menuOpen(MN_MAIN); return; }
	if (BR_PG[i] == -2) { menuOpen(MN_EXP); return; }
	gCock = 0; closeStep(); gPage = BR_PG[i]; gSel = -1; if (gPage == PG_MASTER) gScroll = gScrollT = (float)(PG_MASTER * 8);
	toast(BR_N[i], "  (B: BACK)");
}

// ---- input
static int cLockable(const Slot* s) { return s->kind == 0 && s->idx < NP && s->idx != P_LEN && s->idx != P_RATE && s->idx != P_STRUCT; }
static int cHoldOK(void) { return gHoldStep >= 0 && gEdit == gHoldStep; }
static float gDialAcc[4];   // a dial drag's leftover movement
static void cTouchDown(int x, int y) {
	gTouchX0 = x; gTouchY0 = y; gTouchLastY = y; gTouchT = 0; gTouchMoved = 0; gTouchKind = 0;
	if (gBrowse) { if (x >= BR_X && x < BR_X + BR_W && y >= BR_Y + 26 && y < BR_Y + 26 + NBR * 21) { gBrowseSel = (y - BR_Y - 26) / 21; gTouchKind = 40; } else if (x < BR_X || x >= BR_X + BR_W || y < BR_Y || y >= BR_Y + BR_H) gBrowse = 0; return; }
	if (y < CT_H) { gTab = x / 40; gCSel = -1; return; }
	if (y >= CP_Y && y < CP_Y + CP_H + 1) { int n = CSN[gTab], cur = gSub[gTab] % n;
		if (x < 26) gSub[gTab] = (cur + n - 1) % n; else if (x >= 294) gSub[gTab] = (cur + 1) % n;
		else { int k = (cur / 5) * 5 + (x - 26) / 54; if (k < n) gSub[gTab] = k; }
		gCSel = -1; return; }
	if (y >= CD_Y && y < CD_Y + CD_H - 2) {
		if (isMixFaders()) {
			int t = x / 40;
			if (t > 7) t = 7;
			selectTrack(t); gTouchKind = 48; gTouchIdx = t;
			float nv = 1.f - (float)(y - (CD_Y + 16)) / 54.f; gSong.p[t][P_LEVEL] = nv < 0 ? 0 : nv > 1 ? 1 : nv; gChanged = 1; return;
		}
		int j = x / 80; if (j > 3) j = 3;
		if (gYHeld) { gTouchKind = 41; gTouchIdx = ((y - CD_Y) / 44 > 1 ? 1 : (y - CD_Y) / 44) * 4 + j; return; }
		Slot s = cSlot(j);
		if (s.kind == 30) { gTouchKind = 42; gTouchIdx = s.idx; return; }
		if (!s.v) return;
		if ((gHeldKeys & K_B) && cLockable(&s)) { engLockClear(gSong.curPat, gTrk, -1, s.idx); gChanged = 1; toast("LOCKS CLEARED: ", s.name); return; }
		CK.mPar = -1; CK.mCnt = 0; CK.mFull = 0;
		if (gRec && gPlaying && gEdit < 0 && !gLHeld && cLockable(&s)) { CK.mPar = s.idx; CK.mTrk = gTrk; CK.mBase = *s.v; }
		gDialAcc[0] = gDialAcc[1] = gDialAcc[2] = gDialAcc[3] = 0; gTouchKind = 43; gTouchIdx = j; gCSel = j; gSelT = 2.f; return;
	}
	if (y >= CM_Y - 2) {
		if (x < CM_X - 3) { gTouchKind = y < CM_Y + CM_RH - 2 ? 44 : 45; CK.recT = 0; CK.recHold = 0; return; }   // the mode pill / REC (a 2 px no-man's-land before the grid)
		if (x < CM_X) return;
		int col = (x - CM_X) / CM_W; if (col > 7) col = 7;
		int row = (y - CM_Y) / CM_RH; if (row > 1) row = 1;
		if (gGrid == 0) {
			int si = stepPgView() * 16 + row * 8 + col;
			if (si >= engTrackLen(gTrk)) return;
			if (gLHeld) { openStep(si); gLUsed = 1; gTouchKind = 0; return; }   // L + a step: lock to it
			if ((gHeldKeys & K_B)) { Step* st = &gSong.pat[gSong.curPat].s[gTrk][si]; st->on = 0; engLockClear(gSong.curPat, gTrk, si, -1); mm_set(st->lock, 0, NL); gChanged = 1; toast("STEP CLEARED", 0); return; }
			gTouchKind = 46; gTouchIdx = si; gVelDrag = 0; mm_cpy(gRampWas, gSong.pat[gSong.curPat].s[gTrk], sizeof(gRampWas)); return;
		}
		if (gGrid == 1) {
			if (row == 0) { selectTrack(col); engAudition(col, 0.9f); return; }
			if (gYHeld) { gSolo ^= (u8)(1 << col); gYUsed = 1; toast(gSong.name[col], (gSolo >> col) & 1 ? " SOLO" : " SOLO OFF"); return; }
			if (gLHeld) { gLUsed = 1; toggleGlobMute(col); return; }
			gTouchKind = 49; gTouchIdx = col;
			return;
		}
		{ int h = CM_RH + CM_PH; float vel = 0.12f + 0.88f * (float)(y - CM_Y) / (float)h; vel = vel < 0.12f ? 0.12f : vel > 1 ? 1 : vel;   // 4D
		  u8 bit = (u8)(1 << col);
		  if ((gPadLatch & bit) && !gLHeld) {   // tap a latched pad: release hold
			gPadLatch &= (u8)~bit; gPress[col] = 0; engNoteOff(col); toast(gSong.name[col], " HOLD OFF"); return;
		  }
		  if (gLHeld) {
			gLUsed = 1;
			if (gPadLatch & bit) { gPadLatch &= (u8)~bit; gPress[col] = 0; engNoteOff(col); toast(gSong.name[col], " HOLD OFF"); return; }
			gPadLatch |= bit; gTouchKind = 47; gTouchIdx = col; gPadY0[col] = y; gPress[col] = 0; CK.padVel = vel; CK.padRoll = 0;
			if (col != gTrk) { gTrk = col; closeStep(); }
			engAuditionNote(col, vel, 60, 0); toast(gSong.name[col], " HOLD ON"); return;
		  }
		  gTouchKind = 47; gTouchIdx = col; gPadY0[col] = y; gPress[col] = 0; CK.padVel = vel; CK.padRoll = 0; if (col != gTrk) { gTrk = col; closeStep(); } liveHit(col, vel, -1, 0); }
	}
}
static void cTouchHeld(int x, int y, float dt) {
	gTouchT += dt;
	int dx = x - gTouchX0, dy = y - gTouchY0; if (dx * dx + dy * dy > 36) gTouchMoved = 1;
	if (gTouchKind == 43) {   // a dial: relative drag, no jumps
		Slot s = cSlot(gTouchIdx); float d = (float)(gTouchLastY - y) / 100.f;
		if (d != 0 && s.v) {
			float* acc = gDialAcc; float nv;
			if (s.steps > 40) {   // long ranges (LEN's 128 steps): one step per 5 px of a slow drag, a fast flick moves 3x
				int pd = gTouchLastY - y; float stp = 1.f / (float)(s.steps - 1);
				acc[gTouchIdx] += (float)pd * (pd > 6 || pd < -6 ? 3.f : 1.f);
				nv = *s.v; while (acc[gTouchIdx] >= 5.f) { nv += stp; acc[gTouchIdx] -= 5.f; } while (acc[gTouchIdx] <= -5.f) { nv -= stp; acc[gTouchIdx] += 5.f; }
				nv = quant(nv < 0 ? 0 : nv > 1 ? 1 : nv, s.steps); }
			else if (s.steps > 1) { acc[gTouchIdx] += d; float stp = 1.f / (float)(s.steps - 1), need = s.steps > 40 ? stp : stp < 0.2f ? 0.2f : stp;
				nv = *s.v; while (acc[gTouchIdx] >= need * 0.6f) { nv += stp; acc[gTouchIdx] -= need * 0.6f; } while (acc[gTouchIdx] <= -need * 0.6f) { nv -= stp; acc[gTouchIdx] += need * 0.6f; }
				nv = quant(nv < 0 ? 0 : nv > 1 ? 1 : nv, s.steps); }
			else nv = *s.v + d;
			cSlotSet(&s, nv);
		}
		gTouchLastY = y; gSelT = 2.f;
		if (gRec && gPlaying && CK.mPar >= 0 && gTouchMoved) {   // real-time P-Lock motion recording
			int mt = CK.mTrk, si = gPlayStep[mt];
			if (si >= 0 && si < NSTEP && gSong.pat[gSong.curPat].s[mt][si].on) {
				if (engLockSet(gSong.curPat, mt, si, CK.mPar, gSong.p[mt][CK.mPar])) { CK.mCnt++; gChanged = 1; }
				else if (!CK.mFull) { CK.mFull = 1; toast("LOCK POOL FULL (64)", 0); }
			}
		}
		if (!gTouchMoved && gTouchT >= 0.5f && s.kind == 9 && s.locked) { engLockClear(gSong.curPat, gTrk, gEdit, s.idx); toast("UNLOCKED ", s.name); gChanged = 1; gTouchKind = 0; }
	}
	if (gTouchKind == 48) { float nv = 1.f - (float)(y - (CD_Y + 16)) / 54.f; gSong.p[gTouchIdx][P_LEVEL] = nv < 0 ? 0 : nv > 1 ? 1 : nv; gChanged = 1; }
	if (gTouchKind == 46) {
		if (!gVelDrag && (dy > 6 || dy < -6) && dy * dy > 4 * dx * dx && gHoldStep < 0) gVelDrag = 1;   // straight up / down: the step's velocity
		if (gVelDrag) {
			Step* st = &gSong.pat[gSong.curPat].s[gTrk][gTouchIdx]; const Step* was = &gRampWas[gTouchIdx];
			int v0 = was->on ? was->vel : 100, v = v0 + (gTouchY0 - y) * 3 / 2; v = v < 1 ? 1 : v > 127 ? 127 : v;
			if (!st->on) { st->on = 1; if (!st->ratchet) st->ratchet = 1; if (!st->chance) st->chance = 100; }
			if (st->vel != v) { st->vel = (u8)v; gChanged = 1; char n[8]; mm_itoa(v, n); toast("VELOCITY ", n); }
		} else if (!gTouchMoved && gTouchT >= 0.3f && gHoldStep < 0) { openStep(gTouchIdx); gHoldStep = gTouchIdx; }   // hold: the dials are the step's
	}
	if (gTouchKind == 45 && !gTouchMoved) { CK.recT += dt; if (CK.recT >= 0.4f && !CK.recHold) { CK.recHold = 1; gRec ^= 1; toast(gRec ? "REC: HITS GO INTO THE PATTERN" : "REC OFF", 0); } }
	if (gTouchKind == 47) { float pr = (float)(gPadY0[gTouchIdx] - y) / 60.f; if (pr < 0) pr = -pr; gPress[gTouchIdx] = pr > 1 ? 1 : pr; }   // 4D: pressure
	if (gTouchKind == 49 && !gTouchMoved && gTouchT >= 0.4f) { toggleGlobMute(gTouchIdx); gTouchKind = 0; }   // hold mute pad: global mute
}
static void cTouchUp(void) {
	switch (gTouchKind) {
	case 40: browseOpen(gBrowseSel); break;
	case 41: {   // FUNC
		gYUsed = 1; int b = gTouchIdx;
		if (b == 0 || b == 1) {
			if (cHoldOK()) buttonPress(b + 1);
			else { static Step clip[NSTEP]; static int has; Step* row = gSong.pat[gSong.curPat].s[gTrk];
				if (b == 0) { mm_cpy(clip, row, sizeof(clip)); has = 1; toast("TRACK COPIED", 0); }
				else if (has) { mm_cpy(row, clip, sizeof(clip)); gChanged = 1; toast("TRACK PASTED", 0); } else toast("COPY A TRACK FIRST", 0); }
		}
		if (b == 2) { Step* row = gSong.pat[gSong.curPat].s[gTrk]; for (int i = 0; i < NSTEP; i++) { row[i].on = 0; engLockClear(gSong.curPat, gTrk, i, -1); } gChanged = 1; toast("TRACK CLEARED (FUNC UNDO)", 0); }
		if (b == 3) mutateTrack(0.6f);
		if (b == 4) histUndo(0);
		if (b == 5) histUndo(1);
		if (b == 6) gFill = 0;
		if (b == 7) { if (gTapN && gTime - gTapT[(gTapN - 1) & 3] > 2.f) gTapN = 0;
			gTapT[gTapN & 3] = gTime; gTapN++;
			if (gTapN >= 3) { int n = gTapN > 4 ? 4 : gTapN; float span = gTapT[(gTapN - 1) & 3] - gTapT[(gTapN - n) & 3]; float bpm = 60.f * (float)(n - 1) / span;
				if (bpm >= 40 && bpm <= 240) { engSetBpm((int)(bpm + 0.5f)); gChanged = 1; char nb[8]; mm_itoa((int)(bpm + 0.5f), nb); toast("TAP ", nb); } } else toast("TAP AGAIN", 0); }
		break; }
	case 42: cAction(gTouchIdx); break;
	case 43:
		if (CK.mPar >= 0) {
			if (CK.mCnt > 0) { gSong.p[CK.mTrk][CK.mPar] = CK.mBase; toast("MOTION LOCKED: ", PINFO[CK.mPar].name); }
			CK.mPar = -1; CK.mCnt = 0; CK.mFull = 0;
		}
		break;
	case 44: gGrid = (gGrid + 1) % 3; if (gGrid == 0) { int np = (engTrackLen(gTrk) + 15) / 16; (void)np; } toast("MATRIX: ", gGrid == 0 ? "STEPS" : gGrid == 1 ? "MUTE (HOLD/L: GLOBAL, Y: SOLO)" : "4D PADS (SLIDE = PRESSURE)"); break;
	case 45: if (!CK.recHold) toast("HOLD REC TO ARM / DISARM IT", 0); CK.recHold = 0; CK.recT = 0; break;
	case 46:
		if (gHoldStep >= 0) { gHoldStep = -1; if (!gLHeld) closeStep(); }
		else if (gVelDrag) gVelDrag = 0;
		else if (gTouchIdx < engTrackLen(gTrk)) { Step* s = &gSong.pat[gSong.curPat].s[gTrk][gTouchIdx]; s->on ^= 1; if (s->on) { if (!s->vel) s->vel = 100; if (!s->ratchet) s->ratchet = 1; if (!s->chance) s->chance = 100; if (!gPlaying) engAudition(gTrk, (float)s->vel / 127.f); } gChanged = 1; }
		break;
	case 47:
		CK.padRoll = 0;
		if (!((gPadLatch >> gTouchIdx) & 1)) { gPress[gTouchIdx] = 0; liveRelease(gTouchIdx); }
		else if (!gRpt) gRptMask &= ~(1u << gTouchIdx);
		break;
	case 49: togglePatMute(gTouchIdx); break;
	}
	gTouchKind = 0;
}
static int cockpitUpdate(const UiIn* in) {
	u32 d = in->down, h = in->held, u = in->up; float dt = in->dt; gHeldKeys = h;
	if (gBrowse) {   // the browser takes the buttons
		if (d & K_DDOWN) gBrowseSel = (gBrowseSel + 1) % NBR;
		if (d & K_DUP) gBrowseSel = (gBrowseSel + NBR - 1) % NBR;
		if (d & K_A) browseOpen(gBrowseSel);
		if (d & (K_B | K_SELECT)) gBrowse = 0;
	} else {
		// START: play / stop (hold it: stop and back to the top)
		if (d & K_START) transport();
		// SELECT: the browser; hold it: save the session
		static float selT; static int selUsed;
		if (d & K_SELECT) { selT = 0; selUsed = 0; }
		if (h & K_SELECT) { selT += dt; if (selT > 0.6f && !selUsed) { selUsed = 1; if (gSong.slot) sessSave(gSong.slot); else menuOpen(MN_SAVE); } }
		if ((u & K_SELECT) && !selUsed) { cockReset(); if (!gCock) { gCock = 1; toast("COCKPIT", 0); } else { gBrowse = 1; gBrowseSel = 0; } }
		// L: P-LOCK while held; a quick tap = the tab to the left
		if (d & K_L) { gLHeld = 1; gLT = 0; gLUsed = 0; }
		if (h & K_L) gLT += dt;
		if (u & K_L) { gLHeld = 0; if (!gLUsed && gLT < 0.3f && !(h & K_R)) { gTab = (gTab + NCT - 1) % NCT; gCSel = -1; if (!gCock) gCock = 1; } if (gEdit >= 0 && gHoldStep < 0) closeStep(); }
		// R: a quick tap = the next tab; hold = the matrix's mode
		if (d & K_R) { gRT = 0; gRUsed = 0; }
		if (h & K_R) { gRT += dt; if (gRT > 0.4f && !gRUsed) { gRUsed = 1; gGrid = (gGrid + 1) % 3; toast("MATRIX: ", GRID_N[gGrid]); } }
		if ((u & K_R) && !gRUsed) { if (gLHeld) { gLUsed = 1; gTab = (gTab + NCT - 1) % NCT; } else gTab = (gTab + 1) % NCT; gCSel = -1; if (!gCock) gCock = 1; }
		// Y: FUNC while held; held alone a while = RELOAD
		if (d & K_Y) { gYHeld = 1; gYT = 0; gYUsed = 0; }
		if (h & K_Y) { gYT += dt; if (gYT > 1.0f && !gYUsed && !in->touch) { gYUsed = 1; markRevert(); } }
		if (u & K_Y) { gYHeld = 0; gFill = 0; }
		if (gYHeld && in->touch && gTouchKind == 41 && gTouchIdx == 6) gFill = gPlaying;   // FUNC FILL: while held
		// X: true audio-buffer SNIP LOOP while held (L + X cycles length; hold X + D-pad changes length live)
		if ((d & K_X) && gLHeld) { gSnipDiv = (gSnipDiv + 1) % NSNIP; gLUsed = 1; toast("SNIP LENGTH: ", SNIP_NAMES[gSnipDiv]); }
		if ((d & K_X) && !gLHeld) { gSnipOn = 1; toast("SNIP LOOP ", SNIP_NAMES[gSnipDiv % NSNIP]); }
		if (u & K_X) gSnipOn = gSnipLatch;
		// A: play the track (records with REC); B: back
		if (d & K_A) liveHit(gTrk, 1.f, -1, 0);
		if (u & K_A) liveRelease(gTrk);
		if (d & K_B) {
			if (!gCock) { gCock = 1; cockReset(); }
			else if (gPadLatch) { for (int t = 0; t < NTRK; t++) if ((gPadLatch >> t) & 1) { gPress[t] = 0; engNoteOff(t); } gPadLatch = 0; toast("HOLD RELEASED", 0); }
			else if (gEdit >= 0 && !in->touch) { closeStep(); gHoldStep = -1; }
		}
		// the D-pad
		if ((h & K_X) && !gLHeld) {   // holding X + D-pad: change audio SNIP LOOP length live (1/1..1/128)
			if (d & (K_DLEFT | K_DDOWN)) { gSnipDiv = gSnipDiv > 0 ? gSnipDiv - 1 : 0; toast("SNIP ", SNIP_NAMES[gSnipDiv]); }
			if (d & (K_DRIGHT | K_DUP)) { gSnipDiv = gSnipDiv < NSNIP - 1 ? gSnipDiv + 1 : NSNIP - 1; toast("SNIP ", SNIP_NAMES[gSnipDiv]); }
		} else if (gTouchKind == 47 && gPlaying) {   // 4D pad held + D-pad: instant ratchet roll (L = triplet)
			int dir = (h & K_DLEFT) ? 1 : (h & K_DDOWN) ? 2 : (h & K_DRIGHT) ? 3 : (h & K_DUP) ? 4 : 0;
			int t = gTouchIdx;
			if (dir) {
				static const float RG[5] = {0, 2.f, 1.f, 0.5f, 0.25f};
				static const char* RN[5] = {"", "1/8", "1/16", "1/32", "1/64"};
				int trip = gLHeld ? 1 : 0;
				if (trip) gLUsed = 1;
				int code = dir | (trip << 3);
				float g = RG[dir] * (trip ? (2.f / 3.f) : 1.f);
				gRptG16 = g; gRptVel[t] = CK.padVel > 0.05f ? CK.padVel : 0.85f;
				if (!(gRptMask & (1u << t))) { gRptFrom[t] = engPos16() + g * 0.25; gRptMask |= 1u << t; }
				if (CK.padRoll != code) { CK.padRoll = code; toast(trip ? "ROLL T: " : "ROLL ", RN[dir]); }
			} else if (CK.padRoll) {
				CK.padRoll = 0;
				if (!gRpt) gRptMask &= ~(1u << t);
			}
		} else if (gYHeld) {   // FUNC + D-pad: patterns (left / right), step pages (up / down), BPM with the C-stick
			if (d & (K_DLEFT | K_DRIGHT)) { int cur = gQueuedPat >= 0 ? gQueuedPat : gSong.curPat, np = (cur + (d & K_DRIGHT ? 1 : NPAT - 1)) % NPAT; engPatternQueue(np); closeStep(); gChanged = 1; gYUsed = 1;
				char n[4]; mm_itoa(np + 1, n); toast(gPlaying ? "NEXT PATTERN: " : "PATTERN ", n); }
			if (d & (K_DUP | K_DDOWN)) { int np = (engTrackLen(gTrk) + 15) / 16; gStepPg = (gStepPg + (d & K_DDOWN ? 1 : np - 1)) % np; gYUsed = 1; }
		} else if (cHoldOK()) {   // holding a step: nudge and roll
			Step* st = editStep();
			if (st && (d & (K_DLEFT | K_DRIGHT))) { int n = st->nudge + (d & K_DRIGHT ? 8 : -8); st->nudge = (s8)(n < -60 ? -60 : n > 60 ? 60 : n); stepToVals(); gChanged = 1; }
			if (st && (d & (K_DUP | K_DDOWN))) { int r = st->ratchet + (d & K_DUP ? 1 : -1); st->ratchet = (u8)(r < 1 ? 1 : r > 8 ? 8 : r); stepToVals(); gChanged = 1; char n[4]; mm_itoa(st->ratchet, n); toast("ROLL ", n); }
		} else if (gCock) {
			if (d & K_DLEFT) { gSub[gTab] = (gSub[gTab] + CSN[gTab] - 1) % CSN[gTab]; gCSel = -1; }
			if (d & K_DRIGHT) { gSub[gTab] = (gSub[gTab] + 1) % CSN[gTab]; gCSel = -1; }
			if (d & K_DUP) selectTrack(gTrk - 1);
			if (d & K_DDOWN) selectTrack(gTrk + 1);
		} else { if (d & K_DUP) selectTrack(gTrk - 1); if (d & K_DDOWN) selectTrack(gTrk + 1); }
		if (d & K_ZL) selectTrack(gTrk - 1);
		if (d & K_ZR) selectTrack(gTrk + 1);
	}
	// circle pad: VARISPEED and the master filter, springing back (L held: fine-tune the dial instead)
	float cx = in->cx, cy = in->cy; if (cx * cx + cy * cy < 0.02f) cx = cy = 0;
	if (gLHeld && gCSel >= 0 && (cy || cx)) { Slot s = cSlot(gCSel); if (s.v) { float nv = *s.v + cy * dt * 0.15f; cSlotSet(&s, s.steps > 1 ? quant(nv, s.steps) : nv); gLUsed = 1; } gVari = 1.f; gPerfFilt = 0; }
	else { static int pushed; if (cx || pushed) gVari = cx >= 0 ? 1.f + cx : 1.f + cx * 0.5f; pushed = cx != 0; gPerfFilt = cy; }
	gXYx = gXYy = 0; if (gXYTouch) { gXYx = gXYtx; gXYy = gXYty; }
	// C-stick: the dial last touched
	if (gCSel >= 0 && gCock && (in->sy > 0.25f || in->sy < -0.25f)) { Slot s = cSlot(gCSel); if (s.v) { float nv = *s.v + in->sy * dt * (s.steps > 1 && s.steps < 40 ? 1.5f : 0.6f); cSlotSet(&s, s.steps > 1 ? quant(nv, s.steps) : nv); gSelT = 2.f; } }
	if (gSelT > 0) gSelT -= dt;
	// touch
	static int was;
	if (gCock || gBrowse) {
		if (in->touch && !was) cTouchDown(in->tx, in->ty);
		else if (in->touch && was) cTouchHeld(in->tx, in->ty, dt);
		else if (!in->touch && was) cTouchUp();
	} else {   // a page from the browser: its own touch
		if (in->touch && !was) touchDown(in->tx, in->ty);
		else if (in->touch && was) touchHeld(in->tx, in->ty, dt);
		else if (!in->touch && was) touchUp();
	}
	was = in->touch;
	if (gEdit >= 0) stepToVals();
	return 0;
}

// ---- the top screen: what the tab is about (the canvas under the sequencer)
static inline float usqrt(float x) { if (x <= 0) return 0; union { float f; u32 i; } u; u.f = x; u.i = 0x1FBD1DF5 + (u.i >> 1); return 0.5f * (u.f + x / u.f); }
static float uAtk(float v) { return 0.0005f + 0.002f * mm_exp2(v * 10.f) - 0.002f; }
static void lineTo(int x0, int y0, int x1, int y1, u32 c) {
	int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy); if (!n) { pset(x0, y0, c); return; }
	for (int i = 0; i <= n; i++) pset(x0 + dx * i / n, y0 + dy * i / n, c);
}
static void drawWave25(int x, int y, int w, int h, int tab, float pos, u32 c) {   // a wavetable in 2.5D: its frames stacked back, the playing one lit
	int fp = (int)(pos * (TFR - 1) + 0.5f);
	for (int f = TFR - 1; f >= 0; f--) {
		int ox = x + f * 2, oy = y + h - 12 - f * 2, ww = w - 34; u32 fc = f == fp ? c : mix(C_BG, c, 0.18f + 0.02f * (float)(TFR - f));
		int py = -1;
		for (int i = 0; i < ww; i += (f == fp ? 1 : 2)) { int k = i * TLEN / ww; int yy = oy - (int)(gTables[tab][f][k] * (float)(h / 3)); if (py >= 0 && f == fp) lineV(ox + i, py, yy, fc); else pset(ox + i, yy, fc); py = yy; }
	}
	int tw = slen(TABLE_SHORT[tab]) * 7 + 4; rect(x, y + h - 11, tw, 10, 0x0B0E13);
	text7(x + 2, y + h - 9, TABLE_SHORT[tab], c);
}
static void drawDiagram(int x, int y, int w, int h, const char* d, float lvl) {   // "[A] > [B] + [C] > [D]": boxes, arrows, pulsing with the level
	int bx = x + 4, by = y + h / 2 - 9; char tok[24]; int tn = 0, prevEnd = -1; int sep = 0;
	u32 bc = mix(C_LINE, C_AMBER, 0.35f + lvl * 0.65f);
	for (const char* p = d; ; p++) {
		if (*p == '[') { tn = 0; continue; }
		if (*p == ']') {
			tok[tn] = 0; int bw = tn * 7 + 8; if (bx + bw > x + w) { bx = x + 4; by += 24; prevEnd = -1; }
			if (prevEnd >= 0) { lineTo(prevEnd, by + 9, bx - 1, by + 9, sep == '+' ? C_DIM : bc); if (sep == '>') { pset(bx - 2, by + 8, bc); pset(bx - 2, by + 10, bc); pset(bx - 3, by + 7, bc); pset(bx - 3, by + 11, bc); } else text7(bx - 9, by + 5, sep == '+' ? "+" : sep == '*' ? "*" : "", C_DIM); }
			rect(bx, by, bw, 18, 0x12161E); frame(bx, by, bw, 18, bc); text7(bx + 4, by + 5, tok, C_TEXT);
			prevEnd = bx + bw; bx += bw + 12; sep = 0; tn = -1; continue;
		}
		if (!*p) break;
		if (tn >= 0 && tn < 22) { tok[tn++] = *p; continue; }
		if (*p == '>' || *p == '+' || *p == '*') sep = *p;
	}
}
static float fltMag(int type, float f, float fc, float res, float gain) {   // |H| of the voice filter at f (the TPT SVF's shapes)
	float w = f / fc, k = 2.f - 1.96f * res, w2 = w * w, den = (1.f - w2) * (1.f - w2) + k * k * w2, inv = 1.f / (den > 1e-9f ? den : 1e-9f);
	float lp = usqrt(inv), hp = w2 * lp, bp = k * w * lp, G = mm_exp2((gain - 0.5f) * 36.f / 6.0206f);
	switch (type) { case 1: return lp; case 2: return hp; case 3: return bp;
	case 4: { float r = 1.f + (G - 1.f) * lp; return r < 0 ? -r : r; } case 5: { float r = 1.f + (G - 1.f) * hp; return r < 0 ? -r : r; }
	case 7: return usqrt((1.f - w2) * (1.f - w2) * inv);
	default: return 1.f + (G - 1.f) * bp; }
}
static void drawContext(int x, int y, int w, int h) {
	rect(x, y, w, h, 0x0B0E13); frame(x, y, w, h, C_LINE);
	const float* P = gSong.p[gTrk]; u32 c = TCOL[gTrk];
	switch (gTab) {
	case CT_OSC: {
		drawWave25(x + 4, y + 2, w / 2 - 8, h - 4, pstep(P[P_TABLE], NTAB), P[P_POS], 0x00E5FF);
		drawWave25(x + w / 2 + 4, y + 2, w / 2 - 8, h - 4, pstep(P[P_O2TAB], NTAB), P[P_O2POS], C_AMBER);
		text7(x + w / 2 - 36, y + 3, "OSC 1", 0x00E5FF); text7(x + w - 40, y + 3, "OSC 2", C_AMBER);
		break; }
	case CT_SND: {
		int s = pstep(P[P_STRUCT], NSTRUCT); char l[40], n[4]; mm_itoa(s, n);
		if (s) { mm_str(l, 40, s < 10 ? "STR-0" : "STR-", n, ": "); int k = slen(l); mm_str(l + k, 30, engStructName(s), 0, 0); }
		else mm_str(l, 40, "LAYERS (NO STRUCTURE)", 0, 0);
		text7(x + 4, y + 3, l, c);
		drawDiagram(x + 2, y + 10, w - 4, h - 12, s ? engStructDiagram(s) : "[WAVE] + [BODY] + [NOISE] + [CLICK] > [FILT] > [DRIVE]", gLvl[gTrk]);
		break; }
	case CT_FLT: {
		int ty = pstep(P[P_FTYPE], NFTYPE); float fc = 20.f * mm_exp2(P[P_FCUT] * 9.966f), fe = fc * mm_exp2((P[P_FENV] - 0.5f) * 16.f); if (fe > 20000.f) fe = 20000.f; if (fe < 20.f) fe = 20.f;
		text7(x + 4, y + 3, FTYPE_NAMES[ty], c);
		for (int pass = 0; pass < 2; pass++) { int py = -1; float cut = pass ? fe : fc;
			if (!ty) { rect(x + 2, y + h / 2, w - 4, 1, C_DIM); break; }
			if (pass && (P[P_FENV] > 0.48f && P[P_FENV] < 0.52f)) break;
			for (int i = 0; i < w - 4; i += pass ? 3 : 1) {
				float f = 20.f * mm_exp2((float)i / (float)(w - 4) * 9.966f), m = fltMag(ty, f, cut, P[P_FRES], P[P_FGAIN]);
				float db = m > 1e-4f ? 6.0206f * mm_log2(m) : -80.f; int yy = y + h / 2 - (int)(db * (float)h / 60.f); if (yy < y + 1) yy = y + 1; if (yy > y + h - 2) yy = y + h - 2;
				if (pass) pset(x + 2 + i, yy, C_DIM); else { if (py >= 0) lineV(x + 2 + i, py, yy, c); py = yy; }
			} }
		break; }
	case CT_MOD: {
		static const int SL[6][2] = {{P_V1D, P_V1A}, {P_V2D, P_V2A}, {P_P1D, P_P1A}, {P_P2D, P_P2A}, {P_MDEST, P_MAMT}, {P_MDEST2, P_MAMT2}};
		static const char* SN[6] = {"VEL 1", "VEL 2", "PRS 1", "PRS 2", "M.EN1", "M.EN2"};
		for (int k = 0; k < 6; k++) { int yy = y + 2 + k * 12; char tn[16]; gFmtTrk = gTrk; engFmtParam(SL[k][0], P[SL[k][0]], tn, 16);
			int on = k == 4 ? 1 : k == 5 ? pstep(P[SL[k][0]], NMDEST + 1) != 0 : pstep(P[SL[k][0]], NMT) != 0; float a = (P[SL[k][1]] - 0.5f) * 2.f;
			text7(x + 4, yy, SN[k], on ? C_TEXT : C_DIM); text7(x + 50, yy, on ? tn : "OFF", on ? c : C_DIM);
			int bx = x + 140, bw = w - 150, mid = bx + bw / 2; rect(bx, yy + 3, bw, 2, 0x1E2532); rect(mid, yy, 1, 8, C_DIM);
			if (on) { int len = (int)(a * (float)(bw / 2)); if (len > 0) rect(mid, yy + 2, len, 4, c); else rect(mid + len, yy + 2, -len, 4, c);
				if (k >= 2 && k < 4) { int pl = (int)(a * gPress[gTrk] * (float)(bw / 2)); if (pl > 0) rect(mid, yy + 2, pl, 4, C_WHITE); else rect(mid + pl, yy + 2, -pl, 4, C_WHITE); } } }
		break; }
	case CT_AMP: {
		int gw = w - 110; float at = uAtk(P[P_AATK]), dc = 0.005f * mm_exp2(P[P_ADEC] * 10.f), rl = 0.03f * mm_exp2(P[P_AREL] * 7.4f), tot = at + dc * 0.6f + rl * 0.5f;
		int ax = x + 4 + (int)(at / tot * (float)gw); lineTo(x + 4, y + h - 4, ax, y + 6, c);
		int py = y + 6, dx = (int)(dc * 0.6f / tot * (float)gw);
		for (int i = 1; i <= dx; i++) { float u = (float)i / (float)(dx > 0 ? dx : 1), e = mm_exp2(-u * 6.f), r = usqrt(e), cv = P[P_ACURV] * 2.f, sh = cv <= 1 ? e + (r - e) * cv : r + (usqrt(r) - r) * (cv - 1.f);
			int yy = y + h - 4 - (int)(sh * (float)(h - 10)); lineV(ax + i, py, yy, c); py = yy; }
		lineTo(ax + dx, py, x + 4 + gw, y + h - 4, C_DIM); text7(x + 6, y + 3, "A D R", C_DIM);
		for (int t = 0; t < NTRK; t++) { int mx = x + w - 100 + t * 12, mh = (int)(gLvl[t] * (float)(h - 8)); rect(mx, y + 4, 8, h - 8, 0x12161E); rect(mx, y + h - 4 - mh, 8, mh, engSilent(t) ? C_DIM : meterCol(gLvl[t], TCOL[t])); }
		break; }
	case CT_EFX: {   // 5 CyDrums EFX bus routings: PAR, SER, SER-M, PAR-M, SPLIT + EXT IN + SC/IN meters
		char a[12], b[12], s1[20], s2[20]; engFmtFx(FX_E1T, gSong.fx[FX_E1T], a); engFmtFx(FX_E2T, gSong.fx[FX_E2T], b);
		mm_str(s1, 20, "I1 ", a, 0); mm_str(s2, 20, "I2 ", b, 0);
		int rt = gSong.opt[OPT_EFXRT] % NEFXRT;
		int ser = rt == EFXRT_SER || rt == EFXRT_SER_M;
		int revPost = rt == EFXRT_SER_M || rt == EFXRT_PAR_M || rt == EFXRT_SPLIT;
		int e1On = pstep(gSong.fx[FX_E1T], NEFX) != 0, e2On = pstep(gSong.fx[FX_E2T], NEFX) != 0;
		u32 bc = mix(C_LINE, C_AMBER, 0.35f + gLvlL * 0.65f);
		const char* end1 = revPost ? "MFX" : "REV/DLY";
		const char* end2 = revPost ? "+REV" : "OUT";
		if (ser) {
			int ym = y + 15;
			rect(x + 6, ym, 34, 18, 0x12161E); frame(x + 6, ym, 34, 18, bc); text7C(x + 23, ym + 5, "TRK", C_TEXT);
			lineTo(x + 40, ym + 9, x + 49, ym + 9, bc); pset(x + 48, ym + 8, bc); pset(x + 48, ym + 10, bc);
			rect(x + 50, ym, 72, 18, 0x12161E); frame(x + 50, ym, 72, 18, e1On ? bc : C_LINE); text7C(x + 86, ym + 5, s1, e1On ? C_TEXT : C_DIM);
			lineTo(x + 122, ym + 9, x + 131, ym + 9, bc); pset(x + 130, ym + 8, bc); pset(x + 130, ym + 10, bc);
			rect(x + 132, ym, 72, 18, 0x12161E); frame(x + 132, ym, 72, 18, e2On ? bc : C_LINE); text7C(x + 168, ym + 5, s2, e2On ? C_TEXT : C_DIM);
			lineTo(x + 204, ym + 9, x + 213, ym + 9, bc); pset(x + 212, ym + 8, bc); pset(x + 212, ym + 10, bc);
			rect(x + 214, ym, 56, 18, 0x12161E); frame(x + 214, ym, 56, 18, bc); text7C(x + 242, ym + 5, end1, C_TEXT);
			lineTo(x + 270, ym + 9, x + 279, ym + 9, bc); pset(x + 278, ym + 8, bc); pset(x + 278, ym + 10, bc);
			rect(x + 280, ym, 36, 18, 0x12161E); frame(x + 280, ym, 36, 18, bc); text7C(x + 298, ym + 5, end2, C_TEXT);
		} else {
			int y1 = y + 6, y2 = y + 28, ym = y + 17;
			rect(x + 6, ym, 50, 18, 0x12161E); frame(x + 6, ym, 50, 18, bc); text7C(x + 31, ym + 5, "TRACKS", C_TEXT);
			lineTo(x + 56, ym + 9, x + 64, ym + 9, bc); lineTo(x + 64, y1 + 9, x + 64, y2 + 9, bc);
			lineTo(x + 64, y1 + 9, x + 71, y1 + 9, e1On ? bc : C_LINE); lineTo(x + 64, y2 + 9, x + 71, y2 + 9, e2On ? bc : C_LINE);
			rect(x + 72, y1, 110, 18, 0x12161E); frame(x + 72, y1, 110, 18, e1On ? bc : C_LINE); text7C(x + 127, y1 + 5, s1, e1On ? C_TEXT : C_DIM);
			rect(x + 72, y2, 110, 18, 0x12161E); frame(x + 72, y2, 110, 18, e2On ? bc : C_LINE); text7C(x + 127, y2 + 5, s2, e2On ? C_TEXT : C_DIM);
			lineTo(x + 182, y1 + 9, x + 190, y1 + 9, e1On ? bc : C_LINE); lineTo(x + 182, y2 + 9, x + 190, y2 + 9, e2On ? bc : C_LINE);
			lineTo(x + 190, y1 + 9, x + 190, y2 + 9, bc); lineTo(x + 190, ym + 9, x + 199, ym + 9, bc);
			pset(x + 198, ym + 8, bc); pset(x + 198, ym + 10, bc); pset(x + 197, ym + 7, bc); pset(x + 197, ym + 11, bc);
			rect(x + 200, ym, 58, 18, 0x12161E); frame(x + 200, ym, 58, 18, bc); text7C(x + 229, ym + 5, end1, C_TEXT);
			lineTo(x + 258, ym + 9, x + 269, ym + 9, bc);
			pset(x + 268, ym + 8, bc); pset(x + 268, ym + 10, bc); pset(x + 267, ym + 7, bc); pset(x + 267, ym + 11, bc);
			rect(x + 270, ym, 38, 18, 0x12161E); frame(x + 270, ym, 38, 18, bc); text7C(x + 289, ym + 5, end2, C_TEXT);
		}
		{ char rb[16]; mm_str(rb, 16, "RT:", EFXRT_NAMES[rt], 0);
		  rrect(x + 240, y + 53, 68, 14, C_ELEV); rframe(x + 240, y + 53, 68, 14, C_AMBER); text7C(x + 274, y + 56, rb, C_AMBER); }
		if (gSnipOn) { char sb[16]; mm_str(sb, 16, "SNIP ", SNIP_NAMES[gSnipDiv % NSNIP], 0);
		  rrect(x + 150, y + 53, 84, 14, C_CYAN); rframe(x + 150, y + 53, 84, 14, C_WHITE); text7C(x + 192, y + 56, sb, C_DARK); }
		if (gSong.fx[FX_INLV] > 0.005f) { char e[48]; char bb[12]; engFmtFx(FX_INBUS, gSong.fx[FX_INBUS], bb); mm_str(e, 48, "[EXT IN] > [", bb, "]"); drawDiagram(x + 2, y + 48, gSnipOn ? 144 : 232, 24, e, gInMeter); }
		{ int mx = x + w - 40, mh = h - 16; float gr = 1.f - gScGR; rect(mx, y + 4, 10, mh, 0x12161E); rect(mx, y + 4, 10, (int)(gr * (float)mh), 0xFF3D71); text7C(mx + 5, y + h - 10, "SC", C_DIM);
		  int ix = x + w - 20, ih = (int)(gInMeter * (float)mh); rect(ix, y + 4, 10, mh, 0x12161E); rect(ix, y + 4 + mh - ih, 10, ih, 0x00E5FF); text7C(ix + 5, y + h - 10, "IN", C_DIM); }
		break; }
	case CT_CFG: {   // all 128 steps of every track
		for (int t = 0; t < NTRK; t++) { int len = engTrackLen(t); const Step* st = gSong.pat[gSong.curPat].s[t];
			for (int i = 0; i < NSTEP; i++) { int px = x + 3 + i * 3, py = y + 3 + t * ((h - 6) / NTRK); if (px + 2 > x + w) break;
				u32 cc = i >= len ? 0x0B0E13 : st[i].on ? TCOL[t] : (i & 15) == 0 ? 0x171D27 : 0x12161E; if (gPlaying && gPlayStep[t] == i) cc = C_WHITE;
				rect(px, py, 2, (h - 6) / NTRK - 1, cc); } }
		break; }
	default: {   // MIX: meters
		for (int t = 0; t < NTRK; t++) { int mx = x + 8 + t * 44, mh = (int)(gLvl[t] * (float)(h - 16)); rect(mx, y + 4, 24, h - 16, 0x12161E); rect(mx, y + h - 12 - mh, 24, mh, engSilent(t) ? C_DIM : meterCol(gLvl[t], TCOL[t]));
			char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 3; k++) nm[k] = gSong.name[t][k]; nm[k] = 0; text7(mx, y + h - 10, nm, C_DIM); }
		for (int ch = 0; ch < 2; ch++) { float n = ch ? gLvlR : gLvlL; int mx = x + w - 30 + ch * 12, mh = (int)(n * (float)(h - 16)); rect(mx, y + 4, 8, h - 16, 0x12161E); rect(mx, y + h - 12 - mh, 8, mh, meterCol(n, C_AMBER)); }
		}
	}
}
static void stepInspect(char* l, int n) {   // the held / edited step, in words: the details the pads don't show
	const Step* st = &gSong.pat[gSong.curPat].s[gTrk][gEdit]; char a[8], b[8], c[8], d[8], e[8];
	mm_itoa(gEdit + 1, a); mm_itoa(st->vel, b); mm_itoa(st->ratchet ? st->ratchet : 1, c); mm_itoa(st->chance > 100 ? 100 : st->chance ? st->chance : 100, d);
	int lk = engStepHasLocks(gSong.curPat, gTrk, gEdit); for (int q = 0; q < NL; q++) lk += st->lock[q] != 0; mm_itoa(lk, e);
	char t[64]; mm_str(t, 64, "STEP ", a, "  VEL "); int k = slen(t); mm_str(t + k, 64 - k, b, "  ROLL ", c); k = slen(t); mm_str(t + k, 64 - k, "  PROB ", d, "%"); k = slen(t);
	if (lk) mm_str(t + k, 64 - k, "  LOCKS ", e, 0);
	mm_str(l, n, t, 0, 0);
}
static int cockFooter(int fy) {   // the top screen's footer, for the cockpit: what's going on, then the keys that matter right now
	if (!gCock) return 0;
	int toast = gToastT > 0; char l[64];
	if (gLHeld) mm_str(l, 64, gEdit >= 0 ? "P-LOCK: TURN A DIAL (HOLD IT = UNLOCK)" : "P-LOCK: TAP A STEP, THEN TURN A DIAL", 0, 0);
	else if (gCSel >= 0 && gSelT > 0) { Slot s = cSlot(gCSel); char v[16]; cFmt(&s, v); mm_str(l, 64, s.name, " ", v); if (!toast) text7N(5, fy + 4, l, 41, C_AMBER); text7N(5, fy + 15, s.help, 41, C_DIM); return 1; }
	else if (gEdit >= 0) stepInspect(l, 64);
	else if (gYHeld) mm_str(l, 64, "FUNC: TAP A BUTTON (D-PAD: PATTERN / PAGE)", 0, 0);
	else if (gGrid == 2) mm_str(l, 64, "4D PADS: VEL+PRESS  D-PAD=ROLL  L=HOLD", 0, 0);
	else if (gGrid == 1) mm_str(l, 64, "MUTE: TAP=PTN  HOLD/L=GLOBAL  Y=SOLO", 0, 0);
	else { const CSub* c = &CS[gTab][gSub[gTab] % CSN[gTab]]; mm_str(l, 64, CT_N[gTab], " - ", c->full); }
	if (!toast) text7N(5, fy + 4, l, 41, gLHeld ? 0xFF2A85 : gEdit >= 0 ? C_WHITE : C_AMBER);
	int px = 5; const char* K[4]; const char* T[4]; u32 C[4]; int n = 0;
	#define PL(k, t, c) do { K[n] = k; T[n] = t; C[n] = c; n++; } while (0)
	if (gHoldStep >= 0) { PL("D-PAD", "NUDGE/ROLL", C_CYAN); PL("B", "+TAP CLEAR", C_REC); PL("L", "+DIAL LOCK", 0xFF2A85); }
	else if (gYHeld) { PL("D-PAD", "PATTERN", C_CYAN); PL("HOLD Y", "RELOAD", C_AMBER); }
	else if (gGrid == 1) { PL("Y", "+TAP SOLO", C_SOLO); PL("R", "HOLD: MODE", C_DIM); PL("SEL", "MENU", C_GREEN); }
	else if (gGrid == 2) { PL("A", "PLAY", C_GREEN); PL("R", "HOLD: MODE", C_DIM); PL("SEL", "MENU", C_GREEN); }
	else if (gRec && gPlaying) { PL("DIAL", "MOTION REC", C_REC); PL("B", "+DIAL CLR", C_AMBER); PL("X", "SNIP", C_AMBER); }
	else { PL("Y", "FUNC", C_CYAN); PL("L", "+TAP LOCK", 0xFF2A85); PL("X", "SNIP", C_AMBER); PL("SEL", "MENU", C_GREEN); }
	#undef PL
	for (int i = 0; i < n; i++) { int w = drawPillW(K[i], T[i]); if (px + w > 294) break; pill(px, fy + 15, K[i], T[i], C[i]); px += w; }
	return 1;
}
