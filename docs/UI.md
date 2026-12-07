# Butter: UI/UX & Dual-Screen Architecture Design Document
**Target Hardware:** Old 2DS / 3DS / New 3DS (Top: 400×240 px | Bottom: 320×240 px Resistive Touch)  
**Core Engine:** Dual-Wavetable + Synth Drum & Groove Synthesizer (`MOLD` engine)  
**Implemented Architecture (Dec 2026, `src/cockpit.inc` & `src/ui.c`):** Ulm / Braun **4×5 2D Slideable Window** + Cycles-rendered matte hardware sprites + 4-bit AA **Inter Tight SemiBold ALL-CAPS** typography + **Read-Only Top-Screen 4×5 Spatial Compass** + **Syrup-Aligned Hardware Controls**

---

## 0. Implemented 4×5 2D Slideable Window Map (Current Shipped UI)

Replaced the earlier 8-tab dial-only prototype below with a clean, zero-collision **4-row × 5-column 2D Window** (`Window2DState` in `src/cockpit.inc`):

### Bottom Screen (320×240 px) — Tactile Control Surface
* **Left Quick-Jump Rail (`x=0..33`):**
  * **Corner Play / Pause keycap (`y=0..21`):** tap = play / pause / resume (`engTransport(2)`/`(1)`), hold = stop.
  * 4 stacked Row tabs (`y=24..155`, `33 px` each, `#0E0D0C` keycaps with `#E8B931` active bottom bar): **`SND`** | **`FXM`** | **`SEQ`** | **`PRF`**
  * Active Track box (`y=159..187`, filled with `TCOL[gTrk]`): tap cycles `TRK 01–08` + auditions
  * **`C` (COLOR) badge (`y=191..211`):** tap = live track COLOR (`+0.35` WT pos, `+0.65` drive); `L + step + C` = flip step COLOR; hold = **COLOR PAINT** mode (step taps flip COLOR without toggling triggers)
  * Pinned **`REC`** button (`y=214..237`): 0.35 s hold-to-arm progress guard (instant tap to disarm)
* **Top Quick-Jump Rail (`x=34..319`, `y=0..21`):** 5 symmetrical `57 px` tabs per row with micro-icons, sub-page indicator dots, and `#E8B931` active underline.
* **Page slider (`y=220..239`):** along the bottom of the viewport when a section has >1 page. Tap a page, or slide along it.
* **Ulm / Braun visual grammar:** warm graphite chassis (`#191816` / `#22211F` powder-coat texture), `#0E0D0C` black controls, `TCOL[gTrk]` 1 px viewport frame, white label boxes (`#E8E5DD`/`#141311`) inside the control area only, and Inter Tight SemiBold all-caps labels.
* **Active Viewport (`x=34..319`, `y=22..219`, or to `239` with one page):**
  * **Knobs** (`UI_FADER` and `UI_HBAR` slots): Blender Cycles matte-black rotary knobs (`SP_KNOB49`) with 11-point Braun radial ticks, `TCOL[gTrk]` pointer notch, white center value readout, and top-screen floating value overlay (`152×60`). Drag up / down anywhere on the square; or focus it and use L + Circle Pad (C-stick Y on New 3DS). **Double tap: back to default.** **`L+R` + drag: CONTROL ALL** (moves all 8 tracks by the same delta, skipping `EX` tracks). Grey knobs with an asleep tag (`FLT OFF`, `OSC2 0`, `NO DST`...) wake what they need on touch.
  * **Choices** (`UI_BTN` slots, `chKind()`): **2 values** = tap to toggle; **3–6 values** = up / down arrows with white value box between them; **7+ values** = caret opening the paged **Option Picker** (D-pad moves, `A` picks, `L`/`R` pages, `B` closes).
  * **FLT** and **AMP** are knob pages; their curves render on the top screen. `FLT` has `CUT`/`RES`/envelope knobs + `DRV` sub-page (`DRIVE`, `D.KIND`).
  * **Faders** stay where faders fit: `PRF > MIX` strips (with inline 25×25 matte pan knobs + `M`/`S` keycaps + `MSTR` strip), `SND > STRUC` macros `M1–M8`, and the horizontal `PRF > XY/SN > SCENE` A↔B crossfader.

