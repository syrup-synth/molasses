// Molasses UI. Top screen = the unit's display: the whole sequencer, always big (every track, its own playhead).
// Bottom screen = the controls: track strip, the selected track's touch steps, two rows of thick vertical sliders.
// D-pad = transport and patterns, L / R = pages, A = play the track, X = tap tempo, Y = mute, C-stick = the slider
// last touched, circle pad = XY (wavetable POS and TUNE of the whole kit), or velocity / nudge while editing a step.
#include "ui.h"
#include "font8.h"
#include "presets.h"

// ---------------------------------------------------------------- look
#define C_BG 0x140D08
#define C_PANEL 0x21160E
#define C_CELL 0x2E2017
#define C_LINE 0x3D2B1D
#define C_TEXT 0xF2DCC0
#define C_DIM 0x8A6F55
#define C_AMBER 0xFFA62B
#define C_WHITE 0xFFF4E0
static const u32 TCOL[NTRK] = {0xFF5A36, 0xFFA62B, 0xFFD23F, 0x9BE564, 0x3FD2C7, 0x4F8CFF, 0xB06CFF, 0xFF5FA8};

enum { PG_TONE, PG_SHAPE, PG_MASTER, PG_FX, PG_COLOR, PG_KITS, PG_LINK, NPG };
#define NSTRIP 5   // TONE, SHAPE, MIX, FX, COLOR: the knob strip
static const char* PG_NAME[NPG] = {"TONE", "SHAPE", "MIX", "FX", "COLOR", "KITS", "LINK"};

// SYRUP LINK settings (the platform does the radio work; see platform/3ds/link.c)
int gLinkMode, gLinkAvail; float gLinkOffsetMs = -25.f, gLinkRx = 99.f; int gLinkPeers; const char* gLinkMsg = "";
static float gLinkV[2] = {0, 0.375f};   // the sliders: mode, delay (-100..+100 ms; starts at -25: Molasses buffers a little more audio than Syrup)
static const char* LINK_N[5] = {"OFF", "HOST", "JOIN", "IR OUT", "IR IN"};

static int gTrk, gPage, gEdit = -1, gSel = -1;   // selected track, page, step being edited, last slider touched
static int gTouchKind, gTouchIdx; static float gTouchT; static int gTouchX0, gTouchY0, gTouchLastY, gTouchMoved;
static float gTapT[4]; static int gTapN; static float gTime;
static int gCopyOk; static Step gClip;
static char gToast[48]; static float gToastT;
static int gChanged;
static const char *gNote1, *gNote2;
void uiNotice(const char* a, const char* b) { gNote1 = a; gNote2 = b; }
static float gFlash[NTRK];

static u32* FB; static int FW;

