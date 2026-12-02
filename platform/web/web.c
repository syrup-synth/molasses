// Molasses in a browser: the same engine and UI compiled to WebAssembly (no libc). The page feeds input and pulls
// audio and the two screens.
#include "../../src/engine.h"
#include "../../src/ui.h"
#define EXPORT __attribute__((visibility("default")))

void* memset(void* d, int c, unsigned long n) { unsigned char* p = (unsigned char*)d; while (n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, unsigned long n) { unsigned char* p = (unsigned char*)d; const unsigned char* q = (const unsigned char*)s; while (n--) *p++ = *q++; return d; }
void* memmove(void* d, const void* s, unsigned long n) { unsigned char* p = (unsigned char*)d; const unsigned char* q = (const unsigned char*)s; if (p < q) while (n--) *p++ = *q++; else { p += n; q += n; while (n--) *--p = *--q; } return d; }

static u32 gTop[TOPW * SCRH], gBot[BOTW * SCRH];
static float gL[4096], gR[4096];
static u32 gPrevHeld;

EXPORT void* topPtr(void) { return gTop; }
EXPORT void* botPtr(void) { return gBot; }
EXPORT float* lPtr(void) { return gL; }
EXPORT float* rPtr(void) { return gR; }
EXPORT void* songPtr(void) { return &gSong; }
EXPORT int songSize(void) { return (int)sizeof(Song); }
EXPORT void init(float sr, int haveLen) { gMidiPortN = 2; gMidiPortNames[1] = "WEB MIDI"; if (!engSongValid(&gSong, haveLen)) gSong.magic = 0; engInit(sr); uiInit(); }
// SESSIONS: the page keeps them in localStorage (the imports below)
#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))
IMPORT("sessRead") int jsSessRead(int slot, void* buf, int max);
IMPORT("sessWrite") int jsSessWrite(int slot, const void* buf, int len, const char* title);
IMPORT("sessTitle") int jsSessTitle(int slot, char* t);
IMPORT("sessDelete") int jsSessDelete(int slot);
IMPORT("textInput") int jsTextInput(const char* hint, char* buf, int max);
int platSessRead(int slot, void* buf, int max) { return jsSessRead(slot, buf, max); }
int platSessWrite(int slot, const void* buf, int len) { return jsSessWrite(slot, buf, len, gSong.title); }
int platSessTitle(int slot, char* t) { t[0] = 0; return jsSessTitle(slot, t); }
int platSessDelete(int slot) { return jsSessDelete(slot); }
int platTextInput(const char* hint, char* buf, int max) { return jsTextInput(hint, buf, max); }
EXPORT void render(int n) { if (n > 4096) n = 4096; engRenderF(gL, gR, n); }
EXPORT int frame(u32 held, int touch, int tx, int ty, float cx, float cy, float dt) {
	UiIn in; in.held = held; in.down = held & ~gPrevHeld; in.up = gPrevHeld & ~held; gPrevHeld = held;
	in.touch = touch; in.tx = tx; in.ty = ty; in.cx = cx; in.cy = cy; in.sx = 0; in.sy = 0; in.dt = dt;
	int ch = uiUpdate(&in); uiDraw(gTop, gBot); return ch;
}
EXPORT void setLatency(float s) { gUiLatency = s; }
EXPORT void setCpu(float f) { gCpuLoad += (f - gCpuLoad) * 0.1f; }
static short gIn[4096];
EXPORT short* inPtr(void) { return gIn; }
EXPORT void input(int n) { if (n > 4096) n = 4096; engInput(gIn, n); }   // the browser's microphone / line in
EXPORT int inputWanted(void) { return engInputOn(); }
EXPORT int playing(void) { return gPlaying; }
EXPORT void resetSong(void) { engSongDefault(&gSong); }

// MIDI: Web MIDI on the page (MIDI port 1 = WEB MIDI); the page passes messages in and sends what comes out
static double gMo[4];
static char gMidiMsgBuf[40];
EXPORT void midiIn(int st, int a, int b) { engMidiIn((u8)st, (u8)a, (u8)b); }
EXPORT double* midiOutPtr(void) { return gMo; }
EXPORT int midiOut(void) { u8 st, a, b; unsigned long long at; if (!engMidiOut(&st, &a, &b, &at)) return 0; gMo[0] = st; gMo[1] = a; gMo[2] = b; gMo[3] = (double)at; return 1; }
EXPORT double sampleClock(void) { return (double)engSampleClock(); }
EXPORT int midiPort(void) { return gMidiPort; }
EXPORT void midiStatus(int code, int nIn, int nOut) {   // 0 nothing yet, 1 no Web MIDI, 2 refused, 3 connected
	if (code == 1) mm_str(gMidiMsgBuf, 40, "THIS BROWSER HAS NO WEB MIDI", 0, 0);
	else if (code == 2) mm_str(gMidiMsgBuf, 40, "MIDI ACCESS REFUSED", 0, 0);
	else if (code == 3) { char a[6], b[6]; mm_itoa(nIn, a); mm_itoa(nOut, b); char t[40]; mm_str(t, 40, "WEB MIDI: ", a, " IN, "); mm_str(gMidiMsgBuf, 40, t, b, " OUT"); }
	else gMidiMsgBuf[0] = 0;
	gMidiMsg = gMidiMsgBuf;
}