| Row | Col 0 | Col 1 | Col 2 | Col 3 | Col 4 |
| --- | --- | --- | --- | --- | --- |
| **`SND`** | **`STRUC`** (4 mode btns + 8 vertical macros `M1–M8`) | **`OSC`** (`O1`, `O2`, `N/T` 6 noise types incl. `CLK8` + 10 tick shapes, `USR` mic/resample/SD `.wav`) | **`LAYR`** (`LYR`, `LYR+`, `DRM`, `303`) | **`FLT`** (`CUT`, `RES`, 8 types, env, `KEY` knobs + `DRV` page) | **`AMP`** (`ADR` knobs + `DYN` incl. `SC.RCV`) |
| **`FXM`** | **`M-ENV`** (2 targets + `M.DEL`) | **`V/PRS`** (`4D` + `4D+` incl. `V.THRS`, `A.SPD`, 3DS `TILT` & `T.AMT`) | **`INSFX`** (`INS` 1/2 + `RT/IN` 5 bus routings, `RV.LO`, `RV.MT`, Ext In, SC) | **`MSTR`** (`MSTR` + `DLY` + `BUS`: `COMP`, `M.DRV`, `M.BLD`, `DUCK`, `REL`, `FX.DCK`) | **`COLOR`** (Ensemble, Tape, Lo-Fi, Verb/Delay tone) |
| **`SEQ`** | **`STEPS`** (2×8 or 4×8 velocity-bar pads, 1–128 steps, `TRIG`/`LOCK`/`KILL`, `C` color badge) | **`LOCKS`** (`STEP`: `CLR`/`CPY`/`PST`, `ON` cycle `OFF/ON/LCK/KIL`, `R.MD` `FLT/UP/DN/FLM/ACC/DEC/OCT` + `BARS` with `SHAPE` wave stamp) | **`GROOV`** (`GROOV` 9 play orders `FWD..CONV`, `EDIT`, `GEN` Shift + saved Euclid, `FEEL`: `GROOVE`, `SMOOTH`, `BRAIN`, `A.FILL`, `ARP`, `A.RT`, `A.SP`, `CHAOS`) | **`TRKS`** (2×4 `TCOL` cards: meters, Pattern/Global Mute, Solo, `L+tap` Swap, `L+R+tap` `EX`, `B+tap` `BR`) | **`CLIPS`** (`CLIPS`: Ableton/FL 8×8 clip & scene launcher with per-clip lengths + `CHAIN`: P1–P8, `PAT VOL`, `BRN -/+`, `RST`, Song chain) |
| **`PRF`** | **`MIX`** (8 thick vertical faders + inline pan knobs + `M`/`S` + `MSTR` mute, plus `PAN/S`) | **`4D`** (8 velocity+pressure pads, 4×2: **XY**, **NOTE** 8 scale lanes + glide, **ROLL** 1/8..1/64; `L` HOLD latch; live REC of hits/notes/rolls/XY/glide) | **`XY/SN`** (**`XY`** 2D pad, **`SNIP`** 1-bar audio loop + perf macros, **`PUNCH`** 8 OP-XY momentary/latch/recordable Punch-In FX, **`SCENE`** Octatrack A/B crossfader morph + `EX` diff map) | **`BRWS`** (2×4 launcher: Kits, Song, Pads, XY, Link, Sessions, **SD Library**, WAV Export) | **`CFG`** (`SETUP`, `MIDI` incl. `CH 1-8` & per-track `M.NOTE`, `TAP`: Shake/Mic tap, `SENS`, `MUTATE`, `TUNE.Q`) |

### Top Screen (400×240 px) — Read-Only Telemetry & Spatial Compass
* **Header (`y=0..18`):** Cycles-rendered isometric Butter waffle/pat logo, Play/Pause indicator, persistent red `REC` badge, pattern (`P1..P8` + queued), BPM, `TCOL[gTrk]` track pill, `ROW>SEC` badge, Braun grille micro-dots, CPU %.
* **Top-Mid Band (`y=19..103`):**
  * **Left (`234 px`):** Context-aware visualizer (Structure block diagram, dual 2.5D Wavetables, Filter Bode curve, ADR + meters, 6-lane Mod bars, dynamic 5-topology EFX routing, 8×8 Clip Macro Matrix, or live Scope).
  * **Right (`162 px`):** Read-only **4×5 Spatial Compass Minimap** with snappy 3-frame eased active-cell highlight + sub-page indicator.
