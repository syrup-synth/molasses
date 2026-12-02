// SESSIONS and the session menu: SELECT > PROJECT opens it, SAVE AS a slot, change things, LOAD it back, RENAME, NEW, DELETE.
// The platform's storage is faked here (in memory).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/ui.h"
static unsigned char store[NSESS + 1][sizeof(Song)]; static int storeLen[NSESS + 1];
int platSessRead(int slot, void* buf, int max) { int n = storeLen[slot] < max ? storeLen[slot] : max; memcpy(buf, store[slot], (size_t)n); return n; }
int platSessWrite(int slot, const void* buf, int len) { memcpy(store[slot], buf, (size_t)len); storeLen[slot] = len; return 1; }
int platSessTitle(int slot, char* t) { if (!storeLen[slot]) return 0; memcpy(t, ((Song*)store[slot])->title, 16); return 1; }
int platSessDelete(int slot) { storeLen[slot] = 0; return 1; }
int platTextInput(const char* hint, char* buf, int max) { (void)hint; snprintf(buf, (size_t)max + 1, "%s", "acid jam"); return 1; }
static unsigned char fakeWav0[44 + 16 + 2048 * 8 * 2]; static int fakeWav0Len;
static unsigned char fakeWav1[44 + 256 * 4 * 2 * 4]; static int fakeWav1Len;
static unsigned char expBuf[1 << 20]; static int expLen, expOpen, expClosed; static char expName[64];
static void put16(unsigned char* p, unsigned v) { p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)((v >> 8) & 255); }
static void put32(unsigned char* p, u32 v) { p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)((v >> 8) & 255); p[2] = (unsigned char)((v >> 16) & 255); p[3] = (unsigned char)((v >> 24) & 255); }
static void buildFakeWavs(void) {
	// File 0: JUNK chunk + 16-bit mono PCM (8 cycles x 2048 samples, harmonics 1..8)
	unsigned char* p = fakeWav0;
	u32 dsz = 2048u * 8u * 2u;
	memcpy(p, "RIFF", 4); put32(p + 4, 4u + 16u + 24u + 8u + dsz); memcpy(p + 8, "WAVE", 4);
	memcpy(p + 12, "JUNK", 4); put32(p + 16, 8u); memset(p + 20, 0, 8);
	memcpy(p + 28, "fmt ", 4); put32(p + 32, 16u); put16(p + 36, 1u); put16(p + 38, 1u); put32(p + 40, 44100u); put32(p + 44, 88200u); put16(p + 48, 2u); put16(p + 50, 16u);
	memcpy(p + 52, "data", 4); put32(p + 56, dsz);
	for (int c = 0; c < 8; c++) for (int i = 0; i < 2048; i++) {
		short s = (short)(24000.f * sinf(6.2831853f * (float)(c + 1) * (float)i / 2048.f));
		put16(p + 60 + (c * 2048 + i) * 2, (unsigned)(unsigned short)s);
	}
	fakeWav0Len = 60 + (int)dsz;
	// File 1: 32-bit IEEE float stereo (4 cycles x 256 samples)
	p = fakeWav1; dsz = 256u * 4u * 2u * 4u;
	memcpy(p, "RIFF", 4); put32(p + 4, 36u + dsz); memcpy(p + 8, "WAVE", 4);
	memcpy(p + 12, "fmt ", 4); put32(p + 16, 16u); put16(p + 20, 3u); put16(p + 22, 2u); put32(p + 24, 48000u); put32(p + 28, 384000u); put16(p + 32, 8u); put16(p + 34, 32u);
	memcpy(p + 36, "data", 4); put32(p + 40, dsz);
	for (int c = 0; c < 4; c++) for (int i = 0; i < 256; i++) {
		union { float f; u32 u; } v;
		v.f = 0.8f * sinf(6.2831853f * (float)(c + 1) * (float)i / 256.f);
		int off = 44 + (c * 256 + i) * 8;
		put32(p + off, v.u); put32(p + off + 4, v.u);
	}
	fakeWav1Len = 44 + (int)dsz;
}
int platWavList(int idx, char* name32) {
	if (idx == 0) { snprintf(name32, 32, "SERUM_16.WAV"); return 1; }
	if (idx == 1) { snprintf(name32, 32, "FLOAT_32.WAV"); return 1; }
	name32[0] = 0; return 0;
}
int platWavRead(int idx, void* buf, int max) {
	const unsigned char* s = idx == 0 ? fakeWav0 : idx == 1 ? fakeWav1 : 0;
	int n = idx == 0 ? fakeWav0Len : idx == 1 ? fakeWav1Len : 0;
	if (!s || n <= 0) return 0;
	if (n > max) n = max;
	memcpy(buf, s, (size_t)n); return n;
}
int platExportOpen(const char* name) { snprintf(expName, sizeof(expName), "%s", name); expLen = 0; expOpen = 1; expClosed = 0; return 1; }
int platExportWrite(const void* buf, int len) {
	if (!expOpen || expLen + len > (int)sizeof(expBuf)) return 0;
	memcpy(expBuf + expLen, buf, (size_t)len); expLen += len; return 1;
}
int platExportClose(void) { expOpen = 0; expClosed = 1; return 1; }
static UiIn in; static float L[4096], R[4096];
static void step(int n) { for (int i = 0; i < n; i++) { in.dt = 1.f / 60; if (in.down) in.held |= in.down; uiUpdate(&in); engRenderF(L, R, 545); in.held &= ~in.down; in.down = 0; } }
static void tap(int x, int y) { in.touch = 1; in.tx = x; in.ty = y; step(2); in.touch = 0; step(1); }
static void press(u32 k) { in.down = k; step(1); in.up = k; step(1); in.up = 0; }
static void openMenu(void) { press(K_SELECT); tap(160, 68 + 5 * 21); }   // SELECT > PROJECT
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
#define ITEM(i) 140, 34 + (i) * 24 + 10   // a main-menu button
#define UPB 296, 60
#define OKB 296, 120
#define DNB 296, 180
static void slotPick(int k) {   // on a slot list: the side arrows to slot k, then OK (the list opens on the session's slot)
	int at = gSong.slot ? gSong.slot - 1 : 0, d = (k - 1) - at;
	for (int i = 0; i < (d < 0 ? -d : d); i++) tap(296, d < 0 ? 60 : 180);   // the side UP / DOWN arrows
	tap(OKB);
}
#define SLOT(k) k
int main(void) {
	gSong.magic = 0; engInit(32728); uiInit();
	openMenu();   // SELECT opens the browser; PROJECT is the session menu
	tap(ITEM(5)); check(!strcmp(gSong.title, "ACID JAM"), "RENAME (keyboard, upper case)");
	tap(ITEM(3)); slotPick(3); check(storeLen[3] == (int)sizeof(Song) && gSong.slot == 3, "SAVE AS slot 3");
	float bpm = engBpm(); gSong.pat[0].s[0][5].on ^= 1; gSong.m[M_BPM] = 0.9f; Song keep = gSong;
	openMenu(); tap(ITEM(2)); check(!memcmp(store[3], &gSong, sizeof(Song)), "SAVE (to its slot again)");
	openMenu(); tap(ITEM(1)); check(gSong.slot == 3, "NEW asks first"); tap(ITEM(1));
	check(gSong.slot == 0 && !gSong.title[0] && gSong.magic == SONG_MAGIC, "NEW SESSION (on the second tap)");
	openMenu(); tap(ITEM(4)); slotPick(3);
	check(!memcmp(&gSong, &keep, sizeof(Song)) && gSong.slot == 3, "LOAD it back, exactly");
	(void)bpm;
	openMenu(); tap(ITEM(3)); slotPick(9); openMenu(); tap(ITEM(4)); slotPick(12); check(gSong.slot == 9 && storeLen[9], "SAVE AS slot 9; LOAD an empty slot: nothing");
	press(K_B);   // back to the main menu
	tap(ITEM(6)); slotPick(9); check(storeLen[9] != 0, "DELETE asks first"); slotPick(9); check(storeLen[9] == 0, "DELETE");
	press(K_B); press(K_B); press(K_START); check(gPlaying, "closed: START plays");
	// the side arrows on the main menu: DOWN twice and OK = SAVE (to its slot); holding DOWN repeats
	openMenu(); tap(DNB); tap(DNB); storeLen[3] = 0; int sl = gSong.slot; tap(OKB); check(storeLen[sl] != 0 || sl == 0, "side DOWN DOWN OK = SAVE");
	press(K_B); press(K_B); openMenu(); in.touch = 1; in.tx = 296; in.ty = 180; step(60); in.touch = 0; step(1); press(K_B);
	// an older song in a slot loads converted
	static Song8 o; memset(&o, 0, sizeof o); o.magic = SONG_MAGIC_MOL8; for (int t = 0; t < NTRK; t++) { for (int k = 0; k < NP8; k++) o.p[t][k] = 0.4f; o.p[t][P_LEN] = 15.f / 127; }
	memcpy(store[5], &o, sizeof o); storeLen[5] = (int)sizeof o;
	openMenu(); tap(ITEM(4)); slotPick(5); check(gSong.magic == SONG_MAGIC && gSong.slot == 5 && engTrackLen(0) == 16, "an older session loads (converted)");
	// SD .wav wavetable picker (16-bit PCM with JUNK chunk + 32-bit float stereo)
	buildFakeWavs();
	press(K_SELECT); tap(160, 68 + 7 * 21);   // SELECT > WAV EXPORT & SD TABLES
	tap(ITEM(4));                              // SD .WAV > USER 1
	tap(OKB);                                  // pick SERUM_16.WAV (item 0)
	int z0 = 0, z15 = 0;
	for (int i = 1; i < TLEN; i++) {
		if (gTables[NTAB9][0][i - 1] < 0 && gTables[NTAB9][0][i] >= 0) z0++;
		if (gTables[NTAB9][15][i - 1] < 0 && gTables[NTAB9][15][i] >= 0) z15++;
	}
	int fltOk = engUserTableFromWav(1, fakeWav1, fakeWav1Len);
	int zf15 = 0;
	for (int i = 1; i < TLEN; i++) if (gTables[NTAB9 + 1][15][i - 1] < 0 && gTables[NTAB9 + 1][15][i] >= 0) zf15++;
	printf("  SD .wav: PCM16 z0=%d z15=%d, FLT32 ok=%d z15=%d\n", z0, z15, fltOk, zf15);
	check(z0 <= 1 && z15 >= 7 && fltOk && zf15 >= 3, "SD .wav picker (PCM16 + JUNK & IEEE float32 stereo)");
	// Internal resample of live output into USER 3
	engSongDefault(&gSong); engSongFix(); snprintf(gSong.title, 16, "ACID JAM");
	engTransport(0); engAudition(0, 1.f);
	for (int k = 0; k < 10; k++) engRenderF(L, R, 4096);
	int rsmOk = engResampleUserTable(2);
	int rsmNz = 0;
	for (int f = 0; f < TFR; f++) for (int i = 0; i < TLEN; i++) if (gSong.utab[2][f][i]) rsmNz++;
	check(rsmOk && rsmNz > 1000, "internal resample live output > USER 3");
	// WAV Export: 2-bar stereo mix & track stem via UI
	press(K_SELECT); tap(160, 68 + 7 * 21);   // SELECT > WAV EXPORT & SD TABLES
	tap(ITEM(0));                              // EXPORT MIX (2 BARS)
	int wavHdrOk = expClosed && expLen > 44 && !memcmp(expBuf, "RIFF", 4) && !memcmp(expBuf + 8, "WAVE", 4) && !memcmp(expBuf + 36, "data", 4);
	u32 dataSz = (u32)expBuf[40] | ((u32)expBuf[41] << 8) | ((u32)expBuf[42] << 16) | ((u32)expBuf[43] << 24);
	int expPeak = 0;
	for (int i = 44; i + 1 < expLen; i += 2) {
		short s = (short)((unsigned short)expBuf[i] | ((unsigned short)expBuf[i + 1] << 8));
		int a = s < 0 ? -s : s;
		if (a > expPeak) expPeak = a;
	}
	printf("  WAV export mix: %s, bytes=%d (data=%u), peak=%d\n", expName, expLen, dataSz, expPeak);
	check(wavHdrOk && expLen == (int)(44u + dataSz) && expPeak > 1000 && !strcmp(expName, "ACID_JAM_2B.WAV"), "WAV export 2-bar mix (valid RIFF/WAVE + audio)");
	press(K_SELECT); tap(160, 68 + 7 * 21);
	tap(ITEM(2));                              // EXPORT TRACK STEM (2B)
	check(expClosed && expLen > 44 && !strcmp(expName, "ACID_JAM_T1.WAV"), "WAV export track stem");
	return fails != 0;
}
