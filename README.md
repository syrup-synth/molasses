# Butter

A wavetable + synth drum machine for the 3DS / 2DS. Syrup's companion.

![install](install-qr.png)

Install: scan the QR code with FBI (Remote Install → Scan QR Code). Sound needs `/3ds/dspfirm.cdc`: open Syrup once (it sets it up) or run DSP1.

## The sound

8 tracks. Every track is the same voice, so any track can be any drum:

- **Wavetable oscillator**: 64 tables, 16 frames each: the original 8 (BASIC, METAL, FORMANT, HARMONIC, FOLD, PULSE, BITS, GRIT), then CRUSH, FOLD, SHAPER, DUTY, MORPH, FORMULA and GLITCH, 8 each. Each hit can start partway up the table and sweep back to POS (SCAN / SWEEP).
- **Synth body**: sine → triangle → square, with a pitch drop (DROP / FALL) for kicks and toms, and FM that bends the wavetable.
- **Noise**: LP / BP / HP filter with resonance, and BURST for claps.
- **OSC 2** (OSC2 page): a second wavetable oscillator with its own table, position, pitch (SEMI ±24, FINE), FM from the body, decay, and scan.
- **16 scan modes** for both oscillators (MODE1 / MODE): SWEEP (the original), FWD, REV, SAW, RAMP, TRI, SINE, RANDOM, SMOOTH, STEP 2/3/4/8, BOUNCE, EXP, LOG. SCAN is how far, SPEED how fast.
- **Noise colour** (N.TYPE): WHITE, PINK, BROWN, PURPLE, RES. **TICK**: a short pitched tick on the attack (T.TONE, T.DEC).
- **FILTER** (FILT page): OFF, LPF, HPF, BPF, LSF, HSF, PEQ with CUT, RES, GAIN, its own envelope (F.ENV up or down 8 octaves, F.ATK, F.DEC) and KEY tracking.
- **MOD envelope** (FILT page): an attack / decay envelope sent up or down to PITCH, O1 POS, O2 POS, O2 PITCH, FM, CUTOFF, N.COLOR, O2 LVL, NOISE or WAVE.
- **Click, drive, voice filter and crush.**
- **DRUM: Syrup's drum engine** as a layer on any track. Syrup's kits (808, 909, LOFI, CHIP, PERC, WAVE, ten drums each) are ported sample for sample and run live at Syrup's 32728 Hz, read out at TUNE + P.ENV the way Syrup plays its drums. The DRUM page has Syrup's SOUND editor knobs: P.ENV, P.DEC, DECAY, TONE, DRIVE. WAVE kit drums are made from the track's own wavetable at POS. DRUM sets how loud the layer is (off by default on the older kits). The S.808, S.909, S.LOFI, S.CHIP, S.PERC and S.WAVE kits use it alone.
- **Delay and reverb** on a shared send. The delay is tape-style ping-pong, synced to the steps: TIME glides without clicks, the repeats lose lows and highs and saturate (high FDBK runs away dub-style but never blows up), with a slow wow. The reverb is Mutable Instruments' Rings / Elements reverb after a short pre-delay: SIZE sets the decay and the pre-delay. The returns duck a little under the drums, then a glue compressor and soft clipper on the master.

- **303: Syrup's SQUELCH as an instrument** on any track (DRUM page, second row): SQUELCH is Syrup's patch (a narrow pulse in two detuned voices, a sync saw that chatters at 7 Hz, Syrup's DIRTY filter); SAW and SQUARE are a 303's oscillators through Syrup's ACID filter. CUT, RES, ENV, DEC, ACC (hard hits, velocity 92 and up, open it further and stack like a 303's accents), GLIDE. The ACID and SQLCH kits put it on track 8, and the ACID and SQUELCH beats have basslines.

## Sound Structures (SND tab)