* **Centered Value Overlay (`152×60`):** Semi-transparent dark bezel showing large 2× parameter name + value during knob/fader/scene changes (auto-hides after 0.6 s).
* **Lower Half (`y=105..216`):** 8-track × 16-step live timeline with `#E8B931` playhead, note labels, slide bars, P-lock dots, clip slot/length readout, and right-edge `TCOL` peak meters.
* **Footer (`y=218..239`):** Context-sensitive Syrup key-hint pills (swapping to live `PARAM VAL — help` during edits) + compact live master scope.

### Syrup-Aligned Conflict-Free Hardware Controls
* **`X` / `ZR`:** Play / Stop | **`SELECT + X`:** Audio Snip Loop (`1/1`–`1/128`, + D-Pad shifts length live)
* **`Y` / `ZL`:** Record (0.35 s hold to arm, instant tap to disarm; `SELECT + Y` instant toggle)
* **`L` / `R` tap:** Slide Left / Right | **`L+R` + knob drag:** `CONTROL ALL` (skips `EX` tracks) | **`L` hold:** P-Lock (`L+tap step`), 4D HOLD latch, Global Mute, Clip Edit, or Swap Tracks (`SEQ > TRKS`) | **`R` hold + D-Pad Up/Down:** Jump Rows
* **`A`:** Audition Track | **`B`:** Back / Release Holds / `B+tap` control clears track locks / `B+tap` track card toggles `BR` (`BRAIN`)
* **`START`:** `FUNC` overlay (`COPY`/`PASTE`/`CLEAR`/`MUTATE`/`UNDO`/`REDO`/`FILL`/`TAP`/`MARK`/`RELOAD`/`SESS`/`PANIC`/`INIT PAT`; hold: Sessions)
* **`SELECT`:** Browser modal incl. **SD Library** (`PATCH`/`KIT`/`PAT`/`EFX` with 8 patch tags) | **`SELECT + L/R`:** Undo/Redo | **`SELECT + Up/Down`:** Next Pattern / Panic (`engPanic`)
* **Button-only `COLOR` & Euclid:** **`SELECT + A`:** toggle track `COLOR` (or step `COLOR` when editing a step) | **`SELECT + D-Left/D-Right`:** Euclid pulses `-` / `+` | **`SELECT + B`:** Euclid rotate
* **Circle Pad / C-Stick:** Circle Pad X/Y = VariSpeed / Master Filter (`L` + Circle Pad = fine-tune focused control); New 3DS C-Stick Y = adjust focused control, **C-Stick X = Scene A↔B crossfade** when `SCENE MORPH` is active.

---

## Original Prototype Notes (Historical Reference)

The sections below are the original early CY-3DS wireframe notes kept for reference:

## 1. User POV & Ergonomic Philosophy

### The "Two-Handed Cockpit" Model
Unlike desktop DAWs or knob-per-function hardware, a 3DS musician holds the console with two hands—or rests it on a desk using a stylus in their dominant hand. The UI must eliminate menu diving and tiny hitboxes while leveraging hardware controls for instantaneous muscle memory.

* **Left Hand (Hardware Anchor):** Thumb rests on the **Circle Pad** (live performance warp/filter) and **D-Pad** (step nudging, page switching, ratchet rolls); index finger rests on the **`L` Shoulder** (`P-LOCK` modifier).
* **Right Hand (Stylus / Action):** Stylus taps steps, drags virtual rotary dials, and plays the **4D Touch Pads**; thumb hits **`A/B/X/Y`** (`Trigger`, `Clear`, `Snip Loop`, `FUNC`) and **`R` Shoulder** (page cycling).
* **Eyes (Zero-Latency Feedback):** The **Top Screen** is strictly *read-only telemetry* (waveforms, signal flow, meters). The **Bottom Screen** is strictly *tactile control* (large touch targets, step pads, tabs). The user never has to look at the top screen to aim a stylus tap.

### Core Workflow Loop
1. **Select / Audition:** Tap a Track (`T1–T8`) or hit `A` to audition the sound.
2. **Sculpt:** Tap a top tab (`OSC`, `SND`, `FLT`, `MOD`, `AMP`, `EFX`) and sweep 1 of 4 large dials while watching the Top Screen visualize the DSP change in real time.
3. **Sequence:** Tap steps on the bottom 2×8 grid.
4. **Animate (P-Lock):** Hold `L` + tap a step + drag any dial to lock that parameter per step.
5. **Perform:** Use the Circle Pad (`VariSpeed`), `X` (`Snip Loop`), and `4D Pads` (Velocity + Pressure) live.

