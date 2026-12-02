# Molasses: design document

Matt's feature list for a 3DS drum and groove synth: CyDrums' best ideas, plus fixes for what holds CyDrums back. Each item has a status:

- ✅ = in Molasses now
- 🔨 = being built
- ⬜ = not started
- ↔ = Molasses does it differently, and why

Last checked: 2 Dec 2026.

## 1. Core sound engine (per track)

| Feature | Status | Notes |
| --- | --- | --- |
| Dual wavetable oscillators | ✅ | OSC 1 (TONE page) and OSC 2 (O2 page), 64 tables each. |
| Start / end position, scan speed | ✅ | POS is where the scan settles, SCAN is how far it travels, SWEEP / SPEED is how fast. |
| Scan curve (linear / exp / log) | ✅ | 16 scan modes per oscillator, including FWD, EXP and LOG. |
| Scan direction (fwd, rev, ping-pong, one-shot, loop) | ✅ | FWD / REV are one-shot, SAW / RAMP loop, TRI is ping-pong. Also SINE, RANDOM, SMOOTH, STEP 2–8 and BOUNCE. |
| User wavetables from SD (.wav) | ⬜ | Planned: load `sdmc:/3ds/molasses/tables/*.wav` into USER slots, and sample the mic into a USER table. |
| Tick oscillator, 1–20 ms | ✅ | TICK, T.TONE and T.DEC on the O2 page. |
| Tick shapes (pulse, saw, burst, HF click) | ⬜ | Only a sine tick so far. The spare O2-page slot is reserved for a T.TYPE knob. |
| Noise colours (white, pink, brown, band-pass / resonant) | ✅ | N.TYPE: WHITE PINK BROWN PURPLE RES. MODE adds LP / BP / HP, GB chip noise, 808 metal and bell. |
| 16–22 Sound Structures with 6–8 macros | 🔨 | 22 written: 5 kicks, 3 snares, 2 claps, rim, 6 metal, tom, membrane, pluck, synth, zap. Each has 8 named macros. |
| Filter (LPF, HPF, BPF, notch, shelves) | ✅ | LPF HPF BPF LSF HSF PEQ are done. NOTCH is ⬜. |
| Filter AD envelope with invert | ✅ | F.ATK / F.DEC. F.ENV is bipolar, so turning it below centre inverts the envelope. |
| ADR amp envelope with curve | 🔨 | AMP page: A.ATK A.DEC A.REL CURVE. |
| Post-amp soft clip | 🔨 | AMP page: CLIP. DRIVE (4 types) already runs after the envelopes. |

## 2. "4D" expressive modulation

| Feature | Status | Notes |
| --- | --- | --- |
| Touch velocity (tap height) and pressure (slide while held) | ⬜ | Next, on the PADS page. |
| Velocity → 2 targets | 🔨 | MOD page: V1 / V2. |
| Pressure → 2 targets | 🔨 | MOD page: P1 / P2. Sources are MIDI poly aftertouch, channel pressure and pad slides. |
| Loopable mod envelope / LFO | 🔨 | M.LOOP: ONE or LOOP. One target now. A second target (M2) is ⬜. |
| 40+ targets | 🔨 | 65 targets. Wavetable index, positions, scan, tick, FM, cutoff and all 8 macros move live. |
| Gyro / accelerometer → pressure or macro | ⬜ | Shake-to-mutate already uses the accelerometer. TILT as a pressure source is planned. |

## 3. Track architecture and mixing

| Feature | Status | Notes |
| --- | --- | --- |
| 8 tracks | ✅ | |
| Track 8 mono or 4-voice poly (chords) | ⬜ | Planned: a CHORD knob, a chord per step, and up to 4 voices. |
| Choke groups | ✅ | CHOKE A / B / C. |
| Glide / legato | 🔨 | SND page: LEGATO, GLIDE. SLIDE steps glide too. The 303 layer already slides. |
| Scale quantization for melodic tracks | ✅ | The pads' NOTES mode has 12 scales, a key and an octave. |
| 2 insert FX buses, 16–20 effects | 🔨 | E1 / E2 each pick from 10 effects. Going to 22: overdrive, fuzz, EQ, delay, ping-pong, LP / HP, comb, room, tremolo, autowah, decimate. |
| Global reverb send | ✅ | SEND to the Rings reverb and the tape delay. |
| Sidechain compressor | ✅ | SC key tracks duck everything else. Per-target ducking (any track → any track) is ⬜. |
| Mic / line-in through inserts, reverb and sidechain | ⬜ | Planned: an INPUT on the MFX page with level, bus (DRY / E1 / E2) and 12-bit. |
| Master filter | ✅ | MF page. |
| Master compressor / limiter | ↔ | A fixed glue compressor and soft clipper. An amount knob is planned. |
| VariSpeed | ✅ | SONG page VARI. |
| Snip Loop (beat repeat) | ↔ | Sequencer STUTTER, 1/4 to 1/32. An audio-buffer snip on X is planned with the button map. |

