// Molasses: wavetable + synthesis drum machine. The engine is plain C with no libc, shared by the 3DS build,
// the web build and the host tests. One shared clock; every hit is placed on its exact sample.
#ifndef MOLASSES_ENGINE_H
#define MOLASSES_ENGINE_H

#include <stdint.h>   // compiler-provided (no libc needed)
typedef uint8_t u8;
typedef int8_t s8;
typedef uint32_t u32;

#define NTRK 8        // tracks (one drum voice each)
#define NSTEP 128     // steps per track per pattern (CyDrums: 1..128)
#define NSTEP7 32     // a MOL7 song and older had 32
#define NPAT 8        // patterns
#define NTAB 68       // wavetables: 8 categories of 8 (CyDrums has 64 waves), then 4 USER ones (sampled, or .wav files)
#define NTAB9 64      // a MOL9 song had no USER tables
#define NUTAB 4
#define NTAB8 8       // a MOL8 song and older had the first 8
#define TFR 16        // frames per table
#define TLEN 256      // samples per frame

// per-track sound parameters, all stored 0..1. Five rows of eight = the TONE, SHAPE and DRUM pages.
enum {
	// TONE, row 1: the wavetable oscillator
	P_TABLE, P_POS, P_SCAN, P_STIME, P_FM, P_WAVE, P_WOCT, P_WDEC,
	// TONE, row 2: the synth body (pitch drop, shape) and the shared amp
	P_TUNE, P_DROP, P_PTIME, P_SHAPE, P_BODY, P_DECAY, P_CLICK, P_DRIVE,
	// SHAPE, row 1: noise and filter
	P_NOISE, P_NDEC, P_COLOR, P_RES, P_NMODE, P_BURST, P_FILTER, P_CRUSH,
	// SHAPE, row 2: out
	P_LEVEL, P_PAN, P_SEND, P_CHOKE, P_VEL, P_LEN, P_RATE, P_XY,
	// DRUM: Syrup's drum engine as a layer (its kits' circuits, played live), with Syrup's SOUND editor knobs
	P_SYR, P_SKIT, P_SSND, P_PENV, P_PDEC, P_SDEC, P_STONE, P_SDRV,
	// 303: Syrup's SQUELCH (and a 303's saw / square) through Syrup's acid / dirty filter, as an instrument layer
	P_BASS, P_BWAVE, P_BCUT, P_BRES, P_BENV, P_BDEC, P_BACC, P_GLIDE,
	// SEQ: how the track's sequence plays (CyDrums' sequence settings)
	P_DIR, P_RNDSTP, P_TSWING, P_DICE, P_GATE, P_SEQ5, P_SEQ6, P_SEQ7,
	P_SEQ8, P_SEQ9, P_SEQ10, P_SEQ11, P_SEQ12, P_SEQ13, P_SEQ14, P_SEQ15,   // (the SEQ page's empty second row)
	// OSC 2 (CyDrums' second wavetable oscillator) and the scan modes
	P_O2, P_O2TAB, P_O2POS, P_O2SEMI, P_O2FINE, P_O2SCAN, P_O2STIME, P_O2SMODE,
	P_O1SMODE, P_O2DEC, P_O2FM, P_NTYPE, P_TICK, P_TTONE, P_TDEC, P_OSC7,
	// FILTER (OFF LPF HPF BPF LSF HSF PEQ) with its envelope, and the MOD envelope
	P_FTYPE, P_FCUT, P_FRES, P_FGAIN, P_FENV, P_FATK, P_FDEC, P_FKEY,
	P_MDEST, P_MAMT, P_MATK, P_MDEC, P_MLOOP, P_FLT5, P_FLT6, P_FLT7,
	// SND: the Sound Structure (a routing algorithm, CyDrums-style) and its 8 macros (their names follow the structure)
	P_STRUCT, P_LEGATO, P_SGLIDE, P_SN3, P_SN4, P_SN5, P_SN6, P_SN7,
	P_M1, P_M2, P_M3, P_M4, P_M5, P_M6, P_M7, P_M8,
	// AMP: the structure's ADR envelope, its curve, a clipper after it; MOD: velocity and pressure, two targets each
	P_AATK, P_ADEC, P_AREL, P_ACURV, P_ACLIP, P_AM5, P_AM6, P_AM7,
	P_V1D, P_V1A, P_V2D, P_V2A, P_P1D, P_P1A, P_P2D, P_P2A,
	NP
};
#define P_DRIFT P_SEQ5   // SEQ: feel drift (timing wanders a little, hit by hit)
#define P_QTIZE P_SEQ6   // SEQ: non-destructive quantize 0..100% (scales recorded nudge live)
#define P_TRANSP P_SEQ7  // SEQ: track transpose -24..+24 semitones (0.5 = 0 st)
#define P_TRINIT P_SEQ10 // sentinel (1.0 once P_TRANSP is initialized; 0 in older saves = 0 st)
#define P_SCDUCK P_SEQ11 // AMP/SC: per-track sidechain ducking receive 0..1 (1.0 = full duck, 0 = immune)
#define P_PATVOL P_SEQ12 // SONG: per-pattern volume (stored in gSong.p[pat][P_PATVOL], 0.75 = 100%, 0..133%)
#define P_CLR P_SN6     // COLOR (DrumBrute-style): the track's live tone accent, 0 / 1 (+0.35 WT position, +0.65 drive)
#define STEP_CLR 0x80    // Step.gate bit 7: this step flips COLOR (played COLOR = live ^ step); the gate itself is gate & STEP_GATE
#define STEP_GATE 0x7F
#define P_MNOTE  P_SEQ13 // MIDI: custom per-track MIDI note (0 = AUTO GM/C1, 1..128 = note 0..127)
#define P_CHAOS  P_SEQ14 // SEQ/FEEL: live generative density/chaos (0 = off, adds ghost hits & variation)
#define P_EXINIT P_SEQ15 // sentinel (1.0 once P_SCDUCK / P_PATVOL are initialized; 0 in older saves = defaults)
#define P_TTYPE P_OSC7   // OSC: tick shape (SINE, PULSE, H.SAW, BURST, CLICK)
#define P_MDEL P_FLT5    // MOD: mod envelope delay before attack (0 = off, up to 2 s)
#define P_MDEST2 P_FLT6  // MOD: mod envelope 2nd target (0 = OFF, 1..NMDEST = live targets)
#define P_MAMT2 P_FLT7   // MOD: mod envelope 2nd target amount (bipolar, 0.5 = 0)
#define P_VTHRS P_AM5    // MOD: velocity threshold (0 = off; mod only fires above cutoff)
#define P_ASPD P_AM6     // MOD: aftertouch slew (0 = instant, up to 1.2 s smoothing)
#define P_WTFREE P_AM7   // OSC: wavetable scan retrigger (0 = RETR per hit, 1 = FREE running)
#define NTTYPE 10        // tick shapes: SINE PULSE H.SAW BURST CLICK SNAP METAL WOOD ZAP CRACK
#define NP9 96   // a MOL9 song: twelve rows
#define NSTRUCT 31  // OFF (the classic layers), STR-01 .. 22 (Matt's spec), 8 extras
#define NLT 26      // live targets (the mod envelope's, and pressure's while a note sounds)
#define NMT 66      // every mod target (OFF, the live ones, then the ones set when a hit starts)
#define NP8 56   // a MOL8 song: seven rows
#define NSMODE 16   // scan modes
#define NFTYPE 8    // OFF LPF HPF BPF LSF HSF PEQ NOTCH
#define NFTYPE9 7
#define NNTYPE 6    // WHITE PINK BROWN PURPLE RES CLK8 (MOLB; a MOLA song had 5)
#define NNTYPE_A 5
#define NMDEST NLT   // the mod envelope's destinations (a MOL9 song had 10)
#define NMDEST9 10
#define NP7 48   // a MOL7 song: six rows
#define NRATE 12 // note lengths: 1/1 .. 1/64 with triplets
#define NP5 32   // a MOL5 song had the first four rows only
#define NP6 40   // a MOL6 song: five rows
#define NBWAVE 3 // SQUELCH, SAW, SQUARE
#define NSCALE 32   // CHROMA..ACID (0..11 preserved) + 20 world & synth scales (CyDrums p.34-36)
#define NCHAIN 32   // SONG entries
#define NSKIT 6  // Syrup's kits: 808 909 LOFI CHIP PERC WAVE
#define NSSND 10 // drums per kit

