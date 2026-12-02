Here is the full, fleshed-out specification for the **22 Sound Structures** (`STR-01` through `STR-22`) and their exact **8-slot macro mappings** (`macros[0..7]`), designed to plug straight into `cy3ds_engine.h` and your dual-wavetable oscillator engine.

---

### 1. C Enum & Macro Descriptor Definitions

```c
typedef enum {
    // Family A: Dual-Oscillator Subtractive / Bass / Synth (01 - 04)
    STR_01_DUAL_PUNCH_KICK = 0,
    STR_02_SUB_808_BASS,
    STR_03_WT_STAB_LEAD,
    STR_04_POLY_CHORD_VOICE,     // Best on Track 8 (4-voice pooled)

    // Family B: 2-Op FM / Phase Mod Percussion (05 - 10)
    STR_05_FM_METALLIC_HAT,
    STR_06_FM_SNARE_BODY,
    STR_07_FM_COWBELL_AGOGO,
    STR_08_FM_ZAP_LASER,
    STR_09_FM_BELL_CHIME,
    STR_10_FM_CROSS_TOM,

    // Family C: Ring-Mod & Cross-Mod Percussion (11 - 15)
    STR_11_RING_CYMBAL_RIDE,
    STR_12_RING_INDUSTRIAL_HIT,
    STR_13_RING_METALLIC_RIM,
    STR_14_CROSS_MOD_TOM,
    STR_15_CROSS_MOD_PERC,

    // Family D: Burst / Noise / Transient Percussion (16 - 22)
    STR_16_MULTI_CLAP_BURST,
    STR_17_SNARE_WIRE_SNAP,
    STR_18_SHAKER_SAND_LOOP,
    STR_19_TICK_CLICK_RIM,
    STR_20_NOISE_SWEEP_RISER,
    STR_21_GRANULAR_WT_PLUCK,
    STR_22_EXT_IN_VOCODER_GATE,

    CY3DS_STRUCTURE_COUNT
} SoundStructureID;

typedef struct {
    const char *short_name;
    const char *topology_diagram;
    const char *macro_labels[CY3DS_STR_MACROS];
    float       macro_defaults[CY3DS_STR_MACROS];
} StructureSpec;

```

---

### 2. Family A: Dual-Wavetable Subtractive, Bass & Synth (`STR-01` to `STR-04`)

#### `STR-01` — Dual Punch Kick

* **Signal Path:** `[WT1 + WT2] -> [Pitch Env] -> [Fold/Drive] -> [LPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT1+WT2] ──► [PTCH ENV] ──► [FOLD] ──► [LPF] ──► [AMP]`
* **8 Macros (`macros[0..7]`):**
1. `PTCH DEC` — Pitch sweep decay time (`5 ms` to `400 ms`)
2. `PTCH AMT` — Pitch drop depth in semitones (`0` to `+48 st`)
3. `OSC BAL` — Blend between WT1 (sub/body) and WT2 (click/harmonic)
4. `FOLD AMT` — Pre-filter wavefolder intensity
5. `SUB TUN` — WT1 coarse/fine pitch offset
6. `TOP TUN` — WT2 pitch ratio/offset for beater snap
7. `TICK MIX` — Transient tick impulse blend
8. `TAIL DEC` — Amp decay shaping for boom length



#### `STR-02` — Sub / 808 Bass

* **Signal Path:** `[WT1 (Sub) + WT2 (Harmonic)] -> [Glide/Portamento] -> [Saturation] -> [LPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT1+WT2] ──► [GLIDE/SAT] ──► [LPF] ──► [AMP ADR]`
* **8 Macros:**
1. `808 DEC` — Low-end envelope decay (`40 ms` to `2500 ms`)
2. `SLIDE TIM` — Portamento / glide time between notes
3. `SAT DRIV` — Warm tube/tape saturation drive
4. `WT2 MIX` — Harmonic overtone layer level
5. `WT2 POS` — Wavetable scan position for WT2 harmonics
6. `SUB BOUN` — Initial pitch transient scoop amount
7. `LPF CUT` — Structure-linked lowpass cutoff bias
8. `REL TAIL` — Release tail length on note-off