## 4. Step sequencer and generative tools

| Feature | Status | Notes |
| --- | --- | --- |
| 128 steps (8 pages × 16) | ✅ | Per-track length and note length (polymeters). |
| Step and real-time recording, tied notes | ✅ | Count-in and click. GATE / step OFF TIM give long notes. |
| P-lock any parameter, including the wavetable | ✅ | In step edit every sound knob locks, TABLE included, so one track can play a kit. |
| Ratchets (2, 3, 4, 6, 8) | ✅ | ROLL 1–8. |
| Nudge (micro-timing) | ✅ | ±45% of a step. |
| Probability | ✅ | 0–100% per step, plus Elektron-style trig conditions. |
| Track swing | ✅ | |
| Humanize (timing and velocity drift) | 🔨 | SEQ page DRIFT does timing. Velocity drift is ⬜. |
| Mutate / randomize | ✅ | Shake to mutate the track. A FUNC randomize is planned with the button map. |
| Pattern reload safety net | ✅ | MARK / REVERT. Y-hold reload is planned with the button map. |

## 5. Dual-screen UI and ergonomics

| Feature | Status | Notes |
| --- | --- | --- |
| Live wavetable / scan display (top) | ✅ | A mini wave view of the selected track. |
| Structure block diagram (top) | ⬜ | Planned for the SND page. |
| 8-track mixer graph + playheads | ✅ | Every track shows its own playhead and length. The MIX page has meters. |
| 7 parameter pages (CFG OSC SND FLT MOD AMP EFX) | ↔ | Molasses has more, smaller pages (TN O2 FL SH SN AM MD …), 16 knobs on each. SND, AMP and MOD are being added. |
| 4 big dials per sub-page | ↔ | 8 knobs per row, 2 rows. The strip scrolls. |
| 2×8 pad grid: steps / mute / velocity pads | ↔ | PADS page (drums or notes). Steps are on the top screen. Mute / solo is on MIX. |
| Hardware shortcuts (L p-lock, Y FUNC, X snip, circle pad vari / filter, D-pad rolls) | 🔨 | Switching to the doc's button map. |

## 6. Storage and connectivity

| Feature | Status | Notes |
| --- | --- | --- |
| Save / load projects | ✅ | 16 sessions from the START menu. |
| Save patterns, kits, patches (with tags), EFX chains | ⬜ | Kits are presets only for now. |
| WAV export / stems / resample to wavetable | ⬜ | |
| Wireless MIDI | ✅ | RTP-MIDI and UDP over Wi-Fi, IR adapter, Web MIDI, clock in and out, SYRUP LINK. |
| Single-channel drum map (ch 10) | ✅ | GM notes, or C1 ROW (C1–G1 = tracks 1–8). |
| Per-track MIDI channels (ch 1–8) | ⬜ | |

---

## The original list (Matt)

Here is a focused, prioritized feature list tailored for a **Nintendo 3DS Drum & Groove Synthesizer** built around your existing dual-wavetable oscillator engine—combining the best of CyDrums with upgrades that directly solve its limitations and take advantage of the 3DS hardware.

---

### 1. Core Sound Engine (Per Track)

