// ---------------------------------------------------------------- Butter 4x5 2D Slideable Window UI (cockpit.inc)
// Symmetrical 4-row x 5-col 2D map with quick-jump rails, 3 simple control primitives (Fader, H-Bar, Btn),
// WYSIWYG canvases (FLT 2D curve, AMP ADR, 2x8 velocity STEPS, LOCKS, 8-track TRKS, MIX faders, 4D pads, XY),
// read-only top-screen 4x5 spatial compass, and Syrup-aligned conflict-free hardware controls:
//   X / ZR = Play/Stop | Y / ZL = Record (0.35s hold to arm, tap to disarm) | L/R tap = Slide Left/Right
//   L hold = P-Lock / Latch / Global Mute | R hold + D-Pad Up/Down = Jump Rows | A = Audition Track
//   B = Back / Release Hold / Clear Locks (+tap) | START = FUNC Overlay (hold: Sessions)
//   SELECT tap = Browser (hold: Save) | SELECT+X = Audio Snip Loop | SELECT+L/R = Undo/Redo | SELECT+Down = Panic
//   D-Pad Up/Down = Track | D-Pad Left/Right = Sub-page (or Nudge/Roll/Snip) | Circle Pad = VariSpeed / Master Filter

#define WROWS 4
#define WCOLS 5

enum { WR_SND = 0, WR_FXM = 1, WR_SEQ = 2, WR_PRF = 3 };
static const char* WR_N[WROWS] = {"SND", "FXM", "SEQ", "PRF"};

typedef enum {
	UI_FADER = 0,   // vertical drag (levels, macros, decays, FX)
	UI_HBAR  = 1,   // horizontal drag (bipolar auto-queried via engParamBipolar)
	UI_BTN   = 2,   // tap to toggle / cycle / trigger action
	UI_CANV  = 3    // direct WYSIWYG canvas
} UiCtrlKind;

typedef enum {
	DOM_NONE = -1,
	DOM_TRK  = 0,   // P_*   (per-track sound & seq)
	DOM_MST  = 1,   // M_*   (master)
	DOM_CLR  = 2,   // X_*   (global color)
	DOM_DRV  = 3,   // dtype[gTrk]
	DOM_FX   = 4,   // FX_*  (insert / master FX / ext in)
	DOM_OPT  = 5,   // OPT_* (global options)
	DOM_LINK = 6,   // PG_LINK slots (0..6)
	DOM_PERF = 7,   // live perf & snip (0..6)
	DOM_ACT  = 8,   // one-shot actions (A_*)
	DOM_STEP = 9,   // gStepVal[0..7]
	DOM_TC   = 10   // gSong.tc / gSong.tcStrength
} ParamDom;

enum {
	A_MUTATE, A_MARK, A_RELOAD,
	A_SMP1, A_SMP2, A_SMP3, A_SMP4,
	A_RIFF, A_DBL, A_HALF, A_CLRLK,
	A_RSM1, A_RSM2, A_RSM3, A_RSM4,
	A_SD1, A_SD2, A_SD3, A_SD4,
	A_CPYPG, A_SWPTK,
	A_SHFL, A_SHFR, A_EUCM, A_EUCP, A_EUCR,
	NACT
};
static const char* ACT_N[NACT] = {
	"MUTATE", "MARK", "RELOAD",
	"SMP 1", "SMP 2", "SMP 3", "SMP 4",
	"RIFF", "LEN x2", "LEN /2", "CLR LCK",
	"RSM 1", "RSM 2", "RSM 3", "RSM 4",
	"SD 1", "SD 2", "SD 3", "SD 4",
	"CPY PG", "SWP TK",
	"SHF <", "SHF >", "EUC -", "EUC +", "EUC R"
};
static const char* ACT_H[NACT] = {
	"MUTATE: SHAKE UP THE TRACK'S STEPS AND SOUND", "MARK: REMEMBER EVERY PARAMETER AS IT IS", "RELOAD: BACK TO THE MARK",
	"SAMPLE MIC / INPUT (1 S) INTO USER 1", "SAMPLE MIC / INPUT (1 S) INTO USER 2", "SAMPLE MIC / INPUT (1 S) INTO USER 3", "SAMPLE MIC / INPUT (1 S) INTO USER 4",
	"RIFF: GENERATE A 303 BASSLINE ON THIS TRACK", "DOUBLE LENGTH: COPIES STEPS + LOCKS UP TO 128", "HALVE TRACK LENGTH (STEPS STAY)", "CLEAR ALL P-LOCKS ON THIS TRACK",
	"RESAMPLE LIVE OUTPUT (1 S) INTO USER 1", "RESAMPLE LIVE OUTPUT (1 S) INTO USER 2", "RESAMPLE LIVE OUTPUT (1 S) INTO USER 3", "RESAMPLE LIVE OUTPUT (1 S) INTO USER 4",
	"LOAD SD .WAV INTO USER 1", "LOAD SD .WAV INTO USER 2", "LOAD SD .WAV INTO USER 3", "LOAD SD .WAV INTO USER 4",
	"COPY CURRENT 16-STEP PAGE + LOCKS TO NEXT PAGE", "SWAP ACTIVE TRACK WITH NEXT TRACK (SEL+L: UNDO)",
	"SHIFT THE TRACK ONE STEP LEFT (LOCKS GO WITH IT)", "SHIFT THE TRACK ONE STEP RIGHT (LOCKS GO WITH IT)",
	"EUCLID: ONE PULSE FEWER, SPREAD EVENLY", "EUCLID: ONE PULSE MORE, SPREAD EVENLY", "EUCLID: ROTATE THE PATTERN ONE STEP"
};
#define OPT_RVMUTE 200   // virtual option id -> bit 1 of gSong.opt[OPT_MUTE] (PRE vs POST reverb mute)
#define OPT_TUNEQ 201    // virtual option id -> bits 1..2 of gSong.opt[OPT_VARIP]: TUNE.Q FREE / SEMI / SCALE
#define OPT_AFILL 202    // virtual: gSong.autoFill (OFF 2B 4B 8B 16B)
#define OPT_GROOVE 203   // virtual: gSong.groove[gTrk]
#define OPT_SMTH 204     // virtual: gSong.smoothMask bit gTrk
#define OPT_BRAIN 205    // virtual: gSong.brainMask bit gTrk
#define OPT_ARP 206      // virtual: gSong.arpMode[gTrk] (OFF UP DN U/D RND STRM)
#define OPT_ARPR 207     // virtual: gSong.arpRate[gTrk] (1/16 1/8 1/32 1/16T 1/8T)
#define OPT_ARPS 208     // virtual: gSong.arpSpan[gTrk] (TRI 7TH OCT 2OCT 5TH)

typedef struct {
	const char* lbl;   // override label (0 = use engine/slot name)
	s8          dom;   // ParamDom
	u8          id;    // enum index within dom
	u8          kind;  // UiCtrlKind
} UiSlot;

typedef enum {
	VW_SLOTS = 0,
	VW_STRUC,
	VW_FLT,
	VW_AMP,
	VW_USR,
	VW_STEPS,
	VW_LOCKS,
	VW_LBARS,
	VW_TRKS,
	VW_CLIPS,
	VW_SONG,
	VW_MIX,
	VW_PANSND,
	VW_4D,
	VW_XY,
	VW_PUNCH,
	VW_SCENE,
	VW_BRWS
} ViewKind;

typedef struct {
	const char*   subNm;    // pill label when a section has >1 sub-page
	const char*   full;     // top-screen description
	u8            view;     // ViewKind
	u8            nSlots;   // 0..8
	UiSlot        slots[8];
} UiSub;

typedef struct {
	const char*   id;       // top rail label (4-5 chars)
	const char*   mini;     // 2-3 char minimap micro-code
	u8            nSub;
	const UiSub*  subs;
} UiSection;

// ---- Row 0: SND (STRUC | OSC | LAYR | FLT | AMP)
static const UiSub SUB_STRUC[] = {
	{"STRUC", "SOUND STRUCTURE + 8 MACROS", VW_STRUC, 4, {
		{0, DOM_TRK, P_STRUCT, UI_BTN}, {0, DOM_TRK, P_LEGATO, UI_BTN},
		{0, DOM_TRK, P_SGLIDE, UI_HBAR}, {"SCAN.R", DOM_TRK, P_WTFREE, UI_BTN},
		{0, DOM_NONE, 0, 0}, {0, DOM_NONE, 0, 0}, {0, DOM_NONE, 0, 0}, {0, DOM_NONE, 0, 0}
	}}
};
static const UiSub SUB_OSC[] = {
	{"O1", "OSC 1: WAVETABLE, SCAN, TUNE, FM", VW_SLOTS, 8, {
		{0, DOM_TRK, P_TABLE, UI_BTN}, {0, DOM_TRK, P_POS, UI_FADER},
		{0, DOM_TRK, P_SCAN, UI_HBAR}, {0, DOM_TRK, P_STIME, UI_FADER},
		{0, DOM_TRK, P_O1SMODE, UI_BTN}, {0, DOM_TRK, P_WOCT, UI_HBAR},
		{0, DOM_TRK, P_TUNE, UI_HBAR}, {0, DOM_TRK, P_FM, UI_FADER}
	}},
	{"O2", "OSC 2: LEVEL, WAVETABLE, PITCH, SCAN", VW_SLOTS, 8, {
		{0, DOM_TRK, P_O2, UI_FADER}, {0, DOM_TRK, P_O2TAB, UI_BTN},
		{0, DOM_TRK, P_O2POS, UI_FADER}, {0, DOM_TRK, P_O2SCAN, UI_HBAR},
		{0, DOM_TRK, P_O2STIME, UI_FADER}, {0, DOM_TRK, P_O2SEMI, UI_HBAR},
		{0, DOM_TRK, P_O2FINE, UI_HBAR}, {0, DOM_TRK, P_O2SMODE, UI_BTN}
	}},
	{"N/T", "NOISE COLOR + TICK TRANSIENT", VW_SLOTS, 8, {
		{0, DOM_TRK, P_NTYPE, UI_BTN}, {0, DOM_TRK, P_NOISE, UI_FADER},
		{0, DOM_TRK, P_COLOR, UI_FADER}, {0, DOM_TRK, P_NDEC, UI_FADER},
		{0, DOM_TRK, P_TTYPE, UI_BTN}, {0, DOM_TRK, P_TICK, UI_FADER},
		{0, DOM_TRK, P_TTONE, UI_FADER}, {0, DOM_TRK, P_TDEC, UI_FADER}
	}},
	{"USR", "USER WAVETABLES: MIC, RESAMPLE, SD .WAV", VW_USR, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_LAYR[] = {
	{"LYR", "CLASSIC LAYERS: WAVE, BODY, PITCH DROP", VW_SLOTS, 8, {
		{0, DOM_TRK, P_WAVE, UI_FADER}, {0, DOM_TRK, P_BODY, UI_FADER},
		{0, DOM_TRK, P_SHAPE, UI_FADER}, {0, DOM_TRK, P_DECAY, UI_FADER},
		{0, DOM_TRK, P_DROP, UI_FADER}, {0, DOM_TRK, P_PTIME, UI_FADER},
		{0, DOM_TRK, P_WDEC, UI_FADER}, {0, DOM_TRK, P_CLICK, UI_FADER}
	}},
	{"LYR+", "OSC2 DEC/FM, NOISE MODE, LPF, CRUSH", VW_SLOTS, 8, {
		{0, DOM_TRK, P_O2DEC, UI_FADER}, {0, DOM_TRK, P_O2FM, UI_FADER},
		{0, DOM_TRK, P_NMODE, UI_BTN}, {0, DOM_TRK, P_RES, UI_FADER},
		{0, DOM_TRK, P_BURST, UI_FADER}, {0, DOM_TRK, P_FILTER, UI_FADER},
		{0, DOM_TRK, P_CRUSH, UI_FADER}, {0, DOM_TRK, P_DRIVE, UI_FADER}
	}},
	{"DRM", "SYRUP DRUM CIRCUIT LAYER", VW_SLOTS, 8, {
		{0, DOM_TRK, P_SYR, UI_FADER}, {0, DOM_TRK, P_SKIT, UI_BTN},
		{0, DOM_TRK, P_SSND, UI_BTN}, {0, DOM_TRK, P_PENV, UI_FADER},
		{0, DOM_TRK, P_PDEC, UI_FADER}, {0, DOM_TRK, P_SDEC, UI_FADER},
		{0, DOM_TRK, P_STONE, UI_FADER}, {0, DOM_TRK, P_SDRV, UI_FADER}
	}},
	{"303", "SYRUP 303 / SQUELCH ACID LAYER", VW_SLOTS, 8, {
		{0, DOM_TRK, P_BASS, UI_FADER}, {0, DOM_TRK, P_BWAVE, UI_BTN},
		{0, DOM_TRK, P_BCUT, UI_FADER}, {0, DOM_TRK, P_BRES, UI_FADER},
		{0, DOM_TRK, P_BENV, UI_FADER}, {0, DOM_TRK, P_BDEC, UI_FADER},
		{0, DOM_TRK, P_BACC, UI_FADER}, {0, DOM_TRK, P_GLIDE, UI_FADER}
	}}
};
static const UiSub SUB_FLT[] = {
	{"FLT", "FILTER: CUT, RES, TYPE + ENVELOPE (CURVE ON TOP SCREEN)", VW_FLT, 8, {
		{0, DOM_TRK, P_FCUT, UI_FADER}, {0, DOM_TRK, P_FRES, UI_FADER},
		{0, DOM_TRK, P_FTYPE, UI_BTN}, {0, DOM_TRK, P_FGAIN, UI_HBAR},
		{0, DOM_TRK, P_FENV, UI_HBAR}, {0, DOM_TRK, P_FATK, UI_FADER},
		{0, DOM_TRK, P_FDEC, UI_FADER}, {0, DOM_TRK, P_FKEY, UI_HBAR}
	}},
	{"DRV", "DRIVE AND ITS KIND", VW_SLOTS, 2, {
		{0, DOM_TRK, P_DRIVE, UI_FADER}, {"D.KIND", DOM_DRV, 0, UI_BTN}
	}}
};
static const UiSub SUB_AMP[] = {
	{"ADR", "AMP ADR ENVELOPE + OUTPUT BUS", VW_AMP, 8, {
		{0, DOM_TRK, P_AATK, UI_FADER}, {0, DOM_TRK, P_ADEC, UI_FADER},
		{0, DOM_TRK, P_AREL, UI_FADER}, {0, DOM_TRK, P_ACURV, UI_HBAR},
		{0, DOM_TRK, P_LEVEL, UI_FADER}, {0, DOM_TRK, P_PAN, UI_HBAR},
		{0, DOM_TRK, P_SEND, UI_FADER}, {0, DOM_TRK, P_BUS, UI_BTN}
	}},
	{"DYN", "CLIP, SIDECHAIN KEY/RCV, CHOKE, VELOCITY", VW_SLOTS, 8, {
		{0, DOM_TRK, P_ACLIP, UI_FADER}, {"SC KEY", DOM_TRK, P_SCK, UI_FADER},
		{"SC.RCV", DOM_TRK, P_SCDUCK, UI_FADER}, {0, DOM_TRK, P_CHOKE, UI_BTN},
		{0, DOM_TRK, P_VEL, UI_FADER}, {0, DOM_TRK, P_VTHRS, UI_FADER},
		{0, DOM_TRK, P_ASPD, UI_FADER}, {"SCAN.R", DOM_TRK, P_WTFREE, UI_BTN}
	}}
};

// ---- Row 1: FX/M (M-ENV | V/PRS | INSFX | MSTR | COLOR)
static const UiSub SUB_MENV[] = {
	{"M-ENV", "MOD ENVELOPE / LFO (2 TARGETS + DELAY)", VW_SLOTS, 8, {
		{0, DOM_TRK, P_MLOOP, UI_BTN}, {0, DOM_TRK, P_MATK, UI_FADER},
		{0, DOM_TRK, P_MDEC, UI_FADER}, {0, DOM_TRK, P_MDEL, UI_FADER},
		{0, DOM_TRK, P_MDEST, UI_BTN}, {0, DOM_TRK, P_MAMT, UI_HBAR},
		{0, DOM_TRK, P_MDEST2, UI_BTN}, {0, DOM_TRK, P_MAMT2, UI_HBAR}
	}}
};
static const UiSub SUB_VPRS[] = {
	{"4D", "VELOCITY & PRESSURE MODULATION (4 LANES)", VW_SLOTS, 8, {
		{0, DOM_TRK, P_V1D, UI_BTN}, {0, DOM_TRK, P_V1A, UI_HBAR},
		{0, DOM_TRK, P_V2D, UI_BTN}, {0, DOM_TRK, P_V2A, UI_HBAR},
		{0, DOM_TRK, P_P1D, UI_BTN}, {0, DOM_TRK, P_P1A, UI_HBAR},
		{0, DOM_TRK, P_P2D, UI_BTN}, {0, DOM_TRK, P_P2A, UI_HBAR}
	}},
	{"4D+", "VEL THRESH, SLEW, XY, WT FREE, 3DS TILT", VW_SLOTS, 6, {
		{0, DOM_TRK, P_VTHRS, UI_FADER}, {0, DOM_TRK, P_ASPD, UI_FADER},
		{0, DOM_TRK, P_XY, UI_FADER}, {"SCAN.R", DOM_TRK, P_WTFREE, UI_BTN},
		{"TILT", DOM_PERF, 7, UI_BTN}, {"T.AMT", DOM_PERF, 8, UI_FADER},
		{0, DOM_NONE, 0, 0}, {0, DOM_NONE, 0, 0}
	}}
};
static const UiSub SUB_INSFX[] = {
	{"INS", "INSERT FX 1 & INSERT FX 2 (22 EFFECTS)", VW_SLOTS, 8, {
		{0, DOM_FX, FX_E1T, UI_BTN}, {0, DOM_FX, FX_E1A, UI_FADER},
		{0, DOM_FX, FX_E1B, UI_FADER}, {0, DOM_FX, FX_E1C, UI_FADER},
		{0, DOM_FX, FX_E2T, UI_BTN}, {0, DOM_FX, FX_E2A, UI_FADER},
		{0, DOM_FX, FX_E2B, UI_FADER}, {0, DOM_FX, FX_E2C, UI_FADER}
	}},
	{"RT/IN", "BUS ROUTING, REV LO-CUT & MUTE, EXT IN, SC", VW_SLOTS, 8, {
		{"ROUTE", DOM_OPT, OPT_EFXRT, UI_BTN}, {"RV.LO", DOM_OPT, OPT_RVLC, UI_FADER},
		{"RV.MT", DOM_OPT, OPT_RVMUTE, UI_BTN}, {0, DOM_FX, FX_INLV, UI_FADER},
		{0, DOM_FX, FX_INBUS, UI_BTN}, {0, DOM_FX, FX_INSEND, UI_FADER},
		{0, DOM_FX, FX_SCD, UI_FADER}, {0, DOM_FX, FX_SCR, UI_FADER}
	}}
};
static const UiSub SUB_MSTR[] = {
	{"MSTR", "TEMPO, SWING, MASTER FILTER, COMP, VERB", VW_SLOTS, 8, {
		{0, DOM_MST, M_BPM, UI_FADER}, {0, DOM_MST, M_SWING, UI_HBAR},
		{0, DOM_FX, FX_MFILT, UI_HBAR}, {0, DOM_FX, FX_MRES, UI_FADER},
		{0, DOM_FX, FX_MCOMP, UI_FADER}, {0, DOM_MST, M_VOL, UI_FADER},
		{0, DOM_MST, M_VERB, UI_FADER}, {0, DOM_MST, M_VSIZE, UI_FADER}
	}},
	{"DLY", "DELAY + LIVE PERFORMANCE MACROS", VW_SLOTS, 8, {
		{0, DOM_MST, M_DLY, UI_FADER}, {0, DOM_MST, M_DTIME, UI_BTN},
		{0, DOM_MST, M_DFB, UI_FADER}, {"REL.ALL", DOM_PERF, 0, UI_HBAR},
		{"LEN.ALL", DOM_PERF, 1, UI_FADER}, {"MUTE.B", DOM_PERF, 2, UI_BTN},
		{"M.MODE", DOM_OPT, OPT_MUTE, UI_BTN}, {"VARI.P", DOM_OPT, OPT_VARIP, UI_BTN}
	}},
	{"BUS", "MASTER BUS: COMP, PARALLEL DRIVE + BLEND, SIDECHAIN, FX DUCK", VW_SLOTS, 6, {
		{0, DOM_FX, FX_MCOMP, UI_FADER}, {0, DOM_FX, FX_MDRV, UI_FADER},
		{0, DOM_FX, FX_MBLD, UI_FADER}, {0, DOM_FX, FX_SCD, UI_FADER},
		{0, DOM_FX, FX_SCR, UI_FADER}, {0, DOM_FX, FX_FXDCK, UI_FADER}
	}}
};
static const UiSub SUB_COLOR[] = {
	{"COLOR", "MASTER COLOR: ENSEMBLE, TAPE, LO-FI, TONES", VW_SLOTS, 8, {
		{0, DOM_CLR, X_ENS, UI_FADER}, {0, DOM_CLR, X_EDEPTH, UI_FADER},
		{0, DOM_CLR, X_TAPE, UI_FADER}, {0, DOM_CLR, X_BITS, UI_FADER},
		{0, DOM_CLR, X_RATE, UI_FADER}, {0, DOM_CLR, X_VTONE, UI_FADER},
		{0, DOM_CLR, X_VDIFF, UI_FADER}, {0, DOM_CLR, X_DTONE, UI_FADER}
	}}
};

// ---- Row 2: SEQ (STEPS | LOCKS | GROOV | TRKS | SONG)
static const UiSub SUB_STEPS[] = {
	{"STEPS", "2x8 VELOCITY-BAR STEP SEQUENCER (1-128)", VW_STEPS, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_LOCKS[] = {
	{"STEP", "STEP INSPECTOR: VEL, NUDGE, ROLL, PROB, NOTE", VW_LOCKS, 8, {
		{0, DOM_STEP, 0, UI_FADER}, {0, DOM_STEP, 1, UI_HBAR},
		{0, DOM_STEP, 2, UI_BTN}, {0, DOM_STEP, 3, UI_FADER},
		{0, DOM_STEP, 4, UI_BTN}, {0, DOM_STEP, 5, UI_HBAR},
		{0, DOM_STEP, 6, UI_BTN}, {0, DOM_STEP, 7, UI_FADER}
	}},
	{"BARS", "16-STEP PARAMETER LOCK BARS (POS/TUNE/DEC/FM)", VW_LBARS, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_GROOV[] = {
	{"GROOV", "DIRECTION, SWING, DRIFT, TRANSPOSE, QUANTIZE", VW_SLOTS, 8, {
		{0, DOM_TRK, P_DIR, UI_BTN}, {0, DOM_TRK, P_RNDSTP, UI_FADER},
		{0, DOM_TRK, P_TSWING, UI_HBAR}, {0, DOM_TRK, P_DICE, UI_FADER},
		{0, DOM_TRK, P_DRIFT, UI_FADER}, {0, DOM_TRK, P_TRANSP, UI_HBAR},
		{0, DOM_TRK, P_QTIZE, UI_FADER}, {0, DOM_TRK, P_GATE, UI_FADER}
	}},
	{"EDIT", "LEN x2 /2, COPY PAGE, SWAP TRACK, LOCKS, RIFF", VW_SLOTS, 8, {
		{0, DOM_ACT, A_DBL, UI_BTN}, {0, DOM_ACT, A_HALF, UI_BTN},
		{0, DOM_ACT, A_CPYPG, UI_BTN}, {0, DOM_ACT, A_SWPTK, UI_BTN},
		{0, DOM_ACT, A_CLRLK, UI_BTN}, {0, DOM_ACT, A_RIFF, UI_BTN},
		{0, DOM_ACT, A_MUTATE, UI_BTN}, {0, DOM_ACT, A_RELOAD, UI_BTN}
	}},
	{"GEN", "SHIFT, EUCLID, RIFF, MUTATE, CLEAR LOCKS", VW_SLOTS, 8, {
		{0, DOM_ACT, A_SHFL, UI_BTN}, {0, DOM_ACT, A_SHFR, UI_BTN},
		{0, DOM_ACT, A_EUCM, UI_BTN}, {0, DOM_ACT, A_EUCP, UI_BTN},
		{0, DOM_ACT, A_EUCR, UI_BTN}, {0, DOM_ACT, A_RIFF, UI_BTN},
		{0, DOM_ACT, A_MUTATE, UI_BTN}, {0, DOM_ACT, A_CLRLK, UI_BTN}
	}},
	{"FEEL", "GROOVE, SMOOTH, BRAIN, A.FILL, ARP & CHAOS", VW_SLOTS, 8, {
		{"GROOVE", DOM_OPT, OPT_GROOVE, UI_BTN}, {"SMOOTH", DOM_OPT, OPT_SMTH, UI_BTN},
		{"BRAIN", DOM_OPT, OPT_BRAIN, UI_BTN}, {"A.FILL", DOM_OPT, OPT_AFILL, UI_BTN},
		{"ARP", DOM_OPT, OPT_ARP, UI_BTN}, {"A.RT", DOM_OPT, OPT_ARPR, UI_BTN},
		{"A.SP", DOM_OPT, OPT_ARPS, UI_BTN}, {"CHAOS", DOM_TRK, P_CHAOS, UI_FADER}
	}}
};
static const UiSub SUB_TRKS[] = {
	{"TRKS", "8 TRACKS: SELECT, PATTERN/GLOBAL MUTE, SOLO", VW_TRKS, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_CLIPS[] = {
	{"CLIPS", "8x8 ABLETON / FL CLIP & SCENE LAUNCHER", VW_CLIPS, 0, {{0, DOM_NONE, 0, 0}}},
	{"CHAIN", "PATTERNS P1-P8, PAT VOL & SONG CHAIN", VW_SONG, 0, {{0, DOM_NONE, 0, 0}}}
};

// ---- Row 3: PRF (MIX | 4D | XY/SN | BRWS | CFG)
static const UiSub SUB_MIX[] = {
	{"MIX", "8-TRACK VERTICAL MIXER FADERS + METERS", VW_MIX, 0, {{0, DOM_NONE, 0, 0}}},
	{"PAN/S", "8-TRACK PAN (BIPOLAR) & FX SEND", VW_PANSND, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_4D[] = {
	{"XY", "XY PADS: STRIKE HEIGHT = VELOCITY, X = P1, SLIDE UP/DOWN = P2", VW_4D, 0, {{0, DOM_NONE, 0, 0}}},
	{"NOTE", "NOTE PADS: X = A SCALE NOTE (8 ACROSS), SLIDE = GLIDE, UP/DOWN = P2", VW_4D, 0, {{0, DOM_NONE, 0, 0}}},
	{"ROLL", "ROLL PADS: X = ROLL SPEED (1/8..1/64), SLIDE UP/DOWN = ROLL VELOCITY", VW_4D, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_XY[] = {
	{"XY", "LIVE 2D XY PAD + QUICK SNIP LOOP", VW_XY, 0, {{0, DOM_NONE, 0, 0}}},
	{"SNIP", "AUDIO SNIP LOOP (1/1..1/128) & LIVE PERF", VW_SLOTS, 8, {
		{"LOOP", DOM_PERF, 4, UI_BTN}, {"LENGTH", DOM_PERF, 3, UI_BTN},
		{"DEPTH", DOM_PERF, 5, UI_FADER}, {"BAL", DOM_PERF, 6, UI_HBAR},
		{"REL.ALL", DOM_PERF, 0, UI_HBAR}, {"LEN.ALL", DOM_PERF, 1, UI_FADER},
		{"MUTE.B", DOM_PERF, 2, UI_BTN}, {"VARI.P", DOM_OPT, OPT_VARIP, UI_BTN}
	}},
	{"PUNCH", "PUNCH-IN FX: HOLD / LATCH / REC TO STEP LANE", VW_PUNCH, 0, {{0, DOM_NONE, 0, 0}}},
	{"SCENE", "PERFORMANCE SCENES: A / B CROSSFADER MORPH", VW_SCENE, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_BRWS[] = {
	{"BRWS", "KITS, PADS, SESSIONS, WAV EXPORT & LINK", VW_BRWS, 0, {{0, DOM_NONE, 0, 0}}}
};
static const UiSub SUB_CFG[] = {
	{"SETUP", "SCALE, KEY, OCTAVE, CLICK, COUNT-IN, MUTE", VW_SLOTS, 8, {
		{"SCALE", DOM_OPT, OPT_SCALE, UI_BTN}, {"KEY", DOM_OPT, OPT_KEY, UI_BTN},
		{"OCT", DOM_OPT, OPT_OCT, UI_BTN}, {"LEGATO", DOM_OPT, OPT_LEGATO, UI_BTN},
		{"CLICK", DOM_OPT, OPT_CLICK, UI_BTN}, {"COUNT", DOM_OPT, OPT_COUNT, UI_BTN},
		{"M.MODE", DOM_OPT, OPT_MUTE, UI_BTN}, {"TC", DOM_TC, 0, UI_BTN}
	}},
	{"MIDI", "SYRUP LINK, MIDI IN/OUT/CLOCK & NOTE MAP", VW_SLOTS, 8, {
		{0, DOM_LINK, 0, UI_BTN}, {0, DOM_LINK, 1, UI_HBAR},
		{0, DOM_LINK, 2, UI_BTN}, {0, DOM_LINK, 3, UI_BTN},
		{0, DOM_LINK, 4, UI_BTN}, {0, DOM_LINK, 5, UI_BTN},
		{0, DOM_LINK, 6, UI_BTN}, {"M.NOTE", DOM_TRK, P_MNOTE, UI_HBAR}
	}},
	{"TAP", "TAP: HIT THE CONSOLE OR THE MIC = A HIT AT THAT VELOCITY; TUNE.Q", VW_SLOTS, 4, {
		{0, DOM_PERF, 9, UI_BTN}, {0, DOM_PERF, 10, UI_FADER},
		{0, DOM_PERF, 11, UI_BTN}, {"TUNE.Q", DOM_OPT, OPT_TUNEQ, UI_BTN}
	}}
};

static const UiSection WGRID[WROWS][WCOLS] = {
	{
		{"STRUC", "STR", 1, SUB_STRUC},
		{"OSC",   "OSC", 4, SUB_OSC},
		{"LAYR",  "LYR", 4, SUB_LAYR},
		{"FLT",   "FLT", 2, SUB_FLT},
		{"AMP",   "AMP", 2, SUB_AMP}
	},
	{
		{"M-ENV", "MEN", 1, SUB_MENV},
		{"V/PRS", "V/P", 2, SUB_VPRS},
		{"INSFX", "INS", 2, SUB_INSFX},
		{"MSTR",  "MST", 3, SUB_MSTR},
		{"COLOR", "CLR", 1, SUB_COLOR}
	},
	{
		{"STEPS", "STP", 1, SUB_STEPS},
		{"LOCKS", "LCK", 2, SUB_LOCKS},
		{"GROOV", "GRV", 4, SUB_GROOV},
		{"TRKS",  "TRK", 1, SUB_TRKS},
		{"CLIPS", "CLP", 2, SUB_CLIPS}
	},
	{
		{"MIX",   "MIX", 2, SUB_MIX},
		{"4D",    "4D",  3, SUB_4D},
		{"XY/SN", "XY",  4, SUB_XY},
		{"BRWS",  "BRW", 1, SUB_BRWS},
		{"CFG",   "CFG", 3, SUB_CFG}
	}
};

// ---- 2D Slideable Window State (encapsulates all cockpit navigation, camera, holds, and focus)
typedef struct {
	int   row, col;                 // active cell: row 0..3, col 0..4
	int   subPage[WROWS][WCOLS];    // remembered sub-page per cell
	float camX, camY;               // snappy 3-frame eased position for minimap & transition cue
	int   dragSlot;                 // -1 if none
	int   focusSlot;                // focused/last-touched slot index (-1 if none)
	int   stepPage;                 // 0..7 for 128-step sequencer (synced with gStepPg)
	int   lockLane;                 // 0..3 (L_POS, L_TUNE, L_DEC, L_FM) on LOCKS > BARS
	int   funcOpen;                 // START FUNC overlay open
	int   dragAdr;                  // 0=A, 1=D, 2=R handle on AMP canvas
	int   snipLatch;                // hands-free LOOP latch on SNIP
	u8    padLatch;                 // 4D pad HOLD bitmask
	float helpT;                    // footer parameter help timer
	// transient hold / chord state (cleared cleanly by winResetHeld)
	int   lHeld, lUsed, rHeld, rUsed, selUsed, startUsed, yArmUsed, recTouchArm;
	int   ctrlAll; float caBase[NTRK];
	int   punchLatchMode;           // 1 = tapping Punch-In FX pads latches instead of momentary
	int   clrPaint, clrHoldUsed, cornUsed; float clrT, cornT;   // C held: COLOR PAINT (step taps flip COLOR); the corner button: tap pause / resume, hold stop   // L+R CONTROL ALL: this knob drag moves every track; their values at touch-down
	float lT, rT, selT, startT, yArmT, recTouchT;
	int   holdStep;
	int   mPar, mTrk, mCnt, mFull;  // live REC motion P-Lock recording state
	float mBase;
	int   padRoll;
	float padVel;
	int   padY0[NTRK], padX0[NTRK];
	float optBuf[8];
	float acc[8];
	// Option Picker Window (opens when tapping any multi-option cycling button)
	int    pickOpen;                // 0 = closed, 1 = UiSlot picker, 2 = custom (LEN/RATE/QTIZE/XY_X/XY_Y)
	UiSlot pickUs;
	int    pickSlotIdx;
	int    pickCustom;
	int    pickLock;                // 1 = apply as step P-lock on gEdit
	int    pickN;
	int    pickCur;
	int    pickSel;
	int    pickPage;
	// Clip Launcher state (8x8 Ableton / FL session grid)
	int    clipBank;                // 0 = scenes 1-4, 1 = scenes 5-8
	int    clipCurT;                // focused track column 0..7
	int    clipCurP;                // focused scene row 0..7
	int    clipDragT;               // drag-copy source track (-1 = none)
	int    clipDragP;               // drag-copy source pattern
	float  clipStopClk;             // double-tap timer for instant STOP ALL
} Window2DState;

static Window2DState gWin;
static u32 gHeldKeys;
static int gCock = 1;
static int gBrowse, gBrowseSel;

// ---- geometry constants (Bottom 320x240)
#define RAIL_W 34
#define RAIL_Y0 24
#define RAIL_RH 33
#define TOP_H 22
#define VP_X 34
#define VP_Y 22
#define VP_W 286
#define VP_H 218
#define SUB_H 20
#define TAB_W 57

static const UiSection* curSec(void) { return &WGRID[gWin.row][gWin.col]; }
static const UiSub* curSub(void) {
	const UiSection* sc = curSec();
	int sp = gWin.subPage[gWin.row][gWin.col];
	if (sp < 0 || sp >= sc->nSub) sp = 0;
	return &sc->subs[sp];
}
static int vpBodyY(void) { return VP_Y; }
static int vpBodyH(void) { return SCRH - VP_Y - (curSec()->nSub > 1 ? SUB_H : 0); }   // the page slider runs along the bottom

static void winJump(int col, int row) {
	if (row < 0) row = WROWS - 1;
	if (row >= WROWS) row = 0;
	if (col < 0) col = WCOLS - 1;
	if (col >= WCOLS) col = 0;
	if (gWin.mPar >= 0 && gWin.mCnt > 0) gSong.p[gWin.mTrk][gWin.mPar] = gWin.mBase;
	gWin.mPar = -1;
	gWin.mCnt = 0;
	gWin.mFull = 0;
	gWin.row = row;
	gWin.col = col;
	gWin.focusSlot = -1;
	gWin.dragSlot = -1;
	gWin.funcOpen = 0;
	gWin.pickOpen = 0;
	gValOvrT = 0;
	gCock = 1;
	gBrowse = 0;
}

static void cockInit(void) {
	mm_set(&gWin, 0, sizeof(gWin));
	gWin.row = WR_SND;
	gWin.col = 0;
	gWin.camX = 0.f;
	gWin.camY = 0.f;
	gWin.dragSlot = -1;
	gWin.focusSlot = -1;
	gWin.holdStep = -1;
	gWin.mPar = -1;
	gCock = 1;
	gBrowse = 0;
}

static void cockHeaderLoc(char* out, int max) {
	if (!gCock) {
		mm_str(out, max, PG_NAME[gPage], 0, 0);
		return;
	}
	mm_str(out, max, WR_N[gWin.row], ">", curSec()->id);
}

static void cockReset(void) {
	gWin.clrPaint = 0; gWin.clrHoldUsed = 0; gWin.clrT = 0;
	if (gWin.mPar >= 0 && gWin.mCnt > 0) gSong.p[gWin.mTrk][gWin.mPar] = gWin.mBase;
	if (gWin.holdStep >= 0 || gEdit >= 0) closeStep();
	gWin.lHeld = 0;
	gWin.lUsed = 0;
	gWin.rHeld = 0;
	gWin.rUsed = 0;
	gWin.selUsed = 0;
	gWin.startUsed = 0;
	gWin.yArmUsed = 0;
	gWin.recTouchArm = 0;
	gWin.lT = 0;
	gWin.rT = 0;
	gWin.selT = 0;
	gWin.startT = 0;
	gWin.yArmT = 0;
	gWin.recTouchT = 0;
	gWin.holdStep = -1;
	gWin.mPar = -1;
	gWin.mCnt = 0;
	gWin.mFull = 0;
	gWin.padRoll = 0;
	gWin.dragSlot = -1;
	gWin.focusSlot = -1;
	gWin.funcOpen = 0;
	gWin.pickOpen = 0;
	gFill = 0;
	gStutLen = 0;
	gSnipOn = gWin.snipLatch;
	gRptMask = 0;
	for (int t = 0; t < NTRK; t++) { gPress[t] = 0; gPressY[t] = 0; gPressXY[t] = 0; }
	gTouchKind = 0;
}

// ---- slot bridge: converts UiSlot -> unified Slot + get/set/fmt/bipolar
static Slot wMakeSlot(const UiSlot* us, int slotIdx) {
	Slot s = {0, "", "", 0, 0, 0, 0};
	int bi = slotIdx & 7;
	int i = us->id;
	switch (us->dom) {
	case DOM_TRK:
		if (gEdit >= 0 && gWin.lHeld && !gWin.ctrlAll && i < NP && i != P_LEN && i != P_RATE && i != P_STRUCT) {
			Lock* L = engLockFind(gSong.curPat, gTrk, gEdit, i);
			gLockVal[i] = L ? (float)L->val / 255.f : gSong.p[gTrk][i];
			s.v = &gLockVal[i];
			s.name = us->lbl ? us->lbl : PINFO[i].name;
			s.help = L ? "P-LOCKED ON THIS STEP (HOLD = UNLOCK)" : "ADJUST TO P-LOCK ON THIS STEP";
			s.steps = PINFO[i].steps;
			s.kind = 9;
			s.idx = i;
			s.locked = L != 0;
		} else {
			s.v = &gSong.p[gTrk][i];
			s.name = us->lbl ? us->lbl : PINFO[i].name;
			s.help = PINFO[i].help;
			s.steps = PINFO[i].steps;
			s.kind = 0;
			s.idx = i;
		}
		if (i >= P_M1 && i <= P_M8 && engMacroName(gTrk, i - P_M1)[0]) {
			static char hb[8][40];
			s.name = engMacroName(gTrk, i - P_M1);
			mm_str(hb[bi], 40, s.name, ": MACRO OF ", engStructName(pstep(gSong.p[gTrk][P_STRUCT], NSTRUCT)));
			s.help = hb[bi];
		}
		return s;
	case DOM_MST:
		s.v = &gSong.m[i];
		s.name = us->lbl ? us->lbl : MINFO[i].name;
		s.help = MINFO[i].help;
		s.steps = MINFO[i].steps;
		s.kind = 1;
		s.idx = i;
		return s;
	case DOM_CLR:
		s.v = &gSong.x[i];
		s.name = us->lbl ? us->lbl : XINFO[i].name;
		s.help = XINFO[i].help;
		s.kind = 7;
		s.idx = i;
		return s;
	case DOM_DRV:
		s.v = &gSong.dtype[gTrk];
		s.name = us->lbl ? us->lbl : "D.KIND";
		s.help = "DRIVE KIND: SOFT, OD, FOLD, TAPE";
		s.steps = 4;
		s.kind = 8;
		s.idx = gTrk;
		return s;
	case DOM_FX: {
		static char nm[8][8];
		engFxName(i, nm[bi]);
		s.v = i == FX_MDRV ? &gSong.mDrive : i == FX_MBLD ? &gSong.mBlend : i == FX_FXDCK ? &gSong.fxDuck : &gSong.fx[i];
		s.name = us->lbl ? us->lbl : nm[bi];
		s.kind = 10;
		s.idx = i;
		s.steps = (i == FX_E1T || i == FX_E2T) ? NEFX : i == FX_INBUS ? 6 : 0;
		s.help = (i == FX_E1T || i == FX_E2T) ? "INSERT TYPE: 22 EFFECTS (ROUTE VIA AMP > BUS)" :
			i == FX_INLV ? "EXTERNAL INPUT LEVEL (MIC / HEADSET)" :
			i == FX_INBUS ? "EXT INPUT BUS: DRY, EFX 1, EFX 2 (12-BIT)" :
			i == FX_INSEND ? "EXT INPUT SEND TO DELAY & REVERB" :
			i == FX_MCOMP ? "MASTER COMPRESSOR AMOUNT" :
			i == FX_MDRV ? "MASTER PARALLEL DRIVE (SOFT CLIP AFTER THE COMP)" :
			i == FX_MBLD ? "MASTER DRIVE BLEND: DRY TO DRIVEN" :
			i == FX_FXDCK ? "THE SIDECHAIN KEYS DUCK THE DELAY + REVERB RETURNS TOO" :
			i == FX_SCD ? "SIDECHAIN DUCKING DEPTH" :
			i == FX_SCR ? "SIDECHAIN RELEASE TIME" :
			i == FX_MFILT ? "MASTER FILTER: LEFT=LPF, RIGHT=HPF" :
			i == FX_MRES ? "MASTER FILTER RESONANCE" : "INSERT EFFECT PARAMETER";
		return s;
	}
	case DOM_LINK:
		return slotP(PG_LINK, i);
	case DOM_ACT:
		s.v = 0;
		s.name = us->lbl ? us->lbl : ACT_N[i];
		s.help = ACT_H[i];
		s.kind = 30;
		s.idx = i;
		return s;
	case DOM_OPT:
		s.kind = 31;
		s.idx = i;
		s.v = &gWin.optBuf[bi];
		if (i == OPT_EFXRT) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] % NEFXRT) / (float)(NEFXRT - 1);
			s.name = "ROUTE"; s.help = "EFX BUS ROUTING: PAR SER SER-M PAR-M SPLIT"; s.steps = NEFXRT;
		} else if (i == OPT_RVLC) {
			gWin.optBuf[bi] = (float)gSong.opt[i] / 100.f;
			s.name = "RV.LO"; s.help = "REVERB LO CUT (KEEPS LOWS CLEAN)"; s.steps = 0;
		} else if (i == OPT_MUTE) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] & 1);
			s.name = "M.MODE"; s.help = "MUTE MODE: PTN (PADS PLAY) OR SND (ALL SILENT)"; s.steps = 2;
		} else if (i == OPT_RVMUTE) {
			gWin.optBuf[bi] = (float)((gSong.opt[OPT_MUTE] >> 1) & 1);
			s.name = "RV.MT"; s.help = "REVERB MUTE: PRE (TAILS RING) OR POST (KILL WET)"; s.steps = 2;
		} else if (i == OPT_AFILL) {
			gWin.optBuf[bi] = (float)(gSong.autoFill % 5) / 4.f;
			s.name = "A.FILL"; s.help = "AUTO FILL: FILL STEPS PLAY IN THE LAST BAR OF EVERY 2 / 4 / 8 / 16"; s.steps = 5;
		} else if (i == OPT_GROOVE) {
			gWin.optBuf[bi] = (float)(gSong.groove[gTrk] % NGROOVE) / (float)(NGROOVE - 1);
			s.name = "GROOVE"; s.help = "THIS TRACK'S GROOVE TABLE: MPC54 MPC62 DILLA DRUNK PUSH PULL"; s.steps = NGROOVE;
		} else if (i == OPT_SMTH) {
			gWin.optBuf[bi] = (float)((gSong.smoothMask >> gTrk) & 1);
			s.name = "SMOOTH"; s.help = "MOTION SMOOTH: LOCKS GLIDE TO THE NEXT LOCKED STEP"; s.steps = 2;
		} else if (i == OPT_BRAIN) {
			gWin.optBuf[bi] = (float)((gSong.brainMask >> gTrk) & 1);
			s.name = "BRAIN"; s.help = "FOLLOW BRAIN: THE PATTERN'S TRANSPOSE (CHAIN > BRN) MOVES THIS TRACK'S NOTES"; s.steps = 2;
		} else if (i == OPT_ARP) {
			gWin.optBuf[bi] = (float)(gSong.arpMode[gTrk] % NARP) / (float)(NARP - 1);
			s.name = "ARP"; s.help = "ARPEGGIATOR (SYNCED TO SCALE & BRAIN): OFF UP DN U/D RND STRM"; s.steps = NARP;
		} else if (i == OPT_ARPR) {
			gWin.optBuf[bi] = (float)(gSong.arpRate[gTrk] % NARPR) / (float)(NARPR - 1);
			s.name = "A.RT"; s.help = "ARPEGGIATOR RATE: 1/16, 1/8, 1/32, 1/16T, 1/8T"; s.steps = NARPR;
		} else if (i == OPT_ARPS) {
			gWin.optBuf[bi] = (float)(gSong.arpSpan[gTrk] % NARPS) / (float)(NARPS - 1);
			s.name = "A.SP"; s.help = "ARPEGGIATOR CHORD / SPAN: TRI, 7TH, OCT, 2OCT, 5TH"; s.steps = NARPS;
		} else if (i == OPT_TUNEQ) {
			gWin.optBuf[bi] = (float)(TUNEQ(gSong.opt[OPT_VARIP]) % 3) / 2.f;
			s.name = "TUNE.Q"; s.help = "TUNE QUANTIZE: FREE, SEMITONES, OR THE SCALE + KEY (SETUP)"; s.steps = 3;
		} else if (i == OPT_VARIP) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] & 1);
			s.name = "VARI.P"; s.help = "VARISPEED: TEMPO ONLY OR TAPE (PITCH + TEMPO)"; s.steps = 2;
		} else if (i == OPT_SCALE) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] % NSCALE) / (float)(NSCALE - 1);
			s.name = "SCALE"; s.help = "SCALE FOR CHROMATIC NOTES & PADS"; s.steps = NSCALE;
		} else if (i == OPT_KEY) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] % 12) / 11.f;
			s.name = "KEY"; s.help = "ROOT KEY FOR SCALE"; s.steps = 12;
		} else if (i == OPT_OCT) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] % 10) / 9.f;
			s.name = "OCT"; s.help = "BASE OCTAVE (-5..+4, 0=C4)"; s.steps = 10;
		} else if (i == OPT_LEGATO) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] & 1);
			s.name = "LEGATO"; s.help = "SLIDE BETWEEN HELD NOTE PADS"; s.steps = 2;
		} else if (i == OPT_CLICK) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] % 3) / 2.f;
			s.name = "CLICK"; s.help = "METRONOME: OFF, REC ONLY, ALWAYS"; s.steps = 3;
		} else if (i == OPT_COUNT) {
			gWin.optBuf[bi] = (float)(gSong.opt[i] % 3) / 2.f;
			s.name = "COUNT"; s.help = "COUNT-IN BARS BEFORE RECORDING (0-2)"; s.steps = 3;
		}
		return s;
	case DOM_PERF:
		s.kind = 32;
		s.idx = i;
		s.v = &gWin.optBuf[bi];
		if (i == 0) { gWin.optBuf[bi] = gPerfRel; s.name = "REL.ALL"; s.help = "RELEASE ALL: SCALE ALL DECAY & RELEASE LIVE"; }
		else if (i == 1) { gWin.optBuf[bi] = gPerfLen; s.name = "LEN.ALL"; s.help = "LENGTH ALL: SHRINK ALL TRACK LENGTHS LIVE"; }
		else if (i == 2) { gWin.optBuf[bi] = (float)(gMuteBus % 5) / 4.f; s.name = "MUTE.B"; s.help = "MUTE BUS: CUT FX INPUT WHILE TAILS RING"; s.steps = 5; }
		else if (i == 3) { gWin.optBuf[bi] = (float)(gSnipDiv % NSNIP) / (float)(NSNIP - 1); s.name = "LENGTH"; s.help = "SNIP LOOP LENGTH: 1/1..1/128 (SEL+X)"; s.steps = NSNIP; }
		else if (i == 4) { gWin.optBuf[bi] = (float)(gSnipOn != 0); s.name = "LOOP"; s.help = "SNIP LOOP: CAPTURE & REPEAT AUDIO (OR SEL+X)"; s.steps = 2; }
		else if (i == 5) { gWin.optBuf[bi] = gSnipDepth; s.name = "DEPTH"; s.help = "SNIP DEPTH: GATE INSIDE EACH SLICE"; }
		else if (i == 6) { gWin.optBuf[bi] = gSnipBal; s.name = "BAL"; s.help = "SNIP BALANCE: DRY (D63) TO WET (W63)"; }
		else if (i == 9) { gWin.optBuf[bi] = (float)(gTapSrc % 3) / 2.f; s.name = "TAP"; s.help = gTapAvail ? "TAP: HIT THE CONSOLE (SHAKE) OR TAP THE MIC; HOW HARD = VELOCITY" : "TAP: ON THE 3DS / 2DS"; s.steps = 3; }
		else if (i == 10) { gWin.optBuf[bi] = gTapSens; s.name = "SENS"; s.help = "TAP SENSITIVITY: HIGHER HEARS SOFTER HITS"; }
		else if (i == 11) { gWin.optBuf[bi] = (float)(gMutate != 0); s.name = "MUTATE"; s.help = "SHAKE TO MUTATE: A LONG SHAKE REWRITES THE TRACK (SELECT+L UNDOES)"; s.steps = 2; }
		else if (i == 7) { gWin.optBuf[bi] = (float)(gTiltMode % 4) / 3.f; s.name = "TILT"; s.help = "3DS TILT MOD: OFF, PRESS, M.FILT, OR XY PAD"; s.steps = 4; }
		else { gWin.optBuf[bi] = gTiltAmt; s.name = "T.AMT"; s.help = "3DS TILT MODULATION DEPTH"; }
		return s;
	case DOM_STEP:
		if (gEdit < 0) openStep(gWin.stepPage * 16);
		stepToVals();
		s.v = &gStepVal[i];
		s.name = SK_N[i];
		s.help = SK_H[i];
		s.steps = i == 2 ? 8 : i == 4 ? NCOND + 1 : i == 5 ? 62 : i == 6 ? 2 : i == 7 ? 33 : 0;
		s.kind = 2;
		s.idx = i;
		return s;
	case DOM_TC:
		s.kind = 33;
		s.idx = i;
		s.v = &gWin.optBuf[bi];
		if (i == 0) {
			gWin.optBuf[bi] = (float)(gSong.tc % NTC) / (float)(NTC - 1);
			s.name = "TC"; s.help = "RECORDING TIMING CORRECT GRID"; s.steps = NTC;
		} else {
			gWin.optBuf[bi] = (float)gSong.tcStrength / 100.f;
			s.name = "TC STR"; s.help = "TIMING CORRECT STRENGTH (0-100%)"; s.steps = 0;
		}
		return s;
	default:
		return s;
	}
}

