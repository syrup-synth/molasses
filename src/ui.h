// Butter UI: drawn in software into two 0xRRGGBB buffers (top 400x240, bottom 320x240), so the 3DS and the
// web page show exactly the same screens. Key bits match libctru's KEY_* values.
#ifndef MOLASSES_UI_H
#define MOLASSES_UI_H
#include "engine.h"

enum {
	K_A = 1 << 0, K_B = 1 << 1, K_SELECT = 1 << 2, K_START = 1 << 3, K_DRIGHT = 1 << 4, K_DLEFT = 1 << 5,
	K_DUP = 1 << 6, K_DDOWN = 1 << 7, K_R = 1 << 8, K_L = 1 << 9, K_X = 1 << 10, K_Y = 1 << 11,
	K_ZL = 1 << 14, K_ZR = 1 << 15
};

typedef struct {
	u32 down, held, up;      // buttons
	int touch, tx, ty;       // bottom screen touch (touch = 1 while held)
	float cx, cy;            // circle pad, -1..1 (up = +)
	float sx, sy;            // C-stick, -1..1
	float dt;                // seconds since the last update
} UiIn;

#define TOPW 400
#define BOTW 320
#define SCRH 240

void uiInit(void);
int uiUpdate(const UiIn* in);   // returns 1 when the song changed (time to save)
void uiDraw(u32* top, u32* bot);
// SYRUP LINK: the UI sets gLinkMode (0 OFF, 1 HOST, 2 JOIN, 3 IR SEND, 4 IR RECEIVE) and gLinkOffsetMs; the platform
// does the radio and fills in the status. gLinkAvail = 0 where there's no radio (the web).
extern int gLinkMode, gLinkAvail, gLinkPeers; extern float gLinkOffsetMs, gLinkRx; extern const char* gLinkMsg;
// TAP: the platform watches the shake sensor (gTapSrc 1) or the mic (2) at sensitivity gTapSens and calls uiTapHit
extern int gTapSrc, gTapAvail, gMutate; extern float gTapSens, gUiLatency;   // gUiLatency: the audio buffering, in seconds
void uiTapHit(float vel);
// MIDI: the UI picks gMidiPort (0 = off .. gMidiPortN - 1, named gMidiPortNames) and the platform connects it and
// carries engMidiIn / engMidiOut; gMidiMsg and gMidiAddr say how it went
extern int gMidiPort, gMidiPortN; extern const char* gMidiPortNames[4]; extern const char* gMidiMsg; extern char gMidiAddr[40];
void uiShake(float amount);   // MUTATE on: a sustained shake (0..1) mutates the selected track
extern int gTiltMode; extern float gTiltAmt;   // 3DS tilt mod: 0=OFF, 1=PRESS (active track), 2=MFILT, 3=XY
void uiTilt(float x, float y);                 // normalized -1..+1 accelerometer/gyro tilt from 3DS hardware
void uiNotice(const char* line1, const char* line2);   // a message that stays on the top screen
// SESSIONS (the START menu): the platform keeps NSESS slots of whole songs. Each has a weak default here (none).
int platSessRead(int slot, void* buf, int max);         // slot 1..NSESS into buf: the bytes read (0 = empty)
int platSessWrite(int slot, const void* buf, int len);  // 1 = saved
int platSessTitle(int slot, char* title16);             // 1 = there's a session there (its title, maybe empty)
int platSessDelete(int slot);
int platTextInput(const char* hint, char* buf, int max);   // a keyboard: 1 = entered
// SD WAVETABLES & WAV EXPORT (weak defaults in ui.c; 3DS uses sdmc:/3ds/butter/wavetables/ and exports/)
int platWavList(int idx, char* name32);                    // idx 0..63: 1 = exists (writes filename), 0 = end
int platWavRead(int idx, void* buf, int max);              // read raw .wav file into buf: bytes read (0 = error)
int platExportOpen(const char* name);                      // open output .wav file in exports/: 1 = ok
int platExportWrite(const void* buf, int len);             // stream bytes to open export: 1 = ok
int platExportClose(void);                                 // close export file: 1 = ok
// SD LIBRARY (patches / kits / patterns / efx chains in sdmc:/3ds/butter/{patches,kits,patterns,efx}/)
int platLibList(int kind, int idx, char* name32, int* tagOut);   // idx 0..63: 1 = exists (display name + tag), 0 = end
int platLibRead(int kind, int idx, void* buf, int max);          // read item idx into buf: bytes read (0 = error)
int platLibWrite(int kind, const char* filename, const void* buf, int len); // atomic save: 1 = ok
int platLibDelete(int kind, int idx);                            // delete item idx: 1 = ok
extern int gCanQuit, gQuit;
void uiMenu(void);   // open the START menu (the platforms do when Molasses starts)   // the platform can quit (the 3DS): the menu's QUIT sets gQuit

#endif