* **Dual Wavetable Oscillators (Your Engine):**
* Independent **Start Pos**, **End Pos**, **Scan Speed**, **Scan Curve** (linear/exp/log), and **Scan Direction** (Forward, Reverse, Ping-Pong, One-Shot, Loop).
* **User Wavetable Support (SD Card):** Load custom `.wav` single-cycle/wavetable strips from `sdmc:/` (fixing CyDrums' factory-only lock).


* **Transient & Noise Layers:**
* **Tick Oscillator:** Micro-impulses (1–20 ms) with selectable shapes (Pulse, Saw, Burst, HF Click) for punchy drum attacks.
* **Multi-Color Noise:** White, Pink, Brown, and Bandpass/Resonant modes for snare wires, claps, and hi-hat sizzle.


* **16–22 Curated "Sound Structures":**
* Pre-wired DSP routing topologies (Kick pitch-envelope + wavefolder, Snare body + clap burst generator, FM/Ring-Mod metallic percussion, Sub/808 bass, Poly-Chord synth) that dynamically map 6–8 macro parameters to the active structure.


* **Per-Voice Filter & Amp:**
* 6-mode filter (LPF, HPF, BPF, Notch, Low/High Shelf) with dedicated AD envelope + invert switch.
* ADR Amp envelope with adjustable curve + post-amp soft-clip/saturation stage (for heavy low-end weight).



### 2. "4D" Expressive Modulation

* **Touch-Simulated Velocity & Aftertouch:**
* In **Pad Play Mode**, vertical tap position sets **Velocity** (0–127) and vertical drag/hold sends continuous **Pressure/Aftertouch**.


* **Modulation Matrix:**
* **Velocity** (2 targets), **Pressure/Aftertouch** (2 targets), and a **Loopable Mod Envelope / LFO** (2 targets).
* Over 40 targets including **Wavetable Index**, **Start/End Pos**, **Scan Speed**, **Tick Level**, **FM Depth**, and **Filter Cutoff**.


* **3DS Sensor Modulation (Bonus):**
* Optional toggle to map **Gyroscope / Accelerometer** tilt to Pressure/Macro modulation for live dub/glitch performance.



### 3. Track Architecture & Mixing

* **8 Tracks with Flexible Voice Pooling:**
* Tracks 1–7 monophonic for drums/bass; Track 8 switchable between **Mono** or **4-Voice Polyphonic** (stealing/pooling voices for chords/pads—a huge upgrade over CyDrums).


* **Choke Groups & Scales:**
* Assignable mute/choke groups (e.g., closed hat cuts open hat), **Glide/Portamento**, **Legato**, and scale quantization for melodic tracks.


* **Bus & Effects Architecture:**
* **2 Insert FX Buses:** 16–20 DSP effects (Bitcrusher, Sample Rate Reducer, Ring Mod, Overdrive, Chorus, Flanger, Delay, Comb Filter, EQ).
* **Global Reverb Send** + **Sidechain Compressor** (any track can trigger ducking on any other track).
* **External Mic / Line-In Routing:** Route the 3DS mic or headset input into Insert FX, Reverb, and Sidechain ducking.
* **Master Performance Bus:** Master Filter, Master Compressor/Limiter, **VariSpeed** (tape pitch/tempo warp), and **Snip Loop** (real-time audio buffer stutter/beat repeat).



### 4. Step Sequencer & Generative Tools

* **128-Step Sequencer (8 Pages × 16 Steps):**
* Step recording, real-time pad recording, and tied/long notes.


* **Full Parameter Locking (`P-Locks`):**
* Lock *any* parameter per step—including **Wavetable Selection** (allowing full multi-drum kits on a single track).


* **Micro-Timing & Ratchets:**
* Sub-step repeats/ratchets (2x, 3x, 4x, 6x, 8x) and unquantized step nudge offsets.


* **Generative Engine:**
* Per-step **Probability** (10%–100%), **Track Swing**, **Humanize** (subtle timing/velocity drift), and **Mutate/Randomize** (with instant Pattern Reload safety net).



### 5. 3DS Dual-Screen UI & Ergonomics

* **Top Screen (400×240) — Visual Feedback:**
* Live dual-wavetable waveform/scan cursor display.
* Visual DSP block diagram of the currently selected **Sound Structure** so you immediately see how Osc 1, Osc 2, Noise, Tick, and FM interact.
* 8-track horizontal mixer bar graph + step playhead overview.


* **Bottom Screen (320×240) — Tactile Surface:**
* Top tab bar for the 7 parameter pages (`CFG`, `OSC`, `SND`, `FLT`, `MOD`, `AMP`, `EFX`).
* 4 large touch dials per sub-page (paired with Circle Pad fine-tuning).
* Bottom 2×8 pad grid switching seamlessly between **16 Steps**, **Track Select/Mute**, and **8 Velocity/Pressure Drum Pads**.


* **Hardware Shortcuts:**
* `L` = Hold for **P-Lock**; `Y` = **FUNC** (Copy/Paste/Randomize/Reload); `X` = **Snip Loop**; `Circle Pad` = **VariSpeed / Master Filter**; `D-Pad + Pad` = **Instant Ratchet Roll**.



### 6. Storage & Connectivity

* **SD Card (`sdmc:/`) Management:**
* Save/load **Projects**, **Patterns**, **DrumKits**, **Sound Patches** (with searchable tags like *Kick, Snare, Hat, Bass, Perc, FX*), and **EFX Chains**.


* **WAV Export / Resampling:**
* Bounce patterns or individual stems directly to `.wav` on the SD card, or resample internal output back into a user wavetable.


* **Sync & MIDI:**
* Wireless UDP/NetMIDI or serial/link sync, supporting both **Per-Track Channels (Ch 1–8)** and a **Single-Channel Drum Map (Ch 10)** mode.

