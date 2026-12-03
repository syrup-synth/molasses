Here is the end-to-end signal routing workflow for the **CY-3DS** synthesizer, broken down into the **Per-Voice DSP Engine**, the **16–22 Sound Structure Topologies**, and the **8-Track Mixer & Bus Architecture** (including external input and sidechain paths).

---

### 1. Master Signal Flow Overview (Voice-to-Output)

```text
[TRACK 1-8 VOICE ENGINE]
  ├── Sound Sources: [Osc 1 (WT)] + [Osc 2 (WT)] + [Noise Gen] + [Tick Osc]
  │         │
  │         ▼
  ├── [SOUND STRUCTURE ROUTING MATRIX (STR 01–22)]
  │     (Sub-paths: Pitch Env, FM/Cross-Mod, Wavefolder, Clap Burst Env)
  │         │
  │         ▼
  ├── [MULTI-MODE FILTER] ◄── [Filter AD Env] + [Vel / Press / Mod Env]
  │         │
  │         ▼
  ├── [AMP VCA + SOFT CLIPPER] ◄── [Amp ADR Env]
  │         │
  └─────────┼─────────────────────────────────────────────────────────┐
            │ (Per-Track Bus Routing)                                 │
            ▼                                                         ▼
   ┌────────┴────────┬──────────────────┐                  [SIDECHAIN TRIGGER]
   ▼                 ▼                  ▼                             │
[DRY BUS]     [INSERT FX 1]      [INSERT FX 2]                        │
   │                 │                  │                             │
   │                 └────────┬─────────┘                             │
   │                          ▼                                       │
   ├──────────────────────────┤                                       │
   │                          ├──► [REVERB SEND] ──► [GLOBAL REVERB]  │
   │                          │                            │          │
   ▼                          ▼                            ▼          │
[8-CH STEREO MIXER SUM] ◄─────┴────────────────────────────┘          │
   ▲                                                                  │
   │ (External Mic / Headset Line-In ──► Optional Insert 1/2)         │
   │                                                                  │
   ▼                                                                  ▼
[SIDECHAIN COMPRESSOR] ◄──────────────────────────────────────────────┘
   │
   ▼
[MASTER FILTER] ──► [DELAY + REVERB RETURNS] ──► [SNIP LOOP BUFFER] ──► [CLICK] ──► [COLOR] ──► [MASTER COMP + SOFT CLIP + VOL] ──► [TAPE VARISPEED RESAMPLER] ──► [3DS STEREO OUT]

(The master filter sits after the delay/reverb in the PARALLEL and SERIES routings. TAPE VariSpeed resamples the whole
output, so voices, delay, reverb, Snip Loop and the clock bend together; TEMPO VariSpeed only moves the clock.
Voice order as built: sources -> FILTER -> DRIVE -> CRUSH -> AMP CLIP. MIX fader, pan and send follow notes that are
already sounding, glided over 16 samples; master levels, insert knobs and the master filter glide too.)

```

---

### 2. Stage 1: Per-Voice Sound Structure Topologies (`SND` Page)

Instead of hardwiring oscillators into a single mixer, each voice routes its 4 raw generators (**Osc 1**, **Osc 2**, **Noise**, **Tick**) through a selectable **Structure Algorithm** before hitting the main Filter.

* **Topology A — Dual-Osc Subtractive / Bass (`STR-01` to `STR-04`):**
```text
[Osc 1] ──► [Pitch Env 1] ──┐
[Osc 2] ──► [Pitch Env 2] ──┼──► [Pre-Filter Wavefolder/Drive] ──► [Main Filter]
[Tick ] ────────────────────┤
[Noise] ────────────────────┘

```


* *Use Case:* 808 kicks, sub basses, synth stabs (supports Glide/Legato).
* *Macro Mappings:* `Pitch Decay`, `Pitch Depth`, `Osc 1/2 Balance`, `Wavefold Amt`.


