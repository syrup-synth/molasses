# Butter: design document

Matt's feature list for a 3DS drum and groove synth: CyDrums' best ideas, plus fixes for what holds CyDrums back. Each item has a status:

- ✅ = in Butter now
- 🔨 = being built
- ⬜ = not started
- ↔ = Butter does it differently, and why

Last checked: 7 Dec 2026 (Ulm/Braun 4×5 UI, Clip Launcher & MOLD Tier 3 engine).

Also in docs/: UI.md (the screen spec), SIGNAL_FLOW.md, PAGES.md, STRUCTURES.md and concept.png.

## 1. Core sound engine (per track)

| Feature | Status | Notes |
| --- | --- | --- |
| Dual wavetable oscillators | ✅ | OSC 1 (TONE page) and OSC 2 (O2 page), 64 tables each. |
| Start / end position, scan speed | ✅ | POS is where the scan settles, SCAN is how far it travels, SWEEP / SPEED is how fast. |
| Scan curve (linear / exp / log) | ✅ | 16 scan modes per oscillator, including FWD, EXP and LOG. |
| Scan direction (fwd, rev, ping-pong, one-shot, loop) | ✅ | FWD / REV are one-shot, SAW / RAMP loop, TRI is ping-pong. Also SINE, RANDOM, SMOOTH, STEP 2–8 and BOUNCE. |
| User wavetables | ✅ | 4 USER tables, saved with the session. `OSC > USER` samples mic/line-in; `OSC > RESMP` resamples 1 s of live output; `OSC > SD WT` (and `SELECT > WAV & SD`) picks `.wav` files (8/16/24-bit PCM or 32-bit float, mono/stereo) from `sdmc:/3ds/butter/wavetables/`. |
| Tick oscillator, 1–20 ms | ✅ | TICK, T.TONE and T.DEC on the O2 page. |
| Tick shapes (pulse, saw, burst, HF click) | ✅ | T.TYPE on SND > OSC > N/T: all 10 shapes (`SINE`, `PULSE`, `H.SAW`, `BURST`, `CLICK`, `SNAP`, `METAL`, `WOOD`, `ZAP`, `CRACK`). |
| Wavetable scan Retrigger ON/OFF | ✅ | `MOD > 4D+ > SCAN.R`: `RETR` (retriggers per hit) or `FREE` (free-running scan clock across hits so hats/perc evolve continuously). |
| Noise colours (white, pink, brown, band-pass / resonant) | ✅ | N.TYPE: `WHITE`, `PINK`, `BROWN`, `PURPLE`, `RES`, `CLK8` (stepped 8-bit clocked by `COLOR`). MODE adds LP / BP / HP, GB chip noise, 808 metal and bell. |
| 16–22 Sound Structures with 6–8 macros | ✅ | STR-01 to STR-22 follow docs/STRUCTURES.md, plus 8 extras. Each has 8 named macros and a signal-flow diagram. |
| Filter (LPF, HPF, BPF, notch, shelves) | ✅ | LPF HPF BPF LSF HSF PEQ NOTCH. |
| Filter AD envelope with invert | ✅ | F.ATK / F.DEC. F.ENV is bipolar, so turning it below centre inverts the envelope. |
| ADR amp envelope with curve | ✅ | AMP > ENV: A.ATK A.DEC A.REL CURVE. |
| Post-amp soft clip | ✅ | AMP > CLIP. |

## 2. "4D" expressive modulation

| Feature | Status | Notes |
| --- | --- | --- |
| Touch velocity (tap height) and pressure (slide while held) | ✅ | Matrix 4D mode. |
| Velocity → 2 targets | ✅ | `MOD > VEL` + Velocity threshold (`MOD > 4D+ > V.THRS`, p.62 — mod fires only above cutoff). |
| Pressure → 2 targets | ✅ | `MOD > PRESS` + Aftertouch slew (`MOD > 4D+ > A.SPD`, p.63 — 10 ms–1.2 s smoothing to eliminate resistive touchscreen jitter). |
| Loopable mod envelope / LFO | ✅ | `MOD > M.ENV` (`ONE` / `LOOP`, `M.DEC`, `M.DST`, `M.AMT`) + `MOD > M.ENV+` (`M.ATK`, `M.DEL` delay up to 2 s, and 2nd target `M.DST2` / `M.AMT2`). |
| 40+ targets | ✅ | 65 targets. |
| Gyro / accelerometer → pressure or macro | ✅ | `FXM > V/PRS > 4D+` (`TILT`: `OFF` / `PRESS` / `MFILT` / `XY`, plus `T.AMT` depth) feeds smoothed 3DS accelerometer tilt into track pressure, master filter, or 2D XY pad (alongside shake-to-mutate). |

## 3. Track architecture and mixing