---

## 2. Global Persistent Chrome (Always Visible)

To prevent the user from ever getting lost in sub-menus, both screens maintain a fixed top/bottom header and footer.

### Top Screen (400×240 px)
* **Top Status Bar (20 px height):** `[PAT: A01] | [T1: KICK 01] | [STR-04: FM DRUM] | [126.0 BPM] [SWG: 54%]`
* **Main Canvas (200 px height):** Context-sensitive telemetry (changes automatically when the user switches bottom tabs).
* **Bottom Status Bar (20 px height):** `[P-LOCK: READY] | [CHOKE: GRP A] | [FX: SNIP 1/16] | [CPU: 42%]`

### Bottom Screen (320×240 px)
* **Top Page Bar (28 px height):** 7 high-contrast tabs: `[CFG] [OSC] [SND] [FLT] [MOD] [AMP] [EFX]`
* **Middle Parameter Zone (124 px height):** Up to 4 large touch dials/sliders (`64×64 px` hitboxes) + sub-page switcher pills.
* **Bottom Performance Matrix (88 px height):** 2×8 grid (`38×38 px` pads) with a mode toggle pill on the left edge (`[STEP]`, `[MUTE]`, `[4D PAD]`).

---

## 3. Screen-by-Screen Wireframes & Workflows

### Screen 1: `[OSC]` — Dual Wavetable, Noise & Tick Engine
**User Goal:** Shape the raw harmonic timbre, wavetable scan movement, and initial drum transient ("stick/beater" attack).

* **Top Screen (Telemetry):**
  * **Left/Center:** Dual 2.5D/2D wavetable cross-sections (`OSC 1` in Cyan, `OSC 2` in Amber) showing real-time **Start Pos**, **End Pos**, and a glowing playhead cursor tracing the scan curve on every trigger.
  * **Right:** Mini transient envelope preview showing the `Tick` impulse burst (1–20 ms) colliding with the `Noise` floor.
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[OSC 1]` | `[OSC 2]` | `[NOISE / TICK]`
  * **4 Virtual Dials (`OSC 1` & `OSC 2`):**
    1. `WAVE TABLE` (Tap to open SD card/factory browser; drag to scrub tables)
    2. `START POS` (0% – 100%)
    3. `END POS` (0% – 100%)
    4. `SCAN SPD/DIR` (Center = 0; Left = Reverse; Right = Forward; Hold `Y` for Curve/Loop mode)
  * **4 Virtual Dials (`NOISE / TICK`):**
    1. `NOISE COLOR` (White, Pink, Brown, Bandpass)
    2. `NOISE LVL` (0 – 127)
    3. `TICK TYPE` (Off, Pulse, Half-Saw, Burst, HF Click)
    4. `TICK LVL` (0 – 127)

---

### Screen 2: `[SND]` — Sound Structures (DSP Topologies)
**User Goal:** Quickly reconfigure how `OSC 1`, `OSC 2`, `Noise`, and `Tick` interact (e.g., switching from a sub-heavy 808 kick to a metallic FM hi-hat) without patching wires manually.

* **Top Screen (Telemetry):**
  * **Live Signal Flow Block Diagram:** Draws the exact routing of the active Structure (`1–22`). Highlighted paths pulse in brightness proportional to audio signal level.
  * *Example (`STR-04: FM BELL`):* `[OSC 1] --(FM Depth)--> [OSC 2] + [TICK] ---> [WAVEFOLD] ---> [OUT]`
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[MACRO 1-4]` | `[MACRO 5-8]`
  * **4 Virtual Dials (`MACRO 1-4`):**
    1. `STRUCTURE` (Large center/left selector dial: `01` to `22` with category badge)
    2. `MACRO 1` (Dynamically relabeled, e.g., `FM DEPTH` or `PITCH ENV`)
    3. `MACRO 2` (Dynamically relabeled, e.g., `RATIO` or `DECAY`)
    4. `MACRO 3` (Dynamically relabeled, e.g., `WAVEFOLD` or `CLAP BURST`)
  * **Workflow Tip:** Holding `Y (FUNC)` + turning `STRUCTURE` auditions the new structure automatically with a test trigger.

---

### Screen 3: `[FLT]` — Multi-Mode Filter & Filter Envelope
**User Goal:** Carve out frequency space in the mix or create resonant acid/zap sweeps.

