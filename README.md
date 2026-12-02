# Molasses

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

## Notes (CyDrums' way)

There's no separate bass sequencer: like CyDrums, every step can hold a NOTE, so any track plays melodies.

- **Step edit**: NOTE (the step's pitch; blank = the track's own TUNE) and SLIDE (glide into it from the last note, legato, like a 303's slide). The top screen shows each note's name in its step; slides get a bar from the left.
- **PADS → MODE: NOTES**: the 16 pads play the track's notes from KEY in OCT, CHROMATIC or in a scale (MAJOR, MINOR, DORIAN, PHRYGIAN, LYDIAN, MIXOLYDIAN, HARMONIC MINOR, PENTATONICS, BLUES, ACID). With REC on, they record into the steps' NOTE. Slide your finger from pad to pad to play the next note; with LEGATO on it glides there (the touch screen takes one finger, so that's the 303 slide).
- **RIFF** (KITS page): a bassline generator. Each tap writes a new 303-style riff to the 303 track (the selected track if its 303 is up, otherwise the first that is): a 4- or 8-step motif in the pads' KEY and SCALE (CHROMATIC picks a dark scale), mostly root with octave jumps, accents and slides, repeated with a few changes. SELECT undoes it.
- **303 gate**: a note holds for half a step, or right up to the next note when that one slides.

## The screens

- **Top**: the whole sequencer, always big. Every track shows its own length and playhead (polymeters).
- **Bottom**: the track strip, the selected track's 16 steps (a 1 / 2 tab for tracks longer than 16; tap = on / off, hold = step edit, drag a step straight up / down = its velocity, drag across = turn them on with a velocity ramp: drag upward for rising velocity, downward for falling, flat to paint) and two rows of knobs (drag up / down). The TONE, SHAPE, MIX and FX pages sit side by side; the slider along the bottom slides between them (or L / R). MIX is a mixer: a tall fader per track with its level meter, and M (mute) / S (solo) buttons under each. Solo isn't saved; while any track is soloed only soloed tracks play. FX: tempo, swing, delay, reverb and volume, and each track's send.

Pages (L / R; in step edit L / R slide the strip): **TONE** (wave + body), **OSC2**, **FILT** (filter + mod envelope), **SHAPE** (noise + out), **DRUM** (Syrup's drum engine and the 303), **MIX** (track faders), **FX** (tempo, swing, delay, reverb, volume, sends), **COLOR**, **PADS**, **KITS**, **SONG**, **XY**, **LINK** (LINK and MIDI).

**COLOR** page: ENSEM / DEPTH (the Rings ensemble, on everything above the kick), TAPE (Airwindows TapeHack2 saturation on the mix), BITS / RATE (Airwindows DeRez lo-fi), VTONE / VDIFF (the reverb's tone and diffusion), DTONE (how dark the delay's repeats get). Row 2: each track's DRIVE kind: SOFT, OD (DaisySP overdrive), FOLD (DaisySP wavefolder), TAPE (Airwindows saturation).

**KITS** page: tap a kit to load its 8 sounds (808, 909 and 606 built on the original circuits, CHIP, DUST, TRAP, WAVES, LATIN, ELECTRO, METAL, the Syrup kits, ACID, CYBER (two oscillators, scan modes, coloured noise, the filter and mod envelope), SQLCH, plus the starting kit), or a beat to load it into the pattern you're on with its tempo and swing (HOUSE, BOOM BAP, TRAP, ELECTRO, FUNK, BREAK, DNB, JUNGLE, DEMBOW, HALF TIME, TECHNO, LOFI, 2-STEP, MOTORIK, BOSSA, POLY). Every kit keeps the same track roles (kick, snare, clap, closed hat, open hat, tom, perc, FX), so any beat plays on any kit. UNDO takes back the last load. Kits and beats live in `tools/gen_presets.py`.

The 808 kit uses the TR-808's own recipe: a bridged-T kick at 56 Hz, a snare from two skins at 238 / 476 Hz, hats from six square oscillators at 205 / 304 / 370 / 523 / 540 / 800 Hz (MODE = MTL), and the cowbell's two squares at 540 / 800 Hz (MODE = BELL). The 909 kit has the swept kick with its noise click and saturation, a two-oscillator snare, and 6-bit hats and ride like its sample ROM. The CHIP kit is Syrup's chip drums: Game Boy-style noise (MODE = GB / GB7), hard square bodies, and CRUSH's bottom notch (CHIP) for the 4-bit stepped volume.
**Step edit** (hold a step, or hold A on the cursor): a STEP page slides in at the front of the strip (VEL, NUDGE, RATCH, PROB, COND; CLEAR / COPY / PASTE / DONE). Slide on to TONE or SHAPE and any knob you turn is locked to that step, Elektron-style: locked knobs turn white with their name inverted, locked steps get a white mark. Hold a locked knob to unlock it. Up to 64 locks a pattern.

**Trig conditions** (COND): 1:2, 2:2, 1:3 ... 4:4 (which pass of every 2, 3, 4), 1ST, !1ST, FILL, !FILL, PRE, !PRE. Steps with a condition get an amber bar. Hold D-pad down for FILL.

**XY** page: a big touch pad that moves the kit; tap X: / Y: to pick what each axis moves (POS, TUNE, DECAY, FM, COLOR, FILTER, DRIVE, SEND). Each track's XY knob sets how much it follows. It springs back when you let go; the circle pad does the same in XY mode.

**PADS** page (MPC-style): 16 LEVELS: the 16 pads play the selected track at 16 velocities, or 16 TUNE / DECAY / FILTER values (MODE), and those record as locks. REC: pads, the track buttons, A and TAP hits go into the pattern while it plays. TC (timing correct): OFF, 1/32, 1/16T, 1/16, 1/8T, 1/8; STR: how hard hits are pulled to it (50-100%); swing stays 50-75% like an MPC. Hold TC to apply it to the pattern already there. RPT: NOTE REPEAT: hold a pad (or track button, or A) and it repeats on the TC grid, recording if REC is on. TAP (3DS / 2DS): hit the console (SHAKE, the shake sensor) or tap the mic (MIC; headphones stop the speaker setting it off); how hard you hit is the velocity; SENS sets how small a knock counts. SHAKE: MUTATE (optional): shake the console for a moment and the selected track mutates, its steps (a few flip, velocities wander) and its sound (wave position, scan, FM, tune, decay, shape, noise), as much as you shook; SELECT undoes it.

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
- **PERFORMANCE** (hold): STUTTER 1/4, 1/8, 1/16, 1/32 loops that much of where you are, and lets go back in time with the song; HOLD RANDOM plays every track in random order; VARI bends the tempo from -50% to +100% while you hold it, and springs back. **MARK** keeps the sound as it is (every knob and effect); **REVERT** puts it back after you've performed on it (loading a kit marks it too; SELECT undoes a revert).

**START menu (sessions)**: START opens it (Molasses starts straight into the working song). CONTINUE carries on with the working song (it saves itself as you go, as before). NEW SESSION starts over (tap twice; SELECT undoes it). SAVE writes to the session's slot, SAVE AS picks one of 16 slots (tap twice to save over another), LOAD brings a session back (older ones convert), RENAME names it (the 3DS keyboard), DELETE removes one (tap twice), and QUIT on the 3DS. A session is everything: patterns, kits, notes, effects, the song. On the 3DS they're in sdmc:/3ds/molasses/sessions/; in the browser, in its storage. Move with the ▲ / OK / ▼ buttons on the right edge of the bottom screen (hold an arrow to scroll; the slot lists show 8 at a time with a scroll bar), the D-pad (left/right jumps a page) or by tapping a row. PLAY is D-pad up (START used to be PLAY too).

**UNDO**: SELECT undoes the last edit (12 deep), SELECT + R redoes; UNDO / REDO are also on the KITS page.

| Control | Does |
|---|---|
| D-pad up | play / stop (one transport) |
| START | the menu: sessions (save, load, new, rename) |
| D-pad down (hold) | FILL |
| D-pad left / right | pattern (switches at the bar while playing); hold X to copy this pattern there |
| L / R | page |
| ZL / ZR, or B + L / R | track |
| A | play the track (SEQ pad mode: place / remove the step under the cursor, hold = edit it) |
| B | leave step edit |
| X | circle pad mode: XY or SEQ (a cursor on the top screen's sequencer); B + X: tap tempo |
| Y | mute the track (or hold its button on the strip) |
| SELECT | UNDO (SELECT + R: REDO) |
| Circle pad | XY mode: moves the kit (the XY page's targets). SEQ mode: moves the cursor over the sequencer. In step edit: velocity / nudge |
| C-stick | the knob you touched last |
| SELECT + START | quit |

## Syncing with Syrup (LINK page)

Two consoles, no router: Molasses speaks Syrup's own LINK.

- **Molasses follows Syrup**: Syrup's LINK = WIFI HOST, Molasses' LINK = JOIN. Syrup's PLAY, STOP, tempo and step drive Molasses.
- **Syrup follows Molasses**: Molasses = HOST, Syrup = WIFI JOIN.
- **Infrared**: IR OUT / IR IN, the same with the consoles facing each other.
- **DELAY**: if the two flam, slide it (− = Molasses plays sooner). It starts at −25 ms.

The follower locks onto the host's steps a little at a time, without skipping or doubling a hit.

## MIDI (LINK page)

MIDI works the way it does in Syrup: General MIDI drum notes on channel 10.

- **MIDI**: on the 3DS, WI-FI or IR. WI-FI is Network MIDI / RTP-MIDI (macOS Audio MIDI Setup → Network, iOS apps, rtpMIDI on Windows: add the 3DS's address, port 5004) plus plain MIDI bytes on UDP 5008. IR is the Syrup IR-MIDI adapter (in only; not while LINK uses IR). In the browser it's WEB MIDI (any MIDI device the browser can see).
- **IN**: the channel notes come in on (1-16, OMNI or OFF). Notes play the tracks: 36 kick, 38 snare, 39 clap, 42 closed hat, 46 open hat, toms (41-50) the tom, rim / cowbell / percussion the perc, cymbals the FX track. With REC on they record, timing-corrected like the pads. NOTES = C1 ROW maps C1-G1 (36-43) to tracks 1-8 instead.
- **OUT**: the sequencer's hits go out as the same notes on this channel, each on its sample.
- **CLOCK**: SEND (24 a beat, with START / STOP) or FOLLOW (START, STOP, CONTINUE, song position and tempo from the clock).
- Program change picks the pattern. CC 7 volume; CC 16-23 LEVEL, 24-31 TUNE, 102-109 DECAY and 110-117 DRUM of tracks 1-8.

The song saves itself to `/3ds/molasses/song.bin`.

## Building

- 3DS: `make` with devkitARM (CI builds the .3dsx and .cia on every push; `latest` release = the QR).
- Web: `sh platform/web/build.sh` (clang with wasm32) → `build/web/index.html`, the same engine and screens in a browser.
- Tests: `sh tests/run.sh` (hit timing to the sample, every voice, the screens as PNGs).

GPL-3.0. Effects ported from Mutable Instruments (Emilie Gillet), Airwindows (Chris Johnson) and DaisySP (Electrosmith), all MIT: see THIRD_PARTY_NOTICES.md.
