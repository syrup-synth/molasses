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
EXPORT void init(float sr, int haveSong) { gMidiPortN = 2; gMidiPortNames[1] = "WEB MIDI"; if (!haveSong || (gSong.magic != SONG_MAGIC && gSong.magic != SONG_MAGIC_OLD && gSong.magic != SONG_MAGIC_MOL3 && gSong.magic != SONG_MAGIC_MOL4 && gSong.magic != SONG_MAGIC_MOL5 && gSong.magic != SONG_MAGIC_MOL6 && gSong.magic != SONG_MAGIC_MOL7 && gSong.magic != SONG_MAGIC_MOL8)) gSong.magic = 0; engInit(sr); uiInit(); }
EXPORT void render(int n) { if (n > 4096) n = 4096; engRenderF(gL, gR, n); }
EXPORT int frame(u32 held, int touch, int tx, int ty, float cx, float cy, float dt) {
	UiIn in; in.held = held; in.down = held & ~gPrevHeld; in.up = gPrevHeld & ~held; gPrevHeld = held;
	in.touch = touch; in.tx = tx; in.ty = ty; in.cx = cx; in.cy = cy; in.sx = 0; in.sy = 0; in.dt = dt;
	int ch = uiUpdate(&in); uiDraw(gTop, gBot); return ch;
}
EXPORT void setLatency(float s) { gUiLatency = s; }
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