static int cSlotBipolar(const Slot* s) {
	if ((s->kind == 0 || s->kind == 9) && engParamBipolar(s->idx)) return 1;
	if (s->kind == 2 && s->idx == 1) return 1;
	if (s->kind == 10 && s->idx == FX_MFILT) return 1;
	if (s->kind == 5 && s->idx == 1) return 1;
	if (s->kind == 32 && (s->idx == 0 || s->idx == 6)) return 1;
	return 0;
}

static void cFmt(const Slot* s, char* o);
static void cSlotShowOvr(const Slot* s) {
	if (!s || !s->v) return;
	char ov[16];
	cFmt(s, ov);
	valOvrShow(s->name, ov, TCOL[gTrk]);
}
static void cSlotSet(const Slot* s, float v) {
	if (s->kind == 32) {
		v = v < 0 ? 0 : v > 1 ? 1 : v;
		if (s->idx == 0) gPerfRel = v;
		else if (s->idx == 1) gPerfLen = v < 0.01f ? 0.01f : v;
		else if (s->idx == 2) gMuteBus = (int)(v * 4.f + 0.5f) % 5;
		else if (s->idx == 3) gSnipDiv = (int)(v * (float)(NSNIP - 1) + 0.5f) % NSNIP;
		else if (s->idx == 4) { gWin.snipLatch = v >= 0.5f ? 1 : 0; gSnipOn = gWin.snipLatch; }
		else if (s->idx == 5) gSnipDepth = v;
		else if (s->idx == 6) gSnipBal = v;
		else if (s->idx == 9) gTapSrc = (int)(v * 2.f + 0.5f) % 3;
		else if (s->idx == 10) gTapSens = v < 0.05f ? 0.05f : v;
		else if (s->idx == 11) gMutate = v >= 0.5f;
		else if (s->idx == 7) {
			gTiltMode = (int)(v * 3.f + 0.5f) % 4;
			if (!gTiltMode) { gPerfFilt = 0; gXYx = 0; gXYy = 0; }
		} else {
			gTiltAmt = v;
		}
		__sync_synchronize();
		cSlotShowOvr(s);
		return;
	}
	if (s->kind == 31) {
		v = v < 0 ? 0 : v > 1 ? 1 : v;
		if (s->idx == OPT_RVLC) { gSong.opt[s->idx] = (u8)(int)(v * 100.f + 0.5f); gChanged = 1; cSlotShowOvr(s); return; }
		if (s->idx == OPT_MUTE) {
			gSong.opt[OPT_MUTE] = (u8)((gSong.opt[OPT_MUTE] & ~1u) | (v >= 0.5f ? 1u : 0u));
			gChanged = 1;
			cSlotShowOvr(s);
			return;
		}
		if (s->idx == OPT_AFILL) { gSong.autoFill = (u8)((int)(v * 4.f + 0.5f) % 5); gChanged = 1; cSlotShowOvr(s); return; }
		if (s->idx == OPT_GROOVE) { gSong.groove[gTrk] = (u8)((int)(v * (float)(NGROOVE - 1) + 0.5f) % NGROOVE); gChanged = 1; cSlotShowOvr(s); return; }
		if (s->idx == OPT_SMTH || s->idx == OPT_BRAIN) {
			u8* m = s->idx == OPT_SMTH ? &gSong.smoothMask : &gSong.brainMask;
			*m = (u8)(v >= 0.5f ? (*m | (1u << gTrk)) : (*m & ~(1u << gTrk))); gChanged = 1; cSlotShowOvr(s); return;
		}
		if (s->idx == OPT_ARP) { gSong.arpMode[gTrk] = (u8)((int)(v * (float)(NARP - 1) + 0.5f) % NARP); gChanged = 1; cSlotShowOvr(s); return; }
		if (s->idx == OPT_ARPR) { gSong.arpRate[gTrk] = (u8)((int)(v * (float)(NARPR - 1) + 0.5f) % NARPR); gChanged = 1; cSlotShowOvr(s); return; }
		if (s->idx == OPT_ARPS) { gSong.arpSpan[gTrk] = (u8)((int)(v * (float)(NARPS - 1) + 0.5f) % NARPS); gChanged = 1; cSlotShowOvr(s); return; }
		if (s->idx == OPT_TUNEQ || s->idx == OPT_VARIP) {   // the two share OPT_VARIP: VARI.P bit 0, TUNE.Q bits 1..2
			u8 o = gSong.opt[OPT_VARIP];
			if (s->idx == OPT_TUNEQ) o = (u8)((o & ~6u) | (((u8)(int)(v * 2.f + 0.5f) % 3) << 1));
			else o = (u8)((o & ~1u) | (v >= 0.5f ? 1u : 0u));
			gSong.opt[OPT_VARIP] = o; gChanged = 1; cSlotShowOvr(s); return;
		}
		if (s->idx == OPT_RVMUTE) {
			gSong.opt[OPT_MUTE] = (u8)((gSong.opt[OPT_MUTE] & ~2u) | (v >= 0.5f ? 2u : 0u));
			gChanged = 1;
			cSlotShowOvr(s);
			return;
		}
		int n = s->steps > 1 ? s->steps : 2;
		gSong.opt[s->idx] = (u8)(int)(v * (float)(n - 1) + 0.5f);
		gChanged = 1;
		cSlotShowOvr(s);
		return;
	}
	if (s->kind == 33) {
		v = v < 0 ? 0 : v > 1 ? 1 : v;
		if (s->idx == 0) gSong.tc = (u8)(int)(v * (float)(NTC - 1) + 0.5f);
		else gSong.tcStrength = (u8)(int)(v * 100.f + 0.5f);
		gChanged = 1;
		cSlotShowOvr(s);
		return;
	}
	if (s->kind == 0 && s->idx == P_STRUCT) {
		int was = pstep(gSong.p[gTrk][P_STRUCT], NSTRUCT);
		int now = pstep(v < 0 ? 0 : v > 1 ? 1 : v, NSTRUCT);
		if (now != was) {
			engStructPick(gTrk, now);
			gChanged = 1;
			if (!gPlaying) engAudition(gTrk, 0.85f);
		}
		cSlotShowOvr(s);
		return;
	}
	slotSet(s, v);
	if (s->kind == 9) __sync_synchronize();
	cSlotShowOvr(s);
}