* **Top Screen (Telemetry):**
  * **Interactive Bode Plot / Frequency Curve:** Displays real-time cutoff slope, resonance peak, and a ghosted dashed line showing the Filter Envelope's target excursion.
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[FILTER]` | `[FLT ENV]`
  * **4 Virtual Dials (`FILTER`):**
    1. `TYPE` (`LPF 24dB`, `LPF 12dB`, `HPF`, `BPF`, `NOTCH`, `PEAK EQ`)
    2. `CUTOFF` (20 Hz – 20 kHz)
    3. `RESONANCE` (0% – 100%)
    4. `PRE-DRIVE` (0 – +24 dB saturation into filter)
  * **4 Virtual Dials (`FLT ENV`):**
    1. `ATTACK` (0 ms – 2000 ms)
    2. `DECAY` (5 ms – 5000 ms)
    3. `ENV DEPTH` (-100% to +100% bipolar)
    4. `VEL > CUT` (Velocity-to-cutoff tracking)

---

### Screen 4: `[MOD]` — 4D Expression & Modulation Matrix
**User Goal:** Make static digital wavetables feel organic, velocity-reactive, and alive on every hit.

* **Top Screen (Telemetry):**
  * **Visual Patch Matrix & Live Mod Meters:** Shows active modulation assignments (`SOURCE ---> TARGET`) with real-time horizontal bipolar bars illustrating how much modulation is currently firing.
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[VELOCITY]` | `[PRESSURE]` | `[MOD ENV / LFO]`
  * **4 Virtual Dials (`VELOCITY` & `PRESSURE`):**
    1. `DEST 1` (40+ targets: `WT Pos`, `Scan Spd`, `FM Depth`, `Cutoff`, `Tick Lvl`, etc.)
    2. `DEPTH 1` (-100% to +100%)
    3. `DEST 2` (Secondary modulation destination)
    4. `DEPTH 2` (-100% to +100%)
  * **4 Virtual Dials (`MOD ENV / LFO`):**
    1. `MODE` (`One-Shot Env`, `Loop Env`, `Sync LFO`, `Free LFO`)
    2. `RATE / DEC` (Envelope decay time or LFO clock division)
    3. `DEST` (Target parameter)
    4. `DEPTH` (-100% to +100%)

---

### Screen 5: `[AMP]` — Amp Envelope, Saturation & Track Mix
**User Goal:** Control punch, tail length, low-end weight, and stereo placement.

* **Top Screen (Telemetry):**
  * **Left:** ADR Envelope contour graph with curve tension visualization.
  * **Right:** **8-Track Master Mixer Bridge** (Vertical peak meters for `T1–T8`, Mute/Solo badges, and orange sidechain ducking indicators).
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[ENVELOPE]` | `[MIX / BUS]`
  * **4 Virtual Dials (`ENVELOPE`):**
    1. `ATTACK` (0 ms – 1000 ms)
    2. `DECAY` (10 ms – 8000 ms)
    3. `RELEASE` (5 ms – 4000 ms)
    4. `CURVE / CLIP` (Log/Exp curve + post-amp soft-clip warmth)
  * **4 Virtual Dials (`MIX / BUS`):**
    1. `LEVEL` (0 – 127)
    2. `PAN` (`L64` – `C` – `R64`)
    3. `REV SEND` (0 – 127)
    4. `INSERT BUS` (`DRY`, `INS 1`, `INS 2`, `INS 1+2`)

---

### Screen 6: `[EFX]` — Insert Buses, Reverb, Sidechain & External In
**User Goal:** Glue the drum mix together, add grit/space, and route external audio.

* **Top Screen (Telemetry):**
  * **Bus Routing & Gain Reduction Meter:** Shows `INS 1`, `INS 2`, `REVERB`, `EXT IN` routing, plus a real-time **Sidechain Gain Reduction** meter pulsing in sync with the trigger track.
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[INSERTS]` | `[REV / SC]` | `[EXT / MASTER]`
  * **4 Virtual Dials (`INSERTS`):**
    1. `INS 1 TYPE` (Crusher, Ring Mod, Overdrive, Chorus, Comb, Delay, EQ)
    2. `INS 1 PARAM` (Primary effect depth/time)
    3. `INS 2 TYPE` (Effect algorithm selector)
    4. `INS 2 PARAM` (Primary effect depth/time)
  * **4 Virtual Dials (`REV / SC`):**
    1. `REV TIME` (Decay length)
    2. `REV MIX` (Global return level)
    3. `SC TRIGGER` (`OFF`, `T1`–`T8`, `EXT IN`)
    4. `SC DUCK AMT` (0% – 100% ducking depth)