// master parameters (MASTER page, row 2)
enum { M_BPM, M_SWING, M_DLY, M_DTIME, M_DFB, M_VERB, M_VSIZE, M_VOL, NM };

// per-step locks (STEP edit). 0 = no lock; otherwise value = (lock - 1) / 254
enum { L_POS, L_TUNE, L_DEC, L_FM, NL };

typedef struct {
	u8 on, vel;        // vel 1..127
	s8 nudge;          // -60..60: percent of a step / 1.33 (±45%)
	u8 ratchet;        // 1..4
	u8 chance;         // 0..100 (100 = always)
	u8 lock[NL];
	u8 note;           // MOL7: 0 = the track's own pitch; else a MIDI note (60 = C4 = as tuned), like CyDrums' step NOTE
	u8 slide;          // MOL7: 1 = slide into this note from the last one (303 slide: legato + glide)
	u8 gate;           // MOL8: note-off time (CyDrums' OFF TIM): 0 = the track's GATE; else gate / 4 steps
} Step;
enum { STEP_OFF = 0, STEP_TRIG = 1, STEP_LOCK = 2, STEP_KILL = 3 };   // Step.on (MOLC): LOCK = a trigless lock (moves the sounding note), KILL = cuts it
#define RATCH_CNT 0x0F                       // Step.ratchet: the count (1..8) in the low bits
#define RATCH_MODE(r) (((r) >> 4) & 7)        // and how the repeats go (RM_*) in bits 4..6
enum { RM_FLAT, RM_UP, RM_DN, RM_FLAM, RM_ACCEL, RM_DECEL, RM_OCT, NRM };
// MOLD: Per-track arpeggiator (driven by SCALE + KEY + BRAIN)
enum { ARP_OFF, ARP_UP, ARP_DN, ARP_UD, ARP_RND, ARP_CHRD, NARP };
enum { ARPR_16, ARPR_8, ARPR_32, ARPR_16T, ARPR_8T, NARPR };
enum { ARPS_TRI, ARPS_7TH, ARPS_OCT, ARPS_2OCT, ARPS_5TH, NARPS };
extern const char* ARP_NAMES[NARP];
extern const char* ARPR_NAMES[NARPR];
extern const char* ARPS_NAMES[NARPS];
// MOLD: OP-XY / KO-II style Punch-In Performance FX (8 momentary / latchable / step-recordable master FX)
enum { PFX_TAPE, PFX_HALF, PFX_REV, PFX_HPF, PFX_LPF, PFX_CRUSH, PFX_SCAT, PFX_WASH, NPUNCH };
extern const char* PUNCH_NAMES[NPUNCH];
extern volatile u8 gPunchMask;    // currently held momentary punch-in FX bitmask
extern volatile u8 gPunchLatch;   // latched punch-in FX bitmask
extern volatile u8 gPunchActive;  // live combined bitmask (held | latched | step lane)
void engPunchClear(int pat);      // clear recorded punch-in lane for pattern pat
int engPunchLen(void);            // active punch-in lane length in 16ths (16..128)
// MOLD: Octatrack / Rytm Performance Scenes (A/B crossfader morph, respects caExcl)
extern volatile float gSceneMorph; // 0.0 = Scene A .. 1.0 = Scene B
extern volatile u8 gSceneOn;       // 0 = bypassed, 1 = live A/B morph active
void engSceneCapture(int slot);    // snapshot current song params & FX into Scene A (0) or B (1)
void engSceneRecall(int slot);     // bake Scene A (0) or B (1) into live gSong
void engSceneSwap(void);           // swap Scene A and Scene B
void engSceneClear(void);          // clear both scenes and turn morph off
int engSceneDiffTrack(int t);      // 1 if track t differs between Scene A and Scene B
#define TUNEQ(o) (((o) >> 1) & 3)             // gSong.opt[OPT_VARIP] bits 1..2: TUNE.Q 0 FREE, 1 SEMI, 2 SCALE
void engTrackShift(int pat, int trk, int dir);           // rotate the track's steps (and their locks) one step left (-1) or right (+1)
void engEuclid(int pat, int trk, int pulses, int rot);   // fill the track: pulses spread evenly over its length, rotated
typedef struct { u8 on, vel; s8 nudge; u8 ratchet, chance, lock[NL]; } Step6;   // MOL6 and older: no note
typedef struct { u8 on, vel; s8 nudge; u8 ratchet, chance, lock[NL], note, slide; } Step7;   // MOL7: no gate
typedef struct { Step s[NTRK][NSTEP]; } Pattern;
typedef struct { Step6 s[NTRK][NSTEP7]; } Pattern6;
typedef struct { Step7 s[NTRK][NSTEP7]; } Pattern7;