| Feature | Status | Notes |
| --- | --- | --- |
| 8 tracks | ✅ | |
| Track 8 mono or 4-voice poly (chords) | ✅ | The POLY CHORD structure plays 4 voices from one note on any track. P-lock CHORD per step for changes. |
| Choke groups | ✅ | CHOKE A / B / C. |
| Glide / legato | ✅ | SND > MAC+ and CFG > VOICE. SLIDE steps glide; 808 SUB slides on its own. |
| Scale quantization for melodic tracks | ✅ | `NOTES` mode and `CFG > VOICE` now include 32 scales (all 12 originals + Raga 1–3, Arabic, Spanish, Gypsy, Min Gypsy, Egyptian, Hawaiian, Pelog, Hirajoshi, In-Sen, Iwato, Kumoi, Miyako, Ryukyu, Chinese, Whole Tone, Dim WH, 5th Int.). |
| 2 insert FX buses, 16–20 effects | ✅ | 22 effects + all 5 CyDrums EFX bus routing topologies on `EFX > ROUTE` (`PAR`, `SER` with `INS 1 -> INS 2`, `SER-M`, `PAR-M`, `SPLIT` with `INS 2` dry of reverb) synced to the top-screen diagram. |
| Global reverb send | ✅ | SEND to the Rings reverb and tape delay, Reverb `LO CUT` (`FXM > INSFX > RT/IN > RV.LO`, 40 Hz–1.28 kHz), and Reverb `PRE/POST` mute (`RV.MT`: `PRE` lets existing tails ring when `MUTE BUS` cuts `SEND`; `POST` kills wet return immediately). |
| Sidechain compressor | ✅ | SC key tracks duck other tracks scaled by each track's `SC.RCV` (`SND > AMP > DYN`, `0%..100%`) so individual tracks can receive full, partial, or zero sidechain ducking. |
| Mic / line-in through inserts, reverb and sidechain | ✅ | EFX > EXT: level, bus (DRY / E1 / E2, 12-bit), send. Headset mic works on the jack. |
| Master filter | ✅ | MF page. |
| Master compressor / limiter | ✅ | `FXM > MSTR > BUS`: `COMP` (GLUE up to hard), parallel master drive (`M.DRV` / `M.BLD`), sidechain (`DUCK`/`REL`), and `FX.DCK` (ducks reverb & delay returns under the sidechain key). |
| VariSpeed | ✅ | SONG page VARI and circle pad X bend tempo (-50%..+100%). `MSTR > DLY > VARI.P` switches `TEMPO` (tempo only) vs `TAPE` (pitch-linked ±1 octave tape deck across all engines). |
| Snip Loop (beat repeat) | ✅ | True 1-bar stereo audio-buffer Snip Loop (`PRF > XY/SN > SNIP` + `SELECT+X`): captures live post-FX audio, repeats `1/1`–`1/128` with click-free wrap crossfade, `DEPTH` slice gate, and `BAL` (`D63..CTR..W63`); hold `SELECT+X` + D-pad shifts slice length live. |
| Punch-In Performance FX (OP-XY / KO-II style) | ✅ | `PRF > XY/SN > PUNCH`: 8 momentary / latchable / step-recordable master FX (`TAPE STP`, `HALF-TM`, `REVERSE`, `HP SWEEP`, `LP DIVE`, `CRUSH`, `SCATTER`, `DUB WASH`) with per-pattern `punchLane` recording. |
| Performance Scenes A/B Morph (Octatrack / Rytm style) | ✅ | `PRF > XY/SN > SCENE`: capture Scene A & B snapshots, smoothly crossfade continuous track/synth/macro + FX params via touch crossfader or New 3DS C-stick X, respecting `caExcl` (`EX`). |
| Performance macros (Release All, Length All, Mute Bus, Control All, Color) | ✅ | `REL.ALL`, `LEN.ALL`, `MUTE.B`, `L+R` `CONTROL ALL` (respecting `EX`), and DrumBrute-style `COLOR` (`C` rail button / `SELECT+A` / hold `C` Color Paint). |
| Global Mute & audition-while-muted mode | ✅ | Tap = per-pattern mute (`MUTE`), Hold or `L + tap` = Global Mute (`GLOB`, amber — persists across pattern switches), `Y + tap` = `SOLO`. `CFG > SETUP > M.MODE` switches `PTN` (pads still play while muted) vs `SND` (all sound silent). |
| Per-pattern volume & master reset | ✅ | Draggable `P# VOL` bar, `BRN -/+` (`BRAIN` transpose), and `RST` (master reset every 16/32/48/64 steps) in `SEQ > CLIPS > CHAIN`. |

## 4. Step sequencer and generative tools