// ---------------------------------------------------------------- drawing
static inline u32 mix(u32 a, u32 b, float t) {
	if (t <= 0) return a; if (t >= 1) return b;
	int r = (int)(((a >> 16) & 255) + ((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
	int g = (int)(((a >> 8) & 255) + ((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
	int bl = (int)((a & 255) + ((int)(b & 255) - (int)(a & 255)) * t);
	return (u32)(r << 16 | g << 8 | bl);
}
static void rect(int x, int y, int w, int h, u32 c) {
	if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
	if (x + w > FW) w = FW - x; if (y + h > SCRH) h = SCRH - y;
	for (int j = 0; j < h; j++) { u32* p = FB + (y + j) * FW + x; for (int i = 0; i < w; i++) p[i] = c; }
}
static void frame(int x, int y, int w, int h, u32 c) { rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c); }
static inline void pset(int x, int y, u32 c) { if (x >= 0 && x < FW && y >= 0 && y < SCRH) FB[y * FW + x] = c; }
static void text(int x, int y, const char* s, u32 c) {
	for (; *s; s++, x += 8) { const u8* g = FONT8 + (u8)*s * 8; for (int r = 0; r < 8; r++) for (int b = 0; b < 8; b++) if (g[r] & (0x80 >> b)) pset(x + b, y + r, c); }
}
static int slen(const char* s) { int n = 0; while (s[n]) n++; return n; }
static void text7(int x, int y, const char* s, u32 c) {   // condensed (7 px): slider labels and values
	for (; *s; s++, x += 7) { const u8* g = FONT8 + (u8)*s * 8; for (int r = 0; r < 8; r++) for (int b = 0; b < 7; b++) if (g[r] & (0x80 >> b)) pset(x + b, y + r, c); }
}
static void text7C(int cx, int y, const char* s, u32 c) { text7(cx - (slen(s) * 7 - 1) / 2, y, s, c); }
static void textC(int cx, int y, const char* s, u32 c) { text(cx - slen(s) * 4, y, s, c); }
static void textN(int x, int y, const char* s, int maxc, u32 c) { char b[64]; int i = 0; for (; s[i] && i < maxc && i < 63; i++) b[i] = s[i]; b[i] = 0; text(x, y, b, c); }
static void lineV(int x, int y0, int y1, u32 c) { if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } for (int y = y0; y <= y1; y++) pset(x, y, c); }

static void toast(const char* a, const char* b) { mm_str(gToast, sizeof(gToast), a, b, 0); gToastT = 1.6f; }

// ---------------------------------------------------------------- slider model: what the 16 sliders are on this page
// returns a pointer to the 0..1 value (or 0 for a button / empty), its label, help and positions
typedef struct { float* v; const char* name; const char* help; int steps; int kind; int idx; } Slot;   // kind 0 track, 1 master, 2 step, 3 level, 4 button
static float gStepVal[8];   // step edit values as 0..1, synced both ways with the step
static const char* BTN[4] = {"CLEAR", "COPY", "PASTE", "DONE"};

static Step* editStep(void) { return gEdit >= 0 ? &gSong.pat[gSong.curPat].s[gTrk][gEdit] : 0; }
static void stepToVals(void) {
	Step* s = editStep(); if (!s) return;
	gStepVal[0] = (float)(s->vel - 1) / 126.f; gStepVal[1] = ((float)s->nudge + 60.f) / 120.f;
	gStepVal[2] = (float)(s->ratchet - 1) / 3.f; gStepVal[3] = (float)s->chance / 100.f;
	for (int k = 0; k < NL; k++) gStepVal[4 + k] = s->lock[k] ? (float)(s->lock[k]) / 255.f : 0;
}
static void valsToStep(void) {
	Step* s = editStep(); if (!s) return;
	s->vel = (u8)(1 + (int)(gStepVal[0] * 126.f + 0.5f)); s->nudge = (s8)((int)(gStepVal[1] * 120.f + 0.5f) - 60);
	s->ratchet = (u8)(1 + (int)(gStepVal[2] * 3.f + 0.5f)); s->chance = (u8)(int)(gStepVal[3] * 100.f + 0.5f);
	for (int k = 0; k < NL; k++) { int l = (int)(gStepVal[4 + k] * 255.f + 0.5f); s->lock[k] = (u8)(l < 3 ? 0 : l > 255 ? 255 : l); }
}

static Slot slotP(int pg, int i) {
	Slot s = {0, "", "", 0, 0, 0};
	if (gEdit >= 0) {
		if (i < 8) { s.v = &gStepVal[i]; s.name = LINFO[i].name; s.help = LINFO[i].help; s.steps = i == 2 ? 4 : 0; s.kind = 2; s.idx = i; }
		else { s.kind = 4; s.idx = (i - 8) / 2; s.name = BTN[(i - 8) / 2]; }
		return s;
	}
	if (pg == PG_KITS) return s;
	if (pg == PG_LINK) {
		if (i == 0) { s.v = &gLinkV[0]; s.name = "LINK"; s.help = "HOST: SYRUP FOLLOWS  JOIN: FOLLOW SYRUP"; s.steps = 5; s.kind = 5; s.idx = 0; }
		if (i == 1) { s.v = &gLinkV[1]; s.name = "DELAY"; s.help = "LINK DELAY: + PLAYS LATER, - SOONER"; s.kind = 5; s.idx = 1; }
		return s;
	}
	if (pg == PG_MASTER) {   // the mixer: one tall fader per track
		if (i < 8) { s.v = &gSong.p[i][P_LEVEL]; s.name = gSong.name[i]; s.help = "LEVEL (HOLD THE TRACK BUTTON = MUTE)"; s.kind = 3; s.idx = i; }
		return s;
	}
	if (pg == PG_COLOR) {   // ensemble, tape, lo-fi, reverb / delay tone; and each track's kind of DRIVE
		if (i < 8) { s.v = &gSong.x[i]; s.name = XINFO[i].name; s.help = XINFO[i].help; s.kind = 7; s.idx = i; }
		else { s.v = &gSong.dtype[i - 8]; s.name = gSong.name[i - 8]; s.help = "DRIVE KIND: SOFT, OD, FOLD, TAPE"; s.steps = 4; s.kind = 8; s.idx = i - 8; }
		return s;
	}
	if (pg == PG_FX) {   // tempo, swing, delay, reverb, volume; and each track's send to the delay and reverb
		if (i < 8) { s.v = &gSong.m[i]; s.name = MINFO[i].name; s.help = MINFO[i].help; s.steps = MINFO[i].steps; s.kind = 1; s.idx = i; }
		else { s.v = &gSong.p[i - 8][P_SEND]; s.name = gSong.name[i - 8]; s.help = "SEND: this track to the delay and reverb"; s.kind = 6; s.idx = i - 8; }
		return s;
	}
	int p = pg * 16 + i;
	s.v = &gSong.p[gTrk][p]; s.name = PINFO[p].name; s.help = PINFO[p].help; s.steps = PINFO[p].steps; s.kind = 0; s.idx = p;
	return s;
}
static int gSelPage;   // the page of the knob last touched (the knob strip holds three)
static Slot slot(int i) { return slotP(gPage, i); }
static Slot selSlot(void) { return slotP(gSelPage, gSel); }

static void slotFmt(const Slot* s, char* o) {
	o[0] = 0;
	if (!s->v) return;
	if (s->kind == 0 || s->kind == 3 || s->kind == 6) engFmtParam(s->kind == 3 ? P_LEVEL : s->kind == 6 ? P_SEND : s->idx, *s->v, o, 12);
	else if (s->kind == 1) engFmtMaster(s->idx, *s->v, o, 12);
	else if (s->kind == 7) engFmtColor(s->idx, *s->v, o, 12);
	else if (s->kind == 8) engFmtDrive(*s->v, o, 12);
	else if (s->kind == 5) { if (s->idx == 0) mm_str(o, 12, LINK_N[gLinkMode], 0, 0); else { int ms = (int)(gLinkV[1] * 200.f + 0.5f) - 100; int k = 0; if (ms > 0) o[k++] = '+'; k += mm_itoa(ms, o + k); o[k++] = 'M'; o[k++] = 'S'; o[k] = 0; } }
	else if (s->kind == 2) {
		Step* st = editStep(); if (!st) return;
		switch (s->idx) {
		case 0: mm_itoa(st->vel, o); break;
		case 1: { int k = 0; if (st->nudge > 0) o[k++] = '+'; mm_itoa((int)(st->nudge * 100 / 133), o + k); break; }
		case 2: { int k = mm_itoa(st->ratchet, o); o[k++] = 'X'; o[k] = 0; break; }
		case 3: { int k = mm_itoa(st->chance, o); o[k++] = '%'; o[k] = 0; break; }
		default: { int l = st->lock[s->idx - 4]; if (!l) mm_str(o, 12, "--", 0, 0);
			else { float v = (float)(l - 1) / 254.f; static const int PM[4] = {P_POS, P_TUNE, P_DECAY, P_FM}; engFmtParam(PM[s->idx - 4], v, o, 12); } }
		}
	}
}
static float quant(float v, int steps) { if (steps < 2) return v; int i = (int)(v * (float)(steps - 1) + 0.5f); return (float)i / (float)(steps - 1); }
static void slotSet(const Slot* s, float v) {
	if (!s->v) return;
	v = v < 0 ? 0 : v > 1 ? 1 : v;
	*s->v = v;
	if (s->kind == 2) valsToStep();
	if (s->kind == 5) { if (s->idx == 0) { int m = (int)(gLinkV[0] * 4.f + 0.5f); if (!gLinkAvail && m) { m = 0; *s->v = 0; toast("LINK NEEDS A 3DS / 2DS", 0); } gLinkMode = m; } else gLinkOffsetMs = gLinkV[1] * 200.f - 100.f; return; }
	gChanged = 1;
}

// ---------------------------------------------------------------- bottom screen
#define STRIP_H 20
#define STEP_Y 21
#define STEP_H 19
#define SL_Y 62
#define SL_H 89

static void drawKits(void);
static int stepAt(int x, int y) { if (y < STEP_Y || y >= STEP_Y + 2 * STEP_H + 1) return -1; int row = (y - STEP_Y) / (STEP_H + 1); if (row > 1) row = 1; return row * 16 + x / 20; }

// knobs: a ring of the value (270 degrees, from bottom left), a pointer, the value above and the name below
#define KN_Y 62
#define KN_H 77
#define SC_Y 217
#define NCOL (NSTRIP * 8)   // the strip: TONE, SHAPE, MIX, FX side by side, 8 columns each
static float gScroll, gScrollT;   // the strip's position in columns (0..16): the slider at the bottom slides it
static signed char gKA[33][33];   // angle along the sweep (0..100, -1 = the gap at the bottom) for each pixel near a knob
static void knobTable(void) {
	for (int y = 0; y < 33; y++) for (int x = 0; x < 33; x++) {
		float dx = (float)(x - 16), dy = (float)(y - 16), ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
		float a = ax > ay ? (ay / (ax + 1e-6f)) : (ax / (ay + 1e-6f)); a = a * (0.7854f + 0.273f * (1.f - a));   // atan, first octant
		if (ay > ax) a = 1.5708f - a;
		float ang = dx >= 0 ? (dy <= 0 ? 1.5708f - a : 1.5708f + a) : (dy <= 0 ? -1.5708f + a : -1.5708f - a);   // 0 = up, clockwise
		if (ang < -3.1416f) ang += 6.2832f;
		float f = (ang + 2.3562f) / 4.7124f;   // -135 .. +135 degrees -> 0 .. 1
		gKA[y][x] = (signed char)(f < 0 || f > 1 ? -1 : (int)(f * 100.f));
	}
}
static void drawKnob(const Slot* s, int x, int y, int sel) {
	u32 col = s->kind == 1 ? C_AMBER : s->kind == 7 ? 0xE08A5A : s->kind == 3 || s->kind == 6 || s->kind == 8 ? TCOL[s->idx] : s->kind == 2 ? C_WHITE : s->kind == 5 ? 0x3FD2C7 : TCOL[gTrk];
	rect(x, y, 40, KN_H - 1, sel ? 0x2A1C12 : C_PANEL);
	if (!s->v) return;
	char val[16]; slotFmt(s, val);
	text7C(x + 20, y + 3, val, sel ? C_WHITE : C_TEXT);
	float v = *s->v; int off = s->kind == 2 && s->idx >= 4 && v < 0.012f;   // a step lock that's off
	int cx = x + 20, cy = y + 36, lit = (int)(v * 100.f + 0.5f);
	for (int j = 0; j < 33; j++) for (int i = 0; i < 33; i++) {
		int dx = i - 16, dy = j - 16, r2 = dx * dx + dy * dy;
		if (r2 > 256) continue;
		if (r2 >= 132) { int a = gKA[j][i]; if (a < 0) continue; pset(cx + dx, cy + dy, !off && a <= lit ? col : 0x3A291C); }   // the ring
		else if (r2 <= 90) pset(cx + dx, cy + dy, r2 > 72 ? 0x0C0805 : 0x1A110B);   // the cap
	}
	if (s->steps > 1 && s->steps <= 12) for (int k = 0; k < s->steps; k++) { float a = -2.3562f + 4.7124f * (float)k / (float)(s->steps - 1); pset(cx + (int)(mm_sin(a) * 18.5f), cy - (int)(mm_sin(a + 1.5708f) * 18.5f), C_DIM); }
	if (!off) { float a = -2.3562f + 4.7124f * v, sx = mm_sin(a), cy2 = -mm_sin(a + 1.5708f);
		for (int k = 2; k <= 8; k++) { int px = cx + (int)(sx * (float)k + (sx < 0 ? -0.5f : 0.5f)), py = cy + (int)(cy2 * (float)k + (cy2 < 0 ? -0.5f : 0.5f)); pset(px, py, C_WHITE); pset(px + 1, py, C_WHITE); } }
	char nm[8]; int k = 0; for (; s->name[k] && k < 5; k++) nm[k] = s->name[k]; nm[k] = 0;
	text7C(x + 20, y + KN_H - 13, nm, sel ? C_AMBER : C_DIM);
}
static int stripPage(void) { return gPage < NSTRIP; }
static void drawFader(int t, int x, int y, int sel) {   // MIX: a tall thick fader per track, with its hit light
	Slot s = slotP(PG_MASTER, t); int h = 2 * KN_H - 1, mut = (gSong.mute >> t) & 1; u32 c = mut ? C_DIM : TCOL[t];
	rect(x, y, 40, h, sel ? 0x2A1C12 : C_PANEL);
	char val[16]; slotFmt(&s, val); text7C(x + 20, y + 3, val, sel ? C_WHITE : C_TEXT);
	int ty = y + 14, th = h - 30, tx = x + 9, tw = 22;
	rect(tx, ty, tw, th, 0x0C0805);
	for (int k = 0; k <= 4; k++) { int yy = ty + th - 3 - k * (th - 6) / 4; rect(tx - 5, yy, 4, 1, C_DIM); }
	int fh = (int)(*s.v * (float)(th - 6));
	rect(tx + 3, ty + th - 3 - fh, tw - 6, fh, mix(C_BG, c, 0.5f));
	rect(tx - 2, ty + th - 7 - fh, tw + 4, 7, c); rect(tx - 2, ty + th - 4 - fh, tw + 4, 1, C_BG);   // the cap
	rect(x + 35, ty + th - (int)(gFlash[t] * (float)th), 3, (int)(gFlash[t] * (float)th), c);   // hit light
	char nm[8]; int k = 0; for (; s.name[k] && k < 5; k++) nm[k] = s.name[k]; nm[k] = 0;
	text7C(x + 20, y + h - 12, nm, mut ? C_DIM : sel ? C_AMBER : C_DIM);
}
static void drawStrip(void) {   // the three knob pages side by side, slid by the bar at the bottom
	for (int c = 0; c < NCOL; c++) {
		int x = (int)((float)c * 40.f - gScroll * 40.f + (gScroll >= 0 ? 0.f : 0.f));
		if (x <= -40 || x >= BOTW) continue;
		int pg = c / 8, i = c % 8;
		if (pg == PG_MASTER) drawFader(i, x, KN_Y, gSel == i && gSelPage == pg);
		else for (int r = 0; r < 2; r++) { Slot sl = slotP(pg, r * 8 + i); drawKnob(&sl, x, KN_Y + r * KN_H, gSel == r * 8 + i && gSelPage == pg); }
		if (i == 0 && c) rect(x, KN_Y, 1, 2 * KN_H - 1, C_AMBER);
	}
	// the bar: the three pages' names, and the window you're looking at
	int y = SC_Y, h = SCRH - SC_Y, tw = BOTW * 8 / NCOL;
	rect(0, y, BOTW, h, 0x0C0805);
	for (int p = 0; p < NSTRIP; p++) { int x0 = p * BOTW / NSTRIP; if (p) rect(x0, y + 3, 1, h - 6, C_LINE); text7C(x0 + BOTW / NSTRIP / 2, y + 8, PG_NAME[p], C_DIM); }
	int tx = (int)(gScroll / (float)(NCOL - 8) * (float)(BOTW - tw));
	rect(tx, y + 1, tw, h - 2, 0x2A1C12);
	rect(tx, y + 1, tw, 2, C_AMBER); rect(tx, y + h - 3, tw, 2, C_AMBER); rect(tx, y + 1, 2, h - 2, C_AMBER); rect(tx + tw - 2, y + 1, 2, h - 2, C_AMBER);
	text7C(tx + tw / 2, y + 8, PG_NAME[(int)(gScroll / 8.f + 0.5f)], C_WHITE);
}
static void drawStepKnobs(void) {   // step edit: the step's knobs, and its buttons
	for (int i = 0; i < 8; i++) { Slot sl = slot(i); drawKnob(&sl, i * 40, KN_Y, gSel == i && gSelPage == gPage); }
	int y = KN_Y + KN_H; rect(0, y, BOTW, SCRH - y, C_BG);
	for (int b = 0; b < 4; b++) { int bx = b * 80 + 4, ok = !(b == 2 && !gCopyOk);
		rect(bx, y + 14, 72, 52, ok ? mix(C_PANEL, C_AMBER, b == 3 ? 0.35f : 0.12f) : C_PANEL);
		frame(bx, y + 14, 72, 52, ok ? C_AMBER : C_LINE); textC(bx + 36, y + 36, BTN[b], ok ? C_TEXT : C_DIM); }
}

static void drawBottom(u32* bot) {
	FB = bot; FW = BOTW; rect(0, 0, BOTW, SCRH, C_BG);
	// track strip
	for (int t = 0; t < NTRK; t++) {
		int x = t * 40, sel = t == gTrk, mut = (gSong.mute >> t) & 1;
		u32 c = TCOL[t];
		rect(x, 0, 39, STRIP_H - 1, sel ? mix(C_BG, c, 0.45f) : mix(C_BG, c, 0.12f + gFlash[t] * 0.4f));
		if (sel) rect(x, STRIP_H - 3, 39, 2, c);
		char nm[8]; int k = 0; for (; gSong.name[t][k] && k < 5; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		text7C(x + 20, 5, nm, mut ? C_DIM : sel ? C_WHITE : C_TEXT);
		if (mut) rect(x + 2, 9, 35, 1, C_DIM);
	}
	// the selected track's steps, two rows of 16
	int len = engTrackLen(gTrk); const Step* st = gSong.pat[gSong.curPat].s[gTrk]; u32 c = TCOL[gTrk];
	for (int i = 0; i < NSTEP; i++) {
		int x = (i & 15) * 20, y = STEP_Y + (i >> 4) * (STEP_H + 1);
		if (i >= len) { rect(x + 1, y, 18, STEP_H, 0x1A110B); continue; }
		u32 bg = (i & 3) == 0 ? 0x3A291C : C_CELL;
		rect(x + 1, y, 18, STEP_H, bg);
		if (st[i].on) {
			float vv = (float)st[i].vel / 127.f; int h = 4 + (int)(vv * (STEP_H - 6));
			rect(x + 2, y + STEP_H - 1 - h, 16, h, mix(bg, c, 0.45f + 0.55f * vv));
			if (st[i].ratchet > 1) for (int r = 0; r < st[i].ratchet; r++) rect(x + 3 + r * 4, y + 2, 2, 2, C_WHITE);
			int lk = 0; for (int k = 0; k < NL; k++) lk |= st[i].lock[k] != 0;
			if (lk) rect(x + 14, y + 2, 3, 3, C_BG);
			if (st[i].chance < 100) for (int yy = y + 1; yy < y + STEP_H - 1; yy += 2) rect(x + 2 + ((yy >> 1) & 1) * 8, yy, 8, 1, bg);
		}
		if (gPlaying && gPlayStep[gTrk] == i) frame(x + 1, y, 18, STEP_H, C_WHITE);
		if (i == gEdit) { frame(x, y - 1, 20, STEP_H + 2, C_AMBER); frame(x + 1, y, 18, STEP_H, C_AMBER); }
	}
	rect(0, SL_Y - 2, BOTW, 1, C_LINE);
	if (gEdit >= 0) drawStepKnobs();
	else if (stripPage()) drawStrip();
	if (gPage == PG_KITS && gEdit < 0) drawKits();
	if (gPage == PG_LINK && gEdit < 0) {
		for (int i = 0; i < 2; i++) { Slot sl = slot(i); drawKnob(&sl, i * 40, KN_Y, gSel == i && gSelPage == gPage); }
		int x = 92, y = SL_Y + 8; u32 st = C_DIM; const char* l1 = gLinkMsg && gLinkMsg[0] ? gLinkMsg : "LINK OFF";
		if (gLinkMode) { int ok = gLinkMode == 1 || gLinkMode == 3 ? 1 : gLinkRx < 1.5f; st = ok ? 0x9BE564 : C_AMBER; l1 = gLinkMsg && gLinkMsg[0] ? gLinkMsg : LINK_N[gLinkMode]; }
		rect(x, y + 1, 6, 6, st); textN(x + 12, y, l1, 26, C_TEXT);
		if (gLinkMode == 1) { char n[24], k[6]; mm_itoa(gLinkPeers, k); mm_str(n, 24, "FOLLOWERS: ", k, 0); text(x + 12, y + 14, n, C_DIM); }
		if (gLinkMode == 2 || gLinkMode == 4) text(x + 12, y + 14, gLinkRx < 1.5f ? "SYNCED TO THE HOST" : "WAITING FOR THE HOST", C_DIM);
		static const char* H[] = {"SYNC WITH SYRUP ON ANOTHER 3DS", "", "JOIN: SYRUP'S LINK = WIFI HOST", "  MOLASSES FOLLOWS ITS PLAY,", "  TEMPO AND STEP", "HOST: SYRUP'S LINK = WIFI JOIN", "IR: THE SAME OVER INFRARED,", "  CONSOLES FACING EACH OTHER", "", "NO ROUTER NEEDED. IF THE TWO", "FLAM, MOVE DELAY."};
		for (int i = 0; i < 11; i++) text7(92, y + 34 + i * 11, H[i], i ? C_DIM : C_TEXT);
	}
}

// ---------------------------------------------------------------- top screen
#define ROW_Y 18
#define ROW_H 24
#define GRID_X 52
#define CELL_W 20

static void drawWaveMini(int x, int y, int w, int h, int t) {
	const float* P = gSong.p[t]; int tb = (int)(P[P_TABLE] * (NTAB - 1) + 0.5f);
	float fp = P[P_POS] * (TFR - 1); int f0 = (int)fp; float ff = fp - (float)f0; int f1 = f0 + 1 < TFR ? f0 + 1 : f0;
	rect(x, y, w, h, 0x0C0805); rect(x, y + h / 2, w, 1, C_LINE);
	int py = -1;
	for (int i = 0; i < w; i++) {
		int k = i * TLEN / w; float v = gTables[tb][f0][k] + (gTables[tb][f1][k] - gTables[tb][f0][k]) * ff;
		int yy = y + h / 2 - (int)(v * (float)(h / 2 - 2));
		if (py >= 0) lineV(x + i, py, yy, TCOL[t]); else pset(x + i, yy, TCOL[t]); py = yy;
	}
}

static void drawTop(u32* top) {
	FB = top; FW = TOPW; rect(0, 0, TOPW, SCRH, C_BG);
	// header: name, transport, pattern, tempo, pages
	rect(0, 0, TOPW, 15, C_PANEL);
	text(4, 4, "MOLASSES", C_AMBER);
	if (gPlaying) { for (int k = 0; k < 7; k++) rect(80 + k, 4 + k / 2, 1, 8 - (k / 2) * 2, C_AMBER); }
	else rect(80, 4, 7, 7, C_DIM);
	char b[32], n[8]; mm_itoa(gSong.curPat + 1, n); mm_str(b, 32, "P", n, 0); text7(94, 4, b, C_TEXT);
	if (gQueuedPat >= 0) { mm_itoa(gQueuedPat + 1, n); mm_str(b, 32, ">", n, 0); text7(110, 4, b, C_AMBER); }
	mm_itoa((int)engBpm(), n); mm_str(b, 32, n, "BPM", 0); text7(128, 4, b, C_TEXT);
	{ int x = 400 - 4; for (int p = NPG - 1; p >= 0; p--) { const char* nm = gEdit >= 0 && p == gPage ? "STEP" : PG_NAME[p]; int w = slen(nm) * 7; x -= w;
		int on = p == gPage; if (on) rect(x - 3, 1, w + 5, 13, mix(C_BG, C_AMBER, gEdit >= 0 ? 0.6f : 0.35f)); text7(x, 4, nm, on ? C_WHITE : C_DIM); x -= 6; } }
	// the sequencer: every track, its own length and playhead
	for (int t = 0; t < NTRK; t++) {
		int y = ROW_Y + t * ROW_H, sel = t == gTrk, mut = (gSong.mute >> t) & 1, len = engTrackLen(t);
		u32 c = TCOL[t];
		if (sel) rect(0, y, TOPW, ROW_H - 1, 0x2A1C12);
		rect(0, y, 4, ROW_H - 1, mut ? C_LINE : c);
		char nm[8]; int k = 0; for (; gSong.name[t][k] && k < 5; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		text(7, y + 8, nm, mut ? C_DIM : sel ? C_WHITE : C_TEXT);
		// which 16 to show: the page with the playhead (or the step being edited)
		int ps = gPlaying ? gPlayStep[t] : 0; if (sel && gEdit >= 0) ps = gEdit;
		int base = len > 16 ? (ps / 16) * 16 : 0;
		const Step* st = gSong.pat[gSong.curPat].s[t];
		for (int i = 0; i < 16; i++) {
			int si = base + i, x = GRID_X + i * CELL_W;
			if (si >= len) { rect(x + 1, y + 2, CELL_W - 2, ROW_H - 5, 0x1A110B); continue; }
			u32 bg = (i & 3) == 0 ? 0x33241A : 0x281B12;
			rect(x + 1, y + 2, CELL_W - 2, ROW_H - 5, bg);
			const Step* s = &st[si];
			if (s->on) {
				float vv = (float)s->vel / 127.f; int nx = (int)((float)s->nudge * (float)CELL_W / 266.f);
				u32 fc = mix(bg, mut ? C_DIM : c, 0.35f + 0.65f * vv);
				rect(x + 3 + nx, y + 4, CELL_W - 6, ROW_H - 9, fc);
				if (s->ratchet > 1) for (int r = 0; r < s->ratchet; r++) rect(x + 4 + nx + r * 3, y + ROW_H - 8, 2, 2, C_BG);
				int lk = 0; for (int q = 0; q < NL; q++) lk |= s->lock[q] != 0;
				if (lk) rect(x + CELL_W - 7 + nx, y + 5, 3, 3, C_BG);
				if (s->chance < 100) for (int yy = y + 5; yy < y + ROW_H - 6; yy += 2) rect(x + 4 + nx, yy, CELL_W - 8, 1, bg);
			}
			if (gPlaying && gPlayStep[t] == si) frame(x, y + 1, CELL_W, ROW_H - 3, C_WHITE);
			if (sel && si == gEdit) frame(x, y + 1, CELL_W, ROW_H - 3, C_AMBER);
		}
		if (len > 16) { char pg[4] = {(char)('1' + base / 16), '/', (char)('0' + (len + 15) / 16), 0}; text(GRID_X + 16 * CELL_W + 4, y + 8, pg, C_DIM); }
		else { int mh = (int)(gFlash[t] * (float)(ROW_H - 9)); rect(GRID_X + 16 * CELL_W + 6, y + 4, 4, ROW_H - 9, 0x1A110B); rect(GRID_X + 16 * CELL_W + 6, y + ROW_H - 5 - mh, 4, mh, c); }   // hit meter, rising from the bottom
	}
	// footer: what you're touching (or the step), the XY, the selected track's wave at its POS
	int fy = ROW_Y + NTRK * ROW_H + 1; rect(0, fy, TOPW, SCRH - fy, C_PANEL);
	if (gNote1) { text(4, fy + 2, gNote1, 0xFF5A36); text(4, fy + 12, gNote2, C_TEXT); }
	else if (gToastT > 0) text(4, fy + 6, gToast, C_AMBER);
	else if (gSel >= 0) {
		Slot s = selSlot(); char v[16]; slotFmt(&s, v); char l[64];
		mm_str(l, 64, s.name, " ", v);
		text(4, fy + 2, l, C_AMBER);
		textN(4, fy + 12, s.help, 37, C_DIM);
	} else {
		char l[48]; mm_str(l, 48, gSong.name[gTrk], " - ", gEdit >= 0 ? "STEP EDIT" : PG_NAME[gPage]); text(4, fy + 2, l, C_TEXT);
		textN(4, fy + 12, gEdit >= 0 ? "PAD: VEL / NUDGE   B: DONE" : "UP: PLAY  L/R: PAGE  A: HIT  X: TAP", 37, C_DIM);
	}
	// XY dot
	{ int x0 = 306, y0 = fy + 1, w = 20, h = 20; frame(x0, y0, w, h, C_LINE); pset(x0 + w / 2, y0 + h / 2, C_LINE);
	  rect(x0 + w / 2 - 1 + (int)(gXYx * 8.f), y0 + h / 2 - 1 - (int)(gXYy * 8.f), 3, 3, C_AMBER); }
	drawWaveMini(330, fy + 1, 66, 20, gTrk);
}

// ---------------------------------------------------------------- kits and beats (KITS page)
static Song gUndo; static int gUndoOk, gKitSel = 0, gBeatSel = -1;
static void snapshot(void) { gUndo = gSong; gUndoOk = 1; }
static void kitLoad(int k) {   // the sounds change; the steps, lengths and rates stay
	snapshot();
	for (int t = 0; t < NTRK; t++) {
		float len = gSong.p[t][P_LEN], rate = gSong.p[t][P_RATE];
		if (k == 0) engKitPreset(&gSong, t, t);
		else { for (int i = 0; i < NP; i++) gSong.p[t][i] = KIT_P[k - 1][t][i]; mm_str(gSong.name[t], 8, KIT_TRACK[k - 1][t], 0, 0); }
		gSong.p[t][P_LEN] = len; gSong.p[t][P_RATE] = rate;
	}
	gKitSel = k; toast("KIT: ", k ? KIT_NAMES[k - 1] : "MOLASSES"); gChanged = 1;
}
static void beatLoad(int b) {   // into the pattern you're on, with its tempo and swing (the sounds stay)
	snapshot();
	const BeatDef* d = &BEATS[b]; Pattern* p = &gSong.pat[gSong.curPat];
	for (int t = 0; t < NTRK; t++) {
		int len = d->len[t]; gSong.p[t][P_LEN] = (float)(len - 1) / (NSTEP - 1);
		gSong.p[t][P_RATE] = d->rate[t] == 0.5f ? 0 : d->rate[t] == 2.f ? 1 : 0.5f;
		for (int i = 0; i < NSTEP; i++) {
			Step* st = &p->s[t][i]; mm_set(st, 0, sizeof(*st)); st->vel = 100; st->ratchet = 1; st->chance = 100;
			char c = i < len ? d->row[t][i] : '.';
			if (c == '.' || !c) continue;
			st->on = 1;
			switch (c) { case 'X': st->vel = 127; break; case 'o': st->vel = 78; break; case 'g': st->vel = 46; break;
				case '2': case '3': case '4': st->ratchet = (u8)(c - '0'); st->vel = 96; break; case '?': st->chance = 50; st->vel = 96; break; default: st->vel = 108; }
		}
	}
	engSetBpm(d->bpm); gSong.m[M_SWING] = d->swing;
	gBeatSel = b; char n[4]; mm_itoa(gSong.curPat + 1, n); toast(d->name, " > PAT "); { int k = slen(gToast); mm_str(gToast + k, 8, n, 0, 0); }
	gChanged = 1;
}
static void undoLoad(void) { if (!gUndoOk) return; Song t = gSong; gSong = gUndo; gUndo = t; toast("UNDONE (TAP AGAIN TO REDO)", 0); gChanged = 1; }
#define KB_Y (SL_Y + 11)
#define BB_Y (SL_Y + 70)
static int kitsHit(int x, int y, int* kind) {   // which KITS page button is at x, y
	if (y >= SL_Y && y < SL_Y + 11 && x >= 256) { *kind = 7; return 0; }
	if (y >= KB_Y && y < KB_Y + 44) { int i = ((y - KB_Y) / 22) * 6 + x / 53; if (x / 53 < 6 && i <= NKIT) { *kind = 5; return i; } }
	if (y >= BB_Y && y < BB_Y + 88) { int i = ((y - BB_Y) / 22) * 4 + x / 80; if (i < NBEAT) { *kind = 6; return i; } }
	return -1;
}
static void drawKits(void) {
	rect(0, SL_Y, BOTW, SCRH - SL_Y, C_BG);
	text7(4, SL_Y + 2, "KITS: TAP TO LOAD THE SOUNDS", C_DIM);
	frame(256, SL_Y, 62, 10, gUndoOk ? C_AMBER : C_LINE); text7(266, SL_Y + 1, "UNDO", gUndoOk ? C_TEXT : C_DIM);
	for (int i = 0; i <= NKIT && i < 12; i++) {
		int x = (i % 6) * 53 + 1, y = KB_Y + (i / 6) * 22, on = i == gKitSel;
		rect(x, y, 51, 20, on ? mix(C_BG, C_AMBER, 0.45f) : C_PANEL); frame(x, y, 51, 20, on ? C_AMBER : C_LINE);
		text7C(x + 26, y + 6, i ? KIT_NAMES[i - 1] : "MOLAS", on ? C_WHITE : C_TEXT);
	}
	text7(4, BB_Y - 11, "BEATS: TAP TO LOAD INTO THIS PATTERN", C_DIM);
	for (int i = 0; i < NBEAT; i++) {
		int x = (i % 4) * 80 + 1, y = BB_Y + (i / 4) * 22, on = i == gBeatSel;
		rect(x, y, 78, 20, on ? mix(C_BG, C_AMBER, 0.45f) : C_PANEL); frame(x, y, 78, 20, on ? C_AMBER : C_LINE);
		text7C(x + 39, y + 6, BEATS[i].name, on ? C_WHITE : C_TEXT);
	}
}

// ---------------------------------------------------------------- input
static void selectTrack(int t) { gTrk = (t + NTRK) % NTRK; if (gEdit >= 0) { gEdit = -1; } }
static void openStep(int i) { Step* s = &gSong.pat[gSong.curPat].s[gTrk][i]; if (!s->on) { s->on = 1; if (!s->vel) s->vel = 100; if (!s->ratchet) s->ratchet = 1; } gEdit = i; gSel = -1; stepToVals(); gChanged = 1; }

static void buttonPress(int b) {
	Step* s = editStep(); if (!s) return;
	if (b == 0) { s->vel = 100; s->nudge = 0; s->ratchet = 1; s->chance = 100; mm_set(s->lock, 0, NL); stepToVals(); toast("STEP CLEARED", 0); }
	else if (b == 1) { gClip = *s; gCopyOk = 1; toast("STEP COPIED", 0); }
	else if (b == 2 && gCopyOk) { *s = gClip; s->on = 1; stepToVals(); toast("STEP PASTED", 0); }
	else if (b == 3) gEdit = -1;
	gChanged = 1;
}

static int gTouchPage, gScrollDrag;
// drag across the steps: they turn on with a velocity ramp that follows the finger (moving up = louder, down = softer)
static int gRamp, gRampDir; static Step gRampWas[NSTEP];
static void rampTo(int x, int y) {
	Step* row = gSong.pat[gSong.curPat].s[gTrk]; int len = engTrackLen(gTrk);
	int s0 = gTouchIdx, base = (s0 / 16) * 16, cx = x < 0 ? 0 : x > BOTW - 1 ? BOTW - 1 : x, s1 = base + cx / 20;
	if (s0 >= len) return;
	if (s1 >= len) s1 = len - 1;
	mm_cpy(row, gRampWas, sizeof(gRampWas));   // the steps as they were, then the ramp over them (dragging back undoes)
	float rise = (float)(gTouchY0 - y) / 70.f; rise = rise < -1 ? -1 : rise > 1 ? 1 : rise;
	float lo = 127.f - 100.f * (rise < 0 ? -rise : rise);
	float v0 = rise > 0.08f ? lo : rise < -0.08f ? 127.f : 100.f, v1 = rise > 0.08f ? 127.f : rise < -0.08f ? lo : 100.f;   // flat drag: paints at 100
	int n = s1 > s0 ? s1 - s0 : s0 - s1, d = s1 >= s0 ? 1 : -1;
	for (int k = 0; k <= n; k++) {
		Step* st = &row[s0 + k * d]; float f = n ? (float)k / (float)n : 1.f;
		st->on = 1; st->vel = (u8)(v0 + (v1 - v0) * f + 0.5f); if (!st->ratchet) st->ratchet = 1; if (!st->chance) st->chance = 100;
	}
	gRampDir = rise > 0.08f ? 1 : rise < -0.08f ? -1 : 0; gChanged = 1;
}
static void touchScroll(int x) {   // the bar: the window follows the finger
	int tw = BOTW * 8 / NCOL; float f = (float)(x - tw / 2) / (float)(BOTW - tw); f = f < 0 ? 0 : f > 1 ? 1 : f;
	gScrollT = gScroll = f * (float)(NCOL - 8); gScrollDrag = 1;
}
static void touchDown(int x, int y) {
	gTouchX0 = x; gTouchY0 = y; gTouchLastY = y; gTouchT = 0; gTouchMoved = 0; gTouchKind = 0;
	if (y < STRIP_H) { gTouchKind = 1; gTouchIdx = x / 40; return; }
	int si = stepAt(x, y);
	if (si >= 0) { gTouchKind = 2; gTouchIdx = si; gRamp = 0; mm_cpy(gRampWas, gSong.pat[gSong.curPat].s[gTrk], sizeof(gRampWas)); return; }
	if (y >= SL_Y && gPage == PG_KITS && gEdit < 0) { int k = 0, i = kitsHit(x, y, &k); if (i >= 0) { gTouchKind = k; gTouchIdx = i; } return; }
	if (y >= KN_Y) {
		if (gEdit >= 0) {
			if (y >= KN_Y + KN_H) { gTouchKind = 4; gTouchIdx = x / 80; return; }
			gTouchKind = 3; gTouchIdx = x / 40; gTouchPage = gPage; gSel = gTouchIdx; gSelPage = gPage; return;
		}
		if (stripPage()) {
			if (y >= SC_Y) { gTouchKind = 8; touchScroll(x); return; }
			int c = (int)(((float)x + gScroll * 40.f) / 40.f); if (c < 0) c = 0; if (c >= NCOL) c = NCOL - 1;
			int r = (y - KN_Y) / KN_H; if (r > 1) r = 1; if (c / 8 == PG_MASTER) r = 0;
			Slot s = slotP(c / 8, r * 8 + c % 8); if (!s.v) return;
			gTouchKind = 3; gTouchIdx = r * 8 + c % 8; gTouchPage = c / 8; gSel = gTouchIdx; gSelPage = gTouchPage; return;
		}
		int i = ((y - KN_Y) / KN_H) * 8 + x / 40; if (i > 15) i = 15;
		Slot s = slot(i); if (!s.v) return;
		gTouchKind = 3; gTouchIdx = i; gTouchPage = gPage; gSel = i; gSelPage = gPage;
	}
}
static void touchHeld(int x, int y, float dt) {
	gTouchT += dt;
	int dx = x - gTouchX0, dy = y - gTouchY0; if (dx * dx + dy * dy > 36) gTouchMoved = 1;
	if (gTouchKind == 3) {   // relative drag: no jumps
		Slot s = slotP(gTouchPage, gTouchIdx); float d = (float)(gTouchLastY - y) / (gTouchPage == PG_MASTER ? 124.f : 90.f);
		if (d != 0 && s.v) {
			static float acc[16]; float nv;
			if (s.steps > 1) { acc[gTouchIdx] += d; float stp = 1.f / (float)(s.steps - 1); float need = s.steps > 40 ? stp : stp < 0.25f ? 0.25f : stp;
				nv = *s.v; while (acc[gTouchIdx] >= need * 0.6f && need > 0) { nv += stp; acc[gTouchIdx] -= need * 0.6f; } while (acc[gTouchIdx] <= -need * 0.6f) { nv -= stp; acc[gTouchIdx] += need * 0.6f; }
				nv = quant(nv < 0 ? 0 : nv > 1 ? 1 : nv, s.steps); }
			else nv = *s.v + d;
			slotSet(&s, nv);
		}
		gTouchLastY = y;
	}
	if (gTouchKind == 8) touchScroll(x);
	if (gTouchKind == 2 && gEdit < 0 && (gRamp || (dx > 13 || dx < -13))) { gRamp = 1; rampTo(x, y); }
	if (gTouchKind == 2 && !gRamp && !gTouchMoved && gTouchT >= 0.35f && gEdit != gTouchIdx && gTouchIdx < engTrackLen(gTrk)) { openStep(gTouchIdx); gTouchKind = 0; }
	if (gTouchKind == 1 && !gTouchMoved && gTouchT >= 0.45f) { gSong.mute ^= (u8)(1 << gTouchIdx); gChanged = 1; toast(gSong.name[gTouchIdx], (gSong.mute >> gTouchIdx) & 1 ? " MUTED" : " ON"); gTouchKind = 0; }
}
static void touchUp(void) {
	if (gTouchKind == 1) { selectTrack(gTouchIdx); engAudition(gTrk, 0.9f); }
	else if (gTouchKind == 2 && gRamp) { toast(gRampDir > 0 ? "VELOCITY RAMP UP" : gRampDir < 0 ? "VELOCITY RAMP DOWN" : "STEPS PAINTED", 0); gRamp = 0; }
	else if (gTouchKind == 2) {
		int i = gTouchIdx;
		if (i < engTrackLen(gTrk)) {
			if (gEdit >= 0) { if (i == gEdit) gEdit = -1; else openStep(i); }
			else { Step* s = &gSong.pat[gSong.curPat].s[gTrk][i]; s->on ^= 1; if (s->on) { if (!s->vel) s->vel = 100; if (!s->ratchet) s->ratchet = 1; if (!gPlaying) engAudition(gTrk, (float)s->vel / 127.f); } gChanged = 1; }
		}
	}
	else if (gTouchKind == 8) { gScrollDrag = 0; gScrollT = (float)(int)(gScroll + 0.5f); }   // settles on a whole column
	else if (gTouchKind == 5) kitLoad(gTouchIdx);
	else if (gTouchKind == 6) beatLoad(gTouchIdx);
	else if (gTouchKind == 7) undoLoad();
	else if (gTouchKind == 4) {
		int bx = gTouchX0 / 80; buttonPress(bx);
	}
	gTouchKind = 0;
}

void uiInit(void) { gTrk = 0; gPage = 0; gEdit = -1; gSel = -1; knobTable(); }

int uiUpdate(const UiIn* in) {
	float dt = in->dt; gTime += dt; gChanged = 0;
	gLinkV[0] = (float)gLinkMode / 4.f;   // the platform can turn LINK off (no host found)
	u32 d = in->down, h = in->held;
	// transport (D-pad up, START): one PLAY for everything
	if (d & (K_DUP | K_START)) engTransport(!gPlaying);
	if (d & K_DDOWN) engTransport(0);
	// patterns: left / right (with X held: copy this pattern there)
	if (d & (K_DLEFT | K_DRIGHT)) {
		int cur = gQueuedPat >= 0 ? gQueuedPat : gSong.curPat, np = (cur + (d & K_DRIGHT ? 1 : NPAT - 1)) % NPAT;
		if (h & K_X) { gSong.pat[np] = gSong.pat[gSong.curPat]; char n[4]; mm_itoa(np + 1, n); toast("COPIED TO PAT ", n); gTapN = 0; }
		engPatternQueue(np); gEdit = -1; gChanged = 1;
	}
	// pages and tracks
	if (h & K_B) { if (d & K_L) selectTrack(gTrk - 1); if (d & K_R) selectTrack(gTrk + 1); }
	else { if (d & K_L) { gPage = (gPage + NPG - 1) % NPG; gEdit = -1; gSel = -1; if (stripPage()) gScrollT = (float)(gPage * 8); } if (d & K_R) { gPage = (gPage + 1) % NPG; gEdit = -1; gSel = -1; if (stripPage()) gScrollT = (float)(gPage * 8); } }
	if (d & K_ZL) selectTrack(gTrk - 1);
	if (d & K_ZR) selectTrack(gTrk + 1);
	if ((d & K_B) && gEdit >= 0) gEdit = -1;
	if (d & K_A) engAudition(gTrk, 1.f);
	if (d & K_Y) { gSong.mute ^= (u8)(1 << gTrk); gChanged = 1; toast(gSong.name[gTrk], (gSong.mute >> gTrk) & 1 ? " MUTED" : " ON"); }
	if ((d & K_X) && !(h & (K_DLEFT | K_DRIGHT))) {   // tap tempo
		if (gTapN && gTime - gTapT[(gTapN - 1) & 3] > 2.f) gTapN = 0;
		gTapT[gTapN & 3] = gTime; gTapN++;
		if (gTapN >= 3) { int n = gTapN > 4 ? 4 : gTapN; float span = gTapT[(gTapN - 1) & 3] - gTapT[(gTapN - n) & 3]; float bpm = 60.f * (float)(n - 1) / span;
			if (bpm >= 60 && bpm <= 200) { gSong.m[M_BPM] = (bpm - 60.f) / 140.f; gChanged = 1; char nb[8]; mm_itoa((int)(bpm + 0.5f), nb); toast("TAP ", nb); } }
	}
	if (d & K_SELECT) {   // the selected track takes the next drum's sound
		int k = 0; static const char* KN[8] = {"KICK", "SNARE", "CLAP", "CHAT", "OHAT", "TOM", "PERC", "ZAP"};
		for (int i = 0; i < 8; i++) { int same = 1; for (int c = 0; KN[i][c] || gSong.name[gTrk][c]; c++) if (KN[i][c] != gSong.name[gTrk][c]) { same = 0; break; } if (same) { k = i + 1; break; } }
		engKitPreset(&gSong, gTrk, k % 8); toast("SOUND: ", gSong.name[gTrk]); gChanged = 1;
	}
	// circle pad: XY over the kit, or velocity / nudge on the step being edited
	float cx = in->cx, cy = in->cy; if (cx * cx + cy * cy < 0.02f) cx = cy = 0;
	if (gEdit >= 0) {
		if (cx || cy) { gStepVal[0] += cy * dt * 0.9f; gStepVal[1] += cx * dt * 0.9f;
			for (int k = 0; k < 2; k++) gStepVal[k] = gStepVal[k] < 0 ? 0 : gStepVal[k] > 1 ? 1 : gStepVal[k];
			valsToStep(); gChanged = 1; }
		gXYx = gXYy = 0;
	} else { gXYx = cx; gXYy = cy; }
	// C-stick: the slider last touched
	if (gSel >= 0 && (in->sy > 0.25f || in->sy < -0.25f)) { Slot s = selSlot(); if (s.v) { float nv = *s.v + in->sy * dt * (s.steps > 1 && s.steps < 40 ? 1.5f : 0.6f); slotSet(&s, s.steps > 1 ? (in->sy > 0 ? nv : nv) : nv); if (s.steps > 1) *s.v = quant(*s.v, s.steps), (void)0; } }
	// touch
	static int was;
	if (in->touch && !was) touchDown(in->tx, in->ty);
	else if (in->touch && was) touchHeld(in->tx, in->ty, dt);
	else if (!in->touch && was) touchUp();
	was = in->touch;
	// hit flashes
	for (int t = 0; t < NTRK; t++) { if (gHitFlash[t]) { gFlash[t] = 1; gHitFlash[t] = 0; } else gFlash[t] -= dt * 5.f; if (gFlash[t] < 0) gFlash[t] = 0; }
	if (gToastT > 0) gToastT -= dt;
	if (!gScrollDrag) { float k = dt * 14.f; if (k > 1) k = 1; gScroll += (gScrollT - gScroll) * k; if (gScroll - gScrollT < 0.01f && gScrollT - gScroll < 0.01f) gScroll = gScrollT; }
	if (stripPage() && gEdit < 0) gPage = (int)((gScrollDrag ? gScroll : gScrollT) / 8.f + 0.5f);
	if (gEdit >= 0) stepToVals();
	return gChanged;
}

void uiDraw(u32* top, u32* bot) { drawTop(top); drawBottom(bot); }