#define NLOCK 64      // parameter locks per pattern (Elektron-style lock pool)
typedef struct { u8 trk, step, par, val; } Lock;   // val: 0..255 -> 0..1

// trig conditions live in Step.chance: 0..100 = probability, 101 + COND_* = a condition (plays every time it's true)
enum { COND_1_2, COND_2_2, COND_1_3, COND_2_3, COND_3_3, COND_1_4, COND_2_4, COND_3_4, COND_4_4, COND_1ST, COND_NOT1ST,
	COND_FILL, COND_NOTFILL, COND_PRE, COND_NOTPRE,
	COND_OCT, COND_WT, COND_VEL,   // MOLC chance actions: always plays; half the time up an octave / a random WT position / a random velocity
	COND_RAMP_U, COND_RAMP_D, COND_LK12,   // MOLC step components: the note climbs / falls a scale degree each pass (8 then round); locks on every other pass
	NCOND };
extern const char* COND_NAMES[NCOND];
extern volatile int gFill;   // FILL held
extern volatile int gAutoFillOn;   // AUTO FILL: the last bar of every 2 / 4 / 8 / 16 (gSong.autoFill)
extern volatile float gMeter[NTRK], gMeterL, gMeterR;   // peaks since the UI last read them (it zeroes them)

// what the touch XY page (and the circle pad) moves (SMART adapts per track / active Sound Structure)
enum { XYT_POS, XYT_TUNE, XYT_DECAY, XYT_FM, XYT_COLOR, XYT_FILTER, XYT_DRIVE, XYT_SEND, XYT_SMART, NXYT };
extern const char* XYT_NAMES[NXYT];
int engPadLock(int t, int axis, float v, int* par, float* val);   // a 4D pad axis (-1..1) as a step lock (REC): the parameter and value; 0 if none
void engSmartAxisName(int trk, int axis, char* o, int max);   // what SMART moves on a track (for the XY pads when P1 / P2 are unset)
void engXyAxisName(int trk, int axis, char* o, int max);

#define SONG_BODY(NPX, PATT) \
	u32 magic; \
	char name[NTRK][8]; \
	float p[NTRK][NPX]; \
	float m[NM]; \
	PATT pat[NPAT]; \
	int curPat; \
	u8 mute; \
	float x[8]; \
	float dtype[NTRK]; \
	Lock locks[NPAT][NLOCK]; \
	u8 nlocks[NPAT]; \
	u8 xyTarget[2]; \
	u8 tc, tcStrength;