* **Topology B — 2-Op FM / Phase Mod Percussion (`STR-05` to `STR-10`):**
```text
[Osc 2 (Modulator)] ──► [FM Env] ──► (Modulates Phase/Freq) ──► [Osc 1 (Carrier)] ──┐
[Tick ] ────────────────────────────────────────────────────────────────────────────┼──► [Main Filter]
[Noise] ────────────────────────────────────────────────────────────────────────────┘

```


* *Use Case:* Metallic hi-hats, FM snares, cowbells, bells, zaps.
* *Macro Mappings:* `FM Ratio`, `FM Index`, `FM Decay`, `Feedback`.


* **Topology C — Ring-Mod & Cross-Mod (`STR-11` to `STR-15`):**
```text
[Osc 1] ──┬──► [Ring Modulator] ──┐
[Osc 2] ──┘                       ├──► [HPF / BPF Pre-Shape] ──► [Main Filter]
[Noise] ──────────────────────────┘

```


* *Use Case:* Cymbals, industrial clang, dissonant rims.
* *Macro Mappings:* `Ring Mix`, `Osc 2 Detune`, `Pre-HPF Cutoff`, `Cross-Mod Amt`.


* **Topology D — Multi-Burst Clap / Snare (`STR-16` to `STR-22`):**
```text
[Noise] ──► [Bandpass Filter] ──► [Multi-Trigger Burst Env (3–4 pulses + tail)] ──┐
[Osc 1 + Osc 2 (Body)] ─────────► [Short Pitch Env] ──────────────────────────────┼──► [Main Filter]
[Tick ] ──────────────────────────────────────────────────────────────────────────┘

```


* *Use Case:* Analog/digital claps, crisp snares, shakers.
* *Macro Mappings:* `Burst Spacing (ms)`, `Noise BPF Freq`, `Body/Wire Mix`, `Tail Decay`.



---

### 3. Stage 2: Modulation & 4D Expression Routing (`MOD` Page)

Every voice evaluates modulation at control rate (or audio rate for FM) in this priority order so `P-Locks` and expressive touch work seamlessly together:

1. **Base Patch Value** (loaded from DrumKit/Sound Patch)
2. **Step `P-Lock` Override** (replaces base value for the duration of that step)
3. **Expressive Touch Offsets:**
* `Touch Y-Tap (Velocity)` $\rightarrow$ Scales Amp Level + 2 assignable targets (e.g., `Osc 1 Start Pos`, `Filter Cutoff`).
* `Touch Y-Slide (Pressure)` $\rightarrow$ Continuously modulates 2 assignable targets during note sustain (e.g., `Scan Speed`, `FM Index`).


4. **Mod Envelope / Loopable LFO** $\rightarrow$ Bipolar modulation (`-100%` to `+100%`) routed to 2 targets.
5. **3DS Hardware Sensors (Optional Global/Track Bus):**
* `Gyro X/Y` $\rightarrow$ Mapped as a macro offset across active tracks.



---

### 4. Stage 3: Track Bus, External Input & Master FX Routing (`AMP` & `EFX` Pages)

To solve CyDrums' routing limits, each of the **8 Tracks** plus the **External Mic/Line Input** has a unified bus assignment matrix:

* **Track Output Destination (3-Way Switch per Track):**
1. `DRY`: Bypasses Insert FX; goes straight to the 8-Channel Mixer.
2. `INS 1`: Routes track into **Insert Effect 1** (e.g., Bitcrusher/Drive for drums).
3. `INS 2`: Routes track into **Insert Effect 2** (e.g., Stereo Delay/Chorus for melodic stabs).


* *5 CyDrums EFX Routing Topologies (`EFX > ROUTE`, CyDrums Manual p.74–75):*
  1. **`PAR` (default — Parallel, Rev→MFX):** `(INS 1 | INS 2) -> Reverb -> Master FX`
  2. **`SER` (Series, Rev→MFX):** `INS 1 -> INS 2 -> Reverb -> Master FX`
  3. **`SER-M` (Series, Rev bypasses MFX):** `INS 1 -> INS 2 -> Master FX` (Reverb sums post-MFX)
  4. **`PAR-M` (Parallel, Rev bypasses MFX):** `(INS 1 | INS 2) -> Master FX` (Reverb sums post-MFX)
  5. **`SPLIT` (Split):** `INS 1 -> Reverb`, `INS 2` bypasses Reverb, Reverb sums post-MFX


