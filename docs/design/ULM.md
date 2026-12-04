# Butter: Ulm school restyle (design handoff)

Matt's approved look for Butter's two screens. Source mockups (2x scale, HTML) are in
`docs/design/ulm/`: `Main.dc.html` (top + bottom screen, kick selected), `Mixer.dc.html`
(PRF > MIX), `Clap.dc.html` (same as Main with track 03 clap selected). The mockups use a
web font and `{{...}}` template fields; read them for layout and colours, not as code.

All sizes below are **3DS pixels** (the mockups are 2x). **Restyle only**: keep the existing
geometry, touch kinds, `chKind()` choices, picker, page slider, double-tap defaults and
grey "asleep" tags. Nothing in this doc changes behaviour.

## Palette

| Token | Hex | Use |
| --- | --- | --- |
| bg | `#191816` | outside the panels |
| panel | `#22211F` | screen background |
| rail | `#2B2A27` | left nav rail |
| line | `#3A3935` | dividers only, never text |
| btn | `#0E0D0C` | every button, every knob (ring and cap) |
| btn edge | `#45433E` / knob edge `#4A4945` | 1 px outline |
| text | `#D9D6CE` | labels |
| text hi | `#F2EFE8` | values, active labels |
| dim | `#9C988E` | secondary text, inactive tabs |
| accent | `#E8B931` | active nav underline, play icon, page-map highlight |
| rec | `#D6452B` border, `#F08A74` text | REC button |
| label box | `#E8E5DD` with `#141311` text | text labels inside the control area only |
| row shade | `#2A2926` | selected track row on the top grid |

Track colours (`TCOL`, the old per-drum scheme, toned for graphite):
`#E0645A #E59A45 #DCC24E #5DB86A #4CC2D0 #4C8DDB #A77ED6 #DE5E7C` (tracks 1-8).

## Rules Matt set (each one was a correction, keep them exact)

1. **Knobs are black**: black ring, black cap, white value text inside the knob; the pointer
   notch is the current track's colour.
2. **Navigation buttons are black with plain text and an icon**: no white boxes on them.
   The active section / tab / page is shown by an **accent underline** (4 px at 2x = 2 px)
   along its bottom edge.
3. **White label boxes only inside the control area** (knob labels, stepper value, mixer
   names and dB values). Never on navigation.
4. **Button labels are the same size as the other text.**
5. **Current-drum colour** (`TCOL[gTrk]`):
   - the track box at the bottom of the left rail is filled with it (black text, "track" + number);
   - a 1 px frame (2 px at 2x) around the whole control area inside the navigation;
   - knob pointers; the track name on the top-screen page map; the value overlay's border.
6. **Play/pause** sits in the bottom screen's top-left corner (above the rail's section
   buttons), 24 px tall, black, accent icon.
7. **Value overlay on the TOP screen** (not the bottom): while a value is being changed, a
   large semi-transparent box centred on the top screen: ~150x60, fill `#0E0D0C` at ~78%,
   track-colour border, parameter name small, value large (2x font). Hide ~0.6 s after
   the last change.
8. **Light shadows and slight rounding**: buttons/knobs/label boxes get a 1 px darker drop
   below; corners rounded 1-2 px (3-8 px at 2x). On the 3DS do this cheaply: a 1 px shadow
   rect offset down and a trimmed corner pixel; no alpha blur.

## Top screen (400x240)

- Header 24 px: butter logo (isometric: two pats of butter on a waffle on a plate,
  "BUT" / "TER" on the pats in `#8A5D0A`), play state, bpm, pattern, step, cpu.
- Grid: 8 rows, name column with a 2 px track-colour bar + number in track colour, 16 (or 32)
  steps; hits filled in the track colour with height = velocity; selected row shaded.
- Page map, top-right corner (~88 px wide): 4 rows (SND FXM SEQ PRF) x 5 cells; the current
  cell in accent with dark text; under it "snd > flt 1/2" and "track 01 kick" (track colour).

## Bottom screen (320x240)

- Left rail 36 px: play/pause (24 px), section buttons (icon + label, black, accent underline
  when active), the track box (drum colour), REC (red outline).
- Tabs row 24 px: 5 tabs, icon + label, black, active = accent underline.
- Control area: 4x2 knobs inside the drum-colour frame; each knob has a white label box above it;
  3-6-value choices are a stepper (up arrow, white value box, down arrow).
- Page slider 24 px along the bottom: black segments, active one underlined in accent.

## Mixer (PRF > MIX)

9 strips (8 tracks + master): colour bar + number, white-boxed name, black pan knob with white
text, thick vertical fader whose cap carries a track-colour mark, white-boxed dB value, M / S
buttons. Selected strip shaded; a muted track's name is struck through. Faders, not knobs.

## Font

Inter Tight SemiBold (the mockups' font), baked by `tools/gen_fonts.py` as 16-level antialiased bitmaps with coverage boosted x2.4 so strokes are nearly solid (7 px and 14 px cap height). All UI text draws in capitals: Matt's pick (option C2) for sharpness at 1x.

## Open question for Matt (don't fix on your own)

Clap's colour `#DCC24E` is almost the accent `#E8B931`, so with clap selected the frame and
the active underline read as one colour (see `Clap.dc.html`). Matt hasn't picked a fix yet.