typedef struct { SONG_BODY(NP5, Pattern6) } Song5;   // MOL5 and older (MOL2..4 are shorter prefixes of it)
typedef struct { SONG_BODY(NP6, Pattern6) u8 opt[16]; } Song6;
typedef struct { SONG_BODY(NP7, Pattern7) u8 opt[16]; u8 dir[NTRK]; u8 chainPat[NCHAIN], chainRep[NCHAIN]; u8 chainN, chainLoop, songOn; } Song7;   // MOL7
typedef struct { SONG_BODY(NP8, Pattern) u8 opt[16]; u8 dir7[NTRK]; u8 chainPat[NCHAIN], chainRep[NCHAIN]; u8 chainN, chainLoop, songOn; } Song8;   // MOL8
typedef struct { SONG_BODY(NP9, Pattern) u8 opt[16]; u8 dir7[NTRK]; u8 chainPat[NCHAIN], chainRep[NCHAIN]; u8 chainN, chainLoop, songOn; u8 fxSet; float fx[16]; char title[16]; u8 slot; } Song9;   // MOL9
typedef struct {
	u32 magic;
	char name[NTRK][8];
	float p[NTRK][NP];
	float m[NM];
	Pattern pat[NPAT];
	int curPat;
	u8 mute;           // global mute (bit per track; persists across pattern switches)
	// MOL4: the COLOR page (added at the end so older saves still load)
	float x[8];        // X_*
	float dtype[NTRK]; // each track's drive: SOFT, OD, FOLD, TAPE
	// MOL5: parameter locks (any TONE / SHAPE knob, per step) and the touch XY page's targets
	Lock locks[NPAT][NLOCK];
	u8 nlocks[NPAT];
	u8 xyTarget[2];    // XYT_*
	u8 tc, tcStrength; // MPC-style timing correct: TC_* and strength 0..100 (were spare bytes in MOL5)
	u8 opt[16];        // MOL6: MIDI, the click, the pads' scale (OPT_*); all 0 = the defaults
	u8 patMute[NPAT];  // per-pattern mute mask (reuses MOL7 dir7 slot; 0 in older saves)
	u8 chainPat[NCHAIN], chainRep[NCHAIN];   // SONG: patterns in order, each played chainRep + 1 bars
	u8 chainN, chainLoop, songOn;
	u8 fxSet; float fx[16];   // MOL9, later: the effects (FX_*); an earlier save ends before here: fxSet 0 = the defaults
	char title[16];    // the session's name (empty = untitled)
	u8 slot;           // the session slot it was saved to / loaded from (0 = none)
	s8 utab[NUTAB][TFR][TLEN];   // MOLA: the USER wavetables (all 0 = never sampled: a sine)
	// MOLB (added at the end: a MOLA save loads with these 0)
	float mDrive, mBlend;   // the master bus's parallel drive and its wet / dry blend (0 = bypassed)
	u8 patReset[NPAT];      // each pattern's master reset: 0 OFF, 1..4 = every 16 / 32 / 48 / 64 master 16ths, all tracks back to step 1
	// MOLC (after the MOLB tail: a MOLB save loads with these 0)
	float fxDuck;           // the sidechain duck on the delay and reverb returns (0..1)
	u8 caExcl;              // tracks L+R CONTROL ALL leaves alone (bit per track)
	u8 autoFill;            // AUTO FILL: 0 OFF, 1..4 = the last bar of every 2 / 4 / 8 / 16
	u8 smoothMask;          // MOTION SMOOTH: locks glide to the next locked step (bit per track)
	u8 groove[NTRK];        // each track's groove table (GROOVE_*)
	u8 brainMask;           // tracks that follow BRAIN (the pattern's transpose in scale degrees)
	s8 brainRoot[NPAT];     // each pattern's BRAIN offset, -12..+12 scale degrees
	// MOLD (after the MOLC tail: a MOLC save loads with these 0)
	u8 arpMode[NTRK];       // per-track arpeggiator mode (ARP_*)
	u8 arpRate[NTRK];       // per-track arpeggiator speed (ARPR_*)
	u8 arpSpan[NTRK];       // per-track arpeggiator chord/octave span (ARPS_*)
	u8 eucPulses[NTRK];     // saved Euclid pulse count per track (0..128)
	u8 eucRot[NTRK];        // saved Euclid rotation per track (0..127)
	u8 sceneMask;           // bit 0 = Scene A saved, bit 1 = Scene B saved
	u8 punchLane[NPAT][NSTEP]; // recorded Punch-In FX bitmask per 16th step
	float sceneP[2][NTRK][NP]; // Scene A / B per-track parameter snapshots
	float sceneFx[2][16];      // Scene A / B FX parameter snapshots
	float sceneM[2][NM];       // Scene A / B master parameter snapshots (BPM ignored on morph)
	float sceneDrv[2][3];      // Scene A / B [mDrive, mBlend, fxDuck]
} Song;
#define NSESS 16   // session slots
enum { FX_E1T, FX_E1A, FX_E1B, FX_E1C, FX_E2T, FX_E2A, FX_E2B, FX_E2C, FX_SCD, FX_SCR, FX_MFILT, FX_MRES, FX_INLV, FX_INBUS, FX_MCOMP, FX_INSEND, NFX };   // MOLA: the audio input and the master compressor (0 = off / the glue as before)
#define FX_MDRV NFX         // MOLB: M.DRV (gSong.mDrive), shown with the FX knobs
#define FX_MBLD (NFX + 1)   // MOLB: M.BLD (gSong.mBlend)
#define FX_FXDCK (NFX + 2)  // MOLC: FX.DCK (gSong.fxDuck)
#define NEFX 23   // OFF, then 22: CHORUS FLANGER PHASER RING CRUSH ISOLATE VINYL WOW COMP AUTOPAN, OVERDRIVE FUZZ EQ DELAY PING PONG LP HP COMB ROOM TREMOLO AUTOWAH DECIMATE
#define P_BUS P_SEQ8   // each track's output: DIRECT, EFX 1, EFX 2
#define P_SCK P_SEQ9   // each track's sidechain key: how much it ducks everything else
enum { DIR_FWD, DIR_REV, DIR_PING, DIR_PING2, DIR_RND, DIR_STUT, DIR_DRUNK, DIR_SKIP, DIR_CONV, NDIR };   // PING2 (MOLB); DRUNK SKIP CONV (MOLC)
#define NDIR_A 5   // a MOLA song: FWD REV PING RND STUT
#define NDIR_B 6   // a MOLB song: FWD REV PING PP2 RND STUT
enum { GROOVE_OFF, GROOVE_MPC54, GROOVE_MPC62, GROOVE_DILLA, GROOVE_DRUNK, GROOVE_PUSH, GROOVE_PULL, NGROOVE };   // MOLC: per-track micro-timing tables
extern const char* GROOVE_NAMES[NGROOVE];
enum { OPT_SET, OPT_MIN, OPT_MOUT, OPT_MAP, OPT_CLK, OPT_CLICK, OPT_COUNT, OPT_PORT, OPT_SCALE, OPT_KEY, OPT_OCT, OPT_LEGATO, OPT_EFXRT, OPT_RVLC, OPT_MUTE, OPT_VARIP, NOPT };
enum { EFXRT_PAR, EFXRT_SER, EFXRT_SER_M, EFXRT_PAR_M, EFXRT_SPLIT, NEFXRT };
// OPT_PORT: the platform's MIDI connection (0 = off). OPT_SCALE / KEY / OCT: the pads' NOTES mode (OCT 0..9 = -5..+4,
// 5 = C4). OPT_LEGATO: a pad held while the next is pressed slides into it.
// OPT_MIN: MIDI IN channel 0..15, 16 = OMNI, 17 = OFF. OPT_MOUT: MIDI OUT channel 0..15, 16 = OFF.
// OPT_MAP: 0 = General MIDI drum notes, 1 = a row from C1 (36 = track 1 .. 43 = track 8), 2 = CH 1-8 (chromatic per track).
// OPT_CLK: 0 = off, 1 = send MIDI clock, 2 = follow MIDI clock. OPT_CLICK: 0 off, 1 while recording, 2 always.
// OPT_COUNT: count-in bars before recording (0..2).
// OPT_EFXRT: 5 EFX bus routings (0=PAR, 1=SER, 2=SER-M, 3=PAR-M, 4=SPLIT). OPT_RVLC: reverb lo-cut 0..100 (0=OFF).
// OPT_MUTE: bit 0 = PTN (0) vs SND (1) mute; bit 1 (& 2) = Reverb Mute PRE (0, tails ring) vs POST (1, cuts wet return).
// OPT_VARIP: 0 = TEMPO (VariSpeed bends tempo only), 1 = TAPE (the whole output resampled: pitch, tempo, delay, reverb
// and Snip Loop bend together, ±1 octave; at 2x the engine renders twice as much, so CPU doubles while it's held there).
#define SONG_SIZE_MOL6A ((int)__builtin_offsetof(Song6, opt))   // a MOL6 save from before the options
#define SONG_SIZE_MOL6 ((int)sizeof(Song6))
#define SONG_SIZE_MOL8 ((int)__builtin_offsetof(Song8, dir7))   // the least a MOL8 save holds
#define SONG_SIZE_MOL9 ((int)__builtin_offsetof(Song9, dir7))
#define SONG_SIZE_MOLA ((int)__builtin_offsetof(Song, patMute))
enum { TC_OFF, TC_32, TC_16T, TC_16, TC_8T, TC_8, NTC };
extern const char* TC_NAMES[NTC];
extern const float TC_GRID[NTC];   // in 16ths
enum { X_ENS, X_EDEPTH, X_TAPE, X_BITS, X_RATE, X_VTONE, X_VDIFF, X_DTONE, NX };