#### `STR-03` — Wavetable Stab / Lead

* **Signal Path:** `[WT1 <-> WT2 Dual Scan] -> [Filter Env] -> [Chorus/Width] -> [AMP]`
* **Top-Screen Diagram:** `[WT1<>WT2] ──► [FLT ENV] ──► [STEREO] ──► [AMP]`
* **8 Macros:**
1. `SCAN SPD` — Dual wavetable scan rate
2. `DETUNE` — Stereo/pitch spread between WT1 and WT2
3. `ENV AMT` — Filter envelope modulation depth
4. `FLT DEC` — Filter decay time
5. `WT1 POS` — Base wavetable position for WT1
6. `WT2 POS` — Base wavetable position for WT2
7. `UNISON` — Dual-layer phase/detune weight
8. `AMP DEC` — Stab/lead amplitude decay



#### `STR-04` — Poly Chord Voice (Track 8 4-Voice Pool)

* **Signal Path:** `[4x Pooled WT1+WT2 Voices] -> [Chord Voicing/Spread] -> [LPF] -> [AMP]`
* **Top-Screen Diagram:** `[4V WT1+2] ──► [CHORD/SPRD] ──► [LPF] ──► [AMP]`
* **8 Macros:**
1. `CHORD` — Interval voicing (`Oct`, `5th`, `Min7`, `Maj7`, `Sus2`, `9th`)
2. `SPREAD` — Stereo & detune spread across pooled voices
3. `CUTOFF` — Chord brightness / lowpass cutoff
4. `RESO` — Filter resonance
5. `ATK TIME` — Pad/chord fade-in attack
6. `REL TIME` — Release tail for smooth chord transitions
7. `WT MORPH` — Wavetable frame position across chord voices
8. `VEL->FLT` — Velocity-to-filter opening amount



---

### 3. Family B: 2-Op FM & Phase Modulation Percussion (`STR-05` to `STR-10`)

#### `STR-05` — FM Metallic Hat

* **Signal Path:** `[WT2 (Mod) -> FM Env] -> [WT1 (Carrier)] -> [HPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT2 FM] ──► [WT1 CARR] ──► [HPF] ──► [AMP]`
* **8 Macros:**
1. `FM RATIO` — Inharmonic/metallic frequency ratio (`1.00` to `16.00`)
2. `FM IDX` — FM modulation index / depth
3. `FM DEC` — FM index decay envelope
4. `HPF CUT` — High-pass filter cutoff for crispness
5. `NOISE MX` — Airy noise blend for hat sizzle
6. `CHKE DEC` — Tight decay for closed hats vs. open hats
7. `WT1 POS` — Carrier wavetable timbre slot
8. `WT2 POS` — Modulator wavetable harmonic complexity



#### `STR-06` — FM Snare Body

* **Signal Path:** `[WT2 (Mod)] -> [WT1 (Pitch-Dropped Carrier)] + [Noise] -> [BPF/HPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT2 FM -> WT1] + [NOISE] ──► [BAND/HPF] ──► [AMP]`
* **8 Macros:**
1. `BODY PITCH` — Snare fundamental pitch
2. `FM SNAP` — FM transient punch at attack
3. `SNAP DEC` — FM burst decay speed
4. `NOISE LVL` — Snare wire noise level
5. `WIRE FRQ` — Noise bandpass/highpass center frequency
6. `WIRE DEC` — Snare wire decay time
7. `RATIO` — Modulator-to-carrier pitch ratio
8. `CRISP` — High-frequency presence boost



#### `STR-07` — FM Cowbell / Agogo

