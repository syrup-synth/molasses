Here is the updated sub-page mapping for those 6 missing areas, followed by a clean C header layout (`cy3ds_engine.h`) you can drop straight into your 3DS project alongside `main.c`.

---

### 1. Updated Sub-Page & Modal Mapping

* **`CFG` Page (3 Sub-Pages):**
* *Sub-page 1 (Sequence):* `Length (1–128)` | `Step Div` | `Swing %` | `Choke Group`
* *Sub-page 2 (Generative):* `Probability %` | `Humanize` | `Mutate Amt` | `Seed/Trigger`
* *Sub-page 3 (Voice & Pitch):* `T8 Poly Mode (Mono/4-Poly)` | `Scale` | `Root Note` | `Glide Time`


* **`MOD` Page (3 Sub-Pages):**
* *Sub-page 1 (Velocity/Pressure):* `Vel Target` | `Vel Depth` | `Press Target` | `Press Depth`
* *Sub-page 2 (Mod Env/LFO):* `Attack` | `Decay` | `Target` | `Loop/One-Shot`
* *Sub-page 3 (3DS Gyro/Tilt):* `Gyro X Target` | `Gyro X Depth` | `Gyro Y Target` | `Gyro Y Depth`


* **`AMP` Page (3 Sub-Pages):**
* *Sub-page 1 (Amp Env):* `Attack` | `Decay` | `Release` | `Curve Shape`
* *Sub-page 2 (Pan & Sends):* `Track Pan` | `Soft Clip Drive` | `Reverb Send` | `Insert Bus (Dry/I1/I2)`
* *Sub-page 3 (Sidechain & Bus):* `SC Key Send (0/1)` | `SC Duck Recv (0–100%)` | `Ins 1->2 Serial` | `Legato (0/1)`


* **`MIX` Tab (3 Sub-Pages):**
* *Sub-page 1 (Tracks 1–4):* `T1 Vol` | `T2 Vol` | `T3 Vol` | `T4 Vol`
* *Sub-page 2 (Tracks 5–8):* `T5 Vol` | `T6 Vol` | `T7 Vol` | `T8 Vol`
* *Sub-page 3 (Ext & Master):* `Ext In Gain` | `Ext Bus (Dry/I1/I2)` | `Master Filter` | `Master Limiter`


* **Step Hold Context Override (When holding any Step `1–128`):**
* Hijacks the 4 touch dials to: `Step Velocity` | `Micro-Timing (-50..+50)` | `Ratchet (1x–8x)` | `Probability (10–100%)`


* **`SELECT` Button Full-Screen Browser Overlay:**
* 4 tabs (`DRUMKIT`, `PATCH SEARCH`, `PROJECT/SONG`, `EXPORT/SD`) navigated with `D-Pad` + `A` to load/tag/bounce `.wav`.



---

### 2. Starter C Header (`cy3ds_engine.h`)

