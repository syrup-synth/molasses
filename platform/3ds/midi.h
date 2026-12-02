// MIDI on the 3DS: Wi-Fi (RTP-MIDI, UDP) and the IR adapter (see midi.c)
#ifndef MOLASSES_MIDI_H
#define MOLASSES_MIDI_H
void midiInit(void);
void midiTick(void);
void midiExit(void);
#endif
