// SESSIONS and the session menu: SELECT > PROJECT opens it, SAVE AS a slot, change things, LOAD it back, RENAME, NEW, DELETE.
// The platform's storage is faked here (in memory).
#include <stdio.h>
#include <string.h>
#include "../src/ui.h"
static unsigned char store[NSESS + 1][sizeof(Song)]; static int storeLen[NSESS + 1];
int platSessRead(int slot, void* buf, int max) { int n = storeLen[slot] < max ? storeLen[slot] : max; memcpy(buf, store[slot], (size_t)n); return n; }
int platSessWrite(int slot, const void* buf, int len) { memcpy(store[slot], buf, (size_t)len); storeLen[slot] = len; return 1; }
int platSessTitle(int slot, char* t) { if (!storeLen[slot]) return 0; memcpy(t, ((Song*)store[slot])->title, 16); return 1; }
int platSessDelete(int slot) { storeLen[slot] = 0; return 1; }
int platTextInput(const char* hint, char* buf, int max) { (void)hint; snprintf(buf, (size_t)max + 1, "%s", "acid jam"); return 1; }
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
	return fails != 0;
}