#define SONG_MAGIC 0x4D4F4C44   // "MOLD": Performance Scenes A/B, Punch-In FX, Arp, Chaos, saved Euclid (engSongFix converts MOL2 .. MOLC)
#define SONG_MAGIC_MOLC 0x4D4F4C43   // "MOLC": FX duck, trigless locks, groove, brain, more play orders
#define SONG_SIZE_MOLD ((int)__builtin_offsetof(Song, arpMode))   // a MOLC save ends here
#define SONG_MAGIC_MOLB 0x4D4F4C42   // "MOLB": master drive, pattern reset, PING2, CLK8 noise
#define SONG_SIZE_MOLC ((int)__builtin_offsetof(Song, fxDuck))   // a MOLB save ends here
#define SONG_MAGIC_MOLA 0x4D4F4C41   // "MOLA": Sound Structures, the AMP envelope, velocity / pressure mods
#define SONG_SIZE_MOLB ((int)__builtin_offsetof(Song, mDrive))   // a MOLA save is at least SONG_SIZE_MOLA and ends here
#define SONG_MAGIC_MOL9 0x4D4F4C39
#define SONG_MAGIC_MOL8 0x4D4F4C38
#define SONG_MAGIC_MOL7 0x4D4F4C37
#define SONG_SIZE_MOL7 ((int)__builtin_offsetof(Song7, dir))   // the least a MOL7 save holds
#define SONG_MAGIC_MOL6 0x4D4F4C36
#define SONG_MAGIC_MOL5 0x4D4F4C35
#define SONG_SIZE_MOL5 ((int)sizeof(Song5))
#define SONG_MAGIC_MOL4 0x4D4F4C34
#define SONG_SIZE_MOL4 ((int)__builtin_offsetof(Song5, locks))
#define SONG_MAGIC_OLD 0x4D4F4C32   // the oldest a save can be and still load
#define SONG_MAGIC_MOL3 0x4D4F4C33
#define SONG_SIZE_MOL3 ((int)__builtin_offsetof(Song5, x))   // a MOL3 / MOL2 file stops where x[] starts