Like CyDrums, a track can be built from a **Sound Structure**: a fixed routing of the two wavetable oscillators (WT1 = the OSC 1 table, WT2 = OSC 2), noise, tick and envelopes for one family of drums, with 8 macros named for what they do. The top screen draws the structure's signal flow. STRUCT OFF is the classic layer voice (WAVE + BODY + NOISE + CLICK).

- **A, dual-osc / bass / synth:** 01 PUNCH KICK, 02 808 SUB (glides between notes, its own release), 03 WT STAB (stereo), 04 POLY CHORD (4 voices from one note: OCT, 5TH, MIN7, MAJ7, SUS2, 9TH).
- **B, 2-op FM:** 05 FM HAT, 06 FM SNARE, 07 FM COWBELL, 08 FM ZAP, 09 FM CHIME, 10 FM TOM.
- **C, ring and cross mod:** 11 RING RIDE, 12 IND HIT, 13 RING RIM, 14 XMOD TOM, 15 XMOD PERC.
- **D, burst / noise / wavetable / external:** 16 CLAP BURST (stereo bursts), 17 WIRE SNARE, 18 SHAKER, 19 TICK RIM (PULSE, HALF-SAW, BURST and HF CLICK ticks), 20 NOISE RISER, 21 WT PLUCK, 22 EXT GATE (the microphone through a gate, or playing the wavetables).
- **Extras:** 23 KICK 808, 24 KICK FM, 25 KICK SUB, 26 SNARE RES, 27 CLAP ROOM, 28 CYMBAL 6, 29 MEMBRANE, 30 STRING (Karplus-Strong).

Picking a structure sets its macros to how it was designed. The structure's amp is the **AMP** tab's ADR envelope (A.ATK, A.DEC, A.REL, CURVE from EXP towards fuller, and CLIP, a clipper after everything); when a structure has its own decay macro, A.DEC scales it. LEGATO and GLIDE carry a note into the next one. The full spec is in `docs/STRUCTURES.md`, the design in `docs/DESIGN.md`.

**MOD** tab: velocity to two targets, pressure to two targets (MIDI aftertouch, or a held 4D XY pad: X position drives P1, sliding up / down drives P2), and the mod envelope, which can LOOP like an LFO. 65 targets, including every macro, the wavetable positions, scan, tick, FM and cutoff; the live ones keep moving while a note sounds.

**Inserts** (EFX tab): 22 effects on two buses: CHORUS, FLANGER, PHASER, RING, CRUSH, ISOLATE, VINYL, WOW, COMP, AUTOPAN, OVERDRIVE, FUZZ, EQ, DELAY, PING PONG, LOW PASS, HIGH PASS, COMB, ROOM, TREMOLO, AUTOWAH, DECIMATE. The filter has NOTCH too.