* **Signal Path:** `[WT2 (Square/Metallic Mod)] -> [WT1 (Dual-Pitch Carrier)] -> [BPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT2 FM] ──► [WT1 DUAL] ──► [BPF] ──► [AMP]`
* **8 Macros:**
1. `BELL PITCH` — Base pitch of the bell/agogo
2. `INTERVAL` — Second partial interval (`5th`, `Oct`, `Tritone`, `10th`)
3. `FM DEPTH` — Classic 808-style metallic FM amount
4. `BPF FRQ` — Body resonance center frequency
5. `BPF Q` — Resonant ring emphasis
6. `DECAY` — Ring decay time
7. `TICK ATK` — Stick/mallet strike transient
8. `DAMP` — High-end damping



#### `STR-08` — FM Zap / Laser

* **Signal Path:** `[WT2 -> WT1] + [Fast Pitch + Filter Sweep Env] -> [Wavefold] -> [AMP]`
* **Top-Screen Diagram:** `[WT1/2 FM] ──► [FAST SWEEP] ──► [FOLD] ──► [AMP]`
* **8 Macros:**
1. `SWEEP SPD` — Speed of the pitch/filter laser drop or rise
2. `SWEEP AMT` — Range of frequency sweep
3. `DIR` — Downward zap vs. upward laser sweep
4. `FM AMT` — Metallic chirp modulation depth
5. `WT SCAN` — Wavetable scan during the sweep
6. `FOLD` — Harmonic crunch on the transient
7. `DECAY` — Overall zap length
8. `SUB MIX` — Low-end weight under the zap



#### `STR-09` — FM Bell / Chime

* **Signal Path:** `[WT2 (Long/Slow Decay Mod)] -> [WT1 (Harmonic Carrier)] -> [LPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT2 FM ENV] ──► [WT1 CHIME] ──► [LPF] ──► [AMP]`
* **8 Macros:**
1. `CHIME PITCH` — Fundamental note / chime pitch
2. `HARM RATIO` — Bell harmonic partial ratio
3. `MOD DEC` — How fast the metallic shimmer fades into pure tone
4. `MOD AMT` — Initial shimmer intensity
5. `WT1 POS` — Carrier wavetable position
6. `WT2 POS` — Modulator wavetable position
7. `AMP DEC` — Long chime sustain/decay
8. `BRIGHT` — High-frequency overtone tilt



#### `STR-10` — FM Cross-Mod Tom

* **Signal Path:** `[WT1 <-> WT2 Cross-FM] + [Tom Pitch Env] -> [LPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 <-> WT2] ──► [TOM ENV] ──► [LPF] ──► [AMP]`
* **8 Macros:**
1. `TOM PITCH` — Tuned tom fundamental
2. `PITCH ENV` — Skin tension pitch bend amount
3. `PTCH DEC` — Pitch bend speed
4. `X-MOD AMT` — Cross-modulation between WT1 and WT2
5. `X-MOD DEC` — Decay of cross-modulation grit
6. `HEAD RES` — Drumhead filter resonance
7. `TONE DEC` — Body decay time
8. `TICK MIX` — Beater attack level



---

### 4. Family C: Ring-Mod & Cross-Mod Percussion (`STR-11` to `STR-15`)

#### `STR-11` — Ring Cymbal / Ride

* **Signal Path:** `[WT1 * WT2 (Ring Mod)] + [Noise] -> [HPF/BPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 * WT2] + [NOISE] ──► [HPF/BPF] ──► [AMP]`
* **8 Macros:**
1. `RING MIX` — Balance between raw oscillators and ring-mod output
2. `WT2 RATIO` — Second oscillator tuning for metallic partials
3. `HPF CUT` — High-pass filter cutoff
4. `SHIMMER` — High-frequency wash / noise blend
5. `BELL MIX` — Center bell transient emphasis
6. `DECAY` — Ride/crash tail length
7. `WT1 SCAN` — WT1 wavetable scan position
8. `WT2 SCAN` — WT2 wavetable scan position



#### `STR-12` — Ring Industrial Hit