static void cFmt(const Slot* s, char* o) {
	if (s->kind == 31) {
		static const char* KN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		static const char* CKN[3] = {"OFF", "REC", "ON"};
		static const char* CTN[3] = {"OFF", "1 BAR", "2 BAR"};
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
		if (s->idx == OPT_RVMUTE) { mm_str(o, 12, (gSong.opt[OPT_MUTE] & 2) ? "POST" : "PRE", 0, 0); return; }
		if (s->idx == OPT_VARIP) { mm_str(o, 12, (gSong.opt[OPT_VARIP] & 1) ? "TAPE" : "TEMPO", 0, 0); return; }
		if (s->idx == OPT_TUNEQ) { static const char* TQ[3] = {"FREE", "SEMI", "SCALE"}; mm_str(o, 12, TQ[TUNEQ(gSong.opt[OPT_VARIP]) % 3], 0, 0); return; }
		if (s->idx == OPT_AFILL) { static const char* AF[5] = {"OFF", "2B", "4B", "8B", "16B"}; mm_str(o, 12, AF[gSong.autoFill % 5], 0, 0); return; }
		if (s->idx == OPT_GROOVE) { mm_str(o, 12, GROOVE_NAMES[gSong.groove[gTrk] % NGROOVE], 0, 0); return; }
		if (s->idx == OPT_SMTH) { mm_str(o, 12, (gSong.smoothMask >> gTrk) & 1 ? "ON" : "OFF", 0, 0); return; }
		if (s->idx == OPT_BRAIN) { mm_str(o, 12, (gSong.brainMask >> gTrk) & 1 ? "ON" : "OFF", 0, 0); return; }
		if (s->idx == OPT_ARP) { mm_str(o, 12, ARP_NAMES[gSong.arpMode[gTrk] % NARP], 0, 0); return; }
		if (s->idx == OPT_ARPR) { mm_str(o, 12, ARPR_NAMES[gSong.arpRate[gTrk] % NARPR], 0, 0); return; }
		if (s->idx == OPT_ARPS) { mm_str(o, 12, ARPS_NAMES[gSong.arpSpan[gTrk] % NARPS], 0, 0); return; }
		if (s->idx == OPT_SCALE) { mm_str(o, 12, SCALE_NAMES[gSong.opt[OPT_SCALE] % NSCALE], 0, 0); return; }
		if (s->idx == OPT_KEY) { mm_str(o, 12, KN[gSong.opt[OPT_KEY] % 12], 0, 0); return; }
		if (s->idx == OPT_OCT) {
			int oc = (int)(gSong.opt[OPT_OCT] % 10) - 5, k = 0;
			if (oc > 0) o[k++] = '+';
			mm_itoa(oc, o + k);
			return;
		}
		if (s->idx == OPT_LEGATO) { mm_str(o, 12, (gSong.opt[OPT_LEGATO] & 1) ? "ON" : "OFF", 0, 0); return; }
		if (s->idx == OPT_CLICK) { mm_str(o, 12, CKN[gSong.opt[OPT_CLICK] % 3], 0, 0); return; }
		mm_str(o, 12, CTN[gSong.opt[OPT_COUNT] % 3], 0, 0);
		return;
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
		if (s->idx == 7) {
			static const char* TM[4] = {"OFF", "PRESS", "MFILT", "XY"};
			mm_str(o, 12, TM[gTiltMode % 4], 0, 0);
			return;
		}
		if (s->idx == 8) { int k = mm_itoa((int)(gTiltAmt * 100.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
		if (s->idx == 9) { static const char* TP[3] = {"OFF", "SHAKE", "MIC"}; mm_str(o, 12, gTapAvail ? TP[gTapSrc % 3] : "3DS", 0, 0); return; }
		if (s->idx == 10) { int k = mm_itoa((int)(gTapSens * 100.f + 0.5f), o); o[k++] = '%'; o[k] = 0; return; }
		if (s->idx == 11) { mm_str(o, 12, !gTapAvail ? "3DS" : gMutate ? "ON" : "OFF", 0, 0); return; }
		int bi = (int)((gSnipBal - 0.5f) * 126.f + (gSnipBal >= 0.5f ? 0.5f : -0.5f));
		if (bi == 0) { mm_str(o, 12, "CTR", 0, 0); return; }
		o[0] = bi > 0 ? 'W' : 'D';
		mm_itoa(bi > 0 ? bi : -bi, o + 1);
		return;
	}
	if (s->kind == 33) {
		if (s->idx == 0) { mm_str(o, 12, TC_NAMES[gSong.tc % NTC], 0, 0); return; }
		int k = mm_itoa(gSong.tcStrength, o); o[k++] = '%'; o[k] = 0; return;
	}
	if (s->kind == 30) { o[0] = 0; return; }
	slotFmt(s, o);
}

static int stepPgShown(void);
static void mutateTrack(float amt) { int m = gMutate; gMutate = 1; uiShake(amt); gMutate = m; }
static void cAction(int a) {
	switch (a) {
	case A_MUTATE: mutateTrack(0.6f); break;
	case A_MARK: markTake(); toast("MARKED: RELOAD COMES BACK HERE", 0); break;
	case A_RELOAD: markRevert(); break;
	case A_RIFF: riffGen(); break;
	case A_SHFL: case A_SHFR: histBegin(); engTrackShift(gSong.curPat, gTrk, a == A_SHFL ? -1 : 1); gChanged = 1; toast(a == A_SHFL ? "SHIFTED <" : "SHIFTED >", 0); break;
	case A_EUCM: case A_EUCP: case A_EUCR: {
		int len = engClipLen(gSong.curPat, gTrk);
		int pu = gSong.eucPulses[gTrk];
		int ro = gSong.eucRot[gTrk];
		if (a == A_EUCM) pu = pu > 0 ? pu - 1 : 0;
		if (a == A_EUCP) pu = pu < len ? pu + 1 : len;
		if (a == A_EUCR) ro = len > 0 ? (ro + 1) % len : 0;
		gSong.eucPulses[gTrk] = (u8)pu;
		gSong.eucRot[gTrk] = (u8)ro;
		histBegin(); engEuclid(gSong.curPat, gTrk, pu, ro); gChanged = 1;
		{ char b[24], n1[4], n2[4], n3[4]; mm_itoa(pu, n1); mm_itoa(len, n2); mm_itoa(ro, n3); mm_str(b, 24, "EUC ", n1, "/"); int k = slen(b); mm_str(b + k, 24 - k, n2, " R", n3); toast(b, 0); }
		break;
	}
	case A_DBL: {
		int was = engTrackLen(gTrk), now = engTrackDouble(gSong.curPat, gTrk);
		if (now == was) toast("ALREADY 128 STEPS", 0);
		else { char nb[8]; mm_itoa(now, nb); gChanged = 1; toast("LEN x2 > ", nb); }
		break;
	}
	case A_HALF: {
		int was = engTrackLen(gTrk), now = was > 1 ? was / 2 : 1;
		gSong.p[gTrk][P_LEN] = (float)(now - 1) / (float)(NSTEP - 1);
		gChanged = 1;
		{ char nb[8]; mm_itoa(now, nb); toast("LEN /2 > ", nb); }
		break;
	}
	case A_CLRLK: {
		engLockClear(gSong.curPat, gTrk, -1, -1);
		Step* row = gSong.pat[gSong.curPat].s[gTrk];
		for (int i = 0; i < NSTEP; i++) mm_set(row[i].lock, 0, NL);
		gChanged = 1;
		toast("TRACK LOCKS CLEARED", 0);
		break;
	}
	case A_RSM1: case A_RSM2: case A_RSM3: case A_RSM4:
		doResampleUser(a - A_RSM1);
		break;
	case A_SD1: case A_SD2: case A_SD3: case A_SD4:
		openWavPicker(a - A_SD1);
		break;
	case A_CPYPG: {
		int src = stepPgShown();
		int dst = (src + 1) % 8;
		if (engPageCopy(gSong.curPat, gTrk, src, dst)) {
			gWin.stepPage = dst;
			gStepPg = dst;
			gChanged = 1;
			char pb[4] = {'P', (char)('1' + dst), 0};
			toast("PAGE COPIED > ", pb);
		}
		break;
	}
	case A_SWPTK: {
		int other = (gTrk + 1) % NTRK;
		if (engTrackSwap(gTrk, other)) {
			gTrk = other;
			closeStep();
			gChanged = 1;
			toast("SWAPPED > ", gSong.name[gTrk]);
		}
		break;
	}
	default: {
		int k = a - A_SMP1;
		if (k < 0 || k > 3) break;
		if (gSong.fx[FX_INLV] < 0.005f && !engInputOn()) gSong.fx[FX_INLV] = 0.0f;
		engSampleTable(k);
		{
			char n[24];
			mm_str(n, 24, "SAMPLING INTO USER ", k == 0 ? "1" : k == 1 ? "2" : k == 2 ? "3" : "4", " ...");
			toast(n, 0);
		}
		gSong.p[gTrk][P_TABLE] = (float)(NTAB9 + k) / (float)(NTAB - 1);
		gChanged = 1;
		break;
	}
	}
}

static int cLockable(const Slot* s) { return s->kind == 0 && s->idx < NP && s->idx != P_LEN && s->idx != P_RATE && s->idx != P_STRUCT; }
static int stepPgShown(void) {
	int len = engTrackLen(gTrk), np = (len + 15) / 16;
	if (np < 1) np = 1;
	if (gWin.stepPage >= np) gWin.stepPage = 0;
	if (gWin.stepPage < 0) gWin.stepPage = 0;
	gStepPg = gWin.stepPage;
	return gWin.stepPage;
}
static int stepsPerView(void) { return engTrackLen(gTrk) > 16 ? 32 : 16; }   // the step editor shows 32 pads (4 x 8) for longer tracks
static int stepPgView(void) {
	int pg = stepPgShown();
	if (gPlaying && gWin.holdStep < 0 && gEdit < 0 && engTrackLen(gTrk) > 16) pg = gPlayStep[gTrk] / 16;
	return pg;
}

// ---- shared math & vector helpers (used by both WYSIWYG canvases and top-screen telemetry)
static inline float usqrt(float x) {
	if (x <= 0) return 0;
	union { float f; u32 i; } u;
	u.f = x;
	u.i = 0x1FBD1DF5 + (u.i >> 1);
	return 0.5f * (u.f + x / u.f);
}
static float uAtk(float v) { return 0.0005f + 0.002f * mm_exp2(v * 10.f) - 0.002f; }
static void lineTo(int x0, int y0, int x1, int y1, u32 c) {
	int dx = x1 - x0, dy = y1 - y0;
	int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
	int n = adx > ady ? adx : ady;
	if (!n) { pset(x0, y0, c); return; }
	for (int i = 0; i <= n; i++) pset(x0 + dx * i / n, y0 + dy * i / n, c);
}
static float fltMag(int type, float f, float fc, float res, float gain) {
	float w = f / fc, k = 2.f - 1.96f * res, w2 = w * w;
	float den = (1.f - w2) * (1.f - w2) + k * k * w2;
	float inv = 1.f / (den > 1e-9f ? den : 1e-9f);
	float lp = usqrt(inv), hp = w2 * lp, bp = k * w * lp;
	float G = mm_exp2((gain - 0.5f) * 36.f / 6.0206f);
	switch (type) {
	case 1: return lp;
	case 2: return hp;
	case 3: return bp;
	case 4: { float r = 1.f + (G - 1.f) * lp; return r < 0 ? -r : r; }
	case 5: { float r = 1.f + (G - 1.f) * hp; return r < 0 ? -r : r; }
	case 7: return usqrt((1.f - w2) * (1.f - w2) * inv);
	default: return 1.f + (G - 1.f) * bp;
	}
}

// ---- browser / launcher items (shared by SELECT modal and PRF > BRWS)
enum { BR_KITS, BR_SONG, BR_PADS, BR_XY, BR_LINK, BR_PROJ, BR_LIB, BR_WAV, NBR };
static const char* BR_N[NBR] = {
	"KITS & BEATS", "SONG & PERFORM", "PADS: NOTES, 16 LVLS",
	"XY PAD (FULL)", "LINK & MIDI", "PROJECT (SESSIONS)",
	"SD LIBRARY (PATCH/KIT)", "WAV EXPORT & SD TABLES"
};
static const int BR_PG[NBR] = {PG_KITS, PG_SONG, PG_PADS, PG_XY, PG_LINK, -1, -3, -2};
#define BR_X 34
#define BR_Y 32
#define BR_W 252
#define BR_H 204

static void browseOpen(int i) {
	gBrowse = 0;
	gValOvrT = 0;
	cockReset();
	if (BR_PG[i] == -1) { menuOpen(MN_MAIN); return; }
	if (BR_PG[i] == -2) { menuOpen(MN_EXP); return; }
	if (BR_PG[i] == -3) { menuOpen(MN_LIB); return; }
	gCock = 0;
	closeStep();
	gPage = BR_PG[i];
	gSel = -1;
	if (gPage == PG_MASTER) gScroll = gScrollT = (float)(PG_MASTER * 8);
	toast(BR_N[i], "  (B: BACK)");
}

// ---- 3 simple control primitives renderer (Fader, H-Bar, Btn) inside an arbitrary cell rect

// a choice control: 2 values toggle, a few step with up/down arrows, many open a pop-up list of them all
#define CH_FEW 6
static struct { short x, y, w, h, horiz; } gCellR[16];   // where each slot was drawn (the arrows' halves)
static int chKind(const Slot* s) { int n = s->kind == 5 && s->idx == 2 ? gMidiPortN : s->steps; return s->kind == 30 || n <= 2 ? 0 : n <= CH_FEW ? 1 : 2; }   // 0 toggle, 1 arrows, 2 picker
static void tri(int cx, int cy, int up, u32 c) { for (int r = 0; r < 5; r++) rect(cx - r, up ? cy - 2 + r : cy + 2 - r, 2 * r + 1, 1, c); }

// ---- a control that can't change the sound right now (its layer / filter / destination is off):
// drawn grey with a short tag; touching it switches on what it needs (or says what to do)
typedef struct { const char* tag; const char* msg; s8 dom; u8 id; float on; } SlotGate;
static float gateVal(int dom, int id) { UiSlot t = {0, (s8)dom, (u8)id, UI_FADER}; Slot s = wMakeSlot(&t, 0); return s.v ? *s.v : 1.f; }
static int gateOff(const UiSlot* us, SlotGate* g) {
	g->dom = -1; g->id = 0; g->on = 0; g->msg = 0;
	if (us->dom == DOM_TRK) {
		const float* P = gSong.p[gTrk];
		int id = us->id, ft = pstep(P[P_FTYPE], NFTYPE), st = pstep(P[P_STRUCT], NSTRUCT);
		if (id == P_FCUT || id == P_FRES || id == P_FENV || id == P_FATK || id == P_FDEC || id == P_FKEY || id == P_FGAIN) {
			if (ft == 0) { g->tag = "FLT OFF"; g->msg = "FILTER ON: LPF"; g->dom = DOM_TRK; g->id = P_FTYPE; g->on = 1.f / (NFTYPE - 1); return 1; }
			if (id == P_FGAIN && ft != 4 && ft != 5 && ft != 6) { g->tag = "SHELF"; g->msg = "GAIN: LSF / HSF / PEQ ONLY"; return 1; }
			return 0;
		}
		if ((id == P_AATK || id == P_ADEC || id == P_ACURV) && st == 0) { g->tag = "LAYR"; g->msg = "LAYERED SOUND: DECAYS ON LAYR"; return 1; }
		if ((id == P_O2TAB || id == P_O2POS || id == P_O2SCAN || id == P_O2STIME || id == P_O2SEMI || id == P_O2FINE || id == P_O2SMODE || id == P_O2DEC || id == P_O2FM) && P[P_O2] < 0.01f) {
			g->tag = "OSC2 0"; g->msg = "OSC 2 ON"; g->dom = DOM_TRK; g->id = P_O2; g->on = 0.5f; return 1; }
		if ((id == P_NTYPE || id == P_COLOR || id == P_NDEC || id == P_NMODE) && P[P_NOISE] < 0.01f) {
			g->tag = "NOISE 0"; g->msg = "NOISE ON"; g->dom = DOM_TRK; g->id = P_NOISE; g->on = 0.5f; return 1; }
		if ((id == P_TTYPE || id == P_TTONE || id == P_TDEC) && P[P_TICK] < 0.01f) {
			g->tag = "TICK 0"; g->msg = "TICK ON"; g->dom = DOM_TRK; g->id = P_TICK; g->on = 0.5f; return 1; }
		if ((id == P_SKIT || id == P_SSND || id == P_PENV || id == P_PDEC || id == P_SDEC || id == P_STONE || id == P_SDRV) && P[P_SYR] < 0.01f) {
			g->tag = "DRUM 0"; g->msg = "DRUM LAYER ON"; g->dom = DOM_TRK; g->id = P_SYR; g->on = 0.7f; return 1; }
		if ((id == P_BWAVE || id == P_BCUT || id == P_BRES || id == P_BENV || id == P_BDEC || id == P_BACC || id == P_GLIDE) && P[P_BASS] < 0.01f) {
			g->tag = "303 0"; g->msg = "303 LAYER ON"; g->dom = DOM_TRK; g->id = P_BASS; g->on = 0.7f; return 1; }
		{   // a modulation amount with no destination
			static const u8 AMT[6] = {P_MAMT, P_MAMT2, P_V1A, P_V2A, P_P1A, P_P2A}, DST[6] = {P_MDEST, P_MDEST2, P_V1D, P_V2D, P_P1D, P_P2D};
			for (int k = 0; k < 6; k++)
				if (id == AMT[k] && pstep(P[DST[k]], NMT) == 0) { g->tag = "NO DST"; g->msg = "PICK A DESTINATION FIRST"; return 1; }
			if ((id == P_MATK || id == P_MDEC || id == P_MDEL || id == P_MLOOP) && pstep(P[P_MDEST], NMT) == 0 && pstep(P[P_MDEST2], NMT) == 0) {
				g->tag = "NO DST"; g->msg = "PICK A DESTINATION FIRST"; return 1; }
		}
		return 0;
	}
	if (us->dom == DOM_FX) {
		if ((us->id == FX_E1A || us->id == FX_E1B || us->id == FX_E1C) && pstep(gateVal(DOM_FX, FX_E1T), NEFX) == 0) { g->tag = "EFX OFF"; g->msg = "PICK EFX 1 FIRST"; return 1; }
		if ((us->id == FX_E2A || us->id == FX_E2B || us->id == FX_E2C) && pstep(gateVal(DOM_FX, FX_E2T), NEFX) == 0) { g->tag = "EFX OFF"; g->msg = "PICK EFX 2 FIRST"; return 1; }
		if (us->id == FX_MRES) { float f = gateVal(DOM_FX, FX_MFILT); if (f > 0.48f && f < 0.52f) { g->tag = "CENTRE"; g->msg = "TURN FILT LEFT (LP) OR RIGHT (HP)"; return 1; } }
		return 0;
	}
	if (us->dom == DOM_MST) {
		if ((us->id == M_DTIME || us->id == M_DFB) && gateVal(DOM_MST, M_DLY) < 0.01f) { g->tag = "DLY 0"; g->msg = "DELAY ON"; g->dom = DOM_MST; g->id = M_DLY; g->on = 0.3f; return 1; }
		if (us->id == M_VSIZE && gateVal(DOM_MST, M_VERB) < 0.01f) { g->tag = "VERB 0"; g->msg = "REVERB ON"; g->dom = DOM_MST; g->id = M_VERB; g->on = 0.3f; return 1; }
		return 0;
	}
	if (us->dom == DOM_CLR) {
		if (us->id == X_EDEPTH && gateVal(DOM_CLR, X_ENS) < 0.01f) { g->tag = "ENS 0"; g->msg = "ENSEMBLE ON"; g->dom = DOM_CLR; g->id = X_ENS; g->on = 0.5f; return 1; }
		if (us->id == X_DTONE && gateVal(DOM_MST, M_DLY) < 0.01f) { g->tag = "DLY 0"; g->msg = "DELAY ON"; g->dom = DOM_MST; g->id = M_DLY; g->on = 0.3f; return 1; }
		if (us->id == X_VTONE && gateVal(DOM_MST, M_VERB) < 0.01f) { g->tag = "VERB 0"; g->msg = "REVERB ON"; g->dom = DOM_MST; g->id = M_VERB; g->on = 0.3f; return 1; }
		return 0;
	}
	return 0;
}
static void gateWake(const UiSlot* us) {   // touching a sleeping control: switch on what it needs, or say what to do
	SlotGate g;
	if (!gateOff(us, &g)) return;
	if (g.dom >= 0) { UiSlot t = {0, g.dom, g.id, UI_FADER}; Slot s = wMakeSlot(&t, 0); if (s.v) cSlotSet(&s, g.on); }
	if (g.msg) toast(g.msg, 0);
}

// Braun Regie 510 / Atelier silk-screened 11-point radial graduation ticks (radius 24 px, -135..+135 deg, zero trig at runtime)
static void drawKnobTicks(int cx, int cy, int bip, int off) {
	static const s8 DX[11] = {-17, -22, -24, -22, -14,   0,  14,  22,  24,  22,  17};
	static const s8 DY[11] = { 17,  10,   0, -10, -20, -24, -20, -10,   0,  10,  17};
	u32 base = off ? C_LINE : 0x6C6860;
	u32 stop = off ? C_LINE : C_DIM;
	for (int k = 0; k < 11; k++) {
		int px = cx + DX[k], py = cy + DY[k];
		if (k == 5 && bip && !off) rect(px, py - 1, 1, 2, C_TEXT);   // crisp 12-o'clock bipolar centre detent
		else if (k == 0 || k == 10) rect(px, py, 2, 1, stop);        // min/max stop marks
		else pset(px, py, base);
	}
}

static void drawCtrlCell(int x, int y, int w, int h, const UiSlot* us, int slotIdx, int compact) {
	if (slotIdx >= 0 && slotIdx < 16) { gCellR[slotIdx].x = (short)x; gCellR[slotIdx].y = (short)y; gCellR[slotIdx].w = (short)w; gCellR[slotIdx].h = (short)h; gCellR[slotIdx].horiz = (short)compact; }
	if (us->dom == DOM_NONE) return;
	Slot s = wMakeSlot(us, slotIdx);
	int sel = (gWin.focusSlot == slotIdx);
	int drag = (gWin.dragSlot == slotIdx && (gTouchKind == 51 || gTouchKind == 52));
	u32 tc = TCOL[gTrk];
	if (drag) rrect(x + 2, y + 2, w - 4, h - 4, C_ROWSH);
	if (s.kind == 9 && s.locked) rframe(x + 2, y + 2, w - 4, h - 4, C_AMBER);

	if (s.kind == 30) {
		u32 bc = (s.idx >= A_SMP1 && s.idx <= A_SMP4 && engSampleState() >= 0 && engSampleState() < 100) ? 0x3A1712 : C_BTN;
		srect(x + 4, y + 4, w - 8, h - 8, bc);
		rframe(x + 4, y + 4, w - 8, h - 8, sel ? C_AMBER : C_BTNE);
		textFitC(x + w / 2, y + h / 2 - 4, w - 12, s.name, C_WHITE);
		return;
	}
	if (!s.v) return;

	char val[16];
	cFmt(&s, val);
	int hasLk = (s.kind == 0 && s.idx < NP && engParamHasLocks(gSong.curPat, gTrk, s.idx));
	SlotGate gt;
	int off = gateOff(us, &gt);   // asleep: grey, and the knob says why

	// header label: white label box inside the control area (Rule 3)
	int ly = y + (compact ? 3 : 5);
	lbox(x + w / 2, ly, w - 6, s.name, 0);
	if (hasLk || (s.kind == 9 && s.locked)) rect(x + 4, ly + 1, 3, 3, C_AMBER);

	float v = *s.v;
	if (v < 0) v = 0;
	if (v > 1) v = 1;

	if (us->kind == UI_BTN) {
		int by = y + (compact ? 15 : 22);
		int bh = h - (compact ? 18 : 30);
		if (bh < 16) bh = 16;
		int active = (s.steps == 2 && v >= 0.5f) || (s.kind == 0 && s.idx == P_STRUCT && pstep(v, NSTRUCT) > 0)
			|| (s.kind == 0 && s.idx == P_FTYPE && pstep(v, NFTYPE) > 0)
			|| (s.kind == 32 && s.idx == 4 && gSnipOn);
		int ck = chKind(&s), n = s.steps, cur = pstep(v, n > 1 ? n : 2);
		if (ck == 1) {   // a few values: black up / down arrow buttons, white value box between them
			u32 up = cur < n - 1 ? C_TEXT : C_LINE, dn = cur > 0 ? C_TEXT : C_LINE;
			if (!compact && bh >= 54) {
				int ah = 17, vy = by + ah + 3, vh = bh - 2 * ah - 6;
				if (vh < 13) vh = 13;
				srect(x + 5, by, w - 10, ah, C_BTN); rframe(x + 5, by, w - 10, ah, C_BTNE); tri(x + w / 2, by + ah / 2, 1, up);
				srect(x + 5, vy, w - 10, vh, off ? C_ROWSH : C_LBOX);
				textFitC(x + w / 2, vy + vh / 2 - 4, w - 14, off ? gt.tag : val, off ? C_DIM : C_DARK);
				srect(x + 5, by + bh - ah, w - 10, ah, C_BTN); rframe(x + 5, by + bh - ah, w - 10, ah, C_BTNE); tri(x + w / 2, by + bh - ah / 2, 0, dn);
				gCellR[slotIdx & 15].horiz = 0;
			} else {   // short cell: down on the left, white value in the middle, up on the right
				int aw = 16;
				srect(x + 4, by, aw, bh, C_BTN); rframe(x + 4, by, aw, bh, C_BTNE); tri(x + 4 + aw / 2, by + bh / 2, 0, dn);
				srect(x + w - 4 - aw, by, aw, bh, C_BTN); rframe(x + w - 4 - aw, by, aw, bh, C_BTNE); tri(x + w - 4 - aw / 2, by + bh / 2, 1, up);
				srect(x + 6 + aw, by + 2, w - 12 - 2 * aw, bh - 4, off ? C_ROWSH : C_LBOX);
				textFitC(x + w / 2, by + bh / 2 - 4, w - 2 * aw - 14, off ? gt.tag : val, off ? C_DIM : C_DARK);
				gCellR[slotIdx & 15].horiz = 1;
			}
			return;
		}
		srect(x + 5, by, w - 10, bh, C_BTN);
		rframe(x + 5, by, w - 10, bh, off ? C_LINE : active ? tc : C_BTNE);
		if (active && !off) rect(x + 6, by + bh - 3, w - 12, 2, tc);
		textFitC(x + w / 2, by + bh / 2 - 4, w - 14, off ? gt.tag : val, off ? C_DIM : C_WHITE);
		if (ck == 2) {   // many values: the caret says "tap for the picker"
			int dx = x + w - 13, dy = by + bh - 7;
			rect(dx, dy, 5, 1, C_DIM);
			rect(dx + 1, dy + 1, 3, 1, C_DIM);
			pset(dx + 2, dy + 2, C_DIM);
		}
		return;
	}
	if (us->kind == UI_HBAR || us->kind == UI_FADER) {   // Rule 1: black knob, white value inside, track-colour pointer notch
		int cx, cy, R;
		if (compact) {
			R = (h - 18) / 2;
			if (R < 8) R = 8;
			if (R > 12) R = 12;
			cx = x + 6 + R;
			cy = y + 15 + R;
		} else {
			int top = y + 18, bot = y + h - 4;
			R = (bot - top) / 2;
			if (R > (w - 14) / 2) R = (w - 14) / 2;
			if (R > 24) R = 24;
			if (R < 10) R = 10;
			cx = x + w / 2;
			cy = top + (bot - top) / 2;
		}
		if (R == 24) {
			blitSprite(cx - 24, cy - 24, SP_KNOB49_W, SP_KNOB49_H, SP_KNOB49_PX, SP_KNOB49_PAL);
			drawKnobTicks(cx, cy, cSlotBipolar(&s), off);
		} else if (R == 12) {
			blitSprite(cx - 12, cy - 12, SP_KNOB25_W, SP_KNOB25_H, SP_KNOB25_PX, SP_KNOB25_PAL);
		} else {
			int ro2 = R * R, re2 = (R - 1) * (R - 1);
			u32 edgeC = drag ? C_WHITE : off ? C_LINE : C_KNOBE;
			for (int dy = -R; dy <= R + 1; dy++) for (int dx = -R; dx <= R; dx++) {
				int r2 = dx * dx + dy * dy;
				if (r2 > ro2) {
					if (dy > 0 && dx * dx + (dy - 1) * (dy - 1) <= ro2) pset(cx + dx, cy + dy, C_SHAD);
					continue;
				}
				pset(cx + dx, cy + dy, r2 > re2 ? edgeC : C_BTN);
			}
		}
		{   // crisp inset pointer notch in current track's colour (or red during REC motion / dim when asleep)
			u32 pcol = off ? C_LINE : (s.kind == 0 && gTouchKind == 51 && gWin.mPar == s.idx && gRec && gPlaying) ? C_REC : tc;
			float an = -2.3562f + 4.7124f * v, sx = mm_sin(an), sy = -mm_sin(an + 1.5708f);
			int k0 = R >= 16 ? R - 10 : R - 6, k1 = R >= 16 ? R - 6 : R - 4;
			if (k0 < 2) k0 = 2;
			for (int k = k0; k <= k1; k++) {
				int px = cx + (int)(sx * (float)k + (sx < 0 ? -0.5f : 0.5f));
				int py = cy + (int)(sy * (float)k + (sy < 0 ? -0.5f : 0.5f));
				pset(px, py, pcol); pset(px + 1, py, pcol);
			}
		}
		u32 vc = off ? C_DIM : C_WHITE;
		if (off) mm_str(val, sizeof(val), gt.tag, 0, 0);
		if (compact) textFitC((cx + R + x + w) / 2 + 2, cy - 3, x + w - (cx + R) - 6, val, vc);
		else if (R >= 16) textFitC(cx, cy - 3, 2 * R - 10, val, vc);
		else textFitC(cx, cy + R + 2, w - 6, val, vc);
		return;
	}

}

// ---- WYSIWYG Viewport Renderers (inside x=VP_X..319, y=by..239)
static void drawViewSlots(const UiSub* sub, int by, int bh) {
	int n = sub->nSlots;
	int rows = n > 4 ? 2 : 1;
	int cw = VP_W / 4;
	int ch = bh / rows;
	for (int k = 0; k < n; k++) {
		int r = k / 4, c = k % 4;
		drawCtrlCell(VP_X + c * cw, by + r * ch, cw, ch, &sub->slots[k], k, 0);
	}
}

static void drawViewStruc(const UiSub* sub, int by, int bh) {
	int topH = 42;
	int cw = VP_W / 4;
	for (int k = 0; k < 4; k++) {
		drawCtrlCell(VP_X + k * cw, by, cw, topH, &sub->slots[k], k, 1);
	}
	// 8 vertical macro faders (M1..M8)
	int fy = by + topH + 2;
	int fh = bh - topH - 3;
	int mw = VP_W / 8;   // 35 px each
	u32 tc = TCOL[gTrk];
	int st = pstep(gSong.p[gTrk][P_STRUCT], NSTRUCT);
	for (int m = 0; m < 8; m++) {
		int x = VP_X + m * mw;
		int p = P_M1 + m;
		int slotIdx = 4 + m;
		int sel = gWin.focusSlot == slotIdx;
		int drag = gTouchKind == 53 && gTouchIdx == m;
		UiSlot us = {0, DOM_TRK, (u8)p, UI_FADER};
		Slot s = wMakeSlot(&us, slotIdx);
		float v = s.v ? *s.v : 0.5f;
		u32 col = (s.kind == 9) ? (s.locked ? C_WHITE : C_AMBER) : (gTouchKind == 53 && gWin.mPar == p && gRec && gPlaying) ? C_REC : st ? tc : C_DIM;
		if (sel) rect(x + 1, fy, mw - 1, fh, C_ROWSH);
		if (m > 0) rect(x, fy + 2, 1, fh - 4, C_LINE);
		char nm[8];
		const char* src = engMacroName(gTrk, m);
		if (!src[0]) src = PINFO[p].name;
		int k = 0;
		for (; src[k] && k < 5; k++) nm[k] = src[k];
		nm[k] = 0;
		lbox(x + mw / 2, fy + 2, mw - 2, nm, 0);
		if (engParamHasLocks(gSong.curPat, gTrk, p)) rect(x + 2, fy + 3, 3, 3, C_AMBER);
		int tx = x + mw / 2 - 3, ty = fy + 16, tw = 6, th = fh - 34;
		// Braun Audio 310 / Atelier calibrated 5-mark fader ruler ladder
		for (int q = 0; q <= 4; q++) {
			int ry = ty + 4 + (th - 8) * q / 4;
			int len = (q == 0 || q == 2 || q == 4) ? 5 : 3;
			u32 tc2 = (q == 2) ? C_DIM : C_KNOBE;
			rect(tx - 2 - len, ry, len, 1, tc2);
			rect(tx + tw + 2, ry, len, 1, tc2);
		}
		rect(tx, ty, tw, th, C_DARK);
		recessedFrame(tx, ty, tw, th);
		int ky = ty + th - 5 - (int)(v * (float)(th - 10));
		blitSprite(x + 4, ky - 5, SP_CAP27_W, SP_CAP27_H, SP_CAP27_PX, SP_CAP27_PAL);
		rect(x + 7, ky - 1, mw - 14, 2, drag ? C_AMBER : col);
		char vl[8];
		mm_itoa((int)(v * 100.f + 0.5f), vl);
		lbox(x + mw / 2, fy + fh - 13, mw - 2, vl, 0);
	}
}

__attribute__((unused)) static void drawViewFlt(const UiSub* sub, int by, int bh) {
	int ch = 104;
	int cx = VP_X + 3, cy = by + 2, cw = VP_W - 6;
	const float* P = gSong.p[gTrk];
	u32 tc = TCOL[gTrk];
	int ty = pstep(P[P_FTYPE], NFTYPE);
	rect(cx, cy, cw, ch, 0x0B0E13);
	frame(cx, cy, cw, ch, gTouchKind == 54 ? C_WHITE : C_LINE);
	// subtle frequency & 0dB reference lines
	for (int q = 1; q < 4; q++) rect(cx + cw * q / 4, cy + 1, 1, ch - 2, 0x151C28);
	rect(cx + 1, cy + ch / 2, cw - 2, 1, 0x182030);
	float fc = 20.f * mm_exp2(P[P_FCUT] * 9.966f);
	float fe = fc * mm_exp2((P[P_FENV] - 0.5f) * 16.f);
	if (fe > 20000.f) fe = 20000.f;
	if (fe < 20.f) fe = 20.f;
	if (ty) {
		for (int pass = 0; pass < 2; pass++) {
			if (pass && P[P_FENV] > 0.48f && P[P_FENV] < 0.52f) break;
			float cut = pass ? fe : fc;
			int py = -1;
			for (int i = 0; i < cw - 4; i += pass ? 3 : 1) {
				float f = 20.f * mm_exp2((float)i / (float)(cw - 4) * 9.966f);
				float m = fltMag(ty, f, cut, P[P_FRES], P[P_FGAIN]);
				float db = m > 1e-4f ? 6.0206f * mm_log2(m) : -80.f;
				int yy = cy + ch / 2 - (int)(db * (float)ch / 64.f);
				if (yy < cy + 2) yy = cy + 2;
				if (yy > cy + ch - 3) yy = cy + ch - 3;
				if (pass) pset(cx + 2 + i, yy, C_DIM);
				else {
					if (py >= 0) lineV(cx + 2 + i, py, yy, tc);
					py = yy;
				}
			}
		}
	} else {
		rect(cx + 2, cy + ch / 2, cw - 4, 1, C_DIM);
	}
	// draggable 2D CUT/RES crosshair
	int hx = cx + 4 + (int)(P[P_FCUT] * (float)(cw - 8));
	int hy = cy + ch - 5 - (int)(P[P_FRES] * (float)(ch - 10));
	rect(hx, cy + 2, 1, ch - 4, mix(0x0B0E13, tc, 0.35f));
	rect(cx + 2, hy, cw - 4, 1, mix(0x0B0E13, tc, 0.35f));
	rrect(hx - 5, hy - 5, 11, 11, gTouchKind == 54 ? C_AMBER : tc);
	rframe(hx - 5, hy - 5, 11, 11, C_WHITE);
	// inline readout
	char fcS[12], rsS[12], hd[40];
	engFmtParam(P_FCUT, P[P_FCUT], fcS, 12);
	engFmtParam(P_FRES, P[P_FRES], rsS, 12);
	mm_str(hd, 40, FTYPE_NAMES[ty], "  CUT ", fcS);
	text7(cx + 5, cy + 4, hd, tc);
	mm_str(hd, 40, "RES ", rsS, 0);
	text7(cx + cw - slen(hd) * 7 - 5, cy + 4, hd, C_TEXT);

	// bottom 2x4 controls
	int sy = cy + ch + 3;
	int sh = (by + bh - sy) / 2;
	int sw = VP_W / 4;
	for (int k = 0; k < 8; k++) {
		drawCtrlCell(VP_X + (k % 4) * sw, sy + (k / 4) * sh, sw, sh, &sub->slots[k], k, 1);
	}
}

__attribute__((unused)) static void drawViewAmp(const UiSub* sub, int by, int bh) {
	int ch = 92;
	int cx = VP_X + 3, cy = by + 2, cw = VP_W - 6;
	const float* P = gSong.p[gTrk];
	u32 tc = TCOL[gTrk];
	rect(cx, cy, cw, ch, 0x0B0E13);
	frame(cx, cy, cw, ch, gTouchKind == 55 ? C_WHITE : C_LINE);
	int pad = 10, gw = cw - pad * 2, baseY = cy + ch - 8, topY = cy + 14;
	int ax = cx + pad + (int)(P[P_AATK] * (float)gw * 0.34f);
	int dx = ax + 8 + (int)(P[P_ADEC] * (float)gw * 0.42f);
	int rx = dx + 8 + (int)(P[P_AREL] * (float)(cx + cw - pad - dx - 8));
	if (rx > cx + cw - pad) rx = cx + cw - pad;
	lineTo(cx + pad, baseY, ax, topY, tc);
	int py = topY;
	int span = dx - ax;
	if (span < 1) span = 1;
	for (int i = 1; i <= span; i++) {
		float u = (float)i / (float)span;
		float e = mm_exp2(-u * 6.f), r = usqrt(e), cv = P[P_ACURV] * 2.f;
		float sh = cv <= 1.f ? e + (r - e) * cv : r + (usqrt(r) - r) * (cv - 1.f);
		int yy = baseY - (int)(sh * (float)(baseY - topY));
		lineV(ax + i, py, yy, tc);
		py = yy;
	}
	lineTo(dx, py, rx, baseY, mix(C_DIM, tc, 0.5f));
	// draggable A, D, R handles
	int hyD = py;
	rrect(ax - 5, topY - 5, 11, 11, (gTouchKind == 55 && gWin.dragAdr == 0) ? C_AMBER : tc);
	rframe(ax - 5, topY - 5, 11, 11, C_WHITE);
	text7(ax - 2, topY - 3, "A", C_DARK);
	rrect(dx - 5, hyD - 5, 11, 11, (gTouchKind == 55 && gWin.dragAdr == 1) ? C_AMBER : tc);
	rframe(dx - 5, hyD - 5, 11, 11, C_WHITE);
	text7(dx - 2, hyD - 3, "D", C_DARK);
	rrect(rx - 5, baseY - 10, 11, 11, (gTouchKind == 55 && gWin.dragAdr == 2) ? C_AMBER : C_ELEV);
	rframe(rx - 5, baseY - 10, 11, 11, C_WHITE);
	text7(rx - 2, baseY - 8, "R", C_WHITE);
	text7(cx + cw - 74, cy + 3, "DRAG A/D/R", C_DIM);

	int sy = cy + ch + 3;
	int sh = (by + bh - sy) / 2;
	int sw = VP_W / 4;
	for (int k = 0; k < 8; k++) {
		drawCtrlCell(VP_X + (k % 4) * sw, sy + (k / 4) * sh, sw, sh, &sub->slots[k], k, 1);
	}
}

static void drawViewUsr(int by, int bh) {
	static const int A[12] = {A_SMP1, A_SMP2, A_SMP3, A_SMP4, A_RSM1, A_RSM2, A_RSM3, A_RSM4, A_SD1, A_SD2, A_SD3, A_SD4};
	static const char* RH[3] = {"MIC SAMPLE (1 S)", "INTERNAL RESAMPLE", "LOAD SD .WAV"};
	int rh = bh / 3;
	int cw = VP_W / 4;
	int st = engSampleState();
	for (int r = 0; r < 3; r++) {
		int ry = by + r * rh;
		text7(VP_X + 4, ry + 3, RH[r], r == 0 ? C_REC : r == 1 ? C_CYAN : C_AMBER);
		for (int c = 0; c < 4; c++) {
			int a = A[r * 4 + c];
			int x = VP_X + c * cw + 2, y = ry + 14, w = cw - 4, h = rh - 18;
			u32 bg = (r == 0 && st >= 0 && st < 100) ? 0x3A1712 : C_BTN;
			u32 br = r == 0 ? C_REC : r == 1 ? C_CYAN : C_AMBER;
			srect(x, y, w, h, bg);
			rframe(x, y, w, h, br);
			text7C(x + w / 2, y + h / 2 - 4, ACT_N[a], C_WHITE);
		}
	}
}

static void drawViewSteps(int by, int bh) {
	int len = engClipLen(gSong.curPat, gTrk), spv = stepsPerView(), np = (len + spv - 1) / spv;
	if (np < 1) np = 1;
	int base = stepPgView() * 16 / spv * spv, pg = base / spv;
	u32 tc = TCOL[gTrk];
	// top strip (26 px): < PG 1/8 > | LEN | RATE | QTIZE | P-LOCK indicator
	int barH = 26;
	srect(VP_X + 3, by + 3, 21, barH - 5, C_BTN); rframe(VP_X + 3, by + 3, 21, barH - 5, C_BTNE); text7C(VP_X + 13, by + 9, "<", C_TEXT);
	char pb[8]; pb[0] = (char)('1' + pg); pb[1] = '/'; pb[2] = (char)('0' + np); pb[3] = 0;
	srect(VP_X + 26, by + 3, 34, barH - 5, C_LBOX); text7C(VP_X + 43, by + 9, pb, C_DARK);
	srect(VP_X + 62, by + 3, 21, barH - 5, C_BTN); rframe(VP_X + 62, by + 3, 21, barH - 5, C_BTNE); text7C(VP_X + 72, by + 9, ">", C_TEXT);

	char lb[14], rb[14], qb[14];
	char v1[8], v2[8], v3[8];
	engFmtParam(P_LEN, gSong.p[gTrk][P_LEN], v1, 8);
	engFmtParam(P_RATE, gSong.p[gTrk][P_RATE], v2, 8);
	engFmtParam(P_QTIZE, gSong.p[gTrk][P_QTIZE], v3, 8);
	mm_str(lb, 14, "LN ", v1, 0);
	mm_str(rb, 14, "RT ", v2, 0);
	mm_str(qb, 14, "QT ", v3, 0);
	srect(VP_X + 88, by + 3, 62, barH - 5, C_BTN); rframe(VP_X + 88, by + 3, 62, barH - 5, C_BTNE); textFitC(VP_X + 119, by + 9, 56, lb, C_TEXT);
	srect(VP_X + 152, by + 3, 64, barH - 5, C_BTN); rframe(VP_X + 152, by + 3, 64, barH - 5, C_BTNE); textFitC(VP_X + 184, by + 9, 58, rb, C_TEXT);
	srect(VP_X + 218, by + 3, 65, barH - 5, gWin.lHeld ? 0x3A1724 : C_BTN);
	rframe(VP_X + 218, by + 3, 65, barH - 5, gWin.lHeld ? C_AMBER : C_BTNE);
	textFitC(VP_X + 250, by + 9, 58, gWin.lHeld ? "P-LOCK" : qb, gWin.lHeld ? C_WHITE : C_TEXT);

	// 2x8 (16 steps) or 4x8 (32 steps) velocity-bar step pads, 35 px wide
	int gy = by + barH + 2;
	int gh = bh - barH - 4;
	int ph = gh / (spv / 8);
	int pw = VP_W / 8;   // 35 px
	const Step* st = gSong.pat[gSong.curPat].s[gTrk];
	for (int k = 0; k < spv; k++) {
		int si = base + k;
		int x = VP_X + (k % 8) * pw + 2;
		int y = gy + (k / 8) * ph + 1;
		int w = pw - 3, h = ph - 3;
		if (si >= len) { rrect(x, y, w, h, C_BG); continue; }
		int kind = st[si].on & 3, on = kind == STEP_TRIG;   // LCK / KIL steps draw on their own
		int head = gPlaying && gPlayStep[gTrk] == si;
		int lk = 0;
		if (kind) {
			lk = engStepHasLocks(gSong.curPat, gTrk, si);
			for (int q = 0; q < NL; q++) lk |= st[si].lock[q] != 0;
		}
		u32 bg = stepTint(C_ROWSH, k);
		srect(x, y, w, h, bg);
		if (on) {
			float vv = (float)st[si].vel / 127.f;
			int vh = 6 + (int)(vv * (float)(h - 10));
			rect(x + 2, y + h - 2 - vh, w - 4, vh, mix(bg, tc, 0.55f + 0.45f * vv));
			rect(x + 2, y + h - 2 - vh, w - 4, 2, C_WHITE);
		}
		if (kind == STEP_LOCK) { rframe(x + 3, y + 3, w - 6, h - 6, C_AMBER); textFitC(x + w / 2, y + h - 14, w - 4, "LK", C_AMBER); }   // a trigless lock: hollow amber
		if (kind == STEP_KILL) { rect(x + 2, y + 2, w - 4, h - 4, C_DARK); rframe(x + 3, y + 3, w - 6, h - 6, C_REC); textFitC(x + w / 2, y + h - 14, w - 4, "KL", C_REC); }   // a kill: dark, red
		rframe(x, y, w, h, head ? C_AMBER : (si == gEdit) ? C_WHITE : lk ? C_AMBER : kind == STEP_KILL ? C_REC : on ? tc : C_LINE);
		char n[4]; mm_itoa(si + 1, n);
		text7(x + 3, y + 3, n, kind ? C_WHITE : C_DIM);
		if (lk) { rrect(x + w - 11, y + 3, 9, 10, C_AMBER); text7(x + w - 10, y + 4, "P", C_DARK); }
		if (st[si].gate & STEP_CLR) { rrect(x + w - 11, y + 15, 9, 10, C_WHITE); text7(x + w - 10, y + 16, "C", C_DARK); }   // this step flips COLOR
		if (on && (st[si].ratchet & RATCH_CNT) > 1) {
			char rn[4] = {(char)('0' + (st[si].ratchet & RATCH_CNT)), 'X', 0};
			text7(x + 3, y + 14, rn, C_WHITE);
		}
		if (on && st[si].note) {
			char nn[8]; pitchName(gTrk, st[si].note, nn);
			textFitC(x + w / 2, y + h - 12, w - 4, nn, C_DARK);
		} else if (on) {
			char vn[4]; mm_itoa(st[si].vel, vn);
			textFitC(x + w / 2, y + h - 12, w - 4, vn, C_DARK);
		}
	}
}

static void drawViewLocks(const UiSub* sub, int by, int bh) {
	if (gEdit < 0) openStep(stepPgShown() * 16);
	stepToVals();
	int barH = 22;
	srect(VP_X + 3, by + 3, 21, barH - 5, C_BTN); rframe(VP_X + 3, by + 3, 21, barH - 5, C_BTNE); text7C(VP_X + 13, by + 7, "<", C_TEXT);
	char sb[12], sn[4]; mm_itoa(gEdit + 1, sn); mm_str(sb, 12, "ST ", sn, 0);
	srect(VP_X + 26, by + 3, 54, barH - 5, C_LBOX); text7C(VP_X + 53, by + 7, sb, C_DARK);
	srect(VP_X + 82, by + 3, 21, barH - 5, C_BTN); rframe(VP_X + 82, by + 3, 21, barH - 5, C_BTNE); text7C(VP_X + 92, by + 7, ">", C_TEXT);
	static const char* AB[4] = {"CLR", "CPY", "PST", "ON"};
	static const char* ON_N[4] = {"OFF", "ON", "LCK", "KIL"};
	static const char* RM_N[NRM] = {"FLT", "UP", "DN", "FLM", "ACC", "DEC", "OCT"};
	Step* st = editStep();
	for (int b = 0; b < 5; b++) {   // CLR CPY PST, then the step's kind (OFF / ON / LCK / KIL), then how its repeats go (R.MD)
		int bx = VP_X + 108 + b * 35, bw = b == 4 ? 36 : 33;
		int k = st ? st->on & 3 : 0, on = (b == 3 && k) || (b == 4 && st && RATCH_MODE(st->ratchet));
		u32 oc = b == 3 && k == STEP_KILL ? C_REC : b == 3 && k == STEP_LOCK ? C_AMBER : TCOL[gTrk];
		srect(bx, by + 3, bw, barH - 5, C_BTN);
		rframe(bx, by + 3, bw, barH - 5, on ? oc : C_BTNE);
		if (on) rect(bx + 1, by + barH - 5, bw - 2, 2, oc);
		const char* lb = b == 3 ? ON_N[k] : b == 4 ? (st ? RM_N[RATCH_MODE(st->ratchet) % NRM] : "FLT") : AB[b];
		textFitC(bx + bw / 2, by + 7, bw - 4, lb, C_WHITE);
	}
	drawViewSlots(sub, by + barH + 2, bh - barH - 2);
}

static void drawViewLBars(int by, int bh) {
	static const char* LN[4] = {"POS", "TUNE", "DEC", "FM"};
	static const int LP[4] = {P_POS, P_TUNE, P_DECAY, P_FM};
	int barH = 22;
	for (int l = 0; l < 4; l++) {
		int x = VP_X + 3 + l * 44, on = gWin.lockLane == l;
		srect(x, by + 3, 42, barH - 5, C_BTN);
		rframe(x, by + 3, 42, barH - 5, C_BTNE);
		if (on) rect(x + 1, by + barH - 5, 40, 2, C_AMBER);
		text7C(x + 21, by + 7, LN[l], on ? C_WHITE : C_DIM);
	}
	srect(VP_X + 181, by + 3, 57, barH - 5, C_BTN); rframe(VP_X + 181, by + 3, 57, barH - 5, C_BTNE);   // SHAPE: draw a whole lane at once
	text7C(VP_X + 209, by + 7, "SHAPE", C_TEXT);
	int len = engTrackLen(gTrk), np = (len + 15) / 16;
	if (np < 1) np = 1;
	int pg = stepPgShown();
	char pb[8]; pb[0] = 'P'; pb[1] = (char)('1' + pg); pb[2] = '/'; pb[3] = (char)('0' + np); pb[4] = 0;
	srect(VP_X + 240, by + 3, 43, barH - 5, C_BTN); rframe(VP_X + 240, by + 3, 43, barH - 5, C_BTNE);
	text7C(VP_X + 261, by + 7, pb, C_TEXT);

	int gy = by + barH + 2, gh = bh - barH - 4, ph = gh / 2, pw = VP_W / 8;
	const Step* st = gSong.pat[gSong.curPat].s[gTrk];
	float base = gSong.p[gTrk][LP[gWin.lockLane]];
	for (int k = 0; k < 16; k++) {
		int si = pg * 16 + k;
		int x = VP_X + (k % 8) * pw + 2, y = gy + (k / 8) * ph + 1, w = pw - 3, h = ph - 3;
		if (si >= len) { rrect(x, y, w, h, C_BG); continue; }
		int lv = st[si].lock[gWin.lockLane];
		float v = lv ? (float)(lv - 1) / 254.f : base;
		srect(x, y, w, h, C_ROWSH);
		int vh = 4 + (int)(v * (float)(h - 8));
		u32 fc = lv ? C_AMBER : mix(C_ROWSH, TCOL[gTrk], st[si].on ? 0.42f : 0.14f);
		rect(x + 2, y + h - 2 - vh, w - 4, vh, fc);
		if (lv) rect(x + 2, y + h - 2 - vh, w - 4, 2, C_WHITE);
		rframe(x, y, w, h, (gPlaying && gPlayStep[gTrk] == si) ? C_AMBER : lv ? C_AMBER : C_LINE);
		char n[4]; mm_itoa(si + 1, n);
		text7(x + 3, y + 3, n, lv ? C_WHITE : C_DIM);
	}
}

static void drawViewTrks(int by, int bh) {
	int cw = VP_W / 4, ch = bh / 2;
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + (t % 4) * cw + 3;
		int y = by + (t / 4) * ch + 3;
		int w = cw - 6, h = ch - 6;
		int sel = (t == gTrk);
		int pmut = engMutedPat(t), gmut = engMutedGlob(t), so = (gSolo >> t) & 1;
		u32 tc = TCOL[t];
		srect(x, y, w, h, sel ? C_ROWSH : mix(C_PANEL, tc, gFlash[t] * 0.18f));
		rframe(x, y, w, h, sel ? tc : C_LINE);
		// top 2 px drum-colour bar + white-boxed track name
		rect(x + 3, y + 3, w - 6, 2, tc);
		char hd[10], tn[4]; mm_itoa(t + 1, tn);
		mm_str(hd, 10, tn, " ", gSong.name[t]);
		{   // EX (left out of CONTROL ALL) and BR (follows BRAIN): small tags beside the name
			int ex = (gSong.caExcl >> t) & 1, br = (gSong.brainMask >> t) & 1, nb = ex + br, bw = w - 6 - nb * 20;
			lbox(x + 3 + bw / 2, y + 7, bw, hd, (pmut || gmut) && !so);
			int tx = x + w - 21;
			if (ex) { srect(tx, y + 3, 18, 11, C_AMBER); text7C(tx + 9, y + 5, "EX", C_DARK); tx -= 20; }
			if (br) { srect(tx, y + 3, 18, 11, C_CYAN); text7C(tx + 9, y + 5, "BR", C_DARK); }
		}
		// structure / layer tag + meter bar
		int st = pstep(gSong.p[t][P_STRUCT], NSTRUCT);
		textFitC(x + w / 2, y + 23, w - 8, st ? engStructShort(st) : "LAYERS", C_DIM);
		int mw = w - 12, mh = 5, my = y + 36;
		rect(x + 6, my, mw, mh, C_DARK);
		int fill = (int)(gLvl[t] * (float)mw);
		if (fill > mw) fill = mw;
		if (fill > 0) rect(x + 6, my, fill, mh, engSilent(t) ? C_DIM : meterCol(gLvl[t], tc));
		// M (tap=pattern, hold/L=global) and S (solo) buttons at bottom of card
		int bY = y + h - 25, bH = 21, bW = (w - 10) / 2;
		u32 mBg = gmut ? C_AMBER : pmut ? C_TEXT : C_BTN;
		srect(x + 4, bY, bW, bH, mBg);
		rframe(x + 4, bY, bW, bH, gmut ? C_WHITE : pmut ? C_TEXT : C_BTNE);
		textFitC(x + 4 + bW / 2, bY + 7, bW - 2, gmut ? "GLB" : pmut ? "MUT" : "M", (gmut || pmut) ? C_DARK : C_TEXT);
		srect(x + 6 + bW, bY, bW, bH, so ? C_SOLO : C_BTN);
		rframe(x + 6 + bW, bY, bW, bH, so ? C_WHITE : C_BTNE);
		text7C(x + 6 + bW + bW / 2, bY + 7, "S", so ? C_DARK : C_TEXT);
	}
}

static void drawViewClips(int by, int bh) {
	(void)bh;
	int bank = gWin.clipBank & 1;
	int baseP = bank * 4;
	// 1. Compact Ulm / Braun top toolbar (y = by + 3 .. by + 20)
	{
		int ty = by + 3, th = 17;
		char qb[12], bb[8], lb[12];
		mm_str(qb, 12, "Q:", CLQ_NAMES[gClipQuant % NCLQ], 0);
		srect(VP_X + 3, ty, 47, th, C_BTN);
		rframe(VP_X + 3, ty, 47, th, C_BTNE);
		textFitC(VP_X + 26, ty + 5, 43, qb, C_WHITE);

		srect(VP_X + 52, ty, 54, th, C_BTN);
		rframe(VP_X + 52, ty, 54, th, gClipTrig != CLM_LATCH ? C_AMBER : C_BTNE);
		if (gClipTrig != CLM_LATCH) rect(VP_X + 53, ty + th - 3, 52, 2, C_AMBER);
		textFitC(VP_X + 79, ty + 5, 50, CLM_NAMES[gClipTrig % NCLM], gClipTrig != CLM_LATCH ? C_AMBER : C_WHITE);

		mm_str(bb, 8, bank ? "S5-8" : "S1-4", 0, 0);
		srect(VP_X + 108, ty, 42, th, C_BTN);
		rframe(VP_X + 108, ty, 42, th, bank ? C_AMBER : C_BTNE);
		if (bank) rect(VP_X + 109, ty + th - 3, 40, 2, C_AMBER);
		textFitC(VP_X + 129, ty + 5, 38, bb, C_WHITE);

		int ct = gWin.clipCurT & 7, cp = gWin.clipCurP & 7;
		int rawL = engClipLenRaw(cp, ct), effL = engClipLen(cp, ct);
		char ln[6]; mm_itoa(effL, ln);
		mm_str(lb, 12, "LN:", ln, rawL ? "*" : 0);
		srect(VP_X + 152, ty, 58, th, C_BTN);
		rframe(VP_X + 152, ty, 58, th, rawL ? C_AMBER : C_BTNE);
		textFitC(VP_X + 181, ty + 5, 54, lb, rawL ? C_AMBER : C_TEXT);

		srect(VP_X + 212, ty, 71, th, C_BTN);
		rframe(VP_X + 212, ty, 71, th, gWin.lHeld ? C_AMBER : C_BTNE);
		textFitC(VP_X + 247, ty + 5, 67, gWin.lHeld ? (gClipEmptyStop ? "EMP:STP" : "EMP:KIP") : "CAPT", gWin.lHeld ? C_AMBER : C_TEXT);
	}

	// 2. Track headers (9 columns, fw = 31 px, matching MIX)
	int fw = VP_W / 9;
	int hy = by + 23;
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + t * fw;
		u32 tc = TCOL[t];
		rect(x + 3, hy, fw - 6, 2, tc);
		char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 4; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		lbox(x + fw / 2, hy + 3, fw - 2, nm, engSilent(t));
	}
	{
		int x = VP_X + 8 * fw;
		rect(x, hy, 1, 170, C_LINE);
		rect(x + 4, hy, fw - 6, 2, C_WHITE);
		srect(x + 2, hy + 3, fw - 3, 11, C_BTN);
		rframe(x + 2, hy + 3, fw - 3, 11, C_BTNE);
		textFitC(x + 2 + (fw - 3) / 2, hy + 5, fw - 5, "SCN", C_TEXT);
	}

	// 3. 4x9 Clip Grid (rows 0..3 -> scenes baseP..baseP+3)
	int gy = by + 39, rh = 33;
	int pulse = ((int)(gTime * 6.f)) & 1;
	float qph = engClipQuantPhase();
	for (int r = 0; r < 4; r++) {
		int p = baseP + r;
		int y = gy + r * rh;
		int anyOnScene = 0, allMatchScene = 1;
		for (int t = 0; t < NTRK; t++) {
			int x = VP_X + t * fw + 1;
			int w = fw - 2, h = rh - 3;
			u32 tc = TCOL[t];
			int has = engClipHasHits(p, t);
			int actP = engActivePat(t);
			int playing = (actP == p) && (gPlaying || gClipMode);
			int queued = (gClipMode && gClipQueue[t] == p);
			int focused = (t == gWin.clipCurT && p == gWin.clipCurP);
			if (has) anyOnScene = 1;
			if (has && actP != p) allMatchScene = 0;
			if (!has && gClipEmptyStop && actP >= 0) allMatchScene = 0;

			if (!has && !playing && !queued) {
				// Empty slot: recessed dark well
				rrect(x, y, w, h, C_BG);
				rframe(x, y, w, h, focused ? C_DIM : 0x2C2B28);
				pset(x + w / 2, y + h / 2, 0x3A3935);
				continue;
			}
			u32 bg = playing ? mix(C_BTN, tc, 0.22f) : C_BTN;
			u32 br = queued ? (pulse ? C_AMBER : C_WHITE) : playing ? tc : focused ? C_TEXT : C_BTNE;
			srect(x, y, w, h, bg);
			rframe(x, y, w, h, br);
			if (playing) frame(x + 1, y + 1, w - 2, h - 2, tc);
			if (queued) frame(x + 1, y + 1, w - 2, h - 2, pulse ? C_AMBER : C_DIM);

			// Top-left: play triangle when active, or slot index 1..8
			if (playing) {
				for (int k = 0; k < 4; k++) rect(x + 3 + k, y + 3 + k / 2, 1, 5 - (k / 2) * 2, C_WHITE);
			} else {
				char sn[2] = {(char)('1' + p), 0};
				text7(x + 3, y + 2, sn, queued ? C_AMBER : C_DIM);
			}
			// Top-right: clip length badge (amber if independent length)
			{
				int rawL = engClipLenRaw(p, t), effL = engClipLen(p, t);
				char lb[5]; mm_itoa(effL, lb);
				int lw = textW(lb);
				text7(x + w - 3 - lw, y + 2, lb, rawL ? C_AMBER : C_DIM);
			}
			// Middle: mini 8-segment rhythm density preview of the clip's steps
			if (has) {
				int clen = engClipLen(p, t);
				const Step* st = gSong.pat[p].s[t];
				int segs = 8, segW = 2, sx0 = x + 3, sy0 = y + 14;
				for (int q = 0; q < segs; q++) {
					int i0 = q * clen / segs, i1 = (q + 1) * clen / segs;
					if (i1 <= i0) i1 = i0 + 1;
					int hit = 0;
					for (int i = i0; i < i1 && i < clen; i++) {
						if (st[i].on) { hit = 1; break; }
					}
					u32 sc = hit ? (playing ? tc : mix(C_BTN, tc, 0.55f)) : 0x1E1D1B;
					rect(sx0 + q * 3, sy0, segW, hit ? 5 : 2, sc);
				}
			}
			// Bottom progress sweep (playing) or quantize countdown bar (queued)
			if (playing && gPlaying) {
				float pr = engClipProgress(t);
				int pw = (int)(pr * (float)(w - 6));
				if (pw < 1) pw = 1;
				rect(x + 3, y + h - 5, w - 6, 2, 0x1A1917);
				rect(x + 3, y + h - 5, pw, 2, gClipOneShot[t] ? C_AMBER : tc);
			} else if (queued) {
				int qw = (int)(qph * (float)(w - 6));
				rect(x + 3, y + h - 5, w - 6, 2, 0x262420);
				if (qw > 0) rect(x + 3, y + h - 5, qw, 2, C_AMBER);
			}
		}
		// Column 8: Master Scene Launch button
		{
			int x = VP_X + 8 * fw + 2, w = fw - 3, h = rh - 3;
			int sq = (gClipMode && gClipSceneQ == p);
			int scAct = anyOnScene && allMatchScene && (gPlaying || gClipMode);
			srect(x, y, w, h, sq ? 0x2A2312 : C_BTN);
			rframe(x, y, w, h, sq ? (pulse ? C_AMBER : C_WHITE) : scAct ? C_AMBER : C_BTNE);
			if (scAct) rect(x + 1, y + h - 3, w - 2, 2, C_AMBER);
			for (int k = 0; k < 5; k++) rect(x + 5 + k, y + 10 + k / 2, 1, 7 - (k / 2) * 2, (sq || scAct) ? C_AMBER : anyOnScene ? C_WHITE : C_DIM);
			char sn[2] = {(char)('1' + p), 0};
			text7(x + 14, y + 10, sn, (sq || scAct) ? C_AMBER : anyOnScene ? C_WHITE : C_DIM);
		}
	}

	// 4. Bottom Track Stop Row (y = by + 173 .. by + 193) + Red STOP ALL
	int sy = by + 173, sh = 20;
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + t * fw + 1, w = fw - 2;
		int stopped = (gClipMode && gClipPlay[t] < 0);
		int stopQ = (gClipMode && gClipQueue[t] == -1);
		srect(x, sy, w, sh, C_BTN);
		rframe(x, sy, w, sh, stopQ ? (pulse ? C_AMBER : C_WHITE) : C_BTNE);
		rect(x + w / 2 - 3, sy + sh / 2 - 3, 6, 6, stopQ ? C_AMBER : stopped ? C_LINE : C_TEXT);
	}
	{
		int x = VP_X + 8 * fw + 2, w = fw - 3;
		srect(x, sy, w, sh, C_BTN);
		rframe(x, sy, w, sh, C_REC);
		textFitC(x + w / 2, sy + 6, w - 4, "STOP", C_RECT);
	}
}