**External in** (EFX tab, EXT): the 3DS microphone, or a headset mic on the headphone jack (it's a 4-pole headset jack; to sample a line source use a TRRS splitter and a line-to-mic attenuator), or the browser's input. Level, bus (DRY, EFX 1, EFX 2, or 12-bit versions of each), send to the reverb; the sidechain ducks it and the master filter and compressor get it. **SAMPLE** (OSC tab, USER): one second of the input becomes USER 1-4, a 16-frame wavetable saved with the session. A `.wav` wavetable (2048- or 256-sample cycles) can go into a USER table too. **DRIFT** (CFG): hits land a little early or late.

## The 4×5 2D Slideable Window UI (bottom screen) and buttons

Butter uses a **Symmetrical 4×5 2D Slideable Window** (`src/cockpit.inc`) designed for zero-collision resistive touch and Syrup-aligned muscle memory:

- **Left vertical rail (`x=0..33`)**: 4 stacked row tabs (**SND**, **FXM**, **SEQ**, **PRF**), an active track quick-pill (`T1`–`T8` in track colour — tap to cycle + audition), and a pinned **REC** button (0.35 s hold-to-arm progress bar so stray taps never arm; instant tap to disarm).
- **Top horizontal rail (`y=0..21`)**: 5 symmetrical tabs per row (`57 px` wide) with sub-page indicator dots; multi-page sections get a **page slider along the bottom** (tap or slide). The rail, tabs and slider are steel blue, a frame round the controls.
- **Controls**: ring knobs with the value inside (drag up / down, double tap = default; grey = asleep, touch to wake); choices are a tap toggle (2 values), up / down arrows (3-6) or a picker of every value (7+; D-pad, A, L / R, B). FLT and AMP are knob pages, with their curves on the top screen.
- Sections:
  - **SND**: `STRUC` (4 mode buttons + 8 vertical macro faders `M1–M8`), `OSC` (`O1`, `O2`, `N/T` with 10 tick shapes, `USR` mic/resample/SD `.wav`), `LAYR` (`LYR`, `LYR+`, `DRM`, `303`), `FLT` (`CUT`, `RES`, type, env and `KEY` knobs + a `DRV` page; the curve is on the top screen), `AMP` (`ADR` knobs + `DYN` with per-track `SC.RCV`; the curve is on the top screen).
  - **FXM**: `M-ENV` (2 targets + `M.DEL`), `V/PRS` (`4D` + `4D+` with `V.THRS`, `A.SPD`, 3DS `TILT` & `T.AMT`), `INSFX` (Inserts 1/2 + `RT/IN` 5 bus routings, Reverb `LO CUT` & `PRE/POST` mute, Ext In, SC), `MSTR` (Master/Delay/Reverb/Comp; `BUS`: `COMP`, parallel master drive `M.DRV` + blend `M.BLD`, `DUCK`, `REL`), `COLOR`.
  - **MOLB additions**: `DIR` has `PP2` (ping-pong repeating the ends: 16 steps lock to 32); `N.TYPE` has `CLK8` (held 8-bit noise, clocked by `COLOR`); `SEQ > CLIPS > CHAIN` has `RST` per pattern (every 16 / 32 / 48 / 64 master 16ths, all tracks back to step 1; off in clip mode). MOLA songs and library files load with these off and every knob where it was.
  - **MOLC tier 1**: on `SEQ > LOCKS > STEP`, `ON` cycles `OFF / ON / LCK` (a trigless lock: its locks move the sounding note, no new hit) `/ KIL` (cuts the note), and `R.MD` sets how a step's repeats go (`FLT`, `UP`, `DN`, `FLM` = a softer grace hit 22 ms early). `SEQ > GROOV > GEN`: `SHF <` / `SHF >` (rotate the track, locks too), `EUC -` / `EUC +` / `EUC R` (Euclidean fill), `RIFF`, `MUTATE`, `CLR LCK`. `SEQ > LOCKS > BARS > SHAPE` stamps a whole lane (SINE TRI SAW UP SAW DN SQR RND CLEAR). `CFG > TAP > TUNE.Q`: FREE / SEMI / SCALE (the SETUP scale + key). `FXM > MSTR > BUS > FX.DCK`: the sidechain keys duck the delay + reverb returns. New conditions `OCT?`, `WT?`, `VEL?`: the step always plays, and half the time goes up an octave / to a random WT position / to a random velocity. In `SEQ > TRKS`, L + R + tap a card marks it `EX`: CONTROL ALL leaves it alone.
  - **MOLC tier 2**: `SEQ > GROOV > FEEL`: `GROOVE` (the track's micro-timing table: MPC54 MPC62 DILLA DRUNK PUSH PULL), `SMOOTH` (locks glide to the next locked step: POS, TUNE, CUTOFF, RES, DRIVE, M1-M8), `BRAIN` (the track follows the pattern's transpose), `A.FILL` (FILL steps play in the last bar of every 2 / 4 / 8 / 16). `CHAIN > BRN`: this pattern's transpose in scale degrees (tap left -, right +). In `SEQ > TRKS`, B + tap a card toggles BRAIN (`BR`). `DIR` adds `DRNK` (a step back, still or on), `SKIP` (evens then odds) and `CONV` (outside in). New step components: `RMP+` / `RMP-` (the note climbs / falls a scale degree each pass, 8 passes round) and `LK12` (the step's locks only on every other pass).
  - **SEQ**: `STEPS` (2×8 velocity-bar step pads, 8 pages for 128 steps, `< PG >`/`LEN`/`RATE`/`QTIZE`), `LOCKS` (`STEP` inspector + `BARS` 2×8 lock-bar overview), `GROOV` (`GROOV` + `EDIT`: `LEN x2`, `LEN /2`, `CPY PG`, `SWP TK`, `CLR LCK`, `RIFF`), `TRKS` (2×4 track cards with live meters, Pattern/Global Mute, Solo, `L+tap` Swap), `SONG` (P1–P8 launcher + draggable `P# VOL` bar + chain + stutter).
  - **PRF**: `MIX` (8 full-height vertical faders + `PAN/S`), `4D` (8 XY pads, 4×2: strike height = velocity (bottom loud), X = `P1` from where you touch, slide up / down after the hit = `P2`, or what SMART moves when unset; D-Pad rolls, `L` HOLD latch; slider pages **XY** / **NOTE** (X = 8 scale notes, slide = glide) / **ROLL** (X = 1/8..1/64, slide up / down = roll velocity); with REC on, hits, notes, rolls and the pad's X / Y and glide record onto the steps (step locks, like knob motion)), `XY/SN` (2D XY pad + Audio Snip Loop / Live Perf `REL.ALL`/`LEN.ALL`/`MUTE.B`/`VARI.P`), `BRWS` (direct launcher incl. **SD Library**, WAV Export & Sessions), `CFG` (`SETUP` + `MIDI` with `CH 1-8` & custom per-track `M.NOTE`).
- **One knob, three kinds of choice**: ring knobs (centre-zero ones fill from 12 o'clock), toggles, up / down arrows and the picker; faders stay on MIX, the STRUC macros and the master. No freeform viewport drag, so turning a knob never collides with navigation.

| Button | Does | With a modifier |
| --- | --- | --- |
| X / ZR | play / stop (Syrup-aligned) | SELECT + X: Audio Snip Loop (`1/1`–`1/128`); + D-pad shifts length live |
| Y / ZL | hold 0.35 s to arm REC (instant tap to disarm) | SELECT + Y: instant REC toggle |
| L / R | tap: slide left / right across columns | hold L: P-Lock (`L+tap step`), 4D HOLD latch, Global Mute, or Swap Tracks (`L+tap card` in `SEQ > TRKS`); hold R + D-pad Up/Down: jump rows |
| A | audition active track (records with REC) | |
| B | back / close overlay / release 4D HOLD latches | B + tap any control: clear all P-locks for that parameter on the track |
| START | FUNC overlay (`COPY`, `PASTE`, `CLEAR`, `MUTATE`, `UNDO`, `REDO`, `FILL`, `TAP BPM`, `MARK`, `RELOAD`, `INIT PAT` (a blank pattern; the sounds stay), `SESSIONS`, `PANIC`) | hold START: open Sessions menu |
| L + R + drag a knob | **CONTROL ALL**: the same change to that knob on all 8 tracks (each keeps its own offset; clamped 0..1). Releasing R doesn't flip the page. FUNC > RELOAD brings every track back to the MARK (the loaded kit, or a MARK taken at the first CONTROL ALL) | |
| **C** (rail, above REC) | **COLOR** (DrumBrute-style tone accent): the track's live COLOR on / off (+0.35 WT position, +0.65 drive, smoothed over 1.5 ms). Hold L, tap a step, tap C: that step flips COLOR (it plays live ^ step). Coloured hits get a white cap on the top grid; a step with its own flip shows a C on its pad. **Hold C** (0.35 s): COLOR PAINT (the button shows PNT): step taps flip their COLOR instead of turning them on / off; hold again to leave | |
| corner ▶ / ❚❚ (bottom screen, top left) | stopped: play. Playing: **pause** in place (amber ❚❚ on the top screen). Paused: **resume** from there. **Hold** 0.4 s: stop, back to step 1. X / ZR still play / stop from the top | |
| SELECT | browser modal (`KITS`, `SONG`, `PADS`, `XY`, `LINK & MIDI`, `PROJECT`, `SD LIBRARY`, `WAV EXPORT & SD TABLES`) | hold SELECT: save session; SELECT + L/R: Undo/Redo; SELECT + Down: Panic (all sound off); SELECT + Up: next pattern; SELECT + START: quit |
| D-pad | left / right: sub-page (or slide); up / down: track | holding a step: nudge / roll; holding a 4D pad: live clock-synced rolls (`1/8`–`1/64`, + L for triplets) |
| Circle Pad | X: VariSpeed (`TEMPO` or pitch-linked `TAPE`), Y: Master Filter (LPF/HPF); both spring back | L + Circle Pad: fine-tune focused control |
| C-stick | fine-tune focused control | |

The **top screen (400×240)** shows a unified header (`BTR`, Play/Stop, persistent red `REC` badge, pattern, BPM, track pill, `ROW>SEC`, CPU %), a **top-mid telemetry band** (Left `234 px`: context-aware Structure diagram, dual 2.5D Wavetables, Filter curve, ADR + meters, 6-lane Mod bars, EFX bus routing, or live Scope; Right `162 px`: read-only **4×5 Spatial Compass Minimap** with snappy 3-frame eased active cell), the **8-track × 16-step live timeline** with white playhead + right-edge peak meters, and a context-sensitive key-hint / live parameter help footer + compact master scope.

## Notes (CyDrums' way)

There's no separate bass sequencer: like CyDrums, every step can hold a NOTE, so any track plays melodies.

- **Step edit**: NOTE (the step's pitch; blank = the track's own TUNE) and SLIDE (glide into it from the last note, legato, like a 303's slide). The top screen shows each note's name in its step; slides get a bar from the left.
- **PADS → MODE: NOTES**: the 16 pads play the track's notes from KEY in OCT, CHROMATIC or in a scale (MAJOR, MINOR, DORIAN, PHRYGIAN, LYDIAN, MIXOLYDIAN, HARMONIC MINOR, PENTATONICS, BLUES, ACID). With REC on, they record into the steps' NOTE. Slide your finger from pad to pad to play the next note; with LEGATO on it glides there (the touch screen takes one finger, so that's the 303 slide).
- **RIFF** (KITS page): a bassline generator. Each tap writes a new 303-style riff to the 303 track (the selected track if its 303 is up, otherwise the first that is): a 4- or 8-step motif in the pads' KEY and SCALE (CHROMATIC picks a dark scale), mostly root with octave jumps, accents and slides, repeated with a few changes. FUNC > UNDO takes it back.
- **303 gate**: a note holds for half a step, or right up to the next note when that one slides.

## The other screens (SELECT)

These came before the cockpit and are still there from the SELECT browser (B comes back):


- **Top**: the whole sequencer, always big. Every track shows its own length and playhead (polymeters).
- **Bottom**: the track strip, the selected track's 16 steps (a 1 / 2 tab for tracks longer than 16; tap = on / off, hold = step edit, drag a step straight up / down = its velocity, drag across = turn them on with a velocity ramp: drag upward for rising velocity, downward for falling, flat to paint) and two rows of knobs (drag up / down). MIX is a mixer: a tall fader per track with its level meter, and M (mute) / S (solo) buttons under each. Solo isn't saved; while any track is soloed only soloed tracks play. FX: tempo, swing, delay, reverb and volume, and each track's send.

**COLOR** page: ENSEM / DEPTH (the Rings ensemble, on everything above the kick), TAPE (Airwindows TapeHack2 saturation on the mix), BITS / RATE (Airwindows DeRez lo-fi), VTONE / VDIFF (the reverb's tone and diffusion), DTONE (how dark the delay's repeats get). Row 2: each track's DRIVE kind: SOFT, OD (DaisySP overdrive), FOLD (DaisySP wavefolder), TAPE (Airwindows saturation).

**KITS** page: tap a kit to load its 8 sounds (the default BUTTER kit, plus 28 preset kits: rebuilt 808, 909, 606, CHIP, DUST, TRAP, WAVES, LATIN, ELECTRO, METAL, the Syrup S.* kits, ACID, CYBER, SQLCH, BOOM, XMOD, IND, DUB, IDM, HOUSE, AFRO, RAVE and CHORD — using Sound Structures, Tick shapes, dual wavetables with FREE scan, SVF filters, 4D velocity/pressure mods with V.THRS/A.SPD, and dual-target Mod Envelopes), or a beat to load it into the pattern you're on with its swing (keeping your BPM) (25 beats: HOUSE..POLY rebuilt with ghosts, ratchets, probability, polymeters and melodic/bass notes, plus ACID..ACID 2). Every kit keeps the same track roles (kick, snare, clap, closed hat, open hat, tom/sub, perc, FX/chord), so any beat plays on any kit. UNDO takes back the last load. Kits and beats live in `tools/gen_presets.py`.

The 808 kit uses the TR-808's own recipe: a bridged-T kick at 56 Hz, a snare from two skins at 238 / 476 Hz, hats from six square oscillators at 205 / 304 / 370 / 523 / 540 / 800 Hz (MODE = MTL), and the cowbell's two squares at 540 / 800 Hz (MODE = BELL). The 909 kit has the swept kick with its noise click and saturation, a two-oscillator snare, and 6-bit hats and ride like its sample ROM. The CHIP kit is Syrup's chip drums: Game Boy-style noise (MODE = GB / GB7), hard square bodies, and CRUSH's bottom notch (CHIP) for the 4-bit stepped volume.
**Step edit** (hold a step, or hold A on the cursor): a STEP page slides in at the front of the strip (VEL, NUDGE, RATCH, PROB, COND; CLEAR / COPY / PASTE / DONE). Slide on to TONE or SHAPE and any knob you turn is locked to that step, Elektron-style: locked knobs turn white with their name inverted, locked steps get a white mark. Hold a locked knob to unlock it. Up to 64 locks a pattern.

**Trig conditions** (COND): 1:2, 2:2, 1:3 ... 4:4 (which pass of every 2, 3, 4), 1ST, !1ST, FILL, !FILL, PRE, !PRE. Steps with a condition get an amber bar. Hold FUNC > FILL for FILL.

**XY** page: a big touch pad that moves the kit; tap X: / Y: to pick what each axis moves (POS, TUNE, DECAY, FM, COLOR, FILTER, DRIVE, SEND). Each track's XY knob sets how much it follows. It springs back when you let go; the circle pad does the same in XY mode.

**PADS** page (MPC-style): 16 LEVELS: the 16 pads play the selected track at 16 velocities, or 16 TUNE / DECAY / FILTER values (MODE), and those record as locks. REC: pads, the track buttons, A and TAP hits go into the pattern while it plays. TC (timing correct): OFF, 1/32, 1/16T, 1/16, 1/8T, 1/8; STR: how hard hits are pulled to it (50-100%); swing stays 50-75% like an MPC. Hold TC to apply it to the pattern already there. RPT: NOTE REPEAT: hold a pad (or track button, or A) and it repeats on the TC grid, recording if REC is on. TAP (3DS / 2DS): hit the console (SHAKE, the shake sensor) or tap the mic (MIC; headphones stop the speaker setting it off); how hard you hit is the velocity; SENS sets how small a knock counts. SHAKE: MUTATE (optional): shake the console for a moment and the selected track mutates, its steps (a few flip, velocities wander) and its sound (wave position, scan, FM, tune, decay, shape, noise), as much as you shook; FUNC > UNDO takes it back.

**CLICK and COUNT** (PADS page): CLICK plays a metronome while recording (REC), always (ON) or never; COUNT gives a count-in of 1 or 2 bars when you press PLAY with REC on. The count shows on the top screen, and PLAY starts exactly on the bar.

**SEQ** page (CyDrums' sequence settings, per track):
- **DIR**: play order: FWD, REV, PING (back and forth), RND (random), STUT (while it plays, hold a step on the bottom screen and the track repeats it; slide along to move it).
- **RND.ST**: RANDOM jumps in blocks this many steps long (1-16).
- **SWING**: the track's own swing (GLOBAL = the FX page's).
- **DICE**: how likely each hit is to play (25-100%).
- **GATE**: how long notes hold before they let go (AUTO: drums ring out, the 303 holds half a step).
- **LEN** (1-128 steps) and **RATE** (note length: 1/1, 1/2, 1/2T, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T, 1/64), also on SHAPE.

Tracks run up to 128 steps: the tab at the right of the bottom steps shows a dot per page of 16 (the playhead's page in white); tap it for the next page. Step edit adds **ROLL** (1-8 repeats in the step) and **GATE** (the step's own note-off time, CyDrums' OFF TIM).

**EFX** page (CyDrums' effect buses): two effect slots, each one of CHORUS, FLANGER, PHASER, RING, CRUSH, ISOLATE (a DJ's three-band kill EQ), VINYL (crackle, hiss, wear), WOW (wow and flutter), COMP or AUTOPAN (in time), with three knobs that change with the type. The second row is each track's **BUS**: DRY, EFX 1 or EFX 2.

**MFX** page: the **sidechain compressor** (DUCK depth, REL release) and the **master filter** (FILT: left of centre low-pass, right high-pass, RES). The second row is each track's **SC** key: tracks with a key duck everything else (put the kick's up for the pump).

**SONG** page (CyDrums' SONG and PERFORMANCE):
- **SONG ON / END / ADD / DEL / CLEAR**: a chain of up to 32 patterns. ADD puts the pattern you're on at the end (or tap the + box); tap an entry's top to change its pattern, its bottom for how many bars it plays (x1 .. x16). With SONG ON, PLAY starts at the first entry and each moves on at the bar line; END: ONCE stops at the end, LOOP goes round. The top screen shows where the song is.
- **DIR**: each track's play order, one tap each (the same as the SEQ page's DIR).
- **PERFORMANCE** (hold): STUTTER 1/4, 1/8, 1/16, 1/32 loops that much of where you are, and lets go back in time with the song; HOLD RANDOM plays every track in random order; VARI bends the tempo from -50% to +100% while you hold it, and springs back. **MARK** keeps the sound as it is (every knob and effect); **REVERT** puts it back after you've performed on it (loading a kit marks it too; FUNC > UNDO takes back a revert).

**SD LIBRARY (`SELECT > SD LIBRARY` or `PRF > BRWS`)**: save, load, and delete individual tagged **Sound Patches** (`KICK`, `SNARE`, `CLAP`, `HAT`, `BASS`, `PERC`, `SYNTH`, `FX` with live tag filtering), full 8-track **Kits**, **Patterns** (steps, P-locks, per-pattern mute & volume, and sequence grooves), and **EFX Chains** (inserts, bus routing, reverb low-cut/mute, color, sends & sidechain without touching BPM) under `sdmc:/3ds/butter/{patches,kits,patterns,efx}/`. Every load is undoable (`SELECT+L`).

**PROJECT (sessions)**: SELECT > PROJECT opens it (Butter starts straight into the working song). CONTINUE carries on with the working song (it saves itself as you go, as before). NEW SESSION starts a clean INIT session: the default kit and mixer, every pattern blank (no steps, locks or notes), no song chain, untitled (tap twice; FUNC > UNDO takes it back). SAVE writes to the session's slot, SAVE AS picks one of 16 slots (tap twice to save over another), LOAD brings a session back (older ones convert), RENAME names it (the 3DS keyboard), DELETE removes one (tap twice), and QUIT on the 3DS. A session is everything: patterns, kits, notes, effects, the song. On the 3DS they're in sdmc:/3ds/butter/sessions/; in the browser, in its storage. Move with the ▲ / OK / ▼ buttons on the right edge of the bottom screen (hold an arrow to scroll; the slot lists show 8 at a time with a scroll bar), the D-pad (left/right jumps a page) or by tapping a row.

**UNDO**: `SELECT + L` (or `START > FUNC > UNDO`) takes back the last edit (12 deep), `SELECT + R` (`REDO`) puts it back; UNDO / REDO are also on the KITS page.

The buttons are in the table under **The 4×5 2D Slideable Window UI** above. SELECT + START quits.

## Syncing with Syrup (LINK page)

Two consoles, no router: Butter speaks Syrup's own LINK.

- **Butter follows Syrup**: Syrup's LINK = WIFI HOST, Butter's LINK = JOIN. Syrup's PLAY, STOP, tempo and step drive Butter.
- **Syrup follows Butter**: Butter = HOST, Syrup = WIFI JOIN.
- **Infrared**: IR OUT / IR IN, the same with the consoles facing each other.
- **DELAY**: if the two flam, slide it (− = Butter plays sooner). It starts at −25 ms.

The follower locks onto the host's steps a little at a time, without skipping or doubling a hit.

## MIDI (LINK page)

MIDI works the way it does in Syrup: General MIDI drum notes on channel 10.

- **MIDI**: on the 3DS, WI-FI or IR. WI-FI is Network MIDI / RTP-MIDI (macOS Audio MIDI Setup → Network, iOS apps, rtpMIDI on Windows: add the 3DS's address, port 5004) plus plain MIDI bytes on UDP 5008. IR is the Syrup IR-MIDI adapter (in only; not while LINK uses IR). In the browser it's WEB MIDI (any MIDI device the browser can see).
- **IN**: the channel notes come in on (1-16, OMNI or OFF). Notes play the tracks: 36 kick, 38 snare, 39 clap, 42 closed hat, 46 open hat, toms (41-50) the tom, rim / cowbell / percussion the perc, cymbals the FX track. With REC on they record, timing-corrected like the pads. NOTES = C1 ROW maps C1-G1 (36-43) to tracks 1-8 instead.
- **OUT**: the sequencer's hits go out as the same notes on this channel, each on its sample.
- **CLOCK**: SEND (24 a beat, with START / STOP) or FOLLOW (START, STOP, CONTINUE, song position and tempo from the clock).
- Program change picks the pattern. CC 7 volume; CC 16-23 LEVEL, 24-31 TUNE, 102-109 DECAY and 110-117 DRUM of tracks 1-8.

The song saves itself to `/3ds/butter/song.bin`.

## Building

- 3DS: `make` with devkitARM (CI builds the .3dsx and .cia on every push; `latest` release = the QR).
- Web: `sh platform/web/build.sh` (clang with wasm32) → `build/web/index.html`, the same engine and screens in a browser.
- Tests: `sh tests/run.sh` (hit timing to the sample, every voice, the screens as PNGs).

GPL-3.0. Effects ported from Mutable Instruments (Emilie Gillet), Airwindows (Chris Johnson) and DaisySP (Electrosmith), all MIT: see THIRD_PARTY_NOTICES.md.