| Feature | Status | Notes |
| --- | --- | --- |
| 128 steps (8 pages × 16) | ✅ | Per-track length and note length (polymeters). |
| Step and real-time recording, tied notes | ✅ | Count-in and click. GATE / step OFF TIM give long notes. |
| P-lock any parameter, including the wavetable | ✅ | Direct step edit (`L + tap step`), trigless `LOCK` & `KILL` steps (`SEQ > LOCKS > STEP`), real-time motion recording, `MOTION SMOOTH` (incl. 303 `P_BCUT`), `BARS > SHAPE` lane stamping, full-fidelity Step `CPY`/`PST`, and `B + tap dial` to clear one parameter's locks. |
| Duplicate & extend sequence (`×2`), copy page, swap/move tracks | ✅ | `SEQ > GROOV > EDIT` has `LEN x2`, `LEN /2`, `CPY PG`, `SWP TK`, `CLR LCK`, `RIFF`; `GEN` has `SHF </>` and saved Euclidean generator (`EUC -/+/R` or `SELECT + D-Left/Right/B`). |
| Track transpose (`TRANSP` ±24 st) & `BRAIN` | ✅ | `SEQ > GROOV > TRANSP` (±24 st), `TUNE.Q` (`FREE`/`SEMI`/`SCALE`), and per-pattern `BRAIN` scale-degree transpose (`CHAIN > BRN`, `TRKS B+tap = BR`). |
| Non-destructive per-track `Q-TIZE` & Groove tables | ✅ | `SEQ > GROOV > Q-TIZE` (0–100% nudge scaling) + `FEEL > GROOVE` (`MPC54`, `MPC62`, `DILLA`, `DRUNK`, `PUSH`, `PULL`) + `AUTO FILL` (`2B..16B`). |
| Ratchets (1–8) & bouncing-ball modes | ✅ | `ROLL 1–8` + `R.MD`: `FLT`, `UP`, `DN`, `FLM` (22 ms grace), `ACC` (accel bounce), `DEC` (decel bounce), `OCT` (octave climb). |
| Nudge (micro-timing) | ✅ | ±45% of a step. |
| Probability, conditions & actions | ✅ | 0–100% per step + 21 trig conditions/actions (`1:2..4:4`, `1ST`, `FILL`, `PRE`, `OCT?`, `WT?`, `VEL?`, `RMP+`, `RMP-`, `LK12`). |
| Arpeggiator & live `CHAOS` density | ✅ | `SEQ > GROOV > FEEL`: scale/BRAIN-synced `ARP` (`UP`/`DN`/`U/D`/`RND`/`STRM`, `A.RT`, `A.SP`) + `CHAOS` live generative ghost-hit density knob. |
| 8×8 Clip & Scene Launcher | ✅ | `SEQ > CLIPS`: Ableton/FL per-track clip launching, sample-accurate launch quantize (`FREE`..`4B`), 5 trigger modes (`LATCH`/`HOLD`/`1-SH`/`LEGA`/`MRCH`), independent per-clip lengths, Capture Scene, drag-copy & `CHAIN` view. |
| Track swing & play directions | ✅ | Per-track swing + 9 directions (`FWD`, `REV`, `PING`, `PP2`, `RND`, `STUT`, `DRNK`, `SKIP`, `CONV`). |
| Humanize (timing and velocity drift) | ✅ | `SEQ > GROOV > DRIFT` humanizes both timing and velocity per hit. |
| Mutate / randomize | ✅ | `FUNC > MUTATE`, `GROOV > EDIT/GEN > MUTATE`, or console shake. |
| Pattern reload safety net | ✅ | `MARK` / `RELOAD` snapshots & restores sound/FX knobs **and** active pattern steps, locks, mutes, groove, arp, Euclid & punch lane. |

## 5. Dual-screen UI and ergonomics

| Feature | Status | Notes |
| --- | --- | --- |
| Live wavetable / scan display (top) | ✅ | A mini wave view of the selected track. |
| Structure block diagram (top) | ✅ | SND tab. Plus per-tab views: 2.5D wavetables, filter curve, mod slots, ADR, insert chain. |
| 8-track mixer graph + playheads | ✅ | Every track shows its own playhead and length. The MIX page has meters. |
| 7 parameter pages (CFG OSC SND FLT MOD AMP EFX) | ✅ | The cockpit: those 7 plus MIX, each in sub-pages. |
| 4 big dials per sub-page | ✅ | |
| 2×8 pad grid: steps / mute / velocity pads | ✅ | STEP, MUTE (Y = solo), 4D. |
| Hardware shortcuts (L p-lock, Y FUNC, X snip, circle pad vari / filter, D-pad rolls) | ✅ | Holding a step, the D-pad nudges and rolls it. Holding a 4D pad + D-pad triggers live clock-synced rolls (`1/8`–`1/64` + triplets); `L + tap 4D pad` (and `HOLD` in `PADS > NOTES`) latches notes/chords & pressure until tapped again or `B` pressed. |
| Cockpit `MIX` thick vertical faders | ✅ | `MIX > FADERS`: all 8 thick vertical track faders with integrated live meters, caps, and mute/solo badges right in the cockpit. |