static void drawViewSong(int by, int bh) {
	(void)bh;
	Song* S = &gSong;
	text7(VP_X + 4, by + 3, "PATTERNS (TAP TO QUEUE)", C_DIM);
	int pw = (VP_W - 8) / 8;
	for (int p = 0; p < NPAT; p++) {
		int x = VP_X + 4 + p * pw, y = by + 12;
		int cur = (S->curPat == p), q = (gQueuedPat == p);
		srect(x + 1, y, pw - 2, 24, C_BTN);
		rframe(x + 1, y, pw - 2, 24, cur ? C_AMBER : q ? C_GREEN : C_BTNE);
		if (cur) rect(x + 2, y + 21, pw - 4, 2, C_AMBER);
		char pn[4] = {'P', (char)('1' + p), 0};
		text7C(x + pw / 2, y + 8, pn, cur ? C_WHITE : q ? C_GREEN : C_TEXT);
	}
	// Per-pattern volume bar (y = by + 39..56): drag left/right to level-match P1-P8 (unity 100% at 75%)
	{
		int vx = VP_X + 4, vy = by + 39, vw = VP_W - 144, vh = 17;
		float pv = (S->p[S->curPat][P_EXINIT] > 0.5f) ? S->p[S->curPat][P_PATVOL] : 0.75f;
		srect(vx, vy, vw, vh, C_BTN);
		rframe(vx, vy, vw, vh, gTouchKind == 65 ? C_WHITE : C_BTNE);
		int ux = vx + (int)(0.75f * (float)(vw - 2));
		int fw = (int)(pv * (float)(vw - 2));
		if (fw > 0) rect(vx + 1, vy + 2, fw, vh - 4, mix(C_BTN, C_AMBER, 0.55f));
		rect(ux, vy + 1, 1, vh - 2, C_WHITE);
		char vl[24], pn[4], vn[8];
		mm_itoa(S->curPat + 1, pn);
		mm_itoa((int)(pv / 0.75f * 100.f + 0.5f), vn);
		mm_str(vl, 24, "P", pn, " VOL ");
		int k = slen(vl);
		mm_str(vl + k, 24 - k, vn, "%", 0);
		text7(vx + 6, vy + 5, vl, C_WHITE);
	}
	{   // M.RST: this pattern's master reset (every track back to step 1 every 16 / 32 / 48 / 64 master 16ths)
		static const char* RN[5] = {"RST:OFF", "RST:16", "RST:32", "RST:48", "RST:64"};
		int r = S->patReset[S->curPat % NPAT] % 5, rx = VP_X + VP_W - 68, ry = by + 39;
		srect(rx, ry, 64, 17, C_BTN);
		rframe(rx, ry, 64, 17, r ? C_AMBER : C_BTNE);
		if (r) rect(rx + 1, ry + 14, 62, 2, C_AMBER);
		text7C(rx + 32, ry + 5, RN[r], r ? C_WHITE : C_TEXT);
		int b = S->brainRoot[S->curPat % NPAT], bx = VP_X + VP_W - 136;   // BRN: this pattern's transpose in scale degrees (tap left -, right +)
		char bv[12], bn[6]; int k = 0; if (b > 0) bn[k++] = '+'; mm_itoa(b, bn + k); mm_str(bv, 12, "BRN:", bn, 0);
		srect(bx, ry, 64, 17, C_BTN); rframe(bx, ry, 64, 17, b ? C_CYAN : C_BTNE);
		if (b) rect(bx + 1, ry + 14, 62, 2, C_CYAN);
		text7C(bx + 32, ry + 5, bv, b ? C_WHITE : C_TEXT);
	}
	static const char* CB[5] = {"SONG", "LOOP", "+ADD", "-POP", "CLR"};
	int cy = by + 59, cw = (VP_W - 8) / 5;
	for (int b = 0; b < 5; b++) {
		int x = VP_X + 4 + b * cw;
		int on = (b == 0 && S->songOn) || (b == 1 && S->chainLoop);
		srect(x + 1, cy, cw - 2, 17, C_BTN);
		rframe(x + 1, cy, cw - 2, 17, on ? C_AMBER : C_BTNE);
		if (on) rect(x + 2, cy + 14, cw - 4, 2, C_AMBER);
		text7C(x + cw / 2, cy + 5, CB[b], on ? C_WHITE : C_TEXT);
	}
	int gy = by + 79, gw = (VP_W - 8) / 8;
	for (int i = 0; i < 16; i++) {
		int x = VP_X + 4 + (i % 8) * gw, y = gy + (i / 8) * 27;
		int here = S->songOn && gPlaying && i == gSongIdx;
		if (i >= S->chainN) {
			rrect(x + 1, y, gw - 2, 24, C_BG);
			if (i == S->chainN) text7C(x + gw / 2, y + 8, "+", C_DIM);
			continue;
		}
		srect(x + 1, y, gw - 2, 24, C_BTN);
		rframe(x + 1, y, gw - 2, 24, here ? C_AMBER : C_BTNE);
		if (here) rect(x + 2, y + 21, gw - 4, 2, C_AMBER);
		char p[4] = {'P', (char)('1' + S->chainPat[i] % NPAT), 0};
		char b2[6]; b2[0] = 'x'; mm_itoa(S->chainRep[i] + 1, b2 + 1);
		text7C(x + gw / 2, y + 2, p, C_WHITE);
		text7C(x + gw / 2, y + 13, b2, C_DIM);
	}
	// bottom quick perf buttons: STUTTER 1/4..1/32, RANDOM, FULL SONG
	static const char* PB[5] = {"1/4", "1/8", "1/16", "1/32", "RND"};
	static const float SL[4] = {4.f, 2.f, 1.f, 0.5f};
	int py = by + 135;
	for (int b = 0; b < 5; b++) {
		int x = VP_X + 4 + b * cw;
		int on = b < 4 ? (gStutLen == SL[b]) : gPerfRand;
		srect(x + 1, py, cw - 2, 30, on ? C_REC : C_BTN);
		rframe(x + 1, py, cw - 2, 30, on ? C_RECT : C_BTNE);
		text7C(x + cw / 2, py + 5, b < 4 ? "STUT" : "HOLD", on ? C_DARK : C_DIM);
		text7C(x + cw / 2, py + 17, PB[b], on ? C_DARK : C_WHITE);
	}
	srect(VP_X + 4, by + 169, VP_W - 8, 22, C_BTN);
	rframe(VP_X + 4, by + 169, VP_W - 8, 22, C_BTNE);
	rect(VP_X + 5, by + 188, VP_W - 10, 2, C_AMBER);
	text7C(VP_X + VP_W / 2, by + 176, "OPEN FULL SONG & PERFORM", C_WHITE);
}

static int gMmPrev;   // MASTER MUTE before this press (a hold is momentary: release puts it back)
static void drawViewMix(int by, int bh) {
	int fw = VP_W / 9;   // 8 track strips + MSTR
	int ty = by + 44, th = bh - 82;
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + t * fw;
		int sel = (t == gTrk);
		int pmut = engMutedPat(t), gmut = engMutedGlob(t), mut = pmut || gmut, so = (gSolo >> t) & 1;
		int drag = (gTouchKind == 56 && gTouchIdx == t);
		u32 tc = TCOL[t];
		float v = gSong.p[t][P_LEVEL];
		if (sel) rect(x + 1, by + 2, fw - 1, bh - 4, C_ROWSH);
		if (t > 0) rect(x, by + 3, 1, bh - 6, C_LINE);
		// top 2 px drum-colour bar + bone name pill (struck through when muted)
		rect(x + 4, by + 3, fw - 8, 2, tc);
		char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 4; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		lbox(x + fw / 2, by + 6, fw - 2, nm, mut && !so);
		// inline 25x25 matte Blender pan knob with white inset pointer notch + compact pan readout
		{
			int pcx = x + fw / 2, pcy = by + 30;
			float pv = gSong.p[t][P_PAN];
			blitSprite(pcx - 12, pcy - 12, SP_KNOB25_W, SP_KNOB25_H, SP_KNOB25_PX, SP_KNOB25_PAL);
			float an = -2.3562f + 4.7124f * pv, sx = mm_sin(an), sy = -mm_sin(an + 1.5708f);
			for (int q = 8; q <= 10; q++) {
				int px = pcx + (int)(sx * (float)q + (sx < 0 ? -0.5f : 0.5f));
				int py = pcy + (int)(sy * (float)q + (sy < 0 ? -0.5f : 0.5f));
				pset(px, py, C_WHITE);
			}
			char pb[6];
			int pi = (int)((pv - 0.5f) * 200.f + (pv >= 0.5f ? 0.5f : -0.5f));
			if (pi > -3 && pi < 3) { pb[0] = 'C'; pb[1] = 0; }
			else { pb[0] = pi < 0 ? 'L' : 'R'; mm_itoa(pi < 0 ? -pi : pi, pb + 1); }
			textFitC(pcx, pcy - 3, 18, pb, C_WHITE);
		}
		// recessed fader slot + Braun calibrated dB ruler ladder + live meter + thick Blender cap with track-colour mark
		int sx = x + fw / 2 - 5, sw = 5;
		for (int q = 0; q <= 4; q++) {
			int ry = ty + 4 + (th - 8) * q / 4;
			int isUnity = (q == 1);
			rect(sx - (isUnity ? 5 : 3), ry, isUnity ? 4 : 2, 1, isUnity ? C_DIM : C_KNOBE);
			rect(sx + sw + 1, ry, isUnity ? 4 : 2, 1, isUnity ? C_DIM : C_KNOBE);
		}
		rect(sx, ty, sw, th, C_DARK);
		recessedFrame(sx, ty, sw, th);
		int barH = (int)(v * (float)(th - 2));
		if (barH > 0) rect(sx + 1, ty + th - 1 - barH, sw - 2, barH, mix(C_DARK, tc, (mut && !so) ? 0.25f : 0.65f));
		int mh = (int)(gLvl[t] * (float)(th - 2));
		if (mh > th - 2) mh = th - 2;
		rect(x + fw - 7, ty + 1, 3, th - 2, C_BG);
		if (mh > 0) rect(x + fw - 7, ty + th - 1 - mh, 3, mh, engSilent(t) ? C_DIM : meterCol(gLvl[t], tc));
		int ky = ty + th - 5 - (int)(v * (float)(th - 10));
		blitSprite(x + 3, ky - 5, SP_CAP25_W, SP_CAP25_H, SP_CAP25_PX, SP_CAP25_PAL);
		rect(x + 6, ky - 1, fw - 12, 2, drag ? C_AMBER : tc);
		// bone level value pill + separate Ulm M and S keycaps underneath
		{
			char vl[6];
			mm_itoa((int)(v * 100.f + 0.5f), vl);
			lbox(x + fw / 2, by + bh - 35, fw - 4, vl, 0);
		}
		{
			int bY = by + bh - 21, bW = (fw - 5) / 2;
			u32 mBg = gmut ? C_AMBER : pmut ? C_TEXT : C_BTN;
			u32 mBr = gmut ? C_WHITE : pmut ? C_TEXT : C_BTNE;
			u32 mFg = (gmut || pmut) ? C_DARK : C_TEXT;
			srect(x + 2, bY, bW, 16, mBg);
			rframe(x + 2, bY, bW, 16, mBr);
			text7C(x + 2 + bW / 2, bY + 4, gmut ? "G" : "M", mFg);
			srect(x + 3 + bW, bY, bW, 16, so ? C_SOLO : C_BTN);
			rframe(x + 3 + bW, bY, bW, 16, so ? C_WHITE : C_BTNE);
			text7C(x + 3 + bW + bW / 2, bY + 4, "S", so ? C_DARK : C_TEXT);
		}
	}
	{   // MSTR: master volume + MASTER MUTE (tap: on / off; hold: momentary)
		int x = VP_X + 8 * fw, drag = gTouchKind == 67, mm = gMasterMute;
		float v = gSong.m[M_VOL];
		rect(x, by + 3, 1, bh - 6, C_LINE);
		rect(x + 4, by + 3, fw - 6, 2, C_WHITE);
		lbox(x + 2 + (fw - 2) / 2, by + 6, fw - 2, "MSTR", mm);
		// stereo bus indicator aligned with track pan knobs
		{
			int pcx = x + fw / 2 + 1, pcy = by + 30;
			blitSprite(pcx - 12, pcy - 12, SP_KNOB25_W, SP_KNOB25_H, SP_KNOB25_PX, SP_KNOB25_PAL);
			text7C(pcx, pcy - 3, "ST", C_DIM);
		}
		int sx = x + fw / 2 - 2, sw = 5;
		for (int q = 0; q <= 4; q++) {
			int ry = ty + 4 + (th - 8) * q / 4;
			int isUnity = (q == 1);
			rect(sx - (isUnity ? 5 : 3), ry, isUnity ? 4 : 2, 1, isUnity ? C_DIM : C_KNOBE);
			rect(sx + sw + 1, ry, isUnity ? 4 : 2, 1, isUnity ? C_DIM : C_KNOBE);
		}
		rect(sx, ty, sw, th, C_DARK);
		recessedFrame(sx, ty, sw, th);
		int barH = (int)(v * (float)(th - 2));
		if (barH > 0) rect(sx + 1, ty + th - 1 - barH, sw - 2, barH, mm ? 0x3A1712 : mix(C_DARK, C_WHITE, 0.45f));
		int ky = ty + th - 5 - (int)(v * (float)(th - 10));
		blitSprite(x + 3, ky - 5, SP_CAP26_W, SP_CAP26_H, SP_CAP26_PX, SP_CAP26_PAL);
		rect(x + 6, ky - 1, fw - 11, 2, drag ? C_AMBER : C_DARK);
		{
			char vl[6];
			mm_itoa((int)(v * 100.f + 0.5f), vl);
			lbox(x + 2 + (fw - 2) / 2, by + bh - 35, fw - 4, vl, 0);
		}
		int bY = by + bh - 21;
		srect(x + 2, bY, fw - 3, 16, mm ? C_REC : C_BTN);
		rframe(x + 2, bY, fw - 3, 16, mm ? C_RECT : C_BTNE);
		textFitC(x + 2 + (fw - 3) / 2, bY + 4, fw - 4, "MUTE", mm ? C_DARK : C_TEXT);
	}
}

static void drawViewPanSnd(int by, int bh) {
	int half = bh / 2;
	int fw = VP_W / 8;
	text7(VP_X + 4, by + 3, "PAN (DRAG LEFT / RIGHT)", C_DIM);
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + (t % 4) * (VP_W / 4) + 3;
		int y = by + 13 + (t / 4) * ((half - 15) / 2);
		int w = VP_W / 4 - 6, h = (half - 17) / 2;
		u32 tc = TCOL[t];
		float p = gSong.p[t][P_PAN];
		srect(x, y, w, h, t == gTrk ? C_ROWSH : C_PANEL);
		rframe(x, y, w, h, t == gTrk ? tc : C_LINE);
		text7(x + 4, y + 3, gSong.name[t], tc);
		int bx = x + 4, bw = w - 8, by2 = y + h - 13, bh2 = 9;
		rect(bx, by2, bw, bh2, C_DARK);
		int mid = bx + bw / 2, px = bx + 1 + (int)(p * (float)(bw - 2));
		rect(mid, by2 - 1, 1, bh2 + 2, C_DIM);
		if (px >= mid) rect(mid, by2 + 1, px - mid, bh2 - 2, tc);
		else rect(px, by2 + 1, mid - px, bh2 - 2, tc);
		rect(px - 1, by2 - 1, 3, bh2 + 2, C_WHITE);
	}
	int sy = by + half + 2;
	text7(VP_X + 4, sy, "FX SEND (REVERB + DELAY)", C_DIM);
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + t * fw;
		u32 tc = TCOL[t];
		float v = gSong.p[t][P_SEND];
		int tx = x + fw / 2 - 3, ty = sy + 12, tw = 6, th = bh - half - 29;
		rect(tx, ty, tw, th, C_DARK);
		frame(tx, ty, tw, th, t == gTrk ? tc : C_LINE);
		int fh = (int)(v * (float)(th - 2));
		if (fh > 0) rect(tx + 1, ty + th - 1 - fh, tw - 2, fh, mix(C_DARK, tc, 0.72f));
		int ky = ty + th - 4 - (int)(v * (float)(th - 8));
		srect(x + 4, ky - 3, fw - 8, 7, C_CAP);
		rect(x + 6, ky, fw - 12, 1, tc);
		char nm[5]; int k = 0; for (; gSong.name[t][k] && k < 4; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		lbox(x + fw / 2, by + bh - 14, fw - 2, nm, 0);
	}
}