* **Signal Path:** `[WT1 * WT2] -> [Distortion/Fold] -> [BP/HP Filter] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 * WT2] ──► [DIST/FOLD] ──► [FLT] ──► [AMP]`
* **8 Macros:**
1. `GRIT / DRV` — Industrial distortion / wavefold drive
2. `CLASH FRQ` — Oscillator frequency ratio for metallic clash
3. `RING AMT` — Ring modulation depth
4. `FLT FRQ` — Filter center/cutoff frequency
5. `FLT TYPE` — Morph between LPF, BPF, and HPF
6. `PUNCH` — Attack transient boost
7. `DECAY` — Hit decay length
8. `PAN SPREAD` — Stereo width / movement



#### `STR-13` — Ring Metallic Rim

* **Signal Path:** `[WT1 * WT2] + [Tick Impulse] -> [Tight Bandpass] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 * WT2] + [TICK] ──► [TIGHT BPF] ──► [AMP]`
* **8 Macros:**
1. `RIM PITCH` — Rimshot pitch center
2. `RING CLANG` — Ring-mod metallic overtone amount
3. `TICK SNAP` — Sharp rim click transient
4. `BPF Q` — Narrow bandpass resonance
5. `DECAY` — Short percussive decay
6. `WT1 POS` — WT1 wave shape
7. `WT2 POS` — WT2 wave shape
8. `DRIVE` — Edge saturation



#### `STR-14` — Cross-Mod Tom

* **Signal Path:** `[WT1 X-Mod WT2] -> [Pitch Env] -> [LPF] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 X WT2] ──► [PTCH ENV] ──► [LPF] ──► [AMP]`
* **8 Macros:**
1. `PITCH` — Base tom pitch
2. `X-MOD` — Cross-modulation intensity
3. `PTCH ENV` — Pitch sweep amount
4. `ENV DEC` — Sweep decay time
5. `LPF CUT` — Low-pass cutoff
6. `RESO` — Resonance
7. `AMP DEC` — Amplitude decay
8. `WT MORPH` — Wavetable scan offset



#### `STR-15` — Cross-Mod Perc

* **Signal Path:** `[WT1 X-Mod WT2] + [Noise/Tick] -> [Multi-Mode Filter] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 X WT2] + [NOISE/TCK] ──► [FLT] ──► [AMP]`
* **8 Macros:**
1. `PERC PITCH` — Base pitch
2. `X-MOD AMT` — Cross-modulation depth
3. `MOD DEC` — Cross-mod envelope decay
4. `NOISE/TCK` — Blend between noise burst and tick transient
5. `FLT CUT` — Filter cutoff
6. `FLT RES` — Filter resonance
7. `DECAY` — Note decay time
8. `WT POS` — Wavetable scan index



---

### 5. Family D: Burst, Noise, Wavetable & External Structures (`STR-16` to `STR-22`)

#### `STR-16` — Multi-Burst Clap

* **Signal Path:** `[Noise -> BPF] -> [Multi-Pulse Burst Env] + [WT1/2 Reverb/Tail] -> [AMP]`
* **Top-Screen Diagram:** `[NOISE -> BPF] ──► [BURST ENV] + [TAIL] ──► [AMP]`
* **8 Macros:**
1. `BURST CNT` — Number of rapid handclap impulses (`2` to `6`)
2. `BURST GAP` — Spacing between clap bursts (`5 ms` to `45 ms`)
3. `BPF FRQ` — Clap midrange/presence frequency
4. `BPF WIDTH` — Filter bandwidth / resonance
5. `TAIL DEC` — Lush/dense tail decay after bursts
6. `TAIL MIX` — Balance of dry bursts vs. tail
7. `WT BODY` — Subtle pitch/body layer under clap
8. `SPREAD` — Stereo width across clap pulses



#### `STR-17` — Snare Wire Snap

