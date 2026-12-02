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
EXPORT void init(float sr, int haveSong) { if (!haveSong || (gSong.magic != SONG_MAGIC && gSong.magic != SONG_MAGIC_OLD && gSong.magic != SONG_MAGIC_MOL3 && gSong.magic != SONG_MAGIC_MOL4 && gSong.magic != SONG_MAGIC_MOL5)) gSong.magic = 0; engInit(sr); uiInit(); }
EXPORT void render(int n) { if (n > 4096) n = 4096; engRenderF(gL, gR, n); }
EXPORT int frame(u32 held, int touch, int tx, int ty, float cx, float cy, float dt) {
	UiIn in; in.held = held; in.down = held & ~gPrevHeld; in.up = gPrevHeld & ~held; gPrevHeld = held;
	in.touch = touch; in.tx = tx; in.ty = ty; in.cx = cx; in.cy = cy; in.sx = 0; in.sy = 0; in.dt = dt;
	int ch = uiUpdate(&in); uiDraw(gTop, gBot); return ch;
}
EXPORT void setLatency(float s) { gUiLatency = s; }
EXPORT int playing(void) { return gPlaying; }
EXPORT void resetSong(void) { engSongDefault(&gSong); }
