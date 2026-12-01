# Molasses

A wavetable + synth drum machine for the 3DS / 2DS. Syrup's companion.

![install](install-qr.png)

Install: scan the QR code with FBI (Remote Install → Scan QR Code). Sound needs `/3ds/dspfirm.cdc`: open Syrup once (it sets it up) or run DSP1.

## The sound

8 tracks. Every track is the same voice, so any track can be any drum:

- **Wavetable oscillator**: 8 tables (BASIC, METAL, FORMANT, HARMONIC, FOLD, PULSE, BITS, GRIT), 16 frames each. Each hit can start partway up the table and sweep back to POS (SCAN / SWEEP).
- **Synth body**: sine → triangle → square, with a pitch drop (DROP / FALL) for kicks and toms, and FM that bends the wavetable.
- **Noise**: LP / BP / HP filter with resonance, and BURST for claps.
- **Click, drive, voice filter and crush.**
- **Delay and reverb** on a shared send. The delay is tape-style ping-pong, synced to the steps: TIME glides without clicks, the repeats lose lows and highs and saturate (high FDBK runs away dub-style but never blows up), with a slow wow. The reverb is Mutable Instruments' Rings / Elements reverb after a short pre-delay: SIZE sets the decay and the pre-delay. The returns duck a little under the drums, then a glue compressor and soft clipper on the master.

## The screens

- **Top**: the whole sequencer, always big. Every track shows its own length and playhead (polymeters).
- **Bottom**: the track strip, the selected track's steps (tap = on / off, hold = step edit, drag across = turn them on with a velocity ramp: drag upward for rising velocity, downward for falling, flat to paint) and two rows of knobs (drag up / down). The TONE, SHAPE, MIX and FX pages sit side by side; the slider along the bottom slides between them (or L / R). MIX is a mixer: a tall fader per track with its hit light. FX: tempo, swing, delay, reverb and volume, and each track's send.

Pages (L / R): **TONE** (wave + body), **SHAPE** (noise + out), **MIX** (track faders), **FX** (tempo, swing, delay, reverb, volume, sends), **COLOR**, **KITS**, **LINK**.

**COLOR** page: ENSEM / DEPTH (the Rings ensemble, on everything above the kick), TAPE (Airwindows TapeHack2 saturation on the mix), BITS / RATE (Airwindows DeRez lo-fi), VTONE / VDIFF (the reverb's tone and diffusion), DTONE (how dark the delay's repeats get). Row 2: each track's DRIVE kind: SOFT, OD (DaisySP overdrive), FOLD (DaisySP wavefolder), TAPE (Airwindows saturation).

**KITS** page: tap a kit to load its 8 sounds (808, 909 and 606 built on the original circuits, CHIP, DUST, TRAP, WAVES, LATIN, ELECTRO, METAL, plus the starting kit), or a beat to load it into the pattern you're on with its tempo and swing (HOUSE, BOOM BAP, TRAP, ELECTRO, FUNK, BREAK, DNB, JUNGLE, DEMBOW, HALF TIME, TECHNO, LOFI, 2-STEP, MOTORIK, BOSSA, POLY). Every kit keeps the same track roles (kick, snare, clap, closed hat, open hat, tom, perc, FX), so any beat plays on any kit. UNDO takes back the last load. Kits and beats live in `tools/gen_presets.py`.

The 808 kit uses the TR-808's own recipe: a bridged-T kick at 56 Hz, a snare from two skins at 238 / 476 Hz, hats from six square oscillators at 205 / 304 / 370 / 523 / 540 / 800 Hz (MODE = MTL), and the cowbell's two squares at 540 / 800 Hz (MODE = BELL). The 909 kit has the swept kick with its noise click and saturation, a two-oscillator snare, and 6-bit hats and ride like its sample ROM. The CHIP kit is Syrup's chip drums: Game Boy-style noise (MODE = GB / GB7), hard square bodies, and CRUSH's bottom notch (CHIP) for the 4-bit stepped volume.
**Step edit** (hold a step): velocity, nudge, ratchet, chance, and locks for WT POS / TUNE / DECAY / FM.

| Control | Does |
|---|---|
| D-pad up / START | play / stop (one transport) |
| D-pad down | stop |
| D-pad left / right | pattern (switches at the bar while playing); hold X to copy this pattern there |
| L / R | page |
| ZL / ZR, or B + L / R | track |
| A | play the track |
| B | leave step edit |
| X | tap tempo |
| Y | mute the track (or hold its button on the strip) |
| SELECT | give the track the next drum's sound |
| Circle pad | XY over the kit: X moves WT POS, Y moves TUNE (each track's XY slider sets how much). In step edit: velocity / nudge |
| C-stick | the knob you touched last |
| SELECT + START | quit |

## Syncing with Syrup (LINK page)

Two consoles, no router: Molasses speaks Syrup's own LINK.

- **Molasses follows Syrup**: Syrup's LINK = WIFI HOST, Molasses' LINK = JOIN. Syrup's PLAY, STOP, tempo and step drive Molasses.
- **Syrup follows Molasses**: Molasses = HOST, Syrup = WIFI JOIN.
- **Infrared**: IR OUT / IR IN, the same with the consoles facing each other.
- **DELAY**: if the two flam, slide it (− = Molasses plays sooner). It starts at −25 ms.

The follower locks onto the host's steps a little at a time, without skipping or doubling a hit.

The song saves itself to `/3ds/molasses/song.bin`.

## Building

- 3DS: `make` with devkitARM (CI builds the .3dsx and .cia on every push; `latest` release = the QR).
- Web: `sh platform/web/build.sh` (clang with wasm32) → `build/web/index.html`, the same engine and screens in a browser.
- Tests: `sh tests/run.sh` (hit timing to the sample, every voice, the screens as PNGs).

GPL-3.0. Effects ported from Mutable Instruments (Emilie Gillet), Airwindows (Chris Johnson) and DaisySP (Electrosmith), all MIT: see THIRD_PARTY_NOTICES.md.