typedef struct {
	const char* name;   // shown under the slider
	const char* help;   // shown on the top screen
	int steps;          // 0 = continuous; otherwise number of positions
} ParamInfo;
int engParamBipolar(int p);   // centre = none / zero (PAN, SCAN, F.ENV, mod amounts ..): dials draw from the middle

extern const ParamInfo PINFO[NP];
extern const ParamInfo MINFO[NM];
extern const ParamInfo LINFO[NL + 4];   // VEL NUDGE RATCH CHANCE, then the locks
extern const char* TABLE_NAMES[NTAB];
extern const ParamInfo XINFO[NX];
void engFmtColor(int idx, float v, char* out, int n);
void engFmtDrive(float v, char* out, int n);
extern const char* TABLE_SHORT[NTAB];
extern const char* SMODE_NAMES[NSMODE];
extern const char* FTYPE_NAMES[NFTYPE];
extern const char* TTYPE_NAMES[NTTYPE];
extern const char* EFX_NAMES[NEFX];
extern const char* EFXRT_NAMES[NEFXRT];
void engFxName(int i, char* o);              // an effect knob's name (it follows the slot's type)
void engFmtFx(int i, float v, char* o);      // and its value
extern const char* SKIT_NAMES[NSKIT];
extern const char* SCALE_NAMES[NSCALE];
int engScaleNote(int scale, int key, int oct, int i);   // the i-th pad's note (0..15) in a scale
void engNoteName(int note, char* o);   // C4, D#2 ...
extern int gFmtTrk;   // the track whose DRUM SOUND names engFmtParam shows (a PERC kit's are its own)

extern Song gSong;
extern volatile int gPlaying;
extern volatile float gXYx, gXYy;        // circle pad, -1..1
extern volatile int gHitFlash[NTRK];     // set when a track sounds (UI fades it)
extern volatile int gPlayStep[NTRK];     // each track's current step (for the playhead)
extern volatile int gQueuedPat;          // -1 = none; else switches at the next bar
extern float gTables[NTAB][TFR][TLEN];