* **Signal Path:** `[WT1 (Body)] + [Noise -> HPF/Env] + [Tick] -> [Mixer/Comp] -> [AMP]`
* **Top-Screen Diagram:** `[WT1 BODY] + [NOISE SNAP] + [TICK] ──► [AMP]`
* **8 Macros:**
1. `BODY PITCH` — Snare drum shell tuning
2. `BODY DEC` — Shell body decay
3. `SNAP AMT` — Snare wire / noise level
4. `SNAP DEC` — Snare wire decay time
5. `HPF CUT` — High-pass filter on noise wires
6. `TICK CLICK` — Transient attack crispness
7. `COMP/CRUSH` — Snare punch / lo-fi grit
8. `WT2 LAYER` — Secondary harmonic ring layer



#### `STR-18` — Shaker / Sand Loop

* **Signal Path:** `[Noise (Filtered)] * [Shaker Envelope / Gate] + [WT Tick] -> [AMP]`
* **Top-Screen Diagram:** `[NOISE] * [SHAKER ENV] + [TICK] ──► [AMP]`
* **8 Macros:**
1. `SHK DEC` — Shaker grain decay time
2. `HPF CUT` — High-pass frequency for crisp grains
3. `BPF FRQ` — Grain resonance center
4. `GRAIN DENS` — Texture density / modulation
5. `WT TICK` — Subtle wavetable grain click
6. `SWING FEEL` — Push/pull envelope attack curve
7. `PAN` — Stereo placement
8. `LEVEL` — Output level



#### `STR-19` — Tick / Click / Rim

* **Signal Path:** `[Tick Gen (1–20ms)] + [WT1 Short Click] -> [BPF/HPF] -> [AMP]`
* **Top-Screen Diagram:** `[TICK GEN] + [WT1 CLICK] ──► [BPF/HPF] ──► [AMP]`
* **8 Macros:**
1. `TICK TYPE` — Impulse waveform / burst mode
2. `TICK MS` — Impulse duration (`1.0 ms` to `20.0 ms`)
3. `PITCH` — Pitch of the click/rim
4. `FILTER FRQ` — Filter center frequency
5. `FILTER Q` — Resonance for woodblock/rim tones
6. `WT1 MIX` — Wavetable click blend
7. `WT1 POS` — Wavetable waveform position
8. `DECAY` — Short percussive tail



#### `STR-20` — Noise Sweep / Riser

* **Signal Path:** `[WT1 + WT2 + Noise] -> [Swept Filter (LPF/BPF/HPF)] -> [AMP]`
* **Top-Screen Diagram:** `[WT1/2 + NOISE] ──► [SWEPT FILTER] ──► [AMP]`
* **8 Macros:**
1. `START FRQ` — Starting filter frequency
2. `END FRQ` — Ending filter frequency
3. `SWEEP TIME` — Sweep duration (`50 ms` to `4000 ms`)
4. `NOISE MIX` — Noise vs. wavetable drone mix
5. `RESONANCE` — Filter peak resonance
6. `WT SCAN` — Wavetable scan speed during riser
7. `SHAPE` — Linear vs. exponential sweep curve
8. `TRIG MODE` — One-shot trigger vs. gated hold



#### `STR-21` — Granular / Wavetable Pluck

* **Signal Path:** `[WT1 + WT2 Micro-Scan] -> [Fast Pluck Env] -> [Filter] -> [AMP]`
* **Top-Screen Diagram:** `[WT1/2 MICRO-SCAN] ──► [PLUCK ENV] ──► [FLT] ──► [AMP]`
* **8 Macros:**
1. `PLUCK DEC` — Pluck decay time
2. `SCAN POS` — Wavetable scan start/center point
3. `SCAN AMT` — Scan movement per pluck
4. `GRAIN SIZE` — Micro-slice / window length
5. `FLT CUT` — Pluck brightness / cutoff
6. `FLT ENV` — Filter pluck contour
7. `STEREO` — Left/right wavetable offset
8. `DAMP` — High-frequency decay damping



#### `STR-22` — External In / Vocoder Gate