* **Parallel Sends (Per Track):**
* **Reverb Send (`0–100%`):** Post-fader, post-insert tap feeding the global stereo **Drum Reverb** (which returns into the Main Mixer).
* **Sidechain Key Send (`On/Off` + `Amount`):** Taps the track's pre-fader audio to trigger the **Master Sidechain Compressor** (e.g., Track 1 Kick ducks Tracks 2–8 and Reverb, while Track 1 itself bypasses the ducking VCA so the kick stays full volume).


* **External Audio Input (`3DS Mic` or `TRRS Headset In`):**
* Passes through an input gate/gain stage $\rightarrow$ selectable bus (`DRY`, `INS 1`, or `INS 2`) $\rightarrow$ Reverb Send $\rightarrow$ Sidechain Ducking VCA.



---

### 5. Stage 4: Performance Master Chain (Real-Time DSP Order)

The summed stereo mix passes through four performance processors in strict order so live glitches capture effects cleanly:

1. **Master Sidechain Compressor:** Ducks non-keyed tracks based on the sidechain trigger envelope.
2. **Master DJ Filter:** Bipolar resonant Low-Pass (Circle Pad Down) / High-Pass (Circle Pad Up).
3. **Master Compressor / Soft Limiter:** Glues drum transients and prevents clipping when stacking 8 tracks + saturation.
4. **Snip Loop Circular Buffer (`X` Button / `EFX > SNIP`):** Continuously records the post-FX stereo stream into a 1-bar ring buffer (`768 KB` s16 on 3DS). Holding `X` (or latching `LOOP ON`) freezes the captured bar and repeats quantized slices (`1/1` to `1/128`) with click-free wrap crossfade, `DEPTH` slice gating, and `BAL` (`D63..CTR..W63`) wet/dry mix.
5. **VariSpeed Resampler (`Circle Pad Left/Right`):** Adjusts the final DAC/ring-buffer readout sample rate smoothly, pitching and slowing/speeding the entire output like a tape deck or turntable.

---

### 6. User Workflow: Step-by-Step Routing Walkthrough

Here is how a musician interacts with this signal flow during a session:

1. **Select Track & Structure (`SND`):** Tap Track 1 (`Kick`). Pick `STR-01 (Dual Pitch Kick)`. The top screen updates its block diagram to show `Osc 1 + Osc 2 -> Pitch Env -> Wavefolder`.
2. **Shape Wavetables & Transients (`OSC`):** Set Osc 1 to a sine-to-triangle table with a fast downward one-shot scan; add a `4ms Pulse` on the **Tick** oscillator for beater click.
3. **Add 4D Touch Expression (`MOD`):** Route **Velocity** to `Wavefolder Drive` and **Pressure** to `Osc 1 End Pos`. Harder pad taps now add analog grit; sliding the stylus mutates the kick's harmonic tail.
4. **Route FX & Sidechain (`AMP` & `EFX`):**
* Route Track 1 (`Kick`) to `DRY` and enable **Sidechain Key**.
* Route Track 8 (`4-Voice Poly Chord`) to `INS 2` (`Stereo Tape Delay`), add `35% Reverb Send`, and enable **Sidechain Receive**.


5. **Sequence & P-Lock (`CFG` + `L`):** Program a 16-step groove. Hold `L` on Step 14 of the Hi-Hat track and turn the `Wave Table` dial to swap a closed hat wavetable for an open metallic cymbal on just that step.
6. **Live Performance (`Circle Pad` + `X`):** Hold `X` on beat 4 to catch a `1/16` **Snip Loop** stutter, while pulling the **Circle Pad** down-left to sweep the **Master LPF** and **VariSpeed** tape slowdown simultaneously.

If you'd like, we can translate this signal chain into **C struct definitions** (Voice, TrackBus, StructureMacro, MasterFX) ready to plug directly into your existing `main.c` audio callback!