```c
#ifndef CY3DS_ENGINE_H
#define CY3DS_ENGINE_H

#include <stdint.h>
#include <stdbool.h>

#define CY3DS_NUM_TRACKS      8
#define CY3DS_MAX_STEPS       128
#define CY3DS_NUM_STRUCTURES  22
#define CY3DS_STR_MACROS      8

typedef enum {
    SCAN_DIR_FWD = 0,
    SCAN_DIR_REV,
    SCAN_DIR_PINGPONG,
    SCAN_DIR_ONESHOT_FWD,
    SCAN_DIR_ONESHOT_REV
} ScanDirection;

typedef enum {
    CURVE_LINEAR = 0,
    CURVE_EXP,
    CURVE_LOG
} EnvCurve;

typedef enum {
    BUS_DRY = 0,
    BUS_INSERT_1,
    BUS_INSERT_2
} TrackBus;

typedef enum {
    PAD_MODE_STEP = 0,
    PAD_MODE_4D_PLAY,
    PAD_MODE_TRACK_MUTE
} BottomPadMode;

typedef enum {
    PAGE_CFG = 0,
    PAGE_OSC,
    PAGE_SND,
    PAGE_FLT,
    PAGE_MOD,
    PAGE_AMP,
    PAGE_EFX,
    PAGE_MIX,
    PAGE_COUNT
} UiPage;

typedef struct {
    int16_t wt_bank;        // -1 = user SD wavetable index, >=0 = ROM bank
    int16_t wt_index;       // Frame/table slot
    float   start_pos;      // 0.0f .. 1.0f
    float   end_pos;        // 0.0f .. 1.0f
    float   scan_speed;     // Hz or phase/sec
    ScanDirection scan_dir;
    EnvCurve scan_curve;
} WtOscParams;

typedef struct {
    uint8_t  noise_type;    // 0=White, 1=Pink, 2=Brown, 3=Bandpass
    float    noise_level;   // 0.0f .. 1.0f
    uint8_t  tick_type;     // 0=Pulse, 1=HalfSaw, 2=Burst, 3=HFClick
    float    tick_ms;       // 1.0f .. 20.0f
    float    tick_level;    // 0.0f .. 1.0f
} AuxGenParams;

typedef struct {
    uint8_t  structure_id;              // 0 .. CY3DS_NUM_STRUCTURES - 1
    float    macros[CY3DS_STR_MACROS];  // Context-mapped by structure_id
} SoundStructureParams;

typedef struct {
    uint8_t  flt_type;      // LPF, HPF, BPF, Notch, LowShelf, HighShelf
    float    cutoff;        // Normalized or Hz
    float    resonance;     // 0.0f .. 1.0f
    float    drive;         // 0.0f .. 1.0f
    float    env_atk;
    float    env_dec;
    float    env_amt;       // -1.0f .. +1.0f
} FilterParams;

typedef struct {
    uint16_t vel_target;
    float    vel_amt;
    uint16_t press_target;
    float    press_amt;
    uint16_t mod_env_target;
    float    mod_env_amt;
    float    mod_atk;
    float    mod_dec;
    bool     mod_loop;
    uint16_t gyro_x_target;
    float    gyro_x_amt;
    uint16_t gyro_y_target;
    float    gyro_y_amt;
} ModParams;

typedef struct {
    float    amp_atk;
    float    amp_dec;
    float    amp_rel;
    EnvCurve amp_curve;
    float    level;         // 0.0f .. 1.0f
    float    pan;           // -1.0f .. +1.0f
    float    drive;         // Soft clip / saturation
    TrackBus bus;
    float    reverb_send;   // 0.0f .. 1.0f
    bool     sc_key_send;   // Triggers master sidechain ducking
    float    sc_duck_recv;  // 0.0f .. 1.0f
    uint8_t  choke_group;   // 0 = none, 1..4 = group ID
    bool     glide_on;
    float    glide_time;
    bool     legato_on;
    bool     poly_4_mode;   // Enabled on Track 8 for chords/poly voices
} TrackSoundPatch;

typedef struct {
    bool     active;
    uint8_t  note;          // MIDI note / pitch index
    uint8_t  velocity;      // 0 .. 127
    int8_t   micro_timing;  // -50 .. +50
    uint8_t  ratchet;       // 1 .. 8 sub-steps
    uint8_t  probability;   // 10 .. 100 (%)
    // Optional per-step parameter lock (e.g. WT index or cutoff override)
    bool     has_plock;
    uint16_t plock_target;
    float    plock_value;
} SequencerStep;

typedef struct {
    uint16_t      length;       // 1 .. CY3DS_MAX_STEPS
    float         swing;        // 0.50f .. 0.75f
    float         humanize;     // 0.0f .. 1.0f
    uint8_t       scale_id;
    uint8_t       root_note;
    bool          muted;
    bool          solo;
    SequencerStep steps[CY3DS_MAX_STEPS];
} TrackSequence;

typedef struct {
    float         bpm;
    uint8_t       active_track;
    UiPage        active_page;
    uint8_t       active_subpage;
    BottomPadMode pad_mode;
    bool          plock_held;     // L button held
    bool          func_held;      // Y button held
    bool          snip_loop_on;   // X button held
    float         varispeed;      // 0.5f .. 2.0f (Circle Pad X)
    float         master_filter;  // -1.0f (LPF) .. +1.0f (HPF) (Circle Pad Y)
} EngineState;

#endif // CY3DS_ENGINE_H

```

Would you like to flesh out the `SoundStructureParams` enum/table next so each of the 22 structures explicitly defines which macro slot (`0–7`) maps to which DSP parameter?