void engInit(float sampleRate);
void engSongFix(void);                        // after loading a song into gSong: convert / fill it in
int engSongValid(const void* buf, int len);   // 1 = a song (of any version) engSongFix can take
void engSongDefault(Song* s);
void engSongDemo(Song* s);
void engKitPreset(Song* s, int t, int kind);
void engRender(short* outLR, int frames);           // interleaved stereo 16-bit
void engRenderF(float* l, float* r, int frames);    // float, non-interleaved (web, tests)
extern volatile u8 gSolo;   // MIX: soloed tracks (bit per track; not saved)
int engMutedPat(int t);     // muted in the current pattern only
int engMutedGlob(int t);    // globally muted (persists across pattern switches)
int engSilent(int t);       // pattern-muted, globally muted, or another track is soloed
extern volatile int gSongIdx, gSongRep;   // SONG: the entry playing and its bar
extern volatile float gStutLen;   // PERFORMANCE: STUTTER loop length in steps (0 = off)
#define NSNIP 11
extern const char* SNIP_NAMES[NSNIP];
extern volatile int gSnipOn;      // AUDIO SNIP LOOP: 0 = off (recording 1-bar ring), 1 = looping captured audio
extern volatile int gSnipDiv;     // AUDIO SNIP LOOP: length index 0..10 (1/1 .. 1/128, default 5 = 1/16)
extern volatile float gSnipDepth; // AUDIO SNIP LOOP: slice gate depth 0..1 (default 1.0 = full slice)
extern volatile float gSnipBal;   // AUDIO SNIP LOOP: wet/dry balance 0..1 (0 = D63, 0.5 = CTR, 1 = W63)
extern volatile float gPressY[NTRK], gBend[NTRK]; extern volatile u8 gPressXY[NTRK];   // gBend: a 4D NOTE pad slide, semitones   // an XY pad held: gPress = X (-1..1, lane P1), gPressY = Y (lane P2)
extern volatile float gPress[NTRK];   // pressure (aftertouch) per track, 0..1: MIDI aftertouch, or sliding on a held pad
extern volatile float gCpuLoad;
extern volatile float gPerfFilt;       // PERFORMANCE: the circle pad's master filter, -1 (low-pass) .. +1 (high-pass); 0 = the MFX knob
extern volatile float gScGR;
extern float gScope[256]; extern volatile int gScopeW;   // the master output, every 4th sample, for the top screen's scope           // the sidechain's gain right now (1 = no ducking), for the meters        // the platform's audio thread: render time / buffer time (for the header's meter)
void engInput(const short* mono, int n);   // the audio input (3DS microphone, the browser's input): 16-bit mono at the engine's rate
int engInputOn(void);
void engSampleTable(int k);            // sample the input (1 s) into USER table k (0..3)
int engSampleState(void);              // -1 idle, 0..99 percent recorded, 100 just finished (reading it clears it)
int engUserTableFromPcm(int k, const short* pcm, int n);   // a .wav's samples into USER table k: whole cycles (2048 or 256 long) or any sound
int engUserTableFromWav(int k, const void* data, int len); // parse a RIFF/WAVE file (8/16/24-bit PCM or 32-bit float, mono/stereo) into USER k
int engResampleUserTable(int k);                           // internal resample: last 1 s of live master output into USER table k
int engExportWav(int bars, int soloTrk, int (*writeFn)(const void*, int, void*), void* ctx);   // offline stereo 16-bit WAV bounce (soloTrk < 0 = full mix)
extern volatile float gInMeter;                  // is the input turned up (so the platform should run it)
const char* engStructName(int s);      // "KICK SWEEP" ..
const char* engStructShort(int s);     // "BD SWP" ..
void engStructPick(int t, int s);
const char* engMacroName(int t, int k);
const char* engStructDiagram(int s);   // the structure's signal flow, for the top screen
int engStructUsesInput(void);   // a structure's macro k on track t ("" with no structure)      // set track t's structure and its macros' defaults
extern volatile float gVari;      // PERFORMANCE: VARISPEED (1 = as set)
extern volatile float gPerfRel;   // PERFORMANCE: RELEASE ALL (0..1, 0.5 = 1.0x, 0.25x..4.0x)
extern volatile float gPerfLen;   // PERFORMANCE: LENGTH ALL (0..1, 1.0 = 100%, 1%..100%)
extern volatile int gMasterMute;  // PERFORMANCE: MASTER MUTE (fades the whole output out / in over ~10 ms; the clock, song, MIDI and LINK keep running)
extern volatile int gMuteBus;     // PERFORMANCE: MUTE BUS (0=OFF, 1=IN 1, 2=IN 2, 3=SEND, 4=ALL)
extern volatile int gPerfRand;    // PERFORMANCE: RANDOM, every track plays random steps
static inline int pstep(float v, int n) { int i = (int)(v * (float)(n - 1) + 0.5f); return i < 0 ? 0 : i >= n ? n - 1 : i; }   // a 0..1 knob as one of n positions
void fmtGate(int g, char* o);   // a GATE of g / 4 steps
int engStepIdx(int t, long j, int len);   // which step plays at count j (the track's DIR)
extern volatile int gStutStep[NTRK];   // DIR = STUT: the step held on the screen (-1 = none)
void engAudition(int t, float vel);
void engAuditionNote(int t, float vel, int note, int slide);   // play a note (0 = the track's pitch); slide = legato into it
void engNoteOff(int t);   // let go of the track's live note (the 303 layer holds while a pad is held)
void engTransport(int play);                         // 1 = play from the top (or resume after a pause), 0 = stop, 2 = pause in place
extern volatile int gPaused;                         // paused: engTransport(1) carries on from here
void engPanic(void);                                 // silence all voices, latches, snip/stutter, and FX tails
void engPatternQueue(int p);
void engFmtParam(int idx, float v, char* out, int n);
void engFmtMaster(int idx, float v, char* out, int n);
float engBpm(void);
int engTrackLen(int t);
int engPlayLen(int t);   // live playback length (active clip length scaled by gPerfLen)
float engPatVol(int pat);             // per-pattern gain multiplier (0.0 .. 1.333, default 1.0)
void engSetPatVol(int pat, float v);  // set raw 0..1 per-pattern volume (0.75 = 1.0x)
// Ableton / FL Style 8x8 Clip Launcher (zero sizeof(Song) change; per-clip independent lengths packed in P_SN3..P_SN5)
enum { CLQ_FREE, CLQ_BEAT, CLQ_HALF, CLQ_1BAR, CLQ_2BAR, CLQ_4BAR, NCLQ };
enum { CLM_LATCH, CLM_HOLD, CLM_1SHOT, CLM_LEGATO, CLM_MARCH, NCLM };
extern const char* CLQ_NAMES[NCLQ];
extern const char* CLM_NAMES[NCLM];
extern volatile u8 gClipMode;          // 0 = linked pattern (classic), 1 = independent 8x8 clips
extern volatile u8 gClipQuant;         // CLQ_* (default CLQ_1BAR)
extern volatile u8 gClipTrig;          // CLM_* (default CLM_LATCH)
extern volatile u8 gClipEmptyStop;     // 1 = Ableton default (empty scene slot stops track), 0 = keep
extern volatile s8 gClipPlay[NTRK];    // -1 = stopped, 0..7 = active pattern slot per track
extern volatile s8 gClipQueue[NTRK];   // -2 = none, -1 = queued stop, 0..7 = queued slot
extern volatile s8 gClipPrev[NTRK];    // return slot for HOLD / 1-SHOT
extern volatile u8 gClipOneShot[NTRK]; // 1 while playing a 1-SHOT clip
extern volatile s8 gClipSceneQ;        // -1 = none, 0..7 = queued scene
int engActivePat(int t);                       // playing pattern for track t (-1 = clip-stopped)
int engClipLenRaw(int pat, int trk);           // 0 = inherit track LEN, 1..128 = independent length
int engClipLen(int pat, int trk);              // effective clip length 1..128
void engSetClipLen(int pat, int trk, int len); // 0 = AUTO/inherit, 1..128 = independent
int engClipHasHits(int pat, int trk);          // 1 if clip has any active step within engClipLen
void engClipInit(void);
void engClipEnter(void);
void engClipLaunch(int t, int pat);
void engClipRelease(int t);                    // FL HOLD mode release -> return to gClipPrev[t]
void engClipStop(int t, int immediate);
void engClipStopAll(int immediate);
void engSceneLaunch(int scene);
int engClipCapture(int dstScene);              // Ableton Capture Scene (-1 = first empty scene); returns slot or -1
void engClipCopy(int trk, int srcPat, int dstPat);
void engClipClear(int trk, int pat);
float engClipQuantPhase(void);                 // 0..1 progress to next quantize launch boundary
float engClipProgress(int t);                  // 0..1 playback progress within track t's active clip
unsigned long long engSampleClock(void);
void engSetBpm(int bpm);                             // 40..240
int engStepNow(void);                                // the transport's 16th count mod 256, or -1 when stopped
Lock* engLockFind(int pat, int trk, int step, int par);      // the lock, or 0
int engLockSet(int pat, int trk, int step, int par, float v);   // 0 = the pool is full
void engLockClear(int pat, int trk, int step, int par);      // step -1: whole track; par -1: every lock on the step
int engStepHasLocks(int pat, int trk, int step);
int engParamHasLocks(int pat, int trk, int par);
int engTrackSpread(int trk);                                  // finer steps, same groove: step i -> 2i in every pattern (locks too), length x2; 0 if it would pass 128
int engTrackDouble(int pat, int trk);                        // double track length (up to 128), copying steps + locks
int engPageCopy(int pat, int trk, int srcPage, int dstPage); // copy 16-step page (0..7) + its locks to dstPage, extending length if needed
int engTrackSwap(int tA, int tB);                            // swap two tracks (sounds, names, mutes, steps & locks across all patterns)
double engPos16(void);                               // the transport position (16ths) of the audio being rendered now
// NOTE REPEAT (MPC-style): held tracks retrigger on the TC grid; every repeat is logged for recording
extern volatile u32 gRptMask; extern volatile float gRptG16; extern volatile double gRptFrom[NTRK];
extern volatile float gRptVel[NTRK];   // the repeat's velocity (the held pad's level)
extern volatile int gOvrPar[NTRK]; extern volatile float gOvrVal[NTRK];   // a held 16-LEVELS pad: one parameter set for hits that aren't from steps (-1 = none)
float engTrackRate(int t);   // the track's step length in 16ths
typedef struct { int t; double at; } RptHit;
extern RptHit gRptLog[64]; extern volatile int gRptW; extern volatile int gRptFreeN;   // gRptFreeN: repeats played with the transport stopped
void engLinkFollow(int step, int mod, int bpm, double offset16);   // SYRUP LINK: follow a host's step / tempo
// MIDI: the platform feeds raw messages in (one writer) and sends what comes out (one reader), at its time
void engMidiIn(u8 st, u8 a, u8 b);
int engMidiOut(u8* st, u8* a, u8* b, unsigned long long* at);   // 1 = a message, due at sample clock *at
extern volatile int gMidiAct;   // bit 0: something came in, bit 1: something went out (the UI clears it)
typedef struct { int t; double at; float vel; } MidiHit;   // a MIDI note that played a track (for REC)
extern MidiHit gMidiLog[64]; extern volatile int gMidiLogW;
extern volatile int gMidiDirty;   // a MIDI CC changed a sound (save it)
extern const u8 GM_NOTE[NTRK];
int engMidiTrackOf(int note);   // -1 = none
// the click and count-in
extern volatile int gRecOn;   // recording (the click plays in REC mode)
void engCountIn(int bars);    // count in, then play
int engCountBeat(void);       // beats of the count-in left (0 = not counting)

// SD Library: individual Sound Patches (tagged), Kits, Patterns, and EFX Chains
enum { LIB_PATCH = 0, LIB_KIT = 1, LIB_PAT = 2, LIB_EFX = 3, NLIB };
enum { PTAG_KICK = 0, PTAG_SNARE, PTAG_CLAP, PTAG_HAT, PTAG_BASS, PTAG_PERC, PTAG_SYNTH, PTAG_FX, NPTAG };
extern const char* PTAG_NAMES[NPTAG];
extern const char* PTAG_SHORT[NPTAG];
extern const char* LIB_NAMES[NLIB];
int engLibPack(int kind, int idx, const char* name, int tag, void* buf, int max);
int engLibApply(int kind, int idx, const void* buf, int len);
int engLibPeek(int kind, const void* buf, int len, char* name16, int* tagOut);

// tiny helpers (no libc)
void mm_set(void* d, int c, int n);
void mm_cpy(void* d, const void* s, int n);
int mm_itoa(int v, char* o);
void mm_str(char* o, int n, const char* a, const char* b, const char* c);
float mm_sin(float x);
float mm_exp2(float x);
float mm_log2(float x);

#endif