## 6. Storage and connectivity

| Feature | Status | Notes |
| --- | --- | --- |
| Save / load projects | ✅ | 16 sessions from the START menu. |
| Save patterns, kits, patches (with tags), EFX chains | ✅ | `SELECT > SD LIBRARY` (`PRF > BRWS`): save/load/delete individual tagged Sound Patches (`KICK`/`SNARE`/`CLAP`/`HAT`/`BASS`/`PERC`/`SYNTH`/`FX` + live tag filter), full 8-track Kits, Patterns (with P-locks, patMute, patVol & groove), and EFX Chains in `sdmc:/3ds/butter/{patches,kits,patterns,efx}/`. |
| WAV export / stems / resample to wavetable | ✅ | `SELECT > WAV EXPORT & SD TABLES` exports 2-bar/4-bar stereo 16-bit WAV mixes and solo track stems to `sdmc:/3ds/butter/exports/`; `OSC > RESMP` resamples live output directly into `USER 1–4`. |
| Wireless MIDI | ✅ | RTP-MIDI and UDP over Wi-Fi, IR adapter, Web MIDI, clock in and out, SYRUP LINK. |
| Single-channel drum map (ch 10) | ✅ | GM notes, or C1 ROW (C1–G1 = tracks 1–8). |
| Per-track MIDI channels (ch 1–8) & editable note map | ✅ | `PRF > CFG > MIDI` (`NOTES`: `GM`, `C1 ROW`, or `CH 1-8` chromatic per-track channels + aftertouch) plus `M.NOTE` (`AUTO` or custom `C-1..G9` per-track MIDI IN/OUT note override). |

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


## Engine hardening (Dec 2026, from two code reviews)

- **Threads (3DS):** one `LightLock` serializes the audio thread's `engRender` and the UI / MIDI / LINK / tap updates, so a lock deleted mid-scan or a half-loaded song can't be read. Loaded locks pointing outside the song are dropped.
- **Anti-aliasing:** every wavetable has 5 band-limited levels (FFT-built at boot, rebuilt when a USER table changes); a voice reads the level for its pitch each control block. The 6-square cymbal uses polyBLEP. OD and FOLD drive (voice and insert) use first-order ADAA.
- **Zipper:** filter coefficients (the main SVF and every structure SVF) ramp per sample across each 16-sample control block.
- **Denormals:** a 1e-18 DC goes into the SVFs, the 303 ladder, Karplus-Strong, the ROOM / delays and the master reverb.
- **Sample rate:** the master reverb's lines scale with the running rate (the web runs at 44.1 / 48 kHz), so the room sounds the same as on the 3DS.
- **Tests:** `-Wall -Wextra -Werror`, every step fails the run, and CI runs the whole suite again under ASan + UBSan (`SAN=1 sh tests/run.sh`).
- **Not done, on purpose:** splitting engine.c / ui.c into more files (the `.inc` split already keeps structures and the cockpit apart; more files mostly adds headers), and per-instance state for the master FX (each exists once on the master bus; the inserts already keep their own state).

## CyDrums manual audit (Rev.1, 2 Dec 2026)

Reviewed the full 231-page Sonicware CyDrums manual (`TRK-020-UM-01-EN`) against the MOLA engine + cockpit and merged the missing items into sections 1–6 above. Highest-value next picks for Old 2DS hardware:

1. **Real-time P-Lock motion recording** (p.97): write dial moves + 4D pressure onto passing steps while `REC` + `PLAY` is active.
2. **5 EFX bus routing topologies + Reverb `LO CUT` / `PRE-POST` mute** (p.74–78): series (`INS 1 -> INS 2`), reverb in/out of MFX, and split `INS 2` dry of reverb, synced to the top-screen `EFX` diagram.
3. **Duplicate & extend sequence (`×2` length)** + **`RELEASE ALL` / `LENGTH ALL` / `MUTE BUS`** performance macros (p.41, 114–116).
4. **Cockpit D-Pad Roll on 4D pads** (p.30) + **Global Mute / audition-while-muted** (p.29, 153).
5. **4D mod polish**: `V-THRS` (velocity threshold, p.62), `A-SPD` (aftertouch slew for resistive touch, p.63), and Mod Env `DELAY` (p.64).
6. **Pitch-linked `VARI SPEED`** (±1 octave tape deck, p.115) & **1-bar audio-buffer Snip Loop** (p.81, ~512 KB stereo float buffer on 2DS).