---

### Screen 7: `[CFG]` — Sequencer, Voice Pooling & Generative Tools
**User Goal:** Set track step lengths for polyrhythms, configure Track 8 polyphony, and generate rhythmic variations.

* **Top Screen (Telemetry):**
  * **128-Step Overview Grid:** Miniature bird's-eye matrix of all 8 tracks across 8 pages (`1–128` steps) so the user can see song structure and polyrhythmic loop points at a glance.
* **Bottom Screen (Controls):**
  * **Sub-Tabs:** `[TRACK SEQ]` | `[GENERATIVE]` | `[VOICE / MIDI]`
  * **4 Virtual Dials (`TRACK SEQ`):**
    1. `LENGTH` (1 – 128 steps per track independently)
    2. `SCALE / DIV` (`1/16`, `1/8`, `1/32`, `1/16T`, `1/8T`)
    3. `SWING` (50% – 75% per track)
    4. `CHOKE GRP` (`OFF`, `GRP A`, `GRP B`, `GRP C`, `GRP D`)
  * **4 Virtual Dials (`GENERATIVE`):**
    1. `STEP PROB` (10% – 100% probability for selected step or whole track)
    2. `HUMANIZE` (Micro-timing & velocity randomization amount)
    3. `MUTATE` (Tap/turn to randomize parameters within musical bounds)
    4. `RELOAD` (One-tap revert to saved pattern state)
  * **4 Virtual Dials (`VOICE / MIDI`):**
    1. `VOICE MODE` (`MONO`, `LEGATO`, `POLY-4` [for Track 8 chords])
    2. `GLIDE` (0 – 127 portamento time)
    3. `MIDI MODE` (`CH 1-8` per track or `CH 10 DRUM MAP`)
    4. `EXT IN ROUTE` (`OFF`, `THRU`, `INS 1`, `SC DUCK`)

---

## 4. Bottom 2×8 Matrix Modes (Tactile Pad Workflow)

The bottom `88 px` of the touchscreen adapts to what the user is doing without leaving the current sound-design page:

1. **`[STEP]` Mode (Sequencer):**
   * Displays 16 steps for the active page (`PG 1–8`).
   * **Color Coding:** Off = Dark Slate; Active Trigger = Cyan; Parameter-Locked (`P-LOCK`) Step = Glowing Amber; Active Playhead = White Flash.
   * **Interaction:** Tap to toggle step; Hold `L` + Tap Step to inspect/edit P-Locks; Hold Step + D-Pad Left/Right to nudge micro-timing; Hold Step + D-Pad Up/Down to add sub-step ratchets (`2x–8x`).
2. **`[MUTE]` Mode (Live Arrangement):**
   * **Top Row (Pads 1–8):** Select Active Track (`T1–T8`) for editing.
   * **Bottom Row (Pads 9–16):** Instant Mute/Unmute toggles for `T1–T8` (Hold `Y` + Tap to Solo).
3. **`[4D PAD]` Mode (Expressive Finger Drumming):**
   * 8 large vertical pads (`T1–T8`).
   * **Vertical Strike Position (Y-Axis):** Tapping near the top = soft velocity (`10–40`); tapping near the bottom = hard velocity (`100–127`).
   * **Hold & Slide (Aftertouch):** Sliding the stylus vertically while holding a pad continuously modulates `Pressure` (morphing wavetable position or filter cutoff mid-note).

---

## 5. Visual Design & Color Tokens (3DS LCD Optimization)

Because the 3DS screens are `240p` non-OLED panels, high contrast and crisp 1-pixel borders are essential for readability:

* **Background Canvas:** Deep Charcoal (`#12161F`) — reduces glare and maximizes contrast.
* **Panel Surfaces:** Slate Navy (`#1C2331`) with `1px` border (`#2E3A50`).
* **Primary Active / Osc 1 / Step On:** Electric Cyan (`#00E5FF`).
* **Secondary / Osc 2 / P-Lock Active:** Warm Amber (`#FF9100`).
* **Modulation / Sidechain / Alert:** Magenta-Coral (`#FF3D71`).
* **Typography:** Crisp bitmap/pixel-aligned sans-serif (`8px` minimum cap height for labels, `12px` bold for active parameter values) to prevent sub-pixel blurring on the 400×240 top display.