static int gPadCx[NTRK], gPadCy[NTRK], gPadHw[NTRK] = {1, 1, 1, 1, 1, 1, 1, 1}, gPadHh[NTRK] = {1, 1, 1, 1, 1, 1, 1, 1}, gPadY0[NTRK], gPadFy[NTRK];
static int gPadMode[NTRK], gPadNote[NTRK], gPadI[NTRK];   // the mode a pad was struck in (0 XY, 1 NOTE, 2 ROLL), its note / roll zone
static float gPadVel0[NTRK];
static const float ROLL_G[4] = {2.f, 1.f, 0.5f, 0.25f};   // 1/8, 1/16, 1/32, 1/64 (in 16ths)
static int padZone(int t, int x, int n) { int z = (int)((float)(x - (gPadCx[t] - gPadHw[t])) * (float)n / (float)(2 * gPadHw[t])); return z < 0 ? 0 : z > n - 1 ? n - 1 : z; }
static int padScaleNote(int i) { return engScaleNote(gSong.opt[OPT_SCALE], gSong.opt[OPT_KEY] % 12, 5, i); }   // 8 across from KEY, the pad's own octave (60 = as tuned)
static void padXY(int t, int x, int y);
static void padMove(int t, int x, int y) {   // a held pad, by its mode
	if (gPadMode[t] == 1) {   // NOTE: slide across glides between the scale's notes; up / down is still P2
		float fx = (float)(x - (gPadCx[t] - gPadHw[t])) * 8.f / (float)(2 * gPadHw[t]) - 0.5f;
		if (fx < 0) fx = 0;
		if (fx > 7) fx = 7;
		int i0 = (int)fx; float fr = fx - (float)i0; int n0 = padScaleNote(i0), n1 = padScaleNote(i0 < 7 ? i0 + 1 : 7);
		gBend[t] = (float)n0 + (float)(n1 - n0) * fr - (float)gPadNote[t];
		float py = (float)(gPadY0[t] - y) / (float)gPadHh[t];
		gPressY[t] = py > 1.f ? 1.f : py < -1.f ? -1.f : py;
		gPadFy[t] = y; gPress[t] = 0;
		return;
	}
	if (gPadMode[t] == 2) {   // ROLL: across = speed, up / down = the roll's velocity
		int z = padZone(t, x, 4);
		if (z != gPadI[t]) { gPadI[t] = z; gRptG16 = ROLL_G[z]; }
		float v = gPadVel0[t] + (float)(gPadY0[t] - y) / (float)(2 * gPadHh[t]);
		gRptVel[t] = v < 0.1f ? 0.1f : v > 1.f ? 1.f : v;
		gPadFy[t] = y; gPress[t] = (float)(x - gPadCx[t]) / (float)gPadHw[t];
		return;
	}
	padXY(t, x, y);
}
static void padXY(int t, int x, int y) {   // X: the finger's place across the pad (-1..1, centre 0); Y: how far it slid up / down since the strike
	float px = (float)(x - gPadCx[t]) / (float)gPadHw[t], py = (float)(gPadY0[t] - y) / (float)gPadHh[t];
	gPadFy[t] = y;
	gPress[t] = px > 1.f ? 1.f : px < -1.f ? -1.f : px;
	gPressY[t] = py > 1.f ? 1.f : py < -1.f ? -1.f : py;
}
static void drawView4D(int by, int bh) {   // 8 pads, 4 x 2: strike height = velocity (bottom loud); XY: X = P1, slide up / down = P2; NOTE: X = scale note, slide = glide; ROLL: X = speed, slide = roll velocity
	int pw = VP_W / 4, ph = bh / 2, mode = gWin.subPage[gWin.row][gWin.col] % 3;
	for (int t = 0; t < NTRK; t++) {
		int x = VP_X + (t & 3) * pw + 2, y = by + (t >> 2) * ph + 2, w = pw - 4, h = ph - 4;
		int sel = (t == gTrk), lat = (gWin.padLatch >> t) & 1, held = gTouchKind == 47 && gTouchIdx == t;
		u32 tc = TCOL[t];
		srect(x, y, w, h, mix(C_PANEL, tc, gFlash[t] * 0.30f));
		rframe(x, y, w, h, lat ? C_CYAN : sel ? tc : C_LINE);
		rect(x + 2, y + 2, w - 4, 2, lat ? C_CYAN : tc);
		char nm[8]; int k = 0; for (; gSong.name[t][k] && k < 6; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		lbox(x + w / 2, y + 5, w - 4, lat ? "HOLD" : nm, 0);
		int ax = x + 3, ay = y + 18, aw = w - 6, ah = h - 37, cx = ax + aw / 2, cy = ay + ah / 2;
		rect(ax, ay, aw, ah, C_BTN);
		if (mode == 0) {
			rect(cx, ay + 1, 1, ah - 2, C_LINE);   // the centre cross: X zero
			rect(ax + 1, cy, aw - 2, 1, C_LINE);
		} else {   // NOTE: 8 note lanes (the key's root brighter); ROLL: 4 speed lanes
			int nz = mode == 1 ? 8 : 4, on = (held || lat) ? gPadI[t] : -1;
			if (mode == 1 && (held || lat)) {   // the lane under the finger as it glides
				int zi = 0, best = 99;
				for (int z = 0; z < 8; z++) { int dd = padScaleNote(z) - (gPadNote[t] + (int)(gBend[t] + (gBend[t] < 0 ? -0.5f : 0.5f))); if (dd < 0) dd = -dd; if (dd < best) { best = dd; zi = z; } }
				on = zi;
			}
			for (int z = 0; z < nz; z++) {
				int zx = ax + 1 + (aw - 2) * z / nz, zw = (aw - 2) * (z + 1) / nz - (aw - 2) * z / nz;
				if (z == on) rect(zx, ay + 1, zw, ah - 2, mix(C_BTN, tc, 0.30f));
				if (z) rect(zx, ay + 1, 1, ah - 2, (mode == 1 && padScaleNote(z) % 12 == gSong.opt[OPT_KEY] % 12) ? C_DIM : C_LINE);
			}
			if (mode == 2) {
				static const char* RL[4] = {"8", "16", "32", "64"};
				for (int z = 0; z < 4; z++) textFitC(ax + 1 + (aw - 2) * (2 * z + 1) / 8, ay + 3, (aw - 2) / 4, RL[z], z == on ? C_WHITE : C_DIM);
			}
		}
		for (int q = 1; q < 4; q++) rect(ax + 2, ay + ah * q / 4, 3, 1, C_KNOBE);   // velocity ticks down the left edge: soft at the top, loud at the bottom
		if (held || lat || gPressXY[t]) {
			int dx = (int)(gPress[t] * (float)(aw / 2 - 4)), fy = gPadFy[t] < ay + 2 ? ay + 2 : gPadFy[t] > ay + ah - 3 ? ay + ah - 3 : gPadFy[t];
			int sy = gPadY0[t] < ay + 1 ? ay + 1 : gPadY0[t] > ay + ah - 2 ? ay + ah - 2 : gPadY0[t];
			rect(ax + 1, sy, aw - 2, 1, mix(C_BTN, C_WHITE, 0.35f));   // the strike height (velocity)
			if (mode != 1 || !(held || lat)) rect(cx + dx, ay + 1, 1, ah - 2, mix(C_BTN, tc, 0.45f));
			if (mode == 0 || mode == 2) { rrect(cx + dx - 4, fy - 4, 9, 9, tc); rframe(cx + dx - 4, fy - 4, 9, 9, C_WHITE); }
		}
		if (mode == 1) {   // NOTE: the note playing, and what up / down does
			char nn[8], l[24], d2[10];
			if (held || lat) pitchName(t, gPadNote[t] + (int)(gBend[t] + (gBend[t] < 0 ? -0.5f : 0.5f)), nn); else mm_str(nn, 8, "8 NOTES", 0, 0);
			mm_str(l, 24, "X ", nn, 0); textFitC(x + w / 2, y + h - 18, w - 4, l, C_TEXT);
			int n2 = pstep(gSong.p[t][P_P2D], NMT);
			engFmtParam(P_P2D, gSong.p[t][P_P2D], d2, 10);
			if (!n2 || n2 > NLT) engSmartAxisName(t, 1, d2, 10);
			mm_str(l, 24, "Y ", d2, 0); textFitC(x + w / 2, y + h - 9, w - 4, l, C_TEXT);
		} else if (mode == 2) {
			textFitC(x + w / 2, y + h - 18, w - 4, "X SPEED", C_TEXT);
			textFitC(x + w / 2, y + h - 9, w - 4, "Y VELOCITY", C_TEXT);
		} else {   // what X and Y drive: the track's P1 and P2 destinations
			char d1[10], d2[10], l[24];
			engFmtParam(P_P1D, gSong.p[t][P_P1D], d1, 10);
			engFmtParam(P_P2D, gSong.p[t][P_P2D], d2, 10);
			int n1 = pstep(gSong.p[t][P_P1D], NMT), n2 = pstep(gSong.p[t][P_P2D], NMT);
			if (!n1 || n1 > NLT) engSmartAxisName(t, 0, d1, 10);   // P1 unset (or not live): X does what SMART does
			if (!n2 || n2 > NLT) engSmartAxisName(t, 1, d2, 10);
			mm_str(l, 24, "X ", d1, 0); textFitC(x + w / 2, y + h - 18, w - 4, l, C_TEXT);
			mm_str(l, 24, "Y ", d2, 0); textFitC(x + w / 2, y + h - 9, w - 4, l, C_TEXT);
		}
	}
}

static void drawViewXY(int by, int bh) {
	int px = VP_X + 4, py = by + 4, pw = VP_W - 8, ph = bh - 36;
	u32 tc = TCOL[gTrk];
	rect(px, py, pw, ph, C_BTN);
	frame(px, py, pw, ph, gXYTouch ? C_WHITE : C_LINE);
	rect(px + pw / 2, py + 1, 1, ph - 2, C_LINE);
	rect(px + 1, py + ph / 2, pw - 2, 1, C_LINE);
	int cx = px + (int)((gXYx + 1.f) * 0.5f * (float)pw);
	int cy = py + (int)((1.f - gXYy) * 0.5f * (float)ph);
	rect(cx, py + 1, 1, ph - 2, mix(C_BTN, tc, 0.45f));
	rect(px + 1, cy, pw - 2, 1, mix(C_BTN, tc, 0.45f));
	srect(cx - 6, cy - 6, 13, 13, gXYTouch ? C_AMBER : tc);
	rframe(cx - 6, cy - 6, 13, 13, C_WHITE);
	int bY = py + ph + 4, bH = 24;
	char lx[16], ly[16], sn[16];
	int sx = (gSong.xyTarget[0] % NXYT) == XYT_SMART;
	int sy = (gSong.xyTarget[1] % NXYT) == XYT_SMART;
	engXyAxisName(gTrk, 0, lx, 16);
	engXyAxisName(gTrk, 1, ly, 16);
	mm_str(sn, 16, "SNIP ", SNIP_NAMES[gSnipDiv % NSNIP], 0);
	srect(px, bY, 92, bH, C_BTN); rframe(px, bY, 92, bH, C_BTNE);
	if (sx) rect(px + 1, bY + bH - 3, 90, 2, C_AMBER);
	textFitC(px + 46, bY + 8, 86, lx, sx ? C_WHITE : C_TEXT);
	srect(px + 96, bY, 92, bH, C_BTN); rframe(px + 96, bY, 92, bH, C_BTNE);
	if (sy) rect(px + 97, bY + bH - 3, 90, 2, C_AMBER);
	textFitC(px + 142, bY + 8, 86, ly, sy ? C_WHITE : C_TEXT);
	srect(px + 192, bY, pw - 192, bH, gSnipOn ? C_CYAN : C_BTN);
	rframe(px + 192, bY, pw - 192, bH, gSnipOn ? C_WHITE : C_CYAN);
	textFitC(px + 192 + (pw - 192) / 2, bY + 8, pw - 198, sn, gSnipOn ? C_DARK : C_CYAN);
}

static void drawViewPunch(int by, int bh) {
	// Top toolbar: LATCH mode | CLR LN / CLR LT | REC status
	int ty = by + 3, th = 19;
	int anyLat = gPunchLatch != 0;
	int anyLane = 0;
	const u8* lane = gSong.punchLane[gSong.curPat % NPAT];
	int plen = engPunchLen();
	for (int i = 0; i < plen; i++) if (lane[i]) { anyLane = 1; break; }

	srect(VP_X + 3, ty, 66, th, C_BTN);
	rframe(VP_X + 3, ty, 66, th, gWin.punchLatchMode ? C_AMBER : C_BTNE);
	if (gWin.punchLatchMode) rect(VP_X + 4, ty + th - 3, 64, 2, C_AMBER);
	textFitC(VP_X + 36, ty + 6, 60, gWin.punchLatchMode ? "LATCH ON" : "MOMENT", gWin.punchLatchMode ? C_AMBER : C_TEXT);

	srect(VP_X + 72, ty, 66, th, C_BTN);
	rframe(VP_X + 72, ty, 66, th, (anyLat || anyLane) ? C_REC : C_BTNE);
	textFitC(VP_X + 105, ty + 6, 60, anyLat ? "REL ALL" : "CLR LN", (anyLat || anyLane) ? C_WHITE : C_DIM);

	srect(VP_X + 141, ty, VP_W - 144, th, gRec ? 0x2E1410 : C_BG);
	rframe(VP_X + 141, ty, VP_W - 144, th, gRec ? C_REC : C_LINE);
	textFitC(VP_X + 141 + (VP_W - 144) / 2, ty + 6, VP_W - 150,
		gRec ? "REC: HOLD PAD TO RECORD" : "HOLD PAD (B+TAP: CLR)", gRec ? C_RECT : C_DIM);

	// 2 x 4 tactile Ulm/Braun Punch-In FX pads
	static const u32 PCOL[NPUNCH] = {0xE8B931, 0xE8B931, 0xE8B931, 0x5FB7C9, 0x5FB7C9, 0xD6452B, 0xD87B43, 0x6BB67E};
	int gy = by + 26, gh = bh - 30, pw = VP_W / 4, ph = gh / 2;
	u8 act = gPunchActive, held = gPunchMask, lat = gPunchLatch;
	for (int f = 0; f < NPUNCH; f++) {
		int c = f & 3, r = f >> 2;
		int x = VP_X + c * pw + 3, y = gy + r * ph + 2, w = pw - 6, h = ph - 4;
		int isOn = (act >> f) & 1;
		int isLat = (lat >> f) & 1;
		int isHeld = (held >> f) & 1;
		int hasAuto = 0;
		for (int i = 0; i < plen; i++) if ((lane[i] >> f) & 1) { hasAuto = 1; break; }
		u32 col = PCOL[f];
		u32 bg = isOn ? mix(C_BTN, col, 0.30f) : C_BTN;
		srect(x, y, w, h, bg);
		rframe(x, y, w, h, isOn ? C_WHITE : hasAuto ? col : C_BTNE);
		rect(x + 2, y + 2, w - 4, 2, col);
		lbox(x + w / 2, y + 7, w - 6, PUNCH_NAMES[f], 0);
		const char* st = isHeld ? "ACTIVE" : isLat ? "LATCHED" : isOn ? "AUTO" : hasAuto ? "LOCKED" : "READY";
		textFitC(x + w / 2, y + h / 2 + 1, w - 8, st, isOn ? C_WHITE : hasAuto ? col : C_DIM);
		// Mini 16-segment step automation strip along pad bottom
		int sx0 = x + 4, sy0 = y + h - 10, sw = (w - 8) / 16;
		if (sw < 2) sw = 2;
		int curS = gPlaying ? (int)(((long)engPos16()) % plen) : -1;
		for (int q = 0; q < 16; q++) {
			int i0 = q * plen / 16, i1 = (q + 1) * plen / 16;
			if (i1 <= i0) i1 = i0 + 1;
			int hit = 0, playHere = 0;
			for (int i = i0; i < i1 && i < plen; i++) {
				if ((lane[i] >> f) & 1) hit = 1;
				if (i == curS) playHere = 1;
			}
			rect(sx0 + q * sw, sy0, sw - 1 > 0 ? sw - 1 : 1, hit ? 5 : 2,
				playHere ? C_WHITE : hit ? col : 0x262522);
		}
	}
}

static void drawViewScene(int by, int bh) {
	// Top toolbar (y = by + 3 .. by + 23): MORPH | CAP A | CAP B | SWAP | CLR
	int ty = by + 3, th = 20, bw = (VP_W - 10) / 5;
	int hasA = gSong.sceneMask & 1, hasB = (gSong.sceneMask >> 1) & 1;
	static const char* BT[5] = {"MORPH", "CAP A", "CAP B", "SWAP", "CLR"};
	for (int b = 0; b < 5; b++) {
		int x = VP_X + 5 + b * bw;
		int on = (b == 0 && gSceneOn) || (b == 1 && hasA) || (b == 2 && hasB);
		u32 oc = b == 0 ? C_AMBER : b == 1 ? TCOL[0] : b == 2 ? C_CYAN : C_BTNE;
		srect(x + 1, ty, bw - 2, th, C_BTN);
		rframe(x + 1, ty, bw - 2, th, on ? oc : C_BTNE);
		if (on) rect(x + 2, ty + th - 3, bw - 4, 2, oc);
		textFitC(x + bw / 2, ty + 6, bw - 6, BT[b], on ? C_WHITE : C_TEXT);
	}

	// Middle: Machined Braun Horizontal Crossfader A <---> B (y = by + 28 .. by + 114)
	{
		int fx = VP_X + 6, fy = by + 28, fw = VP_W - 12, fh = 84;
		srect(fx, fy, fw, fh, C_PANEL);
		rframe(fx, fy, fw, fh, gSceneOn ? C_AMBER : C_LINE);
		// Header row inside crossfader card: A badge, % readout, B badge
		lbox(fx + 22, fy + 6, 34, hasA ? "A *" : "A", 0);
		{
			char mb[20], pct[6];
			mm_itoa((int)(gSceneMorph * 100.f + 0.5f), pct);
			mm_str(mb, 20, gSceneOn ? "MORPH " : "OFF ", pct, "%");
			text7C(fx + fw / 2, fy + 8, mb, gSceneOn ? C_AMBER : C_DIM);
		}
		lbox(fx + fw - 22, fy + 6, 34, hasB ? "B *" : "B", 0);

		// Horizontal fader track + calibrated 9-point ticks
		int tx = fx + 14, tw = fw - 28, trY = fy + 34, trH = 12;
		for (int q = 0; q <= 8; q++) {
			int gx = tx + tw * q / 8;
			int maj = (q == 0 || q == 4 || q == 8);
			rect(gx, trY - (maj ? 5 : 3), 1, maj ? 4 : 2, maj ? C_DIM : C_KNOBE);
			rect(gx, trY + trH + 1, 1, maj ? 4 : 2, maj ? C_DIM : C_KNOBE);
		}
		rect(tx, trY, tw, trH, C_DARK);
		recessedFrame(tx, trY, tw, trH);
		int mx = tx + 2 + (int)(gSceneMorph * (float)(tw - 4));
		if (mx > tx + 2) rect(tx + 2, trY + 2, mx - (tx + 2), trH - 4, mix(C_DARK, C_AMBER, gSceneOn ? 0.80f : 0.30f));
		if (mx < tx + tw - 2) rect(mx, trY + 2, (tx + tw - 2) - mx, trH - 4, mix(C_DARK, C_CYAN, gSceneOn ? 0.55f : 0.18f));
		// Machined crossfader handle cap
		int cw = 18, cx = tx + (int)(gSceneMorph * (float)(tw - cw));
		srect(cx, trY - 6, cw, trH + 12, C_CAP);
		rframe(cx, trY - 6, cw, trH + 12, gTouchKind == 76 ? C_AMBER : C_WHITE);
		rect(cx + cw / 2 - 1, trY - 3, 2, trH + 6, gSceneOn ? C_AMBER : C_DARK);

		// Bottom row inside card: LOAD A | C-STICK X HINT | LOAD B
		int ly = fy + fh - 21;
		srect(fx + 6, ly, 62, 16, C_BTN); rframe(fx + 6, ly, 62, 16, hasA ? C_BTNE : C_LINE);
		textFitC(fx + 37, ly + 4, 56, "LOAD A", hasA ? C_TEXT : C_DIM);
		textFitC(fx + fw / 2, ly + 4, fw - 144, "C-STICK X: MORPH", C_DIM);
		srect(fx + fw - 68, ly, 62, 16, C_BTN); rframe(fx + fw - 68, ly, 62, 16, hasB ? C_BTNE : C_LINE);
		textFitC(fx + fw - 37, ly + 4, 56, "LOAD B", hasB ? C_TEXT : C_DIM);
	}

	// Bottom: 8-track live morph diff map (tap a track to toggle EX exclude)
	{
		int my = by + 118, mh = bh - 122;
		int tw = VP_W / 4, rh = mh / 2;
		for (int t = 0; t < NTRK; t++) {
			int x = VP_X + (t & 3) * tw + 3, y = my + (t >> 2) * rh + 2;
			int w = tw - 6, h = rh - 4;
			int ex = (gSong.caExcl >> t) & 1;
			int diff = engSceneDiffTrack(t);
			u32 tc = TCOL[t];
			srect(x, y, w, h, C_BTN);
			rframe(x, y, w, h, ex ? C_AMBER : diff ? tc : C_LINE);
			rect(x + 2, y + 2, w - 4, 2, tc);
			char nm[6]; int k = 0; for (; gSong.name[t][k] && k < 5; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
			textFitC(x + w / 2, y + 7, w - 6, nm, ex ? C_DIM : C_WHITE);
			if (ex) {
				srect(x + w / 2 - 12, y + h - 13, 24, 10, C_AMBER);
				text7C(x + w / 2, y + h - 11, "EX", C_DARK);
			} else {
				textFitC(x + w / 2, y + h - 11, w - 6, diff ? "MORPH" : "SAME", diff ? tc : C_DIM);
			}
		}
	}
}

static void drawViewBrws(int by, int bh) {
	int cw = VP_W / 2, ch = bh / 4;
	for (int i = 0; i < NBR; i++) {
		int x = VP_X + (i % 2) * cw + 4;
		int y = by + (i / 2) * ch + 4;
		int w = cw - 8, h = ch - 8;
		int sel = (gWin.focusSlot == i);
		srect(x, y, w, h, C_BTN);
		rframe(x, y, w, h, C_BTNE);
		if (sel) rect(x + 1, y + h - 3, w - 2, 2, C_AMBER);
		textFitC(x + w / 2, y + h / 2 - 4, w - 10, BR_N[i], sel ? C_WHITE : C_TEXT);
	}
}

// ---- START FUNC Overlay (8 live utilities + Sessions shortcut)
static void drawFuncOverlay(void) {
	static const char* F[8] = {"COPY", "PASTE", "CLEAR", "MUTATE", "UNDO", "REDO", "FILL", "TAP BPM"};
	dimRect(VP_X, VP_Y, VP_W, VP_H);
	int bx = VP_X + 6, by = VP_Y + 8, bw = VP_W - 12, bh = VP_H - 16;
	srect(bx, by, bw, bh, C_PANEL);
	rframe(bx, by, bw, bh, C_AMBER);
	rect(bx + 2, by + 2, bw - 4, 18, C_BG);
	text7C(bx + bw / 2, by + 7, "FUNC (START / B: CLOSE)", C_AMBER);
	int cw = (bw - 12) / 4, ch = 52;
	for (int b = 0; b < 8; b++) {
		int x = bx + 6 + (b % 4) * cw + 2;
		int y = by + 26 + (b / 4) * (ch + 4);
		int on = (b == 6 && gFill);
		srect(x, y, cw - 4, ch, on ? C_AMBER : C_BTN);
		rframe(x, y, cw - 4, ch, on ? C_WHITE : C_BTNE);
		textFitC(x + (cw - 4) / 2, y + 14, cw - 8, F[b], on ? C_DARK : C_WHITE);
		textFitC(x + (cw - 4) / 2, y + 30, cw - 8, b < 2 ? (gEdit >= 0 ? "STEP" : "TRACK") : b == 2 ? "TRACK" : b == 6 ? "HOLD" : "", on ? C_DARK : C_DIM);
	}
	// bottom quick row: MARK | RELOAD | INIT PAT | SESSIONS | PANIC
	static const char* Q[5] = {"MARK", "RELOAD", "INIT PAT", "SESSIONS", "PANIC"};
	int qy = by + bh - 46, qw = (bw - 12) / 5;
	for (int b = 0; b < 5; b++) {
		int x = bx + 6 + b * qw + 2;
		u32 br = b == 4 ? C_REC : C_BTNE;
		srect(x, qy, qw - 4, 34, C_BTN);
		rframe(x, qy, qw - 4, 34, br);
		textFitC(x + (qw - 4) / 2, qy + 13, qw - 8, Q[b], b == 4 ? C_RECT : C_WHITE);
	}
}

static void drawBrowse(void) {
	dimRect(0, 22, BOTW, SCRH - 22);
	srect(BR_X, BR_Y, BR_W, BR_H, C_PANEL);
	rframe(BR_X, BR_Y, BR_W, BR_H, C_AMBER);
	rect(BR_X + 2, BR_Y + 2, BR_W - 4, 20, C_BG);
	text7C(BR_X + BR_W / 2, BR_Y + 8, "SELECT: OPEN", C_AMBER);
	for (int i = 0; i < NBR; i++) {
		int y = BR_Y + 26 + i * 21, sel = i == gBrowseSel;
		srect(BR_X + 6, y, BR_W - 12, 19, C_BTN);
		rframe(BR_X + 6, y, BR_W - 12, 19, C_BTNE);
		if (sel) rect(BR_X + 7, y + 16, BR_W - 14, 2, C_AMBER);
		text7(BR_X + 12, y + 6, BR_N[i], sel ? C_WHITE : C_TEXT);
	}
	text7C(BR_X + BR_W / 2, BR_Y + BR_H - 10, "A: OPEN  B: CLOSE  HOLD SEL: SAVE", C_DIM);
}

// ---- Option Picker Window (opens for any cycling button with >= 3 options)
#define PK_X 12
#define PK_Y 10
#define PK_W 296
#define PK_H 220
#define PK_GX 16
#define PK_GY 34
#define PK_GW 288
#define PK_GH 164

static void pickLayout(int n, int* cols, int* rows, int* perPage) {
	if (n <= 4) { *cols = 2; *rows = 2; }
	else if (n <= 6) { *cols = 2; *rows = 3; }
	else if (n <= 8) { *cols = 2; *rows = 4; }
	else if (n <= 12) { *cols = 3; *rows = 4; }
	else { *cols = 4; *rows = 4; }
	*perPage = (*cols) * (*rows);
}

static void pickTitle(char* o, int max) {
	if (gWin.pickOpen == 2) {
		static const char* const CT[7] = {"LENGTH", "RATE", "QUANTIZE", "XY X TARGET", "XY Y TARGET", "CLIP LENGTH", "SHAPE THIS LANE"};
		mm_str(o, max, CT[gWin.pickCustom % 7], 0, 0);
		return;
	}
	Slot s = wMakeSlot(&gWin.pickUs, gWin.pickSlotIdx);
	mm_str(o, max, s.name && s.name[0] ? s.name : "SELECT", gWin.pickLock ? " (LOCK)" : 0, 0);
}

static void pickFmtItem(int k, char* o) {
	o[0] = 0;
	if (gWin.pickOpen == 2) {
		if (gWin.pickCustom == 0) {
			static const char* const LN[5] = {"8 STEPS", "16 STEPS", "32 STEPS", "64 STEPS", "128 STEPS"};
			mm_str(o, 12, LN[k % 5], 0, 0);
		} else if (gWin.pickCustom == 1) {
			engFmtParam(P_RATE, (float)k / (float)(NRATE - 1), o, 12);
		} else if (gWin.pickCustom == 2) {
			static const char* const QN[3] = {"OFF (0%)", "50%", "100%"};
			mm_str(o, 12, QN[k % 3], 0, 0);
		} else if (gWin.pickCustom == 5) {
			static const char* const CLN[11] = {"AUTO (TRK)", "4 STEPS", "6 STEPS", "8 STEPS", "12 STEPS", "16 STEPS", "24 STEPS", "32 STEPS", "48 STEPS", "64 STEPS", "128 STEPS"};
			mm_str(o, 12, CLN[k % 11], 0, 0);
		} else if (gWin.pickCustom == 6) {
			static const char* const SH[7] = {"SINE", "TRI", "SAW UP", "SAW DN", "SQR", "RND", "CLEAR"};
			mm_str(o, 12, SH[k % 7], 0, 0);
		} else {
			mm_str(o, 12, XYT_NAMES[k % NXYT], 0, 0);
		}
		return;
	}
	Slot s = wMakeSlot(&gWin.pickUs, gWin.pickSlotIdx);
	if (s.kind == 31) {
		static const char* const KN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		static const char* const CKN[3] = {"OFF", "REC", "ON"};
		static const char* const CTN[3] = {"OFF", "1 BAR", "2 BAR"};
		if (s.idx == OPT_EFXRT) { mm_str(o, 12, EFXRT_NAMES[k % NEFXRT], 0, 0); return; }
		if (s.idx == OPT_TUNEQ) { static const char* TQ[3] = {"FREE", "SEMI", "SCALE"}; mm_str(o, 12, TQ[k % 3], 0, 0); return; }
		if (s.idx == OPT_GROOVE) { mm_str(o, 12, GROOVE_NAMES[k % NGROOVE], 0, 0); return; }
		if (s.idx == OPT_AFILL) { static const char* AF[5] = {"OFF", "2B", "4B", "8B", "16B"}; mm_str(o, 12, AF[k % 5], 0, 0); return; }
		if (s.idx == OPT_ARP) { mm_str(o, 12, ARP_NAMES[k % NARP], 0, 0); return; }
		if (s.idx == OPT_ARPR) { mm_str(o, 12, ARPR_NAMES[k % NARPR], 0, 0); return; }
		if (s.idx == OPT_ARPS) { mm_str(o, 12, ARPS_NAMES[k % NARPS], 0, 0); return; }
		if (s.idx == OPT_SCALE) { mm_str(o, 12, SCALE_NAMES[k % NSCALE], 0, 0); return; }
		if (s.idx == OPT_KEY) { mm_str(o, 12, KN[k % 12], 0, 0); return; }
		if (s.idx == OPT_OCT) {
			int oc = (k % 10) - 5, p = 0;
			if (oc > 0) o[p++] = '+';
			mm_itoa(oc, o + p);
			return;
		}
		if (s.idx == OPT_CLICK) { mm_str(o, 12, CKN[k % 3], 0, 0); return; }
		mm_str(o, 12, CTN[k % 3], 0, 0);
		return;
	}
	if (s.kind == 32) {
		if (s.idx == 2) {
			static const char* const MB[5] = {"OFF", "IN 1", "IN 2", "SEND", "ALL"};
			mm_str(o, 12, MB[k % 5], 0, 0);
			return;
		}
		if (s.idx == 3) { mm_str(o, 12, SNIP_NAMES[k % NSNIP], 0, 0); return; }
		if (s.idx == 7) {
			static const char* const TM[4] = {"OFF", "PRESS", "MFILT", "XY"};
			mm_str(o, 12, TM[k % 4], 0, 0);
			return;
		}
	}
	if (s.kind == 33) { mm_str(o, 12, TC_NAMES[k % NTC], 0, 0); return; }
	if (s.kind == 5) {
		if (s.idx == 0) { mm_str(o, 12, LINK_N[k % 5], 0, 0); return; }
		if (s.idx == 2) { mm_str(o, 12, k < gMidiPortN ? gMidiPortNames[k] : "OFF", 0, 0); return; }
		if (s.idx == 3) {
			if (k > 16) mm_str(o, 12, "OFF", 0, 0);
			else if (k == 16) mm_str(o, 12, "OMNI", 0, 0);
			else mm_itoa(k + 1, o);
			return;
		}
		if (s.idx == 4) {
			if (k > 15) mm_str(o, 12, "OFF", 0, 0);
			else mm_itoa(k + 1, o);
			return;
		}
		if (s.idx == 5) { mm_str(o, 12, MAP_N[k % 3], 0, 0); return; }
		mm_str(o, 12, CLK_N[k % 3], 0, 0);
		return;
	}
	if (s.kind == 2) {
		if (s.idx == 2) { int p = mm_itoa(k + 1, o); o[p++] = 'X'; o[p] = 0; return; }
		if (s.idx == 4) { mm_str(o, 12, k == 0 ? "OFF" : COND_NAMES[(k - 1) % NCOND], 0, 0); return; }
	}
	float fv = gWin.pickN > 1 ? (float)k / (float)(gWin.pickN - 1) : 0.f;
	Slot tmp = s;
	tmp.v = &fv;
	slotFmt(&tmp, o);
}

static void pickOpenSlot(const UiSlot* us, int slotIdx, const Slot* s, int n) {
	int cur = s->v ? pstep(*s->v, n) : 0;
	int cols, rows, pp;
	pickLayout(n, &cols, &rows, &pp);
	gWin.pickOpen = 1;
	gWin.pickUs = *us;
	gWin.pickSlotIdx = slotIdx;
	gWin.pickLock = (s->kind == 9);
	gWin.pickN = n;
	gWin.pickCur = cur;
	gWin.pickSel = cur;
	gWin.pickPage = cur / pp;
	gWin.funcOpen = 0;
	gValOvrT = 0;
}

static void pickOpenCustom(int customId, int n, int cur) {
	int cols, rows, pp;
	pickLayout(n, &cols, &rows, &pp);
	if (cur < 0) cur = 0;
	if (cur >= n) cur = n - 1;
	gWin.pickOpen = 2;
	gWin.pickCustom = customId;
	gWin.pickLock = 0;
	gWin.pickN = n;
	gWin.pickCur = cur;
	gWin.pickSel = cur;
	gWin.pickPage = cur / pp;
	gWin.funcOpen = 0;
	gValOvrT = 0;
}

static void pickApply(int k) {
	if (k < 0 || k >= gWin.pickN) { gWin.pickOpen = 0; return; }
	char nm[20], vl[16];
	pickTitle(nm, 20);
	pickFmtItem(k, vl);
	if (gWin.pickOpen == 2) {
		if (gWin.pickCustom == 0) {
			static const int LS[5] = {8, 16, 32, 64, 128};
			gSong.p[gTrk][P_LEN] = (float)(LS[k % 5] - 1) / (float)(NSTEP - 1);
		} else if (gWin.pickCustom == 1) {
			int old = pstep(gSong.p[gTrk][P_RATE], NRATE);   // halving the step (1/16 > 1/32, 1/8 > 1/16, ...): spread the steps so the groove stays put
			int half = (k == old + 2 && old >= 3 && old <= 9) ? engTrackSpread(gTrk) : 0;
			gSong.p[gTrk][P_RATE] = (float)k / (float)(NRATE - 1);
			if (half) { char nb[8]; mm_itoa(half, nb); toast("SAME GROOVE, FINER STEPS: LEN ", nb); pickFmtItem(k, vl); gChanged = 1; gWin.pickOpen = 0; return; }
		} else if (gWin.pickCustom == 2) {
			static const float QV[3] = {0.f, 0.5f, 1.f};
			gSong.p[gTrk][P_QTIZE] = QV[k % 3];
		} else if (gWin.pickCustom == 3) {
			gSong.xyTarget[0] = (u8)(k % NXYT);
		} else if (gWin.pickCustom == 5) {
			static const int CLS[11] = {0, 4, 6, 8, 12, 16, 24, 32, 48, 64, 128};
			engSetClipLen(gWin.clipCurP & 7, gWin.clipCurT & 7, CLS[k % 11]);
		} else if (gWin.pickCustom == 6) {   // SHAPE: 16 locks on this page's lane in one go
			histBegin();
			Step* row = gSong.pat[gSong.curPat].s[gTrk];
			int pg = stepPgShown(), len = engTrackLen(gTrk), ln = gWin.lockLane & 3;
			for (int i = 0; i < 16; i++) {
				int si = pg * 16 + i; if (si >= len || si >= NSTEP) break;
				float f = (float)i / 16.f, v = 0.5f;
				switch (k % 7) {
				case 0: v = 0.5f + 0.5f * mm_sin(f * 6.2831853f); break;
				case 1: v = f < 0.5f ? f * 2.f : 2.f - f * 2.f; break;
				case 2: v = (float)i / 15.f; break;
				case 3: v = 1.f - (float)i / 15.f; break;
				case 4: v = i < 8 ? 1.f : 0.f; break;
				case 5: v = mrand(); break;
				}
				row[si].lock[ln] = k % 7 == 6 ? 0 : (u8)(1 + (int)((v < 0 ? 0 : v > 1 ? 1 : v) * 254.f + 0.5f));
			}
			__sync_synchronize();
		} else {
			gSong.xyTarget[1] = (u8)(k % NXYT);
		}
		gChanged = 1;
	} else {
		float fv = gWin.pickN > 1 ? (float)k / (float)(gWin.pickN - 1) : 0.f;
		if (gWin.pickLock && gEdit >= 0 && gWin.pickUs.dom == DOM_TRK) {
			engLockSet(gSong.curPat, gTrk, gEdit, gWin.pickUs.id, fv);
			__sync_synchronize();
			gChanged = 1;
		} else {
			Slot s = wMakeSlot(&gWin.pickUs, gWin.pickSlotIdx);
			if (s.v) cSlotSet(&s, fv);
		}
		gWin.helpT = 2.5f;
	}
	gWin.pickOpen = 0;
	{
		char msg[36];
		mm_str(msg, 36, nm, ": ", vl);
		toast(msg, 0);
	}
}

static void drawPickModal(void) {
	dimRect(0, 0, BOTW, SCRH);
	srect(PK_X, PK_Y, PK_W, PK_H, C_PANEL);
	rframe(PK_X, PK_Y, PK_W, PK_H, C_AMBER);
	rect(PK_X + 2, PK_Y + 2, PK_W - 4, 20, C_BG);
	int cols, rows, pp;
	pickLayout(gWin.pickN, &cols, &rows, &pp);
	int pages = (gWin.pickN + pp - 1) / pp;
	if (gWin.pickPage >= pages) gWin.pickPage = pages - 1;
	if (gWin.pickPage < 0) gWin.pickPage = 0;
	char ttl[24];
	pickTitle(ttl, 24);
	text7(PK_X + 8, PK_Y + 8, ttl, C_AMBER);
	if (pages > 1) {
		char pg[16], a[4], b[4];
		mm_itoa(gWin.pickPage + 1, a);
		mm_itoa(pages, b);
		mm_str(pg, 16, "PG ", a, "/");
		int k = slen(pg);
		mm_str(pg + k, 16 - k, b, 0, 0);
		text7(PK_X + PK_W - 8 - textW(pg), PK_Y + 8, pg, C_WHITE);
	} else {
		text7(PK_X + PK_W - 62, PK_Y + 8, "B: CLOSE", C_DIM);
	}
	u32 acc = (gWin.pickOpen == 1 && gWin.pickUs.dom == DOM_TRK) ? TCOL[gTrk] : C_AMBER;
	int cw = PK_GW / cols, ch = PK_GH / rows;
	int base = gWin.pickPage * pp;
	for (int i = 0; i < pp; i++) {
		int idx = base + i;
		if (idx >= gWin.pickN) break;
		int c = i % cols, r = i / cols;
		int bx = PK_GX + c * cw + 2;
		int by = PK_GY + r * ch + 2;
		int bw = cw - 4, bh = ch - 4;
		int cur = (idx == gWin.pickCur), sel = (idx == gWin.pickSel);
		srect(bx, by, bw, bh, cur ? acc : C_BTN);
		rframe(bx, by, bw, bh, sel ? C_WHITE : cur ? C_WHITE : C_BTNE);
		if (sel && !cur) rect(bx + 1, by + bh - 3, bw - 2, 2, C_AMBER);
		char lbl[16];
		pickFmtItem(idx, lbl);
		textFitC(bx + bw / 2, by + bh / 2 - 4, bw - 6, lbl, cur ? C_DARK : C_WHITE);
	}
	int by = PK_Y + PK_H - 26;
	if (pages > 1) {
		srect(PK_GX, by, 80, 22, C_BTN); rframe(PK_GX, by, 80, 22, C_BTNE);
		text7C(PK_GX + 40, by + 7, "< PREV", C_WHITE);
		srect(PK_GX + 86, by, 116, 22, C_BTN); rframe(PK_GX + 86, by, 116, 22, C_BTNE);
		text7C(PK_GX + 144, by + 7, "CLOSE (B)", C_TEXT);
		srect(PK_GX + 208, by, 80, 22, C_BTN); rframe(PK_GX + 208, by, 80, 22, C_BTNE);
		text7C(PK_GX + 248, by + 7, "NEXT >", C_WHITE);
	} else {
		srect(PK_GX + 84, by, 120, 22, C_BTN); rframe(PK_GX + 84, by, 120, 22, C_BTNE);
		text7C(PK_GX + 144, by + 7, "CLOSE (B)", C_TEXT);
	}
}

// ---- crisp Ulm nav icons (zero float, cheap rects/lines)
static void drawSecIcon(int cx, int cy, int r, u32 c) {   // 11x9 section icon on left rail
	if (r == 0) {   // SND: waveform
		rect(cx - 5, cy, 2, 1, c);
		lineTo(cx - 3, cy, cx - 2, cy - 3, c);
		lineTo(cx - 2, cy - 3, cx, cy + 3, c);
		lineTo(cx, cy + 3, cx + 2, cy - 3, c);
		lineTo(cx + 2, cy - 3, cx + 3, cy, c);
		rect(cx + 3, cy, 3, 1, c);
	} else if (r == 1) {   // FXM: 3 mini sliders
		rect(cx - 3, cy - 4, 1, 9, c); rect(cx - 4, cy - 2, 3, 1, c);
		rect(cx, cy - 4, 1, 9, c);     rect(cx - 1, cy + 2, 3, 1, c);
		rect(cx + 3, cy - 4, 1, 9, c); rect(cx + 2, cy - 1, 3, 1, c);
	} else if (r == 2) {   // SEQ: 2x2 grid
		frame(cx - 4, cy - 4, 4, 4, c); frame(cx + 1, cy - 4, 4, 4, c);
		frame(cx - 4, cy + 1, 4, 4, c); frame(cx + 1, cy + 1, 4, 4, c);
	} else {   // PRF: pad with inner ring
		frame(cx - 4, cy - 4, 9, 9, c);
		frame(cx - 1, cy - 1, 3, 3, c);
	}
}
static void drawTabIcon(int x, int y, int r, int c, u32 col) {   // 7x7 micro-icon on top tabs
	if (r == 0) {
		if (c == 0) { rect(x, y + 1, 7, 1, col); rect(x, y + 3, 7, 1, col); rect(x, y + 5, 7, 1, col); }   // STRUC
		else if (c == 1) { lineTo(x, y + 3, x + 2, y + 1, col); lineTo(x + 2, y + 1, x + 4, y + 5, col); lineTo(x + 4, y + 5, x + 6, y + 3, col); }   // OSC
		else if (c == 2) { lineTo(x, y + 2, x + 3, y, col); lineTo(x + 3, y, x + 6, y + 2, col); lineTo(x, y + 5, x + 3, y + 3, col); lineTo(x + 3, y + 3, x + 6, y + 5, col); }   // LAYR
		else if (c == 3) { rect(x, y + 2, 4, 1, col); lineTo(x + 3, y + 2, x + 6, y + 6, col); }   // FLT
		else { lineTo(x, y + 6, x + 2, y, col); lineTo(x + 2, y, x + 4, y + 3, col); lineTo(x + 4, y + 3, x + 6, y + 6, col); }   // AMP
	} else if (r == 1) {
		if (c == 0) { lineTo(x, y + 6, x + 2, y + 1, col); lineTo(x + 2, y + 1, x + 6, y + 6, col); }   // M-ENV
		else if (c == 1) { rect(x + 3, y, 1, 7, col); rect(x, y + 3, 7, 1, col); }   // V/PRS
		else if (c == 2) { frame(x, y + 1, 3, 5, col); frame(x + 4, y + 1, 3, 5, col); pset(x + 3, y + 3, col); }   // INSFX
		else if (c == 3) { rect(x + 1, y, 1, 7, col); rect(x + 3, y, 1, 7, col); rect(x + 5, y, 1, 7, col); pset(x, y + 2, col); pset(x + 4, y + 4, col); }   // MSTR
		else { lineTo(x + 3, y, x + 6, y + 3, col); lineTo(x + 6, y + 3, x + 3, y + 6, col); lineTo(x + 3, y + 6, x, y + 3, col); lineTo(x, y + 3, x + 3, y, col); }   // COLOR
	} else if (r == 2) {
		if (c == 0) { rect(x, y + 3, 1, 4, col); rect(x + 2, y + 1, 1, 6, col); rect(x + 4, y + 4, 1, 3, col); rect(x + 6, y + 2, 1, 5, col); }   // STEPS
		else if (c == 1) { frame(x + 1, y + 3, 5, 4, col); frame(x + 2, y + 1, 3, 3, col); }   // LOCKS
		else if (c == 2) { lineTo(x, y + 4, x + 2, y + 2, col); lineTo(x + 2, y + 2, x + 4, y + 4, col); lineTo(x + 4, y + 4, x + 6, y + 2, col); }   // GROOV
		else if (c == 3) { rect(x, y + 1, 3, 2, col); rect(x + 4, y + 1, 3, 2, col); rect(x, y + 4, 3, 2, col); rect(x + 4, y + 4, 3, 2, col); }   // TRKS
		else { frame(x, y + 2, 4, 3, col); frame(x + 3, y + 2, 4, 3, col); }   // SONG
	} else {
		if (c == 0) { rect(x + 1, y, 1, 7, col); rect(x + 3, y, 1, 7, col); rect(x + 5, y, 1, 7, col); rect(x, y + 4, 3, 1, col); rect(x + 2, y + 2, 3, 1, col); }   // MIX
		else if (c == 1) { frame(x, y, 3, 3, col); frame(x + 4, y, 3, 3, col); frame(x, y + 4, 3, 3, col); frame(x + 4, y + 4, 3, 3, col); }   // 4D
		else if (c == 2) { frame(x, y, 7, 7, col); rect(x + 4, y + 2, 2, 2, col); }   // XY/SN
		else if (c == 3) { frame(x, y + 2, 7, 5, col); rect(x, y + 1, 3, 1, col); }   // BRWS
		else { frame(x + 2, y + 2, 3, 3, col); pset(x + 3, y, col); pset(x + 3, y + 6, col); pset(x, y + 3, col); pset(x + 6, y + 3, col); }   // CFG
	}
}

static void drawCockpit(u32* bot) {
	FB = bot;
	FW = BOTW;
	texRect(0, 0, BOTW, SCRH, SP_TEX_PANEL_PAL);

	// ---- Left vertical quick-jump rail (x=0..33): top-left Play/Pause keycap + 4 section buttons + track box + REC
	texRect(0, 0, RAIL_W, SCRH, SP_TEX_RAIL_PAL);
	rect(RAIL_W - 2, TOP_H, 1, SCRH - TOP_H, 0x161513);
	rect(RAIL_W - 1, 0, 1, SCRH, C_LINE);
	// Corner Play/Pause button (0..32, 0..21): flush with top tab bar, #0E0D0C keycap with #E8B931 pause/play icon
	rect(0, 0, RAIL_W - 1, TOP_H - 1, C_BTN);
	rect(0, TOP_H - 1, RAIL_W - 1, 1, C_LINE);
	if (gPlaying) {
		rect(12, 6, 3, 10, C_AMBER);
		rect(18, 6, 3, 10, C_AMBER);
	} else {
		for (int k = 0; k < 8; k++) rect(13 + k, 6 + k / 2, 1, 10 - (k / 2) * 2, C_AMBER);
	}
	for (int r = 0; r < WROWS; r++) {
		int y = RAIL_Y0 + r * RAIL_RH + 1, h = RAIL_RH - 2, on = (r == gWin.row);
		u32 fg = on ? C_WHITE : C_TEXT;
		srect(2, y, RAIL_W - 5, h, C_BTN);
		rframe(2, y, RAIL_W - 5, h, C_BTNE);
		if (on) rect(3, y + h - 3, RAIL_W - 7, 2, C_AMBER);
		drawSecIcon(16, y + 9, r, fg);
		textFitC(16, y + 18, 26, WR_N[r], fg);
	}
	// Track box (y=159..187): filled with current drum colour, dark text "TRK" + number (Rule 5)
	{
		char tb[4] = {'0', (char)('1' + gTrk), 0};
		srect(2, 159, RAIL_W - 5, 29, TCOL[gTrk]);
		textFitC(16, 163, 26, "TRK", C_DARK);
		text7C(16, 174, tb, C_DARK);
	}
	// COLOR badge (y=191..211): the track's live COLOR (DrumBrute-style); L + tap flips the edited step's COLOR
	{
		int on = pstep(gSong.p[gTrk][P_CLR], 2);
		Step* es = gEdit >= 0 ? &gSong.pat[gSong.curPat].s[gTrk][gEdit] : 0;
		int stc = es && (es->gate & STEP_CLR);
		int pnt = gWin.clrPaint;
		srect(2, 191, RAIL_W - 5, 21, on ? C_AMBER : C_BTN);
		rframe(2, 191, RAIL_W - 5, 21, pnt ? C_WHITE : on ? C_AMBER : C_BTNE);
		text7C(16, 195, "C", on ? C_DARK : C_TEXT);
		if (pnt) text7C(16, 203, "PNT", on ? C_DARK : C_WHITE);
		else if (es) text7C(16, 203, stc ? "STEP" : "-", on ? C_DARK : (stc ? C_WHITE : C_DIM));
		else if (on) rect(10, 205, 13, 2, C_DARK);
	}
	// Pinned REC button (y=214..237): black with #D6452B outline, #F08A74 text, hold-to-arm progress bar
	{
		float hp = 0;
		if (gTouchKind == 50 && !gWin.recTouchArm) hp = gWin.recTouchT / 0.35f;
		else if ((gHeldKeys & (K_Y | K_ZL)) && !gWin.yArmUsed && !gRec) hp = gWin.yArmT / 0.35f;
		if (hp > 1.f) hp = 1.f;
		srect(2, 214, RAIL_W - 5, 23, gRec ? 0x2E1410 : C_BTN);
		if (hp > 0) rect(3, 233, (int)(27.f * hp), 3, C_REC);
		rframe(2, 214, RAIL_W - 5, 23, C_REC);
		if (gRec) rect(5, 217, 3, 3, C_REC);
		textFitC(16, 217, 28, "REC", gRec ? C_WHITE : C_RECT);
		textFitC(16, 226, 28, gRec ? "ARM" : "HOLD", gRec ? C_RECT : C_DIM);
	}

	// ---- Top horizontal quick-jump rail (x=34..319, y=0..21): 5 black tabs with icons, active = 2 px accent underline
	rect(VP_X, 0, VP_W, TOP_H, C_BTN);
	rect(VP_X, TOP_H - 1, VP_W, 1, C_LINE);
	for (int c = 0; c < WCOLS; c++) {
		int x = VP_X + c * TAB_W, on = (c == gWin.col);
		const UiSection* sc = &WGRID[gWin.row][c];
		u32 fg = on ? C_WHITE : C_DIM;
		if (c > 0) rect(x, 0, 1, TOP_H - 1, C_LINE);
		if (on) rect(x + 1, TOP_H - 3, TAB_W - 2, 2, C_AMBER);
		int lw = textFitW(sc->id, TAB_W - 14);
		int tot = 9 + lw;
		int ix = x + (TAB_W - tot) / 2;
		drawTabIcon(ix, 7, gWin.row, c, fg);
		textFitC(ix + 9 + lw / 2, 7, TAB_W - 14, sc->id, fg);
		if (sc->nSub > 1) {
			int sp = gWin.subPage[gWin.row][c] % sc->nSub;
			int dw = sc->nSub * 4 - 2;
			int dx0 = x + (TAB_W - dw) / 2;
			for (int q = 0; q < sc->nSub; q++) {
				rect(dx0 + q * 4, 2, 2, 2, q == sp ? (on ? C_AMBER : C_DIM) : C_LINE);
			}
		}
	}

	// ---- Bottom page slider (only rendered when current section has >1 sub-page): black segments, active = 2 px accent underline
	const UiSection* sc = curSec();
	const UiSub* sub = curSub();
	if (sc->nSub > 1) {
		int sp = gWin.subPage[gWin.row][gWin.col] % sc->nSub;
		int pw = VP_W / sc->nSub, sy = SCRH - SUB_H;
		texRect(VP_X, sy, VP_W, SUB_H, SP_TEX_PANEL_PAL);
		rect(VP_X, sy, VP_W, 1, C_LINE);
		for (int k = 0; k < sc->nSub; k++) {
			int x = VP_X + k * pw + 3, w = pw - 6, on = (k == sp);
			srect(x, sy + 2, w, SUB_H - 4, C_BTN);
			rframe(x, sy + 2, w, SUB_H - 4, C_BTNE);
			if (on) rect(x + 1, sy + SUB_H - 5, w - 2, 2, C_AMBER);
			textFitC(x + w / 2, sy + 6, w - 4, sc->subs[k].subNm, on ? C_WHITE : C_DIM);
		}
	}

	// ---- Active 2D Viewport body + 1 px drum-colour frame around the whole control area (Rule 5)
	int by = vpBodyY(), bh = vpBodyH();
	switch (sub->view) {
	case VW_STRUC:  drawViewStruc(sub, by, bh); break;
	case VW_FLT: case VW_AMP: drawViewSlots(sub, by, bh); break;   // the curves are on the top screen
	case VW_USR:    drawViewUsr(by, bh); break;
	case VW_STEPS:  drawViewSteps(by, bh); break;
	case VW_LOCKS:  drawViewLocks(sub, by, bh); break;
	case VW_LBARS:  drawViewLBars(by, bh); break;
	case VW_TRKS:   drawViewTrks(by, bh); break;
	case VW_CLIPS:  drawViewClips(by, bh); break;
	case VW_SONG:   drawViewSong(by, bh); break;
	case VW_MIX:    drawViewMix(by, bh); break;
	case VW_PANSND: drawViewPanSnd(by, bh); break;
	case VW_4D:     drawView4D(by, bh); break;
	case VW_XY:     drawViewXY(by, bh); break;
	case VW_PUNCH:  drawViewPunch(by, bh); break;
	case VW_SCENE:  drawViewScene(by, bh); break;
	case VW_BRWS:   drawViewBrws(by, bh); break;
	default:        drawViewSlots(sub, by, bh); break;
	}
	rframe(VP_X + 1, by + 1, VP_W - 2, bh - 2, TCOL[gTrk]);

	if (gWin.funcOpen) drawFuncOverlay();
	if (gWin.pickOpen) drawPickModal();
	if (gBrowse) drawBrowse();
}

// ---- touch handling for 4x5 2D Window
// ---- double tap: a control back to its default (the factory song's value for this track / the master)
static float gDblClk, gDblT = -1.f;
static int gDblSlot = -1;
static const UiSlot* gDblUs;
static int slotDefault(const Slot* s, float* out) {
	static Song def; static int made;
	const char *a = (const char*)s->v, *g0 = (const char*)&gSong;
	if (!s->v || a < g0 || a + sizeof(float) > g0 + sizeof(Song)) return 0;   // not a song value (live perf, step edits)
	if (!made) { engSongDefault(&def); made = 1; }
	*out = *(const float*)((const char*)&def + (a - g0));
	return 1;
}

static int caOk(const UiSlot* us) {   // a per-track knob CONTROL ALL can move (not the structure, length or rate)
	return us->dom == DOM_TRK && us->kind != UI_BTN && us->id < NP && us->id != P_STRUCT && us->id != P_LEN && us->id != P_RATE && us->id != P_CLR;
}
static void colorTap(void) {   // the C button: live COLOR, or (L held) the edited step's COLOR flip
	if (gHeldKeys & K_L) {
		gWin.lUsed = 1;
		if (gEdit < 0) { toast("STEP COLOR: HOLD L, TAP A STEP, THEN C", 0); return; }
		Step* st = &gSong.pat[gSong.curPat].s[gTrk][gEdit];
		histBegin();
		st->gate ^= STEP_CLR;
		__sync_synchronize();
		toast(st->gate & STEP_CLR ? "STEP COLOR: FLIP ON" : "STEP COLOR: OFF", 0);
	} else {
		histBegin();
		int on = !pstep(gSong.p[gTrk][P_CLR], 2);
		gSong.p[gTrk][P_CLR] = on ? 1.f : 0.f;
		__sync_synchronize();
		char nb[9]; mm_cpy(nb, gSong.name[gTrk], 8); nb[8] = 0;
		toast(on ? "COLOR ON: " : "COLOR OFF: ", nb);
	}
	gChanged = 1;
}
static void startSlotTouch(const UiSlot* us, int slotIdx, int x, int y) {
	if (us->dom == DOM_NONE) return;
	gWin.ctrlAll = (gHeldKeys & K_L) && (gHeldKeys & K_R) && caOk(us);
	if (gWin.ctrlAll) {   // L+R: snapshot this knob on all 8 tracks; the drag adds one change to each
		for (int t = 0; t < NTRK; t++) gWin.caBase[t] = gSong.p[t][us->id];
		if (!gMarkSet) markTake();   // so RELOAD can bring every track back
		gWin.lUsed = gWin.rUsed = 1;
	}
	Slot s = wMakeSlot(us, slotIdx);
	gWin.focusSlot = slotIdx;
	gWin.helpT = 2.5f;
	if (s.kind == 30) {
		gTouchKind = 59;
		gTouchIdx = s.idx;
		return;
	}
	if (!s.v) return;
	if ((gHeldKeys & K_B) && cLockable(&s)) {
		engLockClear(gSong.curPat, gTrk, -1, s.idx);
		gChanged = 1;
		toast("LOCKS CLEARED: ", s.name);
		return;
	}
	if (!(gHeldKeys & K_L) && us == gDblUs && slotIdx == gDblSlot && gDblClk - gDblT < 0.35f) {   // the second tap of a double tap
		float d;
		gDblT = -1.f;
		if (slotDefault(&s, &d)) {
			cSlotSet(&s, d);
			gChanged = 1;
			toast("DEFAULT: ", s.name);
			gTouchKind = 0;
			return;
		}
	}
	gDblUs = us; gDblSlot = slotIdx; gDblT = gDblClk;
	if (!(gHeldKeys & K_L)) gateWake(us);   // asleep: wake what it needs (not while p-locking)
	if (us->kind == UI_BTN) {
		gTouchKind = 58;
		gTouchIdx = slotIdx;
		gWin.dragSlot = slotIdx;
		gTouchX0 = x;
		gTouchY0 = y;
		return;
	}
	gWin.mPar = -1;
	gWin.mCnt = 0;
	gWin.mFull = 0;
	if (gRec && gPlaying && gEdit < 0 && !gWin.lHeld && cLockable(&s)) {
		gWin.mPar = s.idx;
		gWin.mTrk = gTrk;
		gWin.mBase = *s.v;
	}
	gWin.acc[slotIdx & 7] = 0;
	gWin.dragSlot = slotIdx;
	gTouchKind = 51;   // every knob turns with an up / down drag
	gTouchIdx = slotIdx;
	gTouchX0 = x;
	gTouchY0 = y;
	gTouchLastY = y;
}

static const UiSlot* activeUiSlot(int slotIdx) {
	const UiSub* sub = curSub();
	if (sub->view == VW_STRUC && slotIdx >= 4 && slotIdx < 12) {
		static UiSlot ms[8];
		int m = slotIdx - 4;
		ms[m].lbl = 0; ms[m].dom = DOM_TRK; ms[m].id = (u8)(P_M1 + m); ms[m].kind = UI_FADER;
		return &ms[m];
	}
	if (slotIdx >= 0 && slotIdx < sub->nSlots) return &sub->slots[slotIdx];
	return 0;
}

static void padRecord(int t) {   // REC + PLAY with a 4D pad held: its movement goes onto the steps it plays (like knob motion)
	int si = gPlayStep[t];
	if (si < 0 || si >= NSTEP) return;
	Step* st = &gSong.pat[gSong.curPat].s[t][si];
	if (!st->on) return;   // like CyDrums' motion locks: on the steps that play
	int mode = gPadMode[t];
	if (mode == 1) {   // NOTE: the glide lands as the note of each step it passes
		int n = gPadNote[t] + (int)(gBend[t] + (gBend[t] < 0 ? -0.5f : 0.5f));
		n = n < 1 ? 1 : n > 127 ? 127 : n;
		if (st->note != (u8)n) { st->note = (u8)n; gChanged = 1; }
	}
	if (mode == 2) return;   // ROLL: each repeat is recorded as a hit, at its velocity
	for (int a = mode == 1 ? 1 : 0; a < 2; a++) {
		int par; float val;
		if (!engPadLock(t, a, a ? gPressY[t] : gPress[t], &par, &val)) continue;
		if (engLockSet(gSong.curPat, t, si, par, val)) { gChanged = 1; gWin.mCnt++; }
		else if (!gWin.mFull) { gWin.mFull = 1; toast("LOCK POOL FULL (64)", 0); }
	}
}

static void recordMotionIfActive(void) {
	if (gRec && gPlaying && gWin.mPar >= 0 && gTouchMoved) {
		int mt = gWin.mTrk, si = gPlayStep[mt];
		if (si >= 0 && si < NSTEP && gSong.pat[gSong.curPat].s[mt][si].on) {
			if (engLockSet(gSong.curPat, mt, si, gWin.mPar, gSong.p[mt][gWin.mPar])) {
				__sync_synchronize();
				gWin.mCnt++;
				gChanged = 1;
			} else if (!gWin.mFull) {
				gWin.mFull = 1;
				toast("LOCK POOL FULL (64)", 0);
			}
		}
	}
}

static void cTouchDown(int x, int y) {
	gTouchX0 = x;
	gTouchY0 = y;
	gTouchLastY = y;
	gTouchT = 0;
	gTouchMoved = 0;
	gTouchKind = 0;
	gWin.dragSlot = -1;

	if (gBrowse) {
		if (x >= BR_X && x < BR_X + BR_W && y >= BR_Y + 26 && y < BR_Y + 26 + NBR * 21) {
			gBrowseSel = (y - BR_Y - 26) / 21;
			gTouchKind = 40;
		} else if (x < BR_X || x >= BR_X + BR_W || y < BR_Y || y >= BR_Y + BR_H) {
			gBrowse = 0;
		}
		return;
	}

	if (gWin.pickOpen) {
		if (x < PK_X || x >= PK_X + PK_W || y < PK_Y || y >= PK_Y + PK_H) {
			gWin.pickOpen = 0;
			return;
		}
		int cols, rows, pp;
		pickLayout(gWin.pickN, &cols, &rows, &pp);
		int pages = (gWin.pickN + pp - 1) / pp;
		int botY = PK_Y + PK_H - 26;
		if (y >= botY && y < botY + 22) {
			if (pages > 1 && x >= PK_GX && x < PK_GX + 80) {
				gWin.pickPage = (gWin.pickPage + pages - 1) % pages;
				gWin.pickSel = gWin.pickPage * pp;
			} else if (pages > 1 && x >= PK_GX + 208 && x < PK_GX + 288) {
				gWin.pickPage = (gWin.pickPage + 1) % pages;
				gWin.pickSel = gWin.pickPage * pp;
			} else {
				gWin.pickOpen = 0;
			}
			return;
		}
		if (x >= PK_GX && x < PK_GX + PK_GW && y >= PK_GY && y < PK_GY + PK_GH) {
			int cw = PK_GW / cols, ch = PK_GH / rows;
			int c = (x - PK_GX) / cw;
			int r = (y - PK_GY) / ch;
			if (c >= cols) c = cols - 1;
			if (r >= rows) r = rows - 1;
			int idx = gWin.pickPage * pp + r * cols + c;
			if (idx < gWin.pickN) {
				gWin.pickSel = idx;
				gTouchKind = 69;   // a picker cell (66 is MASTER MUTE)
				gTouchIdx = idx;
			}
		}
		return;
	}

	// ---- Left rail (x < 34): Play/Pause corner button, 4 sections, Track box, REC
	if (x < RAIL_W) {
		if (y < TOP_H) {   // tap: play (stopped), pause, resume; hold 0.4 s: stop and back to step 1
			gTouchKind = 74; gWin.cornT = 0; gWin.cornUsed = 0;
			if (!gPlaying && !gPaused) { transport(); gWin.cornUsed = 1; }
			return;
		}
		if (y >= RAIL_Y0 && y < RAIL_Y0 + WROWS * RAIL_RH) {
			int r = (y - RAIL_Y0) / RAIL_RH;
			if (r >= WROWS) r = WROWS - 1;
			winJump(gWin.col, r);
			return;
		}
		if (y >= 159 && y < 189) {
			selectTrack(gTrk + 1);
			engAudition(gTrk, 0.85f);
			return;
		}
		if (y >= 189 && y < 213) {   // COLOR: tap = live; L + tap = the edited step; hold = COLOR PAINT
			gTouchKind = 73; gWin.clrT = 0; gWin.clrHoldUsed = 0;
			return;
		}
		if (y >= 213) {
			if (gRec) {
				gRec = 0;
				gWin.recTouchArm = 1;
				toast("REC OFF", 0);
				return;
			}
			gTouchKind = 50;
			gWin.recTouchT = 0;
			gWin.recTouchArm = 0;
			return;
		}
		return;
	}

	// ---- Top horizontal rail (x >= 34, y < 22)
	if (y < TOP_H) {
		int c = (x - VP_X) / TAB_W;
		if (c < 0) c = 0;
		if (c >= WCOLS) c = WCOLS - 1;
		if (c == gWin.col && WGRID[gWin.row][c].nSub > 1) {
			gWin.subPage[gWin.row][c] = (gWin.subPage[gWin.row][c] + 1) % WGRID[gWin.row][c].nSub;
			gWin.focusSlot = -1;
		} else {
			winJump(c, gWin.row);
		}
		return;
	}

	// ---- START FUNC overlay
	if (gWin.funcOpen) {
		int bx = VP_X + 6, by = VP_Y + 8, bw = VP_W - 12, bh = VP_H - 16;
		int cw = (bw - 12) / 4;
		if (y >= by + 26 && y < by + 26 + 108 && x >= bx + 6 && x < bx + bw - 6) {
			int col = (x - (bx + 6)) / cw;
			if (col > 3) col = 3;
			int row = (y - (by + 26)) / 56;
			if (row > 1) row = 1;
			gTouchKind = 41;
			gTouchIdx = row * 4 + col;
			if (gTouchIdx == 6) gFill = gPlaying;
			return;
		}
		int qy = by + bh - 46, qw = (bw - 12) / 5;
		if (y >= qy && y < qy + 36 && x >= bx + 6 && x < bx + bw - 6) {
			static const int QI[5] = {8, 9, 12, 10, 11};   // MARK, RELOAD, INIT PAT, SESSIONS, PANIC
			int col = (x - (bx + 6)) / qw;
			if (col > 4) col = 4;
			gTouchKind = 41;
			gTouchIdx = QI[col];
			return;
		}
		gWin.funcOpen = 0;
		return;
	}

	// ---- Sub-page pill strip
	const UiSection* sc = curSec();
	const UiSub* sub = curSub();
	if (sc->nSub > 1 && y >= SCRH - SUB_H) {
		gTouchKind = 68;   // the page slider: slides on while held
		int pw = VP_W / sc->nSub;
		int k = (x - VP_X) / pw;
		if (k < 0) k = 0;
		if (k >= sc->nSub) k = sc->nSub - 1;
		gWin.subPage[gWin.row][gWin.col] = k;
		gWin.focusSlot = -1;
		return;
	}

	// ---- Viewport body
	int by = vpBodyY(), bh = vpBodyH();
	if (y < by) return;

	switch (sub->view) {
	case VW_FLT: case VW_AMP: case VW_SLOTS: {
		int rows = sub->nSlots > 4 ? 2 : 1;
		int cw = VP_W / 4, ch = bh / rows;
		int c = (x - VP_X) / cw;
		if (c > 3) c = 3;
		int r = (y - by) / ch;
		if (r >= rows) r = rows - 1;
		int k = r * 4 + c;
		if (k < sub->nSlots) startSlotTouch(&sub->slots[k], k, x, y);
		return;
	}
	case VW_STRUC: {
		int topH = 42;
		if (y < by + topH) {
			int c = (x - VP_X) / (VP_W / 4);
			if (c > 3) c = 3;
			startSlotTouch(&sub->slots[c], c, x, y);
			return;
		}
		int m = (x - VP_X) / (VP_W / 8);
		if (m < 0) m = 0;
		if (m > 7) m = 7;
		int p = P_M1 + m;
		UiSlot us = {0, DOM_TRK, (u8)p, UI_FADER};
		Slot s = wMakeSlot(&us, 4 + m);
		gWin.focusSlot = 4 + m;
		gWin.helpT = 2.5f;
		if ((gHeldKeys & K_B) && cLockable(&s)) {
			engLockClear(gSong.curPat, gTrk, -1, p);
			gChanged = 1;
			toast("LOCKS CLEARED: ", s.name);
			return;
		}
		gWin.mPar = -1; gWin.mCnt = 0; gWin.mFull = 0;
		if (gRec && gPlaying && gEdit < 0 && !gWin.lHeld) {
			gWin.mPar = p; gWin.mTrk = gTrk; gWin.mBase = gSong.p[gTrk][p];
		}
		gTouchKind = 53;
		gTouchIdx = m;
		{
			int fy = by + topH + 2, fh = bh - topH - 3;
			int ty = fy + 15, th = fh - 32;
			float nv = 1.f - (float)(y - ty) / (float)th;
			cSlotSet(&s, nv);
		}
		return;
	}
	case VW_USR: {
		static const int A[12] = {A_SMP1, A_SMP2, A_SMP3, A_SMP4, A_RSM1, A_RSM2, A_RSM3, A_RSM4, A_SD1, A_SD2, A_SD3, A_SD4};
		int rh = bh / 3, cw = VP_W / 4;
		int r = (y - by) / rh;
		if (r > 2) r = 2;
		int c = (x - VP_X) / cw;
		if (c > 3) c = 3;
		gTouchKind = 59;
		gTouchIdx = A[r * 4 + c];
		return;
	}
	case VW_STEPS: {
		int barH = 26;
		if (y < by + barH) {
			int len = engClipLen(gSong.curPat, gTrk), spv = stepsPerView(), np = (len + spv - 1) / spv, cur = stepPgShown() * 16 / spv;
			if (np < 1) np = 1;
			if (x < VP_X + 26) { gWin.stepPage = (cur + np - 1) % np * spv / 16; gStepPg = gWin.stepPage; return; }
			if (x < VP_X + 86) { gWin.stepPage = (cur + 1) % np * spv / 16; gStepPg = gWin.stepPage; return; }
			if (x < VP_X + 151) {
				static const int LS[5] = {8, 16, 32, 64, 128};
				int cl = engTrackLen(gTrk), ci = 1;
				for (int q = 0; q < 5; q++) if (cl == LS[q]) { ci = q; break; }
				pickOpenCustom(0, 5, ci);
				return;
			}
			if (x < VP_X + 217) {
				pickOpenCustom(1, NRATE, pstep(gSong.p[gTrk][P_RATE], NRATE));
				return;
			}
			{
				float qv = gSong.p[gTrk][P_QTIZE];
				int qi = qv < 0.25f ? 0 : qv < 0.75f ? 1 : 2;
				pickOpenCustom(2, 3, qi);
			}
			return;
		}
		int spv = stepsPerView(), rows = spv / 8;
		int gy = by + barH + 2, gh = bh - barH - 4, ph = gh / rows, pw = VP_W / 8;
		int col = (x - VP_X) / pw;
		if (col > 7) col = 7;
		int row = (y - gy) / ph;
		if (row > rows - 1) row = rows - 1;
		int si = stepPgView() * 16 / spv * spv + row * 8 + col;
		if (si >= engClipLen(gSong.curPat, gTrk)) return;
		if (gWin.lHeld) {
			openStep(si);
			gWin.lUsed = 1;
			toast("P-LOCK STEP SELECTED", 0);
			return;
		}
		if (gHeldKeys & K_B) {
			Step* st = &gSong.pat[gSong.curPat].s[gTrk][si];
			st->on = 0;
			engLockClear(gSong.curPat, gTrk, si, -1);
			mm_set(st->lock, 0, NL);
			gChanged = 1;
			toast("STEP CLEARED", 0);
			return;
		}
		gTouchKind = 46;
		gTouchIdx = si;
		gVelDrag = 0;
		mm_cpy(gRampWas, gSong.pat[gSong.curPat].s[gTrk], sizeof(gRampWas));
		return;
	}
	case VW_LOCKS: {
		int barH = 22;
		if (y < by + barH) {
			int len = engTrackLen(gTrk);
			if (gEdit < 0) openStep(0);
			if (x < VP_X + 26) { openStep((gEdit + len - 1) % len); return; }
			if (x >= VP_X + 80 && x < VP_X + 106) { openStep((gEdit + 1) % len); return; }
			if (x >= VP_X + 108) {
				int b = (x - (VP_X + 108)) / 35;
				if (b > 4) b = 4;
				Step* st = editStep();
				if (b < 3) buttonPress(b);
				else if (b == 3 && st) {   // OFF > ON > LCK (a trigless lock) > KIL (cuts the note) > OFF
					static const char* ON_T[4] = {"STEP OFF", "STEP ON", "LOCK: MOVES THE NOTE, NO HIT", "KILL: CUTS THE NOTE"};
					histBegin(); st->on = (u8)(((st->on & 3) + 1) & 3);
					if (st->on && !st->vel) st->vel = 100;
					if (st->on && !(st->ratchet & RATCH_CNT)) st->ratchet |= 1;
					if (st->on && !st->chance) st->chance = 100;
					__sync_synchronize(); gChanged = 1; toast(ON_T[st->on & 3], 0);
				} else if (b == 4 && st) {   // R.MD: FLAT, UP, DN, FLAM, ACCEL, DECEL, OCT
					static const char* RM_T[NRM] = {
						"REPEATS: FLAT", "REPEATS: RAMP UP", "REPEATS: RAMP DOWN", "FLAM: A GRACE HIT BEFORE",
						"REPEATS: ACCEL BOUNCE", "REPEATS: DECEL BOUNCE", "REPEATS: OCTAVE CLIMB"
					};
					histBegin(); int m = (RATCH_MODE(st->ratchet) + 1) % NRM;
					st->ratchet = (u8)((st->ratchet & RATCH_CNT) | (m << 4));
					if (!(st->ratchet & RATCH_CNT)) st->ratchet |= 1;
					__sync_synchronize(); gChanged = 1; toast(RM_T[m], 0);
				}
			}
			return;
		}
		int sy = by + barH + 2, sh = (bh - barH - 2) / 2, sw = VP_W / 4;
		int c = (x - VP_X) / sw;
		if (c > 3) c = 3;
		int r = (y - sy) / sh;
		if (r > 1) r = 1;
		startSlotTouch(&sub->slots[r * 4 + c], r * 4 + c, x, y);
		return;
	}
	case VW_LBARS: {
		int barH = 22;
		if (y < by + barH) {
			if (x < VP_X + 179) {
				int l = (x - (VP_X + 2)) / 44;
				if (l >= 0 && l < 4) gWin.lockLane = l;
			} else if (x < VP_X + 239) {
				pickOpenCustom(6, 7, 0);   // SHAPE
			} else {
				int np = (engTrackLen(gTrk) + 15) / 16;
				if (np < 1) np = 1;
				gWin.stepPage = (gWin.stepPage + 1) % np;
				gStepPg = gWin.stepPage;
			}
			return;
		}
		int gy = by + barH + 2, gh = bh - barH - 4, ph = gh / 2, pw = VP_W / 8;
		int col = (x - VP_X) / pw;
		if (col > 7) col = 7;
		int row = (y - gy) / ph;
		if (row > 1) row = 1;
		int si = stepPgShown() * 16 + row * 8 + col;
		if (si >= engTrackLen(gTrk)) return;
		if (gHeldKeys & K_B) {
			gSong.pat[gSong.curPat].s[gTrk][si].lock[gWin.lockLane] = 0;
			gChanged = 1;
			toast("LOCK CLEARED", 0);
			return;
		}
		gTouchKind = 60;
		gTouchIdx = si;
		{
			int py0 = gy + row * ph + 4, ph0 = ph - 8;
			float v = 1.f - (float)(y - py0) / (float)ph0;
			if (v < 0) v = 0;
			if (v > 1) v = 1;
			gSong.pat[gSong.curPat].s[gTrk][si].lock[gWin.lockLane] = (u8)(1 + (int)(v * 254.f + 0.5f));
			gChanged = 1;
		}
		return;
	}
	case VW_TRKS: {
		int cw = VP_W / 4, ch = bh / 2;
		int c = (x - VP_X) / cw;
		if (c > 3) c = 3;
		int r = (y - by) / ch;
		if (r > 1) r = 1;
		int t = r * 4 + c;
		int cardX = VP_X + c * cw + 2, cardY = by + r * ch + 2, w = cw - 4, h = ch - 4;
		if (gHeldKeys & K_B) {   // B + a card: this track follows BRAIN (BR)
			gSong.brainMask ^= (u8)(1u << t); gChanged = 1;
			toast(gSong.name[t], (gSong.brainMask >> t) & 1 ? " FOLLOWS BRAIN" : " IGNORES BRAIN");
			return;
		}
		if ((gHeldKeys & K_L) && (gHeldKeys & K_R)) {   // L+R + a card: leave this track out of CONTROL ALL (EX)
			gWin.lUsed = gWin.rUsed = 1;
			gSong.caExcl ^= (u8)(1u << t); gChanged = 1;
			toast(gSong.name[t], (gSong.caExcl >> t) & 1 ? " EXCLUDED FROM CONTROL ALL" : " IN CONTROL ALL");
			return;
		}
		if (y >= cardY + h - 28) {
			if (x < cardX + w / 2) {
				if (gWin.lHeld) { gWin.lUsed = 1; toggleGlobMute(t); return; }
				gTouchKind = 49;
				gTouchIdx = t;
			} else {
				gSolo ^= (u8)(1 << t);
				toast(gSong.name[t], (gSolo >> t) & 1 ? " SOLO" : " SOLO OFF");
			}
			return;
		}
		if (gWin.lHeld && t != gTrk) {
			gWin.lUsed = 1;
			if (engTrackSwap(gTrk, t)) {
				gTrk = t;
				closeStep();
				gChanged = 1;
				toast("SWAPPED TRACKS", 0);
			}
			return;
		}
		selectTrack(t);
		engAudition(t, 0.9f);
		return;
	}
	case VW_CLIPS: {
		int fw = VP_W / 9;
		int bank = gWin.clipBank & 1, baseP = bank * 4;
		// 1. Toolbar (by + 2 .. by + 21)
		if (y < by + 22) {
			if (x < VP_X + 51) {
				gClipQuant = (u8)((gClipQuant + 1) % NCLQ);
				toast("LAUNCH QUANT: ", CLQ_NAMES[gClipQuant]);
				valOvrShow("QUANT", CLQ_NAMES[gClipQuant], C_AMBER);
			} else if (x < VP_X + 107) {
				gClipTrig = (u8)((gClipTrig + 1) % NCLM);
				toast("CLIP MODE: ", CLM_NAMES[gClipTrig]);
				valOvrShow("MODE", CLM_NAMES[gClipTrig], C_AMBER);
			} else if (x < VP_X + 151) {
				gWin.clipBank ^= 1;
				gWin.clipCurP = (gWin.clipBank & 1) * 4 + (gWin.clipCurP & 3);
			} else if (x < VP_X + 211) {
				static const int CLS[11] = {0, 4, 6, 8, 12, 16, 24, 32, 48, 64, 128};
				int raw = engClipLenRaw(gWin.clipCurP & 7, gWin.clipCurT & 7), ci = 0;
				for (int q = 0; q < 11; q++) {
					if (CLS[q] == raw) { ci = q; break; }
				}
				pickOpenCustom(5, 11, ci);
			} else {
				if (gWin.lHeld) {
					gWin.lUsed = 1;
					gClipEmptyStop ^= 1;
					toast("EMPTY SCENE CELL: ", gClipEmptyStop ? "STOP TRACK (ABLETON)" : "KEEP PLAYING");
				} else {
					histBegin();
					int dst = engClipCapture(-1);
					if (dst >= 0) {
						gChanged = 1;
						gWin.clipBank = dst / 4;
						gWin.clipCurP = dst;
						char nb[4]; mm_itoa(dst + 1, nb);
						toast("CAPTURED TO SCENE ", nb);
					} else {
						toast("ALL 8 SCENES USED (L+SCN TO OVERWRITE)", 0);
					}
				}
			}
			return;
		}
		int col = (x - VP_X) / fw;
		if (col < 0) col = 0;
		if (col > 8) col = 8;
		// 2. Track header tap -> select track
		if (y < by + 38) {
			if (col < NTRK) {
				selectTrack(col);
				gWin.clipCurT = col;
				engAudition(col, 0.85f);
			}
			return;
		}
		// 3. Bottom track Stop row / STOP ALL
		if (y >= by + 172) {
			if (col == 8) {
				int dbl = (gDblClk - gWin.clipStopClk) < 0.4f;
				gWin.clipStopClk = gDblClk;
				engClipStopAll(dbl);
				toast(dbl ? "STOP ALL (NOW)" : "STOP ALL", 0);
			} else {
				int imm = (gClipMode && gClipQueue[col] == -1);
				engClipStop(col, imm);
				toast(gSong.name[col], imm ? " STOPPED" : " STOP QUEUED");
			}
			return;
		}
		// 4. 4x9 Clip Grid / Scene Launch
		int row = (y - (by + 39)) / 33;
		if (row < 0) row = 0;
		if (row > 3) row = 3;
		int pat = baseP + row;
		if (col == 8) {
			if (gWin.lHeld) {
				gWin.lUsed = 1;
				histBegin();
				engClipCapture(pat);
				gChanged = 1;
				char nb[4]; mm_itoa(pat + 1, nb);
				toast("CAPTURED TO SCENE ", nb);
			} else {
				engSceneLaunch(pat);
				gWin.clipCurP = pat;
				char nb[4]; mm_itoa(pat + 1, nb);
				valOvrShow("SCENE", nb, C_AMBER);
			}
			return;
		}
		selectTrack(col);
		gWin.clipCurT = col;
		gWin.clipCurP = pat;
		if (gWin.lHeld) {
			gWin.lUsed = 1;
			gSong.curPat = pat;
			winJump(0, WR_SEQ);   // jump straight to SEQ > STEPS for this clip
			toast("EDITING CLIP", 0);
			return;
		}
		if (gHeldKeys & K_B) {
			histBegin();
			engClipClear(col, pat);
			gChanged = 1;
			toast("CLIP CLEARED (SEL+L: UNDO)", 0);
			return;
		}
		if (gClipTrig == CLM_HOLD) {
			engClipLaunch(col, pat);
			gTouchKind = 71;
			gTouchIdx = col;
			return;
		}
		gWin.clipDragT = col;
		gWin.clipDragP = pat;
		gTouchKind = 72;
		gTouchIdx = pat * 8 + col;
		return;
	}
	case VW_SONG: {
		int pw = (VP_W - 8) / 8, cw = (VP_W - 8) / 5;
		if (y >= by + 12 && y < by + 38) {
			int p = (x - (VP_X + 4)) / pw;
			if (p >= 0 && p < NPAT) {
				gClipMode = 0;   // return to linked pattern mode when queuing a classic pattern
				engPatternQueue(p);
				gChanged = 1;
				char n[4]; mm_itoa(p + 1, n);
				toast(gPlaying ? "NEXT PATTERN: " : "PATTERN ", n);
			}
			return;
		}
		if (y >= by + 39 && y < by + 58 && x >= VP_X + VP_W - 138 && x < VP_X + VP_W - 70) {   // BRN: - / +
			int pt = gSong.curPat % NPAT, b = gSong.brainRoot[pt] + (x < VP_X + VP_W - 104 ? -1 : 1);
			gSong.brainRoot[pt] = (s8)(b < -12 ? -12 : b > 12 ? 12 : b);
			__sync_synchronize(); gChanged = 1;
			{ char bn[8]; int k = 0; if (gSong.brainRoot[pt] > 0) bn[k++] = '+'; mm_itoa(gSong.brainRoot[pt], bn + k); valOvrShow("BRAIN", bn, C_CYAN); }
			if (!gSong.brainMask) toast("BRAIN: SET TRACKS TO FOLLOW (GROOV > FEEL, OR B + TAP IN TRKS)", 0);
			return;
		}
		if (y >= by + 39 && y < by + 58 && x >= VP_X + VP_W - 70) {   // M.RST
			static const char* RV[5] = {"OFF", "16", "32", "48", "64"};
			int pt = gSong.curPat % NPAT, r = (gSong.patReset[pt] + 1) % 5;
			gSong.patReset[pt] = (u8)r;
			__sync_synchronize();
			gChanged = 1;
			valOvrShow("M.RST", RV[r], C_AMBER);
			return;
		}
		if (y >= by + 39 && y < by + 58) {
			float v = (float)(x - (VP_X + 5)) / (float)(VP_W - 146);
			engSetPatVol(gSong.curPat, v);
			gChanged = 1;
			{ char ov[16]; int k = mm_itoa((int)(engPatVol(gSong.curPat) / 0.75f * 100.f + 0.5f), ov); ov[k++] = '%'; ov[k] = 0; valOvrShow("PAT VOL", ov, C_AMBER); }
			gTouchKind = 65;
			return;
		}
		if (y >= by + 59 && y < by + 78) {
			int b = (x - (VP_X + 4)) / cw;
			if (b >= 0 && b < 5) {
				if (b == 0) gClipMode = 0;
				songTouch(20, b, 0, x);
			}
			return;
		}
		if (y >= by + 79 && y < by + 134) {
			int col = (x - (VP_X + 4)) / pw;
			int row = (y - (by + 79)) / 27;
			if (col >= 0 && col < 8 && row >= 0 && row < 2) {
				int e = row * 8 + col;
				int half = ((y - (by + 79)) % 27) >= 13;
				songTouch(21, e * 2 + half, 0, x);
			}
			return;
		}
		if (y >= by + 135 && y < by + 167) {
			int b = (x - (VP_X + 4)) / cw;
			if (b >= 0 && b < 5) { gTouchKind = 61; gTouchIdx = b; songTouch(23, b, 1, x); }
			return;
		}
		if (y >= by + 169) {
			browseOpen(BR_SONG);
			return;
		}
		return;
	}
	case VW_MIX: {
		int fw = VP_W / 9;
		int t = (x - VP_X) / fw;
		if (t < 0) t = 0;
		if (t > 8) t = 8;
		int ty = by + 44, th = bh - 82;
		if (t == 8) {   // MSTR
			if (y >= by + bh - 23) { gMmPrev = gMasterMute; gMasterMute = !gMasterMute; gTouchKind = 66; toast("MASTER ", gMasterMute ? "MUTED" : "ON"); return; }
			if (y < ty - 2) return;
			gTouchKind = 67;
			{ float nv = 1.f - (float)(y - ty) / (float)th; gSong.m[M_VOL] = nv < 0 ? 0 : nv > 1 ? 1 : nv; gChanged = 1; char ov[16]; engFmtMaster(M_VOL, gSong.m[M_VOL], ov, 16); valOvrShow("MSTR", ov, C_WHITE); }
			return;
		}
		if (y >= by + 18 && y < by + 43) {   // inline mixer pan knob (drag up/down)
			selectTrack(t);
			gTouchKind = 70;
			gTouchIdx = t;
			{ char ov[16]; engFmtParam(P_PAN, gSong.p[t][P_PAN], ov, 16); valOvrShow("PAN", ov, TCOL[t]); }
			return;
		}
		if (y >= by + bh - 23) {   // separate M (left) and S (right) buttons
			int sx0 = VP_X + t * fw;
			if (x >= sx0 + fw / 2 || gWin.lHeld) {
				if (gWin.lHeld) gWin.lUsed = 1;
				gSolo ^= (u8)(1 << t);
				toast(gSong.name[t], (gSolo >> t) & 1 ? " SOLO" : " SOLO OFF");
				return;
			}
			gTouchKind = 49;
			gTouchIdx = t;
			return;
		}
		selectTrack(t);
		gTouchKind = 56;
		gTouchIdx = t;
		{
			float nv = 1.f - (float)(y - ty) / (float)th;
			if (nv < 0) nv = 0;
			if (nv > 1) nv = 1;
			gSong.p[t][P_LEVEL] = nv;
			gChanged = 1;
			{ char ov[16]; engFmtParam(P_LEVEL, nv, ov, 16); valOvrShow(gSong.name[t], ov, TCOL[t]); }
		}
		return;
	}
	case VW_PANSND: {
		int half = bh / 2;
		if (y < by + half) {
			int col = (x - VP_X) / (VP_W / 4);
			if (col > 3) col = 3;
			int row = (y - (by + 13)) / ((half - 15) / 2);
			if (row < 0) row = 0;
			if (row > 1) row = 1;
			int t = row * 4 + col;
			selectTrack(t);
			gTouchKind = 62;
			gTouchIdx = t;
			return;
		}
		int t = (x - VP_X) / (VP_W / 8);
		if (t < 0) t = 0;
		if (t > 7) t = 7;
		selectTrack(t);
		gTouchKind = 63;
		gTouchIdx = t;
		return;
	}
	case VW_4D: {   // 8 XY pads (4 x 2): strike height = velocity (bottom loud); X = P1 from where you touch; sliding up / down after the hit = P2
		int pw = VP_W / 4, ph = bh / 2;
		int c = (x - VP_X) / pw, r = (y - by) / ph;
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		if (r < 0) r = 0;
		if (r > 1) r = 1;
		int t = r * 4 + c;
		float vel = 1.f;
		gPadCx[t] = VP_X + c * pw + 1 + 3 + (pw - 8) / 2; gPadHw[t] = (pw - 8) / 2 - 4;   // the pad's XY area, as drawView4D draws it
		gPadCy[t] = by + r * ph + 2 + 17 + (ph - 39) / 2; gPadHh[t] = (ph - 39) / 2 - 4;
		{   // velocity: how low you strike (the pad's bottom 100%, its top 25%)
			float u = (float)(y - (gPadCy[t] - gPadHh[t])) / (float)(2 * gPadHh[t]);
			vel = 0.25f + 0.75f * (u < 0 ? 0 : u > 1 ? 1 : u);
		}
		gPadY0[t] = y;
		u8 bit = (u8)(1 << t);
		if ((gWin.padLatch & bit) && !gWin.lHeld) {
			gWin.padLatch &= (u8)~bit;
			gPress[t] = 0; gPressY[t] = 0; gPressXY[t] = 0; gBend[t] = 0;
			engNoteOff(t);
			toast(gSong.name[t], " HOLD OFF");
			return;
		}
		if (gWin.lHeld) {
			gWin.lUsed = 1;
			if (gWin.padLatch & bit) {
				gWin.padLatch &= (u8)~bit;
				gPress[t] = 0; gPressY[t] = 0; gPressXY[t] = 0; gBend[t] = 0;
				engNoteOff(t);
				toast(gSong.name[t], " HOLD OFF");
				return;
			}
			gWin.padLatch |= bit;
			gTouchKind = 47;
			gTouchIdx = t;
			gPadMode[t] = gWin.subPage[gWin.row][gWin.col] % 3 == 1 ? 1 : 0;   // HOLD: XY or NOTE (a held ROLL is an XY hold)
			gPadVel0[t] = vel;
			gPadNote[t] = 60;
			if (gPadMode[t] == 1) { gPadI[t] = padZone(t, x, 8); gPadNote[t] = padScaleNote(gPadI[t]); gBend[t] = 0; padMove(t, x, y); }
			else padXY(t, x, y);
			gPressXY[t] = 1;
			gWin.padVel = vel;
			gWin.padRoll = 0;
			if (t != gTrk) { gTrk = t; closeStep(); }
			engAuditionNote(t, vel, gPadNote[t], 0);
			toast(gSong.name[t], " HOLD ON");
			return;
		}
		gTouchKind = 47;
		gTouchIdx = t;
		gPadMode[t] = gWin.subPage[gWin.row][gWin.col] % 3; gPadVel0[t] = vel; gWin.mFull = 0;
		gWin.padVel = vel;
		gWin.padRoll = 0;
		if (t != gTrk) { gTrk = t; closeStep(); }
		if (gPadMode[t] == 1) {   // NOTE: the scale note under the finger
			gPadI[t] = padZone(t, x, 8); gPadNote[t] = padScaleNote(gPadI[t]); gBend[t] = 0;
			gPressXY[t] = 1; padMove(t, x, y);
			noteHit(t, gPadNote[t], 0, vel);
			return;
		}
		if (gPadMode[t] == 2) {   // ROLL: a hit, then repeats at the zone's speed while held (with the transport running)
			gPadI[t] = padZone(t, x, 4); gPadFy[t] = y; gPress[t] = 0; gPressY[t] = 0;
			liveHit(t, vel, -1, 0);
			gRptG16 = ROLL_G[gPadI[t]]; gRptVel[t] = vel;
			gRptFrom[t] = engPos16() + ROLL_G[gPadI[t]] * 0.5; gRptMask |= 1u << t;
			return;
		}
		padXY(t, x, y); gPressXY[t] = 1;
		liveHit(t, vel, -1, 0);
		return;
	}
	case VW_XY: {
		int px = VP_X + 4, py = by + 4, pw = VP_W - 8, ph = bh - 36;
		if (y >= py + ph + 2) {
			if (x < px + 94) pickOpenCustom(3, NXYT, gSong.xyTarget[0] % NXYT);
			else if (x < px + 190) pickOpenCustom(4, NXYT, gSong.xyTarget[1] % NXYT);
			else { gWin.snipLatch ^= 1; gSnipOn = gWin.snipLatch; toast(gSnipOn ? "SNIP LOOP ON" : "SNIP LOOP OFF", 0); }
			return;
		}
		gTouchKind = 57;
		gXYTouch = 1;
		{
			float fx = ((float)(x - px) / (float)pw) * 2.f - 1.f;
			float fy = 1.f - ((float)(y - py) / (float)ph) * 2.f;
			gXYtx = fx < -1 ? -1 : fx > 1 ? 1 : fx;
			gXYty = fy < -1 ? -1 : fy > 1 ? 1 : fy;
		}
		return;
	}
	case VW_PUNCH: {
		if (y < by + 24) {
			if (x < VP_X + 70) {
				gWin.punchLatchMode ^= 1;
				toast(gWin.punchLatchMode ? "PUNCH: LATCH MODE" : "PUNCH: MOMENTARY", 0);
			} else if (x < VP_X + 140) {
				if (gPunchLatch) {
					gPunchLatch = 0;
					toast("PUNCH LATCHES CLEARED", 0);
				} else {
					histBegin();
					engPunchClear(gSong.curPat);
					gChanged = 1;
					toast("PUNCH LANE CLEARED", 0);
				}
			}
			return;
		}
		int gy = by + 26, gh = bh - 30, pw = VP_W / 4, ph = gh / 2;
		int c = (x - VP_X) / pw, r = (y - gy) / ph;
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		if (r < 0) r = 0;
		if (r > 1) r = 1;
		int f = r * 4 + c;
		u8 bit = (u8)(1u << f);
		if (gHeldKeys & K_B) {
			histBegin();
			gPunchLatch &= (u8)~bit;
			for (int i = 0; i < NSTEP; i++) gSong.punchLane[gSong.curPat % NPAT][i] &= (u8)~bit;
			gChanged = 1;
			toast("CLEARED ", PUNCH_NAMES[f]);
			return;
		}
		if (gWin.punchLatchMode || gWin.lHeld) {
			if (gWin.lHeld) gWin.lUsed = 1;
			gPunchLatch ^= bit;
			toast(PUNCH_NAMES[f], (gPunchLatch & bit) ? " LATCHED" : " OFF");
			return;
		}
		gPunchMask |= bit;
		gTouchKind = 75;
		gTouchIdx = f;
		if (gRec && gPlaying) {
			int plen = engPunchLen();
			int ps = (int)(((long)engPos16()) % plen);
			if (ps >= 0 && ps < NSTEP) { gSong.punchLane[gSong.curPat % NPAT][ps] |= bit; gChanged = 1; }
		}
		return;
	}
	case VW_SCENE: {
		if (y < by + 26) {
			int bw = (VP_W - 10) / 5;
			int b = (x - (VP_X + 5)) / bw;
			if (b < 0) b = 0;
			if (b > 4) b = 4;
			if (b == 0) {
				if (!gSceneOn && !(gSong.sceneMask & 3)) engSceneCapture(0);
				gSceneOn ^= 1;
				toast(gSceneOn ? "SCENE MORPH ON" : "SCENE MORPH OFF", 0);
			} else if (b == 1) {
				histBegin(); engSceneCapture(0); gChanged = 1; toast("SCENE A CAPTURED", 0);
			} else if (b == 2) {
				histBegin(); engSceneCapture(1); gChanged = 1; toast("SCENE B CAPTURED", 0);
			} else if (b == 3) {
				histBegin(); engSceneSwap(); gChanged = 1; toast("SCENES A <-> B SWAPPED", 0);
			} else {
				histBegin(); engSceneClear(); gChanged = 1; toast("SCENES CLEARED", 0);
			}
			return;
		}
		if (y < by + 114) {
			int fx = VP_X + 6, fy = by + 28, fw = VP_W - 12, fh = 84;
			if (y >= fy + fh - 23) {
				if (x < fx + 72 && (gSong.sceneMask & 1)) {
					histBegin(); engSceneRecall(0); gSceneMorph = 0.f; gChanged = 1; toast("SCENE A LOADED", 0); return;
				}
				if (x > fx + fw - 72 && (gSong.sceneMask & 2)) {
					histBegin(); engSceneRecall(1); gSceneMorph = 1.f; gChanged = 1; toast("SCENE B LOADED", 0); return;
				}
			}
			int tx = fx + 14, tw = fw - 28;
			float v = (float)(x - tx) / (float)tw;
			if (v < 0.f) v = 0.f;
			if (v > 1.f) v = 1.f;
			gSceneMorph = v;
			if (!gSceneOn && (gSong.sceneMask & 3)) gSceneOn = 1;
			gTouchKind = 76;
			{ char ov[16]; int k = mm_itoa((int)(v * 100.f + 0.5f), ov); ov[k++] = '%'; ov[k] = 0; valOvrShow("SCENE A<>B", ov, C_AMBER); }
			return;
		}
		// Bottom 8-track strip: tap track to toggle caExcl (EX)
		int my = by + 118, mh = bh - 122;
		int c = (x - VP_X) / (VP_W / 4);
		int r = (y - my) / (mh / 2);
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		if (r < 0) r = 0;
		if (r > 1) r = 1;
		int t = r * 4 + c;
		histBegin();
		gSong.caExcl ^= (u8)(1u << t);
		gChanged = 1;
		toast(gSong.name[t], (gSong.caExcl >> t) & 1 ? ": SCENE / CA EXCLUDED" : ": INCLUDED");
		return;
	}
	case VW_BRWS: {
		int cw = VP_W / 2, ch = bh / 4;
		int c = (x - VP_X) / cw;
		if (c > 1) c = 1;
		int r = (y - by) / ch;
		if (r > 3) r = 3;
		int idx = r * 2 + c;
		if (idx < NBR) {
			gWin.focusSlot = idx;
			gTouchKind = 64;
			gTouchIdx = idx;
		}
		return;
	}
	}
}

static void cTouchHeld(int x, int y, float dt) {
	gTouchT += dt;
	int dx = x - gTouchX0, dy = y - gTouchY0;
	if (dx * dx + dy * dy > 36) gTouchMoved = 1;

	if (gTouchKind == 73 && !gTouchMoved && !gWin.clrHoldUsed && (gWin.clrT += dt) >= 0.35f) {   // C held: COLOR PAINT on / off
		gWin.clrPaint ^= 1; gWin.clrHoldUsed = 1;
		toast(gWin.clrPaint ? "COLOR PAINT: TAP STEPS" : "COLOR PAINT OFF", 0);
		return;
	}
	if (gTouchKind == 74 && !gWin.cornUsed && (gWin.cornT += dt) >= 0.4f) {   // corner held: STOP (back to step 1)
		engTransport(0); gWin.cornUsed = 1; toast("STOPPED", 0);
		return;
	}
	// Pinned REC hold-to-arm
	if (gTouchKind == 50 && !gTouchMoved) {
		gWin.recTouchT += dt;
		if (gWin.recTouchT >= 0.35f && !gWin.recTouchArm) {
			gWin.recTouchArm = 1;
			gRec = 1;
			toast("REC ARMED: HITS RECORD LIVE", 0);
		}
		return;
	}

	if (gTouchKind == 68) {   // sliding along the page slider
		const UiSection* sc = curSec();
		if (sc->nSub > 1) { int k = (x - VP_X) / (VP_W / sc->nSub); if (k < 0) k = 0; if (k >= sc->nSub) k = sc->nSub - 1;
			if (k != gWin.subPage[gWin.row][gWin.col]) { gWin.subPage[gWin.row][gWin.col] = k; gWin.focusSlot = -1; } }
		return;
	}
	// Vertical fader / Horizontal H-bar drag
	if (gTouchKind == 51 || gTouchKind == 52) {
		const UiSlot* us = activeUiSlot(gTouchIdx);
		if (!us) return;
		Slot s = wMakeSlot(us, gTouchIdx);
		if (!s.v) return;
		int pd = (gTouchKind == 52) ? (x - gTouchX0) : (gTouchLastY - y);
		if (gTouchKind == 52) {
			gTouchX0 = x;
		} else {
			gTouchLastY = y;
		}
		float d = (float)pd / (gTouchKind == 52 ? 64.f : 86.f);
		if (d != 0) {
			float* acc = &gWin.acc[gTouchIdx & 7];
			float nv = *s.v;
			if (s.steps > 40) {
				float stp = 1.f / (float)(s.steps - 1);
				*acc += (float)pd * ((pd > 6 || pd < -6) ? 3.f : 1.f);
				while (*acc >= 5.f) { nv += stp; *acc -= 5.f; }
				while (*acc <= -5.f) { nv -= stp; *acc += 5.f; }
				nv = quant(nv < 0 ? 0 : nv > 1 ? 1 : nv, s.steps);
			} else if (s.steps > 1) {
				float stp = 1.f / (float)(s.steps - 1);
				float need = stp < 0.2f ? 0.2f : stp;
				*acc += d;
				while (*acc >= need * 0.6f) { nv += stp; *acc -= need * 0.6f; }
				while (*acc <= -need * 0.6f) { nv -= stp; *acc += need * 0.6f; }
				nv = quant(nv < 0 ? 0 : nv > 1 ? 1 : nv, s.steps);
			} else {
				nv += d;
			}
			cSlotSet(&s, nv);
			if (gWin.ctrlAll && s.kind == 0 && s.idx < NP) {   // CONTROL ALL: the same change on every other track
				float dlt = *s.v - gWin.caBase[gTrk];
				for (int t = 0; t < NTRK; t++) {
					if (t == gTrk || ((gSong.caExcl >> t) & 1)) continue;   // EX: left out of CONTROL ALL
					float tv = gWin.caBase[t] + dlt;
					tv = tv < 0 ? 0 : tv > 1 ? 1 : tv;
					if (s.steps > 1) tv = quant(tv, s.steps);
					gSong.p[t][s.idx] = tv;
				}
				__sync_synchronize();
				gChanged = 1;
			}
			gWin.helpT = 2.5f;
		}
		recordMotionIfActive();
		if (!gTouchMoved && gTouchT >= 0.5f && s.kind == 9 && s.locked) {
			engLockClear(gSong.curPat, gTrk, gEdit, s.idx);
			__sync_synchronize();
			toast("UNLOCKED ", s.name);
			gChanged = 1;
			gTouchKind = 0;
		}
		return;
	}

	// STRUC macro vertical faders (absolute drag inside fader rail)
	if (gTouchKind == 53) {
		int by = vpBodyY(), bh = vpBodyH(), fy = by + 44, fh = bh - 45;
		int ty = fy + 15, th = fh - 32;
		float nv = 1.f - (float)(y - ty) / (float)th;
		int p = P_M1 + gTouchIdx;
		UiSlot us = {0, DOM_TRK, (u8)p, UI_FADER};
		Slot s = wMakeSlot(&us, 4 + gTouchIdx);
		cSlotSet(&s, nv);
		gWin.helpT = 2.5f;
		recordMotionIfActive();
		return;
	}

	// FLT 2D canvas drag
	if (gTouchKind == 54) {
		int by = vpBodyY(), ch = 104, cy = by + 2, cx = VP_X + 3, cw = VP_W - 6;
		float fx = (float)(x - (cx + 4)) / (float)(cw - 8);
		float fy = 1.f - (float)(y - (cy + 5)) / (float)(ch - 10);
		if (fx < 0) fx = 0;
		if (fx > 1) fx = 1;
		if (fy < 0) fy = 0;
		if (fy > 1) fy = 1;
		if (gEdit >= 0 && gWin.lHeld) {
			engLockSet(gSong.curPat, gTrk, gEdit, P_FCUT, fx);
			engLockSet(gSong.curPat, gTrk, gEdit, P_FRES, fy);
			__sync_synchronize();
		} else {
			gSong.p[gTrk][P_FCUT] = fx;
			gSong.p[gTrk][P_FRES] = fy;
		}
		gChanged = 1;
		gWin.helpT = 2.5f;
		recordMotionIfActive();
		return;
	}

	// AMP ADR canvas drag
	if (gTouchKind == 55) {
		int by = vpBodyY(), ch = 92, cy = by + 2, cx = VP_X + 3, cw = VP_W - 6;
		int pad = 10, gw = cw - pad * 2;
		float nx = (float)(x - (cx + pad)) / (float)gw;
		float ny = 1.f - (float)(y - (cy + 14)) / (float)(ch - 22);
		if (nx < 0) nx = 0;
		if (nx > 1) nx = 1;
		if (ny < 0) ny = 0;
		if (ny > 1) ny = 1;
		if (gWin.dragAdr == 0) {
			float av = nx / 0.34f;
			gSong.p[gTrk][P_AATK] = av > 1.f ? 1.f : av;
		} else if (gWin.dragAdr == 1) {
			float dv = (nx - gSong.p[gTrk][P_AATK] * 0.34f) / 0.42f;
			if (dv < 0) dv = 0;
			if (dv > 1) dv = 1;
			gSong.p[gTrk][P_ADEC] = dv;
			gSong.p[gTrk][P_ACURV] = ny;
		} else {
			float base = gSong.p[gTrk][P_AATK] * 0.34f + gSong.p[gTrk][P_ADEC] * 0.42f;
			float rv = (nx - base) / (1.f - base > 0.1f ? 1.f - base : 0.1f);
			if (rv < 0) rv = 0;
			if (rv > 1) rv = 1;
			gSong.p[gTrk][P_AREL] = rv;
		}
		gChanged = 1;
		gWin.helpT = 2.5f;
		return;
	}

	if (gTouchKind == 67) {   // MSTR fader
		int by = vpBodyY(), bh = vpBodyH(), ty = by + 44, th = bh - 82;
		float nv = 1.f - (float)(y - ty) / (float)th;
		gSong.m[M_VOL] = nv < 0 ? 0 : nv > 1 ? 1 : nv;
		gChanged = 1;
		{ char ov[16]; engFmtMaster(M_VOL, gSong.m[M_VOL], ov, 16); valOvrShow("MSTR", ov, C_WHITE); }
		return;
	}
	// MIX 8 vertical faders + inline pan knobs
	if (gTouchKind == 56) {
		int by = vpBodyY(), bh = vpBodyH(), ty = by + 44, th = bh - 82;
		float nv = 1.f - (float)(y - ty) / (float)th;
		if (nv < 0) nv = 0;
		if (nv > 1) nv = 1;
		gSong.p[gTouchIdx][P_LEVEL] = nv;
		gChanged = 1;
		{ char ov[16]; engFmtParam(P_LEVEL, nv, ov, 16); valOvrShow(gSong.name[gTouchIdx], ov, TCOL[gTouchIdx]); }
		return;
	}
	if (gTouchKind == 70) {
		int d = gTouchLastY - y;
		gTouchLastY = y;
		float nv = gSong.p[gTouchIdx][P_PAN] + (float)d / 64.f;
		gSong.p[gTouchIdx][P_PAN] = nv < 0 ? 0 : nv > 1 ? 1 : nv;
		gChanged = 1;
		{ char ov[16]; engFmtParam(P_PAN, gSong.p[gTouchIdx][P_PAN], ov, 16); valOvrShow("PAN", ov, TCOL[gTouchIdx]); }
		return;
	}

	// XY 2D canvas
	if (gTouchKind == 57) {
		int by = vpBodyY(), bh = vpBodyH(), px = VP_X + 4, py = by + 4, pw = VP_W - 8, ph = bh - 36;
		float fx = ((float)(x - px) / (float)pw) * 2.f - 1.f;
		float fy = 1.f - ((float)(y - py) / (float)ph) * 2.f;
		gXYtx = fx < -1 ? -1 : fx > 1 ? 1 : fx;
		gXYty = fy < -1 ? -1 : fy > 1 ? 1 : fy;
		return;
	}

	// LOCKS > BARS drag
	if (gTouchKind == 60) {
		int by = vpBodyY(), bh = vpBodyH(), gy = by + 24, ph = (bh - 26) / 2;
		int row = (gTouchIdx % 16) / 8;
		int py0 = gy + row * ph + 4, ph0 = ph - 8;
		float v = 1.f - (float)(y - py0) / (float)ph0;
		if (v < 0) v = 0;
		if (v > 1) v = 1;
		gSong.pat[gSong.curPat].s[gTrk][gTouchIdx].lock[gWin.lockLane] = (u8)(1 + (int)(v * 254.f + 0.5f));
		gChanged = 1;
		return;
	}

	// PAN / SEND drags
	if (gTouchKind == 62) {
		int d = x - gTouchX0;
		gTouchX0 = x;
		float nv = gSong.p[gTouchIdx][P_PAN] + (float)d / 60.f;
		gSong.p[gTouchIdx][P_PAN] = nv < 0 ? 0 : nv > 1 ? 1 : nv;
		gChanged = 1;
		{ char ov[16]; engFmtParam(P_PAN, gSong.p[gTouchIdx][P_PAN], ov, 16); valOvrShow("PAN", ov, TCOL[gTouchIdx]); }
		return;
	}
	if (gTouchKind == 63) {
		int d = gTouchLastY - y;
		gTouchLastY = y;
		float nv = gSong.p[gTouchIdx][P_SEND] + (float)d / 64.f;
		gSong.p[gTouchIdx][P_SEND] = nv < 0 ? 0 : nv > 1 ? 1 : nv;
		gChanged = 1;
		{ char ov[16]; engFmtParam(P_SEND, gSong.p[gTouchIdx][P_SEND], ov, 16); valOvrShow("SEND", ov, TCOL[gTouchIdx]); }
		return;
	}
	if (gTouchKind == 65) {
		float v = (float)(x - (VP_X + 5)) / (float)(VP_W - 146);
		engSetPatVol(gSong.curPat, v);
		gChanged = 1;
		{ char ov[16]; int k = mm_itoa((int)(engPatVol(gSong.curPat) / 0.75f * 100.f + 0.5f), ov); ov[k++] = '%'; ov[k] = 0; valOvrShow("PAT VOL", ov, C_AMBER); }
		return;
	}

	// STEPS velocity drag / hold-to-edit
	if (gTouchKind == 46) {
		if (!gVelDrag && (dy > 6 || dy < -6) && dy * dy > 4 * dx * dx && gWin.holdStep < 0) gVelDrag = 1;
		if (gVelDrag) {
			Step* st = &gSong.pat[gSong.curPat].s[gTrk][gTouchIdx];
			const Step* was = &gRampWas[gTouchIdx];
			int v0 = was->on ? was->vel : 100;
			int v = v0 + (gTouchY0 - y) * 3 / 2;
			if (v < 1) v = 1;
			if (v > 127) v = 127;
			if (!st->on) {
				st->on = 1;
				if (!(st->ratchet & RATCH_CNT)) st->ratchet |= 1;
				if (!st->chance) st->chance = 100;
			}
			if (st->vel != v) {
				st->vel = (u8)v;
				gChanged = 1;
				char n[8]; mm_itoa(v, n);
				toast("VELOCITY ", n);
				valOvrShow("VELOCITY", n, TCOL[gTrk]);
			}
		} else if (!gTouchMoved && gTouchT >= 0.3f && gWin.holdStep < 0) {
			openStep(gTouchIdx);
			gWin.holdStep = gTouchIdx;
			toast("STEP SELECTED (D-PAD: NUDGE/ROLL)", 0);
		}
		return;
	}

	// 4D pad continuous pressure
	if (gTouchKind == 47) {   // a held 4D pad: XY, NOTE glide or ROLL speed / velocity
		padMove(gTouchIdx, x, y);
		return;
	}

	// Clip drag-copy tracks last Y
	if (gTouchKind == 72) {
		gTouchLastY = y;
		return;
	}

	// Scene A/B Crossfader horizontal drag
	if (gTouchKind == 76) {
		int tx = VP_X + 20, tw = VP_W - 40;
		float v = (float)(x - tx) / (float)tw;
		if (v < 0.f) v = 0.f;
		if (v > 1.f) v = 1.f;
		gSceneMorph = v;
		if (!gSceneOn && (gSong.sceneMask & 3)) gSceneOn = 1;
		{ char ov[16]; int k = mm_itoa((int)(v * 100.f + 0.5f), ov); ov[k++] = '%'; ov[k] = 0; valOvrShow("SCENE A<>B", ov, C_AMBER); }
		return;
	}

	// Mute hold -> global mute
	if (gTouchKind == 49 && !gTouchMoved && gTouchT >= 0.4f) {
		toggleGlobMute(gTouchIdx);
		gTouchKind = 0;
	}
}

static void cTouchUp(void) {
	gWin.ctrlAll = 0;
	switch (gTouchKind) {
	case 73:
		if (!gWin.clrHoldUsed) colorTap();
		break;
	case 74:
		if (!gWin.cornUsed) {
			if (gPlaying) { engTransport(2); toast("PAUSED", 0); }
			else if (gPaused) { engTransport(1); toast("RESUMED", 0); }
		}
		break;
	case 75:
		gPunchMask &= (u8)~(1u << (gTouchIdx & 7));
		break;
	case 40:
		browseOpen(gBrowseSel);
		break;
	case 41: {
		int b = gTouchIdx;
		if (b == 0 || b == 1) {
			if (gEdit >= 0) buttonPress(b + 1);
			else {
				static Step clip[NSTEP];
				static int has;
				Step* row = gSong.pat[gSong.curPat].s[gTrk];
				if (b == 0) { mm_cpy(clip, row, sizeof(clip)); has = 1; toast("TRACK COPIED", 0); }
				else if (has) { mm_cpy(row, clip, sizeof(clip)); gChanged = 1; toast("TRACK PASTED", 0); }
				else toast("COPY A TRACK FIRST", 0);
			}
		} else if (b == 2) {
			Step* row = gSong.pat[gSong.curPat].s[gTrk];
			for (int i = 0; i < NSTEP; i++) { row[i].on = 0; engLockClear(gSong.curPat, gTrk, i, -1); }
			gChanged = 1;
			toast("TRACK CLEARED (SEL+L: UNDO)", 0);
		} else if (b == 3) {
			mutateTrack(0.6f);
		} else if (b == 4) {
			histUndo(0);
		} else if (b == 5) {
			histUndo(1);
		} else if (b == 6) {
			gFill = 0;
		} else if (b == 7) {
			if (gTapN && gTime - gTapT[(gTapN - 1) & 3] > 2.f) gTapN = 0;
			gTapT[gTapN & 3] = gTime;
			gTapN++;
			if (gTapN >= 3) {
				int n = gTapN > 4 ? 4 : gTapN;
				float span = gTapT[(gTapN - 1) & 3] - gTapT[(gTapN - n) & 3];
				float bpm = 60.f * (float)(n - 1) / span;
				if (bpm >= 40.f && bpm <= 240.f) {
					engSetBpm((int)(bpm + 0.5f));
					gChanged = 1;
					char nb[8]; mm_itoa((int)(bpm + 0.5f), nb);
					toast("TAP ", nb);
				}
			} else {
				toast("TAP AGAIN", 0);
			}
		} else if (b == 8) {
			markTake();
			toast("MARKED", 0);
		} else if (b == 9) {
			markRevert();
		} else if (b == 10) {
			gWin.funcOpen = 0;
			menuOpen(MN_MAIN);
		} else if (b == 12) {   // INIT PAT: a blank pattern (every track's steps and locks); the sounds, lengths and mixer stay
			for (int t = 0; t < NTRK; t++) {
				Step* row = gSong.pat[gSong.curPat].s[t];
				for (int i = 0; i < NSTEP; i++) { mm_set(&row[i], 0, sizeof(Step)); row[i].vel = 100; row[i].ratchet = 1; row[i].chance = 100; }
				engLockClear(gSong.curPat, t, -1, -1);
			}
			closeStep();
			gChanged = 1;
			toast("BLANK PATTERN (SEL+L: UNDO)", 0);
		} else if (b == 11) {
			gWin.funcOpen = 0;
			gWin.padLatch = 0;
			gWin.snipLatch = 0;
			engPanic();
			toast("PANIC: ALL SOUND OFF", 0);
		}
		if (b != 6 && b != 7) gWin.funcOpen = 0;
		break;
	}
	case 46:
		if (gWin.holdStep >= 0) {
			gWin.holdStep = -1;
			if (!gWin.lHeld) closeStep();
		} else if (gVelDrag) {
			gVelDrag = 0;
		} else if (gWin.clrPaint && gTouchIdx < engClipLen(gSong.curPat, gTrk)) {   // COLOR PAINT: the tap flips the step's COLOR
			Step* s = &gSong.pat[gSong.curPat].s[gTrk][gTouchIdx];
			histBegin();
			s->gate ^= STEP_CLR;
			__sync_synchronize();
			gChanged = 1;
			toast(s->gate & STEP_CLR ? "STEP COLOR ON" : "STEP COLOR OFF", 0);
		} else if (gTouchIdx < engClipLen(gSong.curPat, gTrk)) {
			Step* s = &gSong.pat[gSong.curPat].s[gTrk][gTouchIdx];
			s->on = s->on ? STEP_OFF : STEP_TRIG;
			if (s->on) {
				if (!s->vel) s->vel = 100;
				if (!(s->ratchet & RATCH_CNT)) s->ratchet |= 1;
				if (!s->chance) s->chance = 100;
				if (!gPlaying) engAudition(gTrk, (float)s->vel / 127.f);
			}
			gChanged = 1;
		}
		break;
	case 47:
		gWin.padRoll = 0;
		if (!((gWin.padLatch >> gTouchIdx) & 1)) {
			gPress[gTouchIdx] = 0; gPressY[gTouchIdx] = 0; gPressXY[gTouchIdx] = 0; gBend[gTouchIdx] = 0;
			liveRelease(gTouchIdx);
		} else if (!gRpt) {
			gRptMask &= ~(1u << gTouchIdx);
		}
		break;
	case 71:   // FL HOLD mode clip release -> snap back to previous clip
		engClipRelease(gTouchIdx);
		break;
	case 72: {   // Clip tap (launch) or drag within column (copy clip A -> B)
		int srcT = gWin.clipDragT, srcP = gWin.clipDragP;
		int by = vpBodyY(), fw = VP_W / 9;
		int dstT = (gTouchX0 >= 0) ? srcT : srcT;
		int row = (gTouchLastY - (by + 39)) / 33;
		if (row < 0) row = 0;
		if (row > 3) row = 3;
		int dstP = (gWin.clipBank & 1) * 4 + row;
		(void)fw;
		if (gTouchMoved && dstP != srcP && srcT >= 0 && srcT < NTRK) {
			histBegin();
			engClipCopy(dstT, srcP, dstP);
			gChanged = 1;
			gWin.clipCurP = dstP;
			toast("CLIP COPIED", 0);
		} else if (srcT >= 0 && srcT < NTRK) {
			engClipLaunch(srcT, srcP);
		}
		gWin.clipDragT = -1;
		break;
	}
	case 49:
		togglePatMute(gTouchIdx);
		break;
	case 66:   // MASTER MUTE: a hold (0.4 s+) was momentary, so let go = back as it was
		if (gTouchT >= 0.4f) { gMasterMute = gMmPrev; toast("MASTER ", gMasterMute ? "MUTED" : "ON"); }
		break;
	case 50:
		if (!gWin.recTouchArm) toast("HOLD REC TO ARM", 0);
		gWin.recTouchArm = 0;
		gWin.recTouchT = 0;
		break;
	case 51: case 52: case 53: case 54:
		if (gWin.mPar >= 0) {
			if (gWin.mCnt > 0) {
				gSong.p[gWin.mTrk][gWin.mPar] = gWin.mBase;
				toast("MOTION LOCKED: ", PINFO[gWin.mPar].name);
			}
			gWin.mPar = -1;
			gWin.mCnt = 0;
			gWin.mFull = 0;
		}
		break;
	case 57:
		gXYTouch = 0;
		break;
	case 58: {
		const UiSlot* us = activeUiSlot(gTouchIdx);
		if (us) {
			Slot s = wMakeSlot(us, gTouchIdx);
			if (s.v) {
				int n = s.steps > 1 ? s.steps : 2, ck = chKind(&s);
				if (s.kind == 5 && s.idx == 2) n = gMidiPortN;
				int cur = pstep(*s.v, n);
				if (ck == 2) {
					pickOpenSlot(us, gTouchIdx, &s, n);   // many values: the picker
				} else if (ck == 1) {   // a few: the arrow half that was touched
					int i = gTouchIdx & 15;
					int cy = gCellR[i].h > 0 ? (gCellR[i].y + gCellR[i].h / 2 + 4) : (vpBodyY() + (i >= 4 ? vpBodyH() * 3 / 4 : vpBodyH() / 4));
					int up = gCellR[i].horiz ? gTouchX0 >= gCellR[i].x + gCellR[i].w / 2 : gTouchY0 < cy;
					int nxt = cur + (up ? 1 : -1); if (nxt < 0) nxt = 0; if (nxt > n - 1) nxt = n - 1;
					cSlotSet(&s, (float)nxt / (float)(n - 1));
					gWin.helpT = 2.5f;
				} else if (n == 2) {
					cSlotSet(&s, cur ? 0.f : 1.f);
					gWin.helpT = 2.5f;
				}
			}
		}
		break;
	}
	case 69:
		pickApply(gTouchIdx);
		break;
	case 59:
		cAction(gTouchIdx);
		break;
	case 61:
		songTouch(23, gTouchIdx, 0, gTouchX0);
		break;
	case 64:
		browseOpen(gTouchIdx);
		break;
	}
	gWin.dragSlot = -1;
	gTouchKind = 0;
}

// ---- Global Syrup-Aligned Hardware Dispatch (uiUpdate)
static int cockpitUpdate(const UiIn* in) {
	u32 d = in->down, h = in->held, u = in->up;
	float dt = in->dt;
	gHeldKeys = h;

	if (gBrowse) {
		if (d & K_DDOWN) gBrowseSel = (gBrowseSel + 1) % NBR;
		if (d & K_DUP) gBrowseSel = (gBrowseSel + NBR - 1) % NBR;
		if (d & K_A) browseOpen(gBrowseSel);
		if (d & (K_B | K_SELECT)) gBrowse = 0;
	} else if (gWin.pickOpen) {
		int cols, rows, pp;
		pickLayout(gWin.pickN, &cols, &rows, &pp);
		int pages = (gWin.pickN + pp - 1) / pp;
		if (d & K_DRIGHT) gWin.pickSel = (gWin.pickSel + 1) % gWin.pickN;
		if (d & K_DLEFT) gWin.pickSel = (gWin.pickSel + gWin.pickN - 1) % gWin.pickN;
		if (d & K_DDOWN) gWin.pickSel = (gWin.pickSel + cols) % gWin.pickN;
		if (d & K_DUP) gWin.pickSel = (gWin.pickSel + gWin.pickN - cols) % gWin.pickN;
		if (d & K_L) {
			gWin.pickPage = (gWin.pickPage + pages - 1) % pages;
			gWin.pickSel = gWin.pickPage * pp;
		}
		if (d & K_R) {
			gWin.pickPage = (gWin.pickPage + 1) % pages;
			gWin.pickSel = gWin.pickPage * pp;
		}
		gWin.pickPage = gWin.pickSel / pp;
		if (d & K_A) pickApply(gWin.pickSel);
		if (d & (K_B | K_START)) gWin.pickOpen = 0;
	} else {
		// ---- SELECT chords checked FIRST: Undo, Redo, Panic, Pattern, Audio Snip Loop
		if (d & K_SELECT) { gWin.selT = 0; gWin.selUsed = 0; }
		if (h & K_SELECT) {
			gWin.selT += dt;
			if (d & K_L) { gWin.selUsed = 1; histUndo(0); }
			if (d & K_R) { gWin.selUsed = 1; histUndo(1); }
			if (d & K_DDOWN) {
				gWin.selUsed = 1;
				gWin.padLatch = 0;
				gWin.snipLatch = 0;
				engPanic();
				toast("PANIC: ALL SOUND OFF", 0);
			}
			if (d & K_DUP) {
				gWin.selUsed = 1;
				int cur = gQueuedPat >= 0 ? gQueuedPat : gSong.curPat;
				int np = (cur + 1) % NPAT;
				engPatternQueue(np);
				gChanged = 1;
				char n[4]; mm_itoa(np + 1, n);
				toast(gPlaying ? "NEXT PATTERN: " : "PATTERN ", n);
			}
			if (d & K_X) {
				gWin.selUsed = 1;
				gSnipOn = 1;
				toast("SNIP LOOP ", SNIP_NAMES[gSnipDiv % NSNIP]);
			}
			if (d & K_Y) {
				gWin.selUsed = 1;
				gRec ^= 1;
				toast(gRec ? "REC ARMED" : "REC OFF", 0);
			}
			if (d & K_A) {   // button-only C (COLOR): toggles live COLOR, or step COLOR while editing a step
				gWin.selUsed = 1;
				colorTap();
			}
			if (d & K_B) {   // button-only Euclid rotate
				gWin.selUsed = 1;
				cAction(A_EUCR);
			}
			if (!(h & K_X) && (d & K_DLEFT)) {   // button-only Euclid -
				gWin.selUsed = 1;
				cAction(A_EUCM);
			}
			if (!(h & K_X) && (d & K_DRIGHT)) {   // button-only Euclid +
				gWin.selUsed = 1;
				cAction(A_EUCP);
			}
			if (gWin.selT > 0.6f && !gWin.selUsed && !in->touch) {
				gWin.selUsed = 1;
				if (gSong.slot) sessSave(gSong.slot);
				else menuOpen(MN_SAVE);
			}
		}
		if (u & K_X) {
			if (gSnipOn && !gWin.snipLatch) gSnipOn = 0;
		}
		if ((u & K_SELECT) && !gWin.selUsed) {
			cockReset();
			if (!gCock) {
				gCock = 1;
				toast("2D WINDOW", 0);
			} else {
				gBrowse = 1;
				gBrowseSel = 0;
			}
		}

		// ---- Global Play/Stop (X / ZR) — works from ANY cell (when SELECT is not held)
		if (!(h & K_SELECT) && (d & (K_X | K_ZR))) {
			transport();
		}

		// ---- Global Record (Y / ZL) — hold 0.35s to arm (safe guard), instant tap to disarm
		if (!(h & K_SELECT) && (d & (K_Y | K_ZL))) {
			gWin.yArmT = 0;
			gWin.yArmUsed = 0;
			if (gRec) {
				gRec = 0;
				gWin.yArmUsed = 1;
				toast("REC OFF", 0);
			}
		}
		if (!(h & K_SELECT) && (h & (K_Y | K_ZL)) && !gWin.yArmUsed) {
			gWin.yArmT += dt;
			if (gWin.yArmT >= 0.35f) {
				gWin.yArmUsed = 1;
				gRec = 1;
				toast("REC ARMED: HITS RECORD LIVE", 0);
			}
		}
		if (u & (K_Y | K_ZL)) {
			if (!gWin.yArmUsed && !gRec && !(h & K_SELECT)) toast("HOLD Y TO ARM REC (OR SEL+Y)", 0);
			gWin.yArmT = 0;
			gWin.yArmUsed = 0;
		}

		// ---- START: FUNC overlay (hold 0.5s: Project / Sessions menu)
		if (d & K_START) { gWin.startT = 0; gWin.startUsed = 0; }
		if (h & K_START) {
			gWin.startT += dt;
			if (gWin.startT >= 0.5f && !gWin.startUsed) {
				gWin.startUsed = 1;
				gWin.funcOpen = 0;
				menuOpen(MN_MAIN);
			}
		}
		if ((u & K_START) && !gWin.startUsed) {
			if (!gCock) {
				gCock = 1;
				cockReset();
			} else {
				gWin.funcOpen ^= 1;
			}
		}

		// ---- L / R: tap = slide horizontally across 5 columns; L hold = P-Lock modifier; R hold + D-Pad = jump rows
		if (!(h & K_SELECT)) {
			if (d & K_L) { gWin.lHeld = 1; gWin.lT = 0; gWin.lUsed = 0; }
			if (h & K_L) gWin.lT += dt;
			if (u & K_L) {
				gWin.lHeld = 0;
				if (!gWin.lUsed && gWin.lT < 0.28f && !(h & K_R)) {
					winJump(gWin.col - 1, gWin.row);
				}
				if (gEdit >= 0 && gWin.holdStep < 0 && !(gWin.row == WR_SEQ && gWin.col == 1)) closeStep();
			}
			if (d & K_R) { gWin.rHeld = 1; gWin.rT = 0; gWin.rUsed = 0; }
			if ((h & K_L) && (h & K_R)) { gWin.lUsed = 1; gWin.rUsed = 1; }   // L+R (CONTROL ALL): a combo, not a page flip
			if (h & K_R) gWin.rT += dt;
			if (u & K_R) {
				gWin.rHeld = 0;
				if (!gWin.rUsed && gWin.rT < 0.35f) {
					if (gWin.lHeld) { gWin.lUsed = 1; winJump(gWin.col - 1, gWin.row); }
					else winJump(gWin.col + 1, gWin.row);
				}
			}
		}

		// ---- A = Audition active track everywhere (B = back / release hold / close overlay)
		if (d & K_A) {
			if (gCock && gWin.row == WR_PRF && gWin.col == 3 && gWin.focusSlot >= 0 && gWin.focusSlot < NBR) {
				browseOpen(gWin.focusSlot);
			} else {
				liveHit(gTrk, 1.f, -1, 0);
			}
		}
		if (u & K_A) liveRelease(gTrk);

		if (d & K_B) {
			if (gWin.funcOpen) {
				gWin.funcOpen = 0;
			} else if (!gCock) {
				gCock = 1;
				cockReset();
			} else if (gWin.padLatch) {
				for (int t = 0; t < NTRK; t++) {
					if ((gWin.padLatch >> t) & 1) { gPress[t] = 0; gPressY[t] = 0; gPressXY[t] = 0; gBend[t] = 0; engNoteOff(t); }
				}
				gWin.padLatch = 0;
				toast("HOLD RELEASED", 0);
			} else if (gEdit >= 0 && !in->touch) {
				closeStep();
				gWin.holdStep = -1;
			}
		}

		// ---- D-Pad dispatch
		if ((h & K_SELECT) && (h & K_X)) {
			if (d & (K_DLEFT | K_DDOWN)) { gSnipDiv = gSnipDiv > 0 ? gSnipDiv - 1 : 0; toast("SNIP ", SNIP_NAMES[gSnipDiv]); }
			if (d & (K_DRIGHT | K_DUP)) { gSnipDiv = gSnipDiv < NSNIP - 1 ? gSnipDiv + 1 : NSNIP - 1; toast("SNIP ", SNIP_NAMES[gSnipDiv]); }
		} else if (gTouchKind == 47) {   // D-pad rolls on a held pad (stopped too: the engine free-runs them at the tempo)
			int dir = (h & K_DLEFT) ? 1 : (h & K_DDOWN) ? 2 : (h & K_DRIGHT) ? 3 : (h & K_DUP) ? 4 : 0;
			int t = gTouchIdx;
			if (dir) {
				static const float RG[5] = {0, 2.f, 1.f, 0.5f, 0.25f};
				static const char* RN[5] = {"", "1/8", "1/16", "1/32", "1/64"};
				int trip = gWin.lHeld ? 1 : 0;
				if (trip) gWin.lUsed = 1;
				int code = dir | (trip << 3);
				float g = RG[dir] * (trip ? (2.f / 3.f) : 1.f);
				gRptG16 = g;
				gRptVel[t] = gWin.padVel > 0.05f ? gWin.padVel : 0.85f;
				if (!(gRptMask & (1u << t))) { gRptFrom[t] = engPos16() + g * 0.25; gRptMask |= 1u << t; }
				if (gWin.padRoll != code) { gWin.padRoll = code; toast(trip ? "ROLL T: " : "ROLL ", RN[dir]); }
			} else if (gWin.padRoll) {
				gWin.padRoll = 0;
				if (!gRpt) gRptMask &= ~(1u << t);
			}
		} else if (gWin.rHeld && (d & (K_DUP | K_DDOWN))) {
			gWin.rUsed = 1;
			winJump(gWin.col, gWin.row + ((d & K_DDOWN) ? 1 : -1));
		} else if (gWin.holdStep >= 0 && gEdit == gWin.holdStep) {
			Step* st = editStep();
			if (st && (d & (K_DLEFT | K_DRIGHT))) {
				int n = st->nudge + ((d & K_DRIGHT) ? 8 : -8);
				st->nudge = (s8)(n < -60 ? -60 : n > 60 ? 60 : n);
				stepToVals();
				gChanged = 1;
			}
			if (st && (d & (K_DUP | K_DDOWN))) {
				int r = (st->ratchet & RATCH_CNT) + ((d & K_DUP) ? 1 : -1);
				st->ratchet = (u8)((st->ratchet & 0xF0) | (r < 1 ? 1 : r > 8 ? 8 : r));
				stepToVals();
				gChanged = 1;
				char n[4]; mm_itoa(st->ratchet & RATCH_CNT, n);
				toast("ROLL ", n);
			}
		} else if (gCock && !(h & K_SELECT)) {
			if (d & (K_DLEFT | K_DRIGHT)) {
				const UiSection* sc = curSec();
				if (sc->nSub > 1) {
					int sp = gWin.subPage[gWin.row][gWin.col];
					gWin.subPage[gWin.row][gWin.col] = (sp + ((d & K_DRIGHT) ? 1 : sc->nSub - 1)) % sc->nSub;
					gWin.focusSlot = -1;
				} else {
					winJump(gWin.col + ((d & K_DRIGHT) ? 1 : -1), gWin.row);
				}
			}
			if (d & K_DUP) selectTrack(gTrk - 1);
			if (d & K_DDOWN) selectTrack(gTrk + 1);
		} else if (!gCock && !(h & K_SELECT)) {
			if (d & K_DUP) selectTrack(gTrk - 1);
			if (d & K_DDOWN) selectTrack(gTrk + 1);
		}
	}

	// ---- Snappy 3-frame camera easing (low CPU, crisp minimap highlight slide)
	{
		float k = dt * 24.f;
		if (k > 1.f) k = 1.f;
		gWin.camX += ((float)gWin.col - gWin.camX) * k;
		gWin.camY += ((float)gWin.row - gWin.camY) * k;
		float ex = (float)gWin.col - gWin.camX;
		float ey = (float)gWin.row - gWin.camY;
		if (ex > -0.02f && ex < 0.02f) gWin.camX = (float)gWin.col;
		if (ey > -0.02f && ey < 0.02f) gWin.camY = (float)gWin.row;
	}

	// ---- Circle Pad: VariSpeed (X) + Master Filter (Y); L held + focused slot: fine-tune
	{
		float cx = in->cx, cy = in->cy;
		if (cx * cx + cy * cy < 0.02f) { cx = 0; cy = 0; }
		if (gWin.lHeld && gWin.focusSlot >= 0 && (cy != 0 || cx != 0)) {
			const UiSlot* us = activeUiSlot(gWin.focusSlot);
			if (us) {
				Slot s = wMakeSlot(us, gWin.focusSlot);
				if (s.v) {
					float nv = *s.v + cy * dt * 0.15f;
					cSlotSet(&s, s.steps > 1 ? quant(nv, s.steps) : nv);
					gWin.lUsed = 1;
					gWin.helpT = 2.5f;
				}
			}
			gVari = 1.f;
			gPerfFilt = 0;
		} else {
			static int pushed;
			if (cx != 0 || pushed) gVari = cx >= 0 ? 1.f + cx : 1.f + cx * 0.5f;
			pushed = (cx != 0);
			if (cy != 0 || gTiltMode != 2) gPerfFilt = cy;
		}
	}

	if (gXYTouch) {
		gXYx = gXYtx;
		gXYy = gXYty;
	} else if (gTiltMode != 3) {
		gXYx = 0;
		gXYy = 0;
	}

	// ---- C-stick: X sweeps Scene A/B morph when active; Y adjusts focused slot
	if (gSceneOn && (in->sx > 0.20f || in->sx < -0.20f)) {
		float nv = gSceneMorph + in->sx * dt * 1.4f;
		if (nv < 0.f) nv = 0.f;
		if (nv > 1.f) nv = 1.f;
		gSceneMorph = nv;
		{ char ov[16]; int k = mm_itoa((int)(nv * 100.f + 0.5f), ov); ov[k++] = '%'; ov[k] = 0; valOvrShow("SCENE A<>B", ov, C_AMBER); }
	}
	if (gWin.focusSlot >= 0 && gCock && (in->sy > 0.25f || in->sy < -0.25f)) {
		const UiSlot* us = activeUiSlot(gWin.focusSlot);
		if (us) {
			Slot s = wMakeSlot(us, gWin.focusSlot);
			if (s.v) {
				float nv = *s.v + in->sy * dt * ((s.steps > 1 && s.steps < 40) ? 1.5f : 0.6f);
				cSlotSet(&s, s.steps > 1 ? quant(nv, s.steps) : nv);
				gWin.helpT = 2.5f;
			}
		}
	}
	if (gTouchKind == 75 && gRec && gPlaying) {
		int plen = engPunchLen();
		int ps = (int)(((long)engPos16()) % plen);
		if (ps >= 0 && ps < NSTEP) {
			gSong.punchLane[gSong.curPat % NPAT][ps] |= (u8)(1u << (gTouchIdx & 7));
			gChanged = 1;
		}
	}
	if (gWin.helpT > 0) gWin.helpT -= dt;
	gDblClk += dt;
	if (gTouchKind == 47 && gRec && gPlaying && gTouchIdx >= 0 && gTouchIdx < NTRK) padRecord(gTouchIdx);

	// ---- Touch dispatch
	static int was;
	if (gCock || gBrowse) {
		if (in->touch && !was) cTouchDown(in->tx, in->ty);
		else if (in->touch && was) cTouchHeld(in->tx, in->ty, dt);
		else if (!in->touch && was) cTouchUp();
	} else {
		if (in->touch && !was) touchDown(in->tx, in->ty);
		else if (in->touch && was) touchHeld(in->tx, in->ty, dt);
		else if (!in->touch && was) touchUp();
	}
	was = in->touch;
	if (gEdit >= 0) stepToVals();
	return 0;
}

// ---------------------------------------------------------------- Top Screen: Context Telemetry + 4x5 Compass Minimap
static void drawWave25(int x, int y, int w, int h, int tab, float pos, u32 c) {
	int fp = (int)(pos * (TFR - 1) + 0.5f);
	int yMin = y + 3, yMax = y + h - 3;
	for (int f = TFR - 1; f >= 0; f--) {
		int ox = x + f * 2, oy = y + h - 18 - f * 2, ww = w - 34;
		if (ww < 16) ww = 16;
		u32 fc = (f == fp) ? c : mix(C_BG, c, 0.16f + 0.02f * (float)(TFR - f));
		int py = -1;
		for (int i = 0; i < ww; i += (f == fp ? 1 : 2)) {
			int k = i * TLEN / ww;
			int yy = oy - (int)(gTables[tab][f][k] * (float)(h / 4));
			if (yy < yMin) yy = yMin;
			if (yy > yMax) yy = yMax;
			if (py >= 0 && f == fp) lineV(ox + i, py, yy, fc);
			else pset(ox + i, yy, fc);
			py = yy;
		}
	}
	int tw = textW(TABLE_SHORT[tab]) + 4;
	rect(x, y + h - 11, tw, 10, C_BTN);
	text7(x + 2, y + h - 10, TABLE_SHORT[tab], c);
}

static void drawDiagram(int x, int y, int w, int h, const char* d, float lvl) {
	int bx = x + 3, by = y + h / 2 - 12;
	char tok[20];
	int tn = -1, prevEnd = -1, sep = 0;
	u32 bc = mix(C_LINE, C_AMBER, 0.35f + lvl * 0.65f);
	for (const char* p = d; ; p++) {
		if (*p == '[') { tn = 0; continue; }
		if (*p == ']') {
			if (tn < 0) tn = 0;
			tok[tn] = 0;
			int bw = textW(tok) + 6;
			if (bx + bw > x + w - 2) { bx = x + 3; by += 20; prevEnd = -1; }
			if (prevEnd >= 0) {
				lineTo(prevEnd, by + 7, bx - 1, by + 7, sep == '+' ? C_DIM : bc);
				if (sep == '>') { pset(bx - 2, by + 6, bc); pset(bx - 2, by + 8, bc); }
				else text7(bx - 8, by + 3, sep == '+' ? "+" : sep == '*' ? "*" : "", C_DIM);
			}
			srect(bx, by, bw, 15, C_BTN);
			rframe(bx, by, bw, 15, bc);
			text7(bx + 3, by + 4, tok, C_TEXT);
			prevEnd = bx + bw;
			bx += bw + 10;
			sep = 0;
			tn = -1;
			continue;
		}
		if (!*p) break;
		if (tn >= 0 && tn < 18) { tok[tn++] = *p; continue; }
		if (*p == '>' || *p == '+' || *p == '*') sep = *p;
	}
}

static void drawMinimap(int x, int y, int w, int h) {   // Ulm page map in recessed Braun smoked-acrylic window
	rect(x, y, w, h, 0x151412);
	recessedFrame(x, y, w, h);
	int pad = 3, lw = 24;
	int cw = (w - pad * 2 - lw) / WCOLS;   // 26 px per cell
	int ch = 14;                            // 4 x 14 = 56 px, status sits cleanly above centered value overlay
	for (int r = 0; r < WROWS; r++) {
		int ry = y + pad + r * ch;
		textFitC(x + pad + lw / 2 - 1, ry + 3, lw - 2, WR_N[r], r == gWin.row ? C_WHITE : C_DIM);
		for (int c = 0; c < WCOLS; c++) {
			int cx = x + pad + lw + c * cw, cy = ry;
			int on = (r == gWin.row && c == gWin.col);
			srect(cx + 1, cy + 1, cw - 2, ch - 2, on ? C_AMBER : C_MAPOFF);
			textFitC(cx + cw / 2, cy + 3, cw - 2, WGRID[r][c].mini, on ? C_DARK : C_DIM);
		}
	}
	// bottom status lines inside map panel: "SND>FLT 1/2" + "01 KICK" in track colour
	{
		const UiSection* sc = curSec();
		int sy = y + pad + WROWS * ch + 3;
		char loc[24];
		mm_str(loc, 24, WR_N[gWin.row], ">", sc->id);
		if (sc->nSub > 1) {
			int sp = gWin.subPage[gWin.row][gWin.col] % sc->nSub;
			char pg[6] = {' ', (char)('1' + sp), '/', (char)('0' + sc->nSub), 0};
			int k = slen(loc);
			mm_str(loc + k, 24 - k, pg, 0, 0);
		}
		text7N(x + 4, sy, loc, 14, C_WHITE);
		char tn[14], nb[4];
		nb[0] = '0'; nb[1] = (char)('1' + gTrk); nb[2] = ' '; nb[3] = 0;
		mm_str(tn, 14, nb, gSong.name[gTrk], 0);
		int tw = textFitW(tn, 62);
		textFitC(x + w - 4 - tw / 2, sy, 62, tn, TCOL[gTrk]);
	}
}

static void drawContext(int x, int y, int w, int h) {
	// Split top-mid band (400 x 84): Left 232px smoked-acrylic Braun instrument display + Right 162px 4x5 Ulm page map
	int lw = w - 166;
	rect(x, y, lw, h, 0x151412);
	recessedFrame(x, y, lw, h);
	drawMinimap(x + lw + 4, y, w - lw - 4, h);

	const float* P = gSong.p[gTrk];
	u32 tc = TCOL[gTrk];
	int r = gWin.row, c = gWin.col;

	if (r == WR_SEQ && c == 4 && gWin.subPage[r][c] == 0) {   // CLIPS: Full 8x8 Macro Clip Matrix + global launch countdown bar
		int bank = gWin.clipBank & 1;
		int pulse = ((int)(gTime * 6.f)) & 1;
		text7(x + 5, y + 3, "CLIPS", C_AMBER);
		{
			char st[20];
			mm_str(st, 20, CLQ_NAMES[gClipQuant % NCLQ], " ", CLM_NAMES[gClipTrig % NCLM]);
			text7(x + 40, y + 3, st, C_DIM);
		}
		// Global quantize countdown progress bar (top-right of context window)
		{
			int bx = x + lw - 68, bw = 62;
			rect(bx, y + 5, bw, 4, C_ROWSH);
			float qph = engClipQuantPhase();
			int qw = (int)(qph * (float)bw);
			if (qw > 0) rect(bx, y + 5, qw, 4, C_AMBER);
		}
		// 8x8 Macro Clip Overview Matrix (all 8 scenes x 8 tracks)
		int mx0 = x + 22, my0 = y + 14;
		int cw = (lw - 28) / NTRK;   // ~25 px per track
		int ch = 8;                  // 8 x 8 = 64 px (fits cleanly in 84 px!)
		// Active 4-scene bank bracket on the left
		rect(x + 2, my0 + bank * 4 * ch, 2, 4 * ch - 1, C_AMBER);
		for (int p = 0; p < NPAT; p++) {
			int ry = my0 + p * ch;
			char pl[3] = {'S', (char)('1' + p), 0};
			text7(x + 6, ry, pl, (p / 4 == bank) ? C_TEXT : C_DIM);
			for (int t = 0; t < NTRK; t++) {
				int cx = mx0 + t * cw;
				int has = engClipHasHits(p, t);
				int act = (engActivePat(t) == p) && (gPlaying || gClipMode);
				int qd = (gClipMode && gClipQueue[t] == p);
				u32 tc = TCOL[t];
				u32 fc = qd ? (pulse ? C_AMBER : C_WHITE) : act ? tc : has ? mix(0x151412, tc, 0.34f) : 0x1E1D1B;
				rect(cx, ry + 1, cw - 2, ch - 2, fc);
				if (act && gPlaying) {
					int pw = (int)(engClipProgress(t) * (float)(cw - 2));
					if (pw > 0) rect(cx, ry + ch - 2, pw, 1, C_WHITE);
				}
			}
		}
		return;
	}
	if (r == WR_SND && c == 0) {   // STRUC: compact pulsing signal flow diagram
		int s = pstep(P[P_STRUCT], NSTRUCT);
		char l[36], n[4]; mm_itoa(s, n);
		if (s) {
			mm_str(l, 36, s < 10 ? "STR-0" : "STR-", n, " ");
			int k = slen(l);
			mm_str(l + k, 36 - k, engStructName(s), 0, 0);
		} else {
			mm_str(l, 36, "CLASSIC LAYERS", 0, 0);
		}
		text7N(x + 4, y + 3, l, 31, tc);
		drawDiagram(x + 2, y + 14, lw - 4, h - 16, s ? engStructDiagram(s) : "[WT] + [BODY] + [NSE] > [FLT]", gLvl[gTrk]);
		return;
	}
	if (r == WR_SND && c == 1) {   // OSC: dual 2.5D wavetables
		drawWave25(x + 3, y + 2, lw / 2 - 5, h - 4, pstep(P[P_TABLE], NTAB), P[P_POS], C_CYAN);
		drawWave25(x + lw / 2 + 2, y + 2, lw / 2 - 5, h - 4, pstep(P[P_O2TAB], NTAB), P[P_O2POS], C_AMBER);
		text7(x + lw / 2 - 18, y + 3, "O1", C_CYAN);
		text7(x + lw - 18, y + 3, "O2", C_AMBER);
		return;
	}
	if (r == WR_SND && c == 4) {   // AMP: live ADR curve + track levels
		int gw = lw - 76;
		float at = uAtk(P[P_AATK]), dc = 0.005f * mm_exp2(P[P_ADEC] * 10.f), rl = 0.03f * mm_exp2(P[P_AREL] * 7.4f);
		float tot = at + dc * 0.6f + rl * 0.5f;
		int ax = x + 4 + (int)(at / tot * (float)gw);
		lineTo(x + 4, y + h - 4, ax, y + 6, tc);
		int py = y + 6, dx = (int)(dc * 0.6f / tot * (float)gw);
		for (int i = 1; i <= dx; i++) {
			float u = (float)i / (float)(dx > 0 ? dx : 1);
			float e = mm_exp2(-u * 6.f), r2 = usqrt(e), cv = P[P_ACURV] * 2.f;
			float sh = cv <= 1.f ? e + (r2 - e) * cv : r2 + (usqrt(r2) - r2) * (cv - 1.f);
			int yy = y + h - 4 - (int)(sh * (float)(h - 10));
			lineV(ax + i, py, yy, tc);
			py = yy;
		}
		lineTo(ax + dx, py, x + 4 + gw, y + h - 4, C_DIM);
		text7(x + 5, y + 3, "AMP ADR", C_DIM);
		for (int t = 0; t < NTRK; t++) {
			int mx = x + lw - 68 + t * 8;
			int mh = (int)(gLvl[t] * (float)(h - 8));
			rect(mx, y + 4, 6, h - 8, C_ROWSH);
			rect(mx, y + h - 4 - mh, 6, mh, engSilent(t) ? C_DIM : meterCol(gLvl[t], TCOL[t]));
		}
		return;
	}
	if (r == WR_FXM && c <= 1) {   // M-ENV / V-PRS: 6-lane live modulation bars
		static const int SL[6][2] = {{P_V1D, P_V1A}, {P_V2D, P_V2A}, {P_P1D, P_P1A}, {P_P2D, P_P2A}, {P_MDEST, P_MAMT}, {P_MDEST2, P_MAMT2}};
		static const char* SN[6] = {"V1", "V2", "P1", "P2", "M1", "M2"};
		for (int k = 0; k < 6; k++) {
			int yy = y + 3 + k * 13;
			char tn[12]; gFmtTrk = gTrk; engFmtParam(SL[k][0], P[SL[k][0]], tn, 12);
			int on = k == 4 ? 1 : k == 5 ? pstep(P[SL[k][0]], NMDEST + 1) != 0 : pstep(P[SL[k][0]], NMT) != 0;
			float a = (P[SL[k][1]] - 0.5f) * 2.f;
			text7(x + 4, yy, SN[k], on ? C_TEXT : C_DIM);
			text7N(x + 22, yy, on ? tn : "OFF", 9, on ? tc : C_DIM);
			int bx = x + 92, bw = lw - 98, mid = bx + bw / 2;
			rect(bx, yy + 3, bw, 2, C_ROWSH);
			rect(mid, yy, 1, 8, C_DIM);
			if (on) {
				int len = (int)(a * (float)(bw / 2));
				if (len > 0) rect(mid, yy + 2, len, 4, tc);
				else rect(mid + len, yy + 2, -len, 4, tc);
				if (k == 2 || k == 3) {
					int pl = (int)(a * gPress[gTrk] * (float)(bw / 2));
					if (pl > 0) rect(mid, yy + 2, pl, 4, C_WHITE);
					else rect(mid + pl, yy + 2, -pl, 4, C_WHITE);
				}
			}
		}
		return;
	}
	if (r == WR_FXM && c >= 2) {   // INSFX / MSTR / COLOR: compact EFX routing + SC/IN meters + SNIP badge
		char a[10], b[10], s1[16], s2[16];
		engFmtFx(FX_E1T, gSong.fx[FX_E1T], a);
		engFmtFx(FX_E2T, gSong.fx[FX_E2T], b);
		mm_str(s1, 16, "I1:", a, 0);
		mm_str(s2, 16, "I2:", b, 0);
		int rt = gSong.opt[OPT_EFXRT] % NEFXRT;
		u32 bc = mix(C_LINE, C_AMBER, 0.35f + gLvlL * 0.65f);
		srect(x + 5, y + 6, 86, 17, C_BTN); rframe(x + 5, y + 6, 86, 17, pstep(gSong.fx[FX_E1T], NEFX) ? bc : C_BTNE);
		textFitC(x + 48, y + 11, 80, s1, C_TEXT);
		srect(x + 5, y + 27, 86, 17, C_BTN); rframe(x + 5, y + 27, 86, 17, pstep(gSong.fx[FX_E2T], NEFX) ? bc : C_BTNE);
		textFitC(x + 48, y + 32, 80, s2, C_TEXT);
		lineTo(x + 91, y + 14, x + 104, y + 24, bc);
		lineTo(x + 91, y + 35, x + 104, y + 24, bc);
		srect(x + 105, y + 16, 76, 17, C_BTN); rframe(x + 105, y + 16, 76, 17, bc);
		text7C(x + 143, y + 21, "REV/MFX", C_TEXT);
		{
			char rb[14]; mm_str(rb, 14, "RT:", EFXRT_NAMES[rt], 0);
			srect(x + 5, y + 54, 72, 16, C_BTN); rframe(x + 5, y + 54, 72, 16, C_AMBER);
			text7C(x + 41, y + 58, rb, C_AMBER);
		}
		if (gSnipOn) {
			char sb[16]; mm_str(sb, 16, "SNIP ", SNIP_NAMES[gSnipDiv % NSNIP], 0);
			srect(x + 82, y + 54, 96, 16, C_CYAN); rframe(x + 82, y + 54, 96, 16, C_WHITE);
			text7C(x + 130, y + 58, sb, C_DARK);
		}
		int mx = x + lw - 34, mh = h - 18;
		float gr = 1.f - gScGR;
		rect(mx, y + 4, 10, mh, C_ROWSH);
		rect(mx, y + 4, 10, (int)(gr * (float)mh), C_REC);
		text7C(mx + 5, y + h - 11, "SC", C_DIM);
		int ix = x + lw - 18, ih = (int)(gInMeter * (float)mh);
		rect(ix, y + 4, 10, mh, C_ROWSH);
		rect(ix, y + 4 + mh - ih, 10, ih, C_CYAN);
		text7C(ix + 5, y + h - 11, "IN", C_DIM);
		return;
	}

	// Default (FLT, LAYR, SEQ, PRF): Live master waveform + active filter response overlay!
	{
		rect(x + 2, y + h / 2, lw - 4, 1, C_ROWSH);
		// live scope waveform in track color
		int wp = gScopeW, py = -1;
		for (int i = 0; i < lw - 4; i++) {
			float v = gScope[(wp - (lw - 4) + i) & 255];
			int yy = y + h / 2 - (int)(v * (float)(h / 2 - 6));
			if (yy < y + 2) yy = y + 2;
			if (yy > y + h - 3) yy = y + h - 3;
			if (py >= 0) lineV(x + 2 + i, py, yy, mix(C_BG, tc, 0.85f));
			py = yy;
		}
		// filter response curve overlay when filter is active
		int ty = pstep(P[P_FTYPE], NFTYPE);
		if (ty) {
			float fc = 20.f * mm_exp2(P[P_FCUT] * 9.966f);
			int fpy = -1;
			for (int i = 0; i < lw - 4; i++) {
				float f = 20.f * mm_exp2((float)i / (float)(lw - 4) * 9.966f);
				float m = fltMag(ty, f, fc, P[P_FRES], P[P_FGAIN]);
				float db = m > 1e-4f ? 6.0206f * mm_log2(m) : -80.f;
				int yy = y + h / 2 - (int)(db * (float)h / 64.f);
				if (yy < y + 2) yy = y + 2;
				if (yy > y + h - 3) yy = y + h - 3;
				if (fpy >= 0) lineV(x + 2 + i, fpy, yy, C_AMBER);
				fpy = yy;
			}
			text7(x + 4, y + 3, FTYPE_NAMES[ty], C_AMBER);
		} else {
			text7(x + 4, y + 3, "SCOPE", C_DIM);
		}
		if (gSnipOn) {
			char sb[16]; mm_str(sb, 16, "SNIP ", SNIP_NAMES[gSnipDiv % NSNIP], 0);
			rrect(x + lw - 86, y + 3, 82, 13, C_CYAN);
			text7C(x + lw - 45, y + 6, sb, C_DARK);
		}
	}
}

static void stepInspect(char* l, int n) {
	const Step* st = &gSong.pat[gSong.curPat].s[gTrk][gEdit];
	char a[8], b[8], c[8], d[8];
	mm_itoa(gEdit + 1, a);
	mm_itoa(st->vel, b);
	mm_itoa((st->ratchet & RATCH_CNT) ? (st->ratchet & RATCH_CNT) : 1, c);
	mm_itoa(st->chance > 100 ? 100 : st->chance ? st->chance : 100, d);
	char t[64];
	mm_str(t, 64, "ST ", a, " VEL ");
	int k = slen(t);
	mm_str(t + k, 64 - k, b, " x", c);
	k = slen(t);
	mm_str(t + k, 64 - k, " ", d, "%");
	mm_str(l, n, t, 0, 0);
}

static int cockFooter(int fy) {
	if (!gCock) return 0;
	int hasToast = gToastT > 0;
	char l[64];
	if (gWin.lHeld) {
		mm_str(l, 64, gEdit >= 0 ? "P-LOCK: ADJUST CONTROL (HOLD = UNLOCK)" : "P-LOCK: TAP STEP, L+4D=HOLD, L+M=GLOB", 0, 0);
		if (!hasToast) text7N(5, fy + 2, l, 44, 0xFF2A85);
	} else if (gWin.focusSlot >= 0 && gWin.helpT > 0) {
		const UiSlot* us = activeUiSlot(gWin.focusSlot);
		if (us && us->dom != DOM_NONE) {
			Slot s = wMakeSlot(us, gWin.focusSlot);
			char v[16]; cFmt(&s, v);
			mm_str(l, 64, s.name, " ", v);
			if (!hasToast) text7N(5, fy + 2, l, 44, C_AMBER);
			text7N(5, fy + 12, s.help, 44, C_DIM);
			return 1;
		}
	} else if (gEdit >= 0) {
		stepInspect(l, 64);
		if (!hasToast) text7N(5, fy + 2, l, 44, C_WHITE);
	} else {
		const UiSub* sub = curSub();
		mm_str(l, 64, WR_N[gWin.row], " > ", curSec()->id);
		int k = slen(l);
		mm_str(l + k, 64 - k, ": ", sub->full, 0);
		if (!hasToast) text7N(5, fy + 2, l, 44, C_AMBER);
	}
	int px = 5;
	const char* K[4]; const char* T[4]; u32 C[4]; int n = 0;
	#define PL(k, t, c) do { K[n] = k; T[n] = t; C[n] = c; n++; } while (0)
	if (gRec && gPlaying) {
		PL("X", "STOP", C_GREEN); PL("Y", "REC", C_REC); PL("DRAG", "MOTION", C_REC); PL("B", "+CLR", C_AMBER);
	} else if (gWin.row == WR_PRF && gWin.col == 1) {
		PL("A", "HIT", C_GREEN); PL("D-PAD", "ROLL", C_CYAN); PL("L", "HOLD", C_CYAN); PL("X", "PLAY", C_AMBER);
	} else {
		PL("X", "PLAY", C_GREEN); PL("Y", "REC", C_REC); PL("L/R", "SLIDE", C_AMBER); PL("ST", "FUNC", C_CYAN);
	}
	#undef PL
	for (int i = 0; i < n; i++) {
		int w = drawPillW(K[i], T[i]);
		if (px + w > 322) break;
		pill(px, fy + 11, K[i], T[i], C[i]);
		px += w;
	}
	return 1;
}