* **Signal Path:** `[3DS Mic / Line-In] -> [Env Follower / Gate] * [WT1+WT2 Carrier] -> [AMP]`
* **Top-Screen Diagram:** `[EXT IN] ──► [ENV/GATE] * [WT1+2] ──► [AMP]`
* **8 Macros:**
1. `EXT GAIN` — Input gain trim
2. `GATE THRESH` — Envelope follower / gate threshold
3. `CARRIER MIX` — Blend of external audio vs. WT1/WT2 synth
4. `WT1 PITCH` — Carrier 1 pitch/tuning
5. `WT2 PITCH` — Carrier 2 pitch/tuning
6. `ENV ATTACK` — Follower attack speed
7. `ENV DECAY` — Follower release/decay speed
8. `FLT CUT` — Post-gate filter cutoff



---

### 6. Ready-to-Use C Structure Table (`cy3ds_structures.h`)

```c
#ifndef CY3DS_STRUCTURES_H
#define CY3DS_STRUCTURES_H

#include "cy3ds_engine.h"

static const StructureSpec CY3DS_STRUCTURES[CY3DS_STRUCTURE_COUNT] = {
    [STR_01_DUAL_PUNCH_KICK] = {
        "PUNCH KICK",
        "[WT1+WT2] -> [PTCH ENV] -> [FOLD] -> [LPF] -> [AMP]",
        { "PTCH DEC", "PTCH AMT", "OSC BAL", "FOLD AMT", "SUB TUN", "TOP TUN", "TICK MIX", "TAIL DEC" },
        { 0.25f, 0.70f, 0.35f, 0.20f, 0.50f, 0.50f, 0.30f, 0.35f }
    },
    [STR_02_SUB_808_BASS] = {
        "808 SUB",
        "[WT1+WT2] -> [GLIDE/SAT] -> [LPF] -> [AMP ADR]",
        { "808 DEC", "SLIDE TIM", "SAT DRIV", "WT2 MIX", "WT2 POS", "SUB BOUN", "LPF CUT", "REL TAIL" },
        { 0.65f, 0.15f, 0.30f, 0.15f, 0.20f, 0.45f, 0.55f, 0.20f }
    },
    [STR_03_WT_STAB_LEAD] = {
        "WT STAB",
        "[WT1<>WT2] -> [FLT ENV] -> [STEREO] -> [AMP]",
        { "SCAN SPD", "DETUNE", "ENV AMT", "FLT DEC", "WT1 POS", "WT2 POS", "UNISON", "AMP DEC" },
        { 0.30f, 0.25f, 0.60f, 0.35f, 0.10f, 0.50f, 0.40f, 0.40f }
    },
    [STR_04_POLY_CHORD_VOICE] = {
        "POLY CHORD",
        "[4V WT1+2] -> [CHORD/SPRD] -> [LPF] -> [AMP]",
        { "CHORD", "SPREAD", "CUTOFF", "RESO", "ATK TIME", "REL TIME", "WT MORPH", "VEL->FLT" },
        { 0.25f, 0.35f, 0.70f, 0.15f, 0.05f, 0.45f, 0.25f, 0.50f }
    },
    [STR_05_FM_METALLIC_HAT] = {
        "FM HAT",
        "[WT2 FM] -> [WT1 CARR] -> [HPF] -> [AMP]",
        { "FM RATIO", "FM IDX", "FM DEC", "HPF CUT", "NOISE MX", "CHKE DEC", "WT1 POS", "WT2 POS" },
        { 0.62f, 0.75f, 0.15f, 0.75f, 0.35f, 0.12f, 0.40f, 0.60f }
    },
    [STR_06_FM_SNARE_BODY] = {
        "FM SNARE",
        "[WT2 FM -> WT1] + [NOISE] -> [BAND/HPF] -> [AMP]",
        { "BODY PITCH", "FM SNAP", "SNAP DEC", "NOISE LVL", "WIRE FRQ", "WIRE DEC", "RATIO", "CRISP" },
        { 0.45f, 0.65f, 0.10f, 0.65f, 0.65f, 0.30f, 0.55f, 0.50f }
    },
    [STR_07_FM_COWBELL_AGOGO] = {
        "FM COWBELL",
        "[WT2 FM] -> [WT1 DUAL] -> [BPF] -> [AMP]",
        { "BELL PITCH", "INTERVAL", "FM DEPTH", "BPF FRQ", "BPF Q", "DECAY", "TICK ATK", "DAMP" },
        { 0.55f, 0.33f, 0.80f, 0.60f, 0.55f, 0.35f, 0.25f, 0.30f }
    },
    [STR_08_FM_ZAP_LASER] = {
        "FM ZAP",
        "[WT1/2 FM] -> [FAST SWEEP] -> [FOLD] -> [AMP]",
        { "SWEEP SPD", "SWEEP AMT", "DIR", "FM AMT", "WT SCAN", "FOLD", "DECAY", "SUB MIX" },
        { 0.70f, 0.85f, 0.00f, 0.50f, 0.40f, 0.35f, 0.25f, 0.20f }
    },
    [STR_09_FM_BELL_CHIME] = {
        "FM CHIME",
        "[WT2 FM ENV] -> [WT1 CHIME] -> [LPF] -> [AMP]",
        { "CHIME PITCH", "HARM RATIO", "MOD DEC", "MOD AMT", "WT1 POS", "WT2 POS", "AMP DEC", "BRIGHT" },
        { 0.60f, 0.71f, 0.55f, 0.60f, 0.15f, 0.35f, 0.75f, 0.65f }
    },
    [STR_10_FM_CROSS_TOM] = {
        "FM TOM",
        "[WT1 <-> WT2] -> [TOM ENV] -> [LPF] -> [AMP]",
        { "TOM PITCH", "PITCH ENV", "PTCH DEC", "X-MOD AMT", "X-MOD DEC", "HEAD RES", "TONE DEC", "TICK MIX" },
        { 0.40f, 0.55f, 0.20f, 0.35f, 0.15f, 0.40f, 0.45f, 0.20f }
    },
    [STR_11_RING_CYMBAL_RIDE] = {
        "RING RIDE",
        "[WT1 * WT2] + [NOISE] -> [HPF/BPF] -> [AMP]",
        { "RING MIX", "WT2 RATIO", "HPF CUT", "SHIMMER", "BELL MIX", "DECAY", "WT1 SCAN", "WT2 SCAN" },
        { 0.75f, 0.68f, 0.70f, 0.45f, 0.30f, 0.65f, 0.25f, 0.50f }
    },
    [STR_12_RING_INDUSTRIAL_HIT] = {
        "IND HIT",
        "[WT1 * WT2] -> [DIST/FOLD] -> [FLT] -> [AMP]",
        { "GRIT / DRV", "CLASH FRQ", "RING AMT", "FLT FRQ", "FLT TYPE", "PUNCH", "DECAY", "PAN SPREAD" },
        { 0.65f, 0.60f, 0.80f, 0.65f, 0.50f, 0.60f, 0.45f, 0.50f }
    },
    [STR_13_RING_METALLIC_RIM] = {
        "RING RIM",
        "[WT1 * WT2] + [TICK] -> [TIGHT BPF] -> [AMP]",
        { "RIM PITCH", "RING CLANG", "TICK SNAP", "BPF Q", "DECAY", "WT1 POS", "WT2 POS", "DRIVE" },
        { 0.65f, 0.55f, 0.70f, 0.75f, 0.12f, 0.30f, 0.60f, 0.35f }
    },
    [STR_14_CROSS_MOD_TOM] = {
        "XMOD TOM",
        "[WT1 X WT2] -> [PTCH ENV] -> [LPF] -> [AMP]",
        { "PITCH", "X-MOD", "PTCH ENV", "ENV DEC", "LPF CUT", "RESO", "AMP DEC", "WT MORPH" },
        { 0.35f, 0.45f, 0.50f, 0.20f, 0.60f, 0.35f, 0.45f, 0.30f }
    },
    [STR_15_CROSS_MOD_PERC] = {
        "XMOD PERC",
        "[WT1 X WT2] + [NOISE/TCK] -> [FLT] -> [AMP]",
        { "PERC PITCH", "X-MOD AMT", "MOD DEC", "NOISE/TCK", "FLT CUT", "FLT RES", "DECAY", "WT POS" },
        { 0.55f, 0.50f, 0.20f, 0.40f, 0.65f, 0.40f, 0.25f, 0.40f }
    },
    [STR_16_MULTI_CLAP_BURST] = {
        "CLAP BURST",
        "[NOISE -> BPF] -> [BURST ENV] + [TAIL] -> [AMP]",
        { "BURST CNT", "BURST GAP", "BPF FRQ", "BPF WIDTH", "TAIL DEC", "TAIL MIX", "WT BODY", "SPREAD" },
        { 0.50f, 0.25f, 0.60f, 0.50f, 0.45f, 0.40f, 0.15f, 0.60f }
    },
    [STR_17_SNARE_WIRE_SNAP] = {
        "WIRE SNARE",
        "[WT1 BODY] + [NOISE SNAP] + [TICK] -> [AMP]",
        { "BODY PITCH", "BODY DEC", "SNAP AMT", "SNAP DEC", "HPF CUT", "TICK CLICK", "COMP/CRUSH", "WT2 LAYER" },
        { 0.45f, 0.25f, 0.75f, 0.30f, 0.55f, 0.45f, 0.35f, 0.20f }
    },
    [STR_18_SHAKER_SAND_LOOP] = {
        "SHAKER",
        "[NOISE] * [SHAKER ENV] + [TICK] -> [AMP]",
        { "SHK DEC", "HPF CUT", "BPF FRQ", "GRAIN DENS", "WT TICK", "SWING FEEL", "PAN", "LEVEL" },
        { 0.15f, 0.75f, 0.70f, 0.60f, 0.25f, 0.50f, 0.50f, 0.75f }
    },
    [STR_19_TICK_CLICK_RIM] = {
        "TICK RIM",
        "[TICK GEN] + [WT1 CLICK] -> [BPF/HPF] -> [AMP]",
        { "TICK TYPE", "TICK MS", "PITCH", "FILTER FRQ", "FILTER Q", "WT1 MIX", "WT1 POS", "DECAY" },
        { 0.25f, 0.20f, 0.65f, 0.70f, 0.50f, 0.40f, 0.30f, 0.10f }
    },
    [STR_20_NOISE_SWEEP_RISER] = {
        "NOISE RISER",
        "[WT1/2 + NOISE] -> [SWEPT FILTER] -> [AMP]",
        { "START FRQ", "END FRQ", "SWEEP TIME", "NOISE MIX", "RESONANCE", "WT SCAN", "SHAPE", "TRIG MODE" },
        { 0.15f, 0.90f, 0.60f, 0.65f, 0.55f, 0.45f, 0.50f, 0.00f }
    },
    [STR_21_GRANULAR_WT_PLUCK] = {
        "WT PLUCK",
        "[WT1/2 MICRO-SCAN] -> [PLUCK ENV] -> [FLT] -> [AMP]",
        { "PLUCK DEC", "SCAN POS", "SCAN AMT", "GRAIN SIZE", "FLT CUT", "FLT ENV", "STEREO", "DAMP" },
        { 0.30f, 0.25f, 0.45f, 0.30f, 0.70f, 0.55f, 0.40f, 0.40f }
    },
    [STR_22_EXT_IN_VOCODER_GATE] = {
        "EXT GATE",
        "[EXT IN] -> [ENV/GATE] * [WT1+2] -> [AMP]",
        { "EXT GAIN", "GATE THRESH", "CARRIER MIX", "WT1 PITCH", "WT2 PITCH", "ENV ATTACK", "ENV DECAY", "FLT CUT" },
        { 0.60f, 0.25f, 0.50f, 0.50f, 0.62f, 0.05f, 0.25f, 0.80f }
    }
};

#endif // CY3DS_STRUCTURES_H

```

Everything is now mapped end-to-end—from high-level sound design topologies and 3DS dual-screen UI layouts down to ready-to-wire C headers.