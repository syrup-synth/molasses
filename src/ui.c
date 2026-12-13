// Butter UI. Top screen = the unit's display: the whole sequencer, always big (every track, its own playhead).
// Bottom screen = the controls: track strip, the selected track's touch steps, two rows of thick vertical sliders.
// D-pad = transport and patterns, L / R = pages, A = play the track, X = tap tempo, Y = mute, C-stick = the slider
// last touched, circle pad = XY (wavetable POS and TUNE of the whole kit), or velocity / nudge while editing a step.
#include "ui.h"
#include "font_ui.h"
#include "sprites.h"
#include "btn3d.h"
#include "presets.h"

// ---------------------------------------------------------------- look
// Butter: Ulm school palette (docs/design/ULM.md) — warm dark graphite, black controls, white control labels, toned track colours
#define C_BG    0x191816   // outside the panels / deep wells
#define C_PANEL 0x22211F   // screen background
#define C_RAIL  0x2B2A27   // left nav rail
#define C_ROWSH 0x2A2926   // selected track row / step cell
#define C_ELEV  0x2A2926   // shaded panel / active card
#define C_CELL  0x2A2926   // step cell background
#define C_MAPOFF 0x2E2D2A  // inactive page-map cell
#define C_LINE  0x3A3935   // dividers only, never text
#define C_BTN   0x0E0D0C   // every button, every knob (ring and cap)
#define C_BTNE  0x45433E   // button 1 px outline
#define C_KNOBE 0x4A4945   // knob 1 px outline, unity tick
#define C_SHAD  0x11100E   // cheap 1 px drop shadow
#define C_TEXT  0xD9D6CE   // labels
#define C_WHITE 0xF2EFE8   // values, active labels
#define C_DIM   0x9C988E   // secondary text, inactive tabs
#define C_AMBER 0xE8B931   // accent: active nav underline, play icon, page-map highlight
#define C_DARK  0x141311   // dark text on white label boxes / track box / accent
#define C_LBOX  0xE8E5DD   // white label boxes inside the control area only
#define C_CAP   0xB8B4AA   // mixer fader cap
#define C_CYAN  0x4CC2D0   // toned cyan
#define C_GREEN 0x5DB86A   // toned green
#define C_PURPLE 0xA77ED6  // toned purple
#define C_REC   0xD6452B   // REC border & badge
#define C_RECT  0xF08A74   // REC text
#define C_SOLO  0xE8B931   // SOLO accent
#define C_NAV   0x2B2A27   // left rail & nav frame
#define C_NAVB  0x0E0D0C   // nav buttons (black)
#define C_NAVL  0x3A3935   // nav dividers
#define C_NAVT  0x9C988E   // nav inactive text
static const u32 TCOL[NTRK] = {0xE0645A, 0xE59A45, 0xDCC24E, 0x5DB86A, 0x4CC2D0, 0x4C8DDB, 0xA77ED6, 0xDE5E7C};

enum { PG_TONE, PG_OSC, PG_FLT, PG_SHAPE, PG_DRUM, PG_SEQ, PG_MASTER, PG_FX, PG_EFX, PG_MFX, PG_COLOR, PG_PADS, PG_KITS, PG_SONG, PG_XY, PG_LINK, NPG };
#define PG_STEP 90   // step edit: the step's own knobs, at the front of the strip
#define NSTRIP 11   // TONE, OSC 2, FILTER, SHAPE, DRUM, SEQ, MIX, FX, EFX, MFX, COLOR: the knob strip
static int pBase(int pg) { static const int B[6] = {0, P_O2, P_FTYPE, 16, 32, 48}; return pg < 6 ? B[pg] : 0; }   // a sound page's first parameter
#define SOUNDPG(pg) ((pg) <= PG_DRUM)
static const char* PG_NAME[NPG] = {"TONE", "OSC2", "FILT", "SHAPE", "DRUM", "SEQ", "MIX", "FX", "EFX", "MFX", "COLOR", "PADS", "KITS", "SONG", "XY", "LINK"};

// SYRUP LINK settings (the platform does the radio work; see platform/3ds/link.c)
int gLinkMode, gLinkAvail; float gLinkOffsetMs = -25.f, gLinkRx = 99.f; int gLinkPeers; const char* gLinkMsg = "";
static float gLinkV[8] = {0, 0.375f};   // the sliders: mode, delay (-100..+100 ms; starts at -25: Molasses buffers a little more audio than Syrup)
static const char* LINK_N[5] = {"OFF", "HOST", "JOIN", "IR OUT", "IR IN"};
int gMidiPort, gMidiPortN = 1; const char* gMidiPortNames[4] = {"OFF", "", "", ""}; const char* gMidiMsg = ""; char gMidiAddr[40];
static const char* MAP_N[3] = {"GM", "C1 ROW", "CH 1-8"};
static const char* CLK_N[3] = {"OFF", "SEND", "FOLLOW"};
static const char* CLICK_N[3] = {"OFF", "REC", "ON"};
static const char* COUNT_N[3] = {"OFF", "1 BAR", "2 BARS"};
static void midiToSliders(void) {   // the MIDI sliders follow the song's settings (a loaded song, the platform turning a port off)
	gLinkV[2] = gMidiPortN > 1 ? (float)gMidiPort / (float)(gMidiPortN - 1) : 0;
	gLinkV[3] = (float)gSong.opt[OPT_MIN] / 17.f; gLinkV[4] = (float)gSong.opt[OPT_MOUT] / 16.f;
	gLinkV[5] = (float)(gSong.opt[OPT_MAP] % 3) / 2.f; gLinkV[6] = (float)gSong.opt[OPT_CLK] / 2.f;
}

static int gTrk, gPage, gEdit = -1, gSel = -1;
// ---- MPC-style recording: REC, TC (timing correct) + strength, NOTE REPEAT, 16 LEVELS, TAP (shake sensor / mic)
int gTapSrc = 1, gTapAvail, gMutate; float gTapSens = 0.75f, gUiLatency = 0.03f;
static int gRec, gRpt, gLvMode, gRptRd, gPadDown = -1;   // gLvMode: what the 16 pads vary
static const char* LV_N[5] = {"VEL", "TUNE", "DECAY", "FILTER", "NOTES"};
static const int LV_P[5] = {-1, P_TUNE, P_DECAY, P_FILTER, -1};
#define LV_NOTES 4   // the pads play notes, CyDrums-style: a scale from KEY in OCT; they record into the steps'NOTE
static int gRecNote, gRecSlide;   // the note a live hit records (0 = none)
static const char* TAP_N[3] = {"OFF", "SHAKE", "MIC"};
static int gTouchKind, gTouchIdx; static float gTouchT; static int gTouchX0, gTouchY0, gTouchLastY, gTouchMoved;
static float gTapT[4]; static int gTapN; static float gTime;
static int gCopyOk; static Step gClip; static int gClipLock[NP];
static char gToast[48]; static float gToastT;
static int gMenu;   // the START menu (sessions) is open
static int gChanged;
static void toast(const char* a, const char* b);
static void togglePatMute(int t) {   // tap: per-pattern mute (or unmute a globally muted track)
	int p = gSong.curPat % NPAT;
	u8 b = (u8)(1 << t);
	if (gSong.mute & b) { gSong.mute &= (u8)~b; gSong.patMute[p] &= (u8)~b; toast(gSong.name[t], " ON"); }
	else { gSong.patMute[p] ^= b; toast(gSong.name[t], (gSong.patMute[p] & b) ? " MUTE (PTN)" : " ON"); }
	gChanged = 1;
}
static void toggleGlobMute(int t) {   // hold / L+tap: global mute (persists across pattern switches)
	int p = gSong.curPat % NPAT;
	u8 b = (u8)(1 << t);
	gSong.mute ^= b;
	if (gSong.mute & b) gSong.patMute[p] &= (u8)~b;
	toast(gSong.name[t], (gSong.mute & b) ? " GLOBAL MUTE" : " GLOBAL OFF");
	gChanged = 1;
}
// ---- UNDO / REDO for every edit: a snapshot is taken before each gesture (a touch, a button, a C-stick turn) and
// kept if the song changed. The pattern you're on isn't part of it (undo never moves you to another pattern).
#define NHIST 12
static Song gHist[NHIST], gRedoH[NHIST], gPend; static int gHistN, gHistTop, gRedoN, gRedoTop, gPendOn;
static int songSame(Song* a, const Song* b) {
	int keep = a->curPat; a->curPat = b->curPat;
	const u8 *p = (const u8*)a, *q = (const u8*)b; int same = 1;
	for (int i = 0; i < (int)sizeof(Song); i++) if (p[i] != q[i]) { same = 0; break; }
	a->curPat = keep; return same;
}
static void histBegin(void) { if (!gPendOn) { gPend = gSong; gPendOn = 1; } }
static void histEnd(void) {
	if (!gPendOn) return;
	gPendOn = 0;
	if (songSame(&gPend, &gSong)) return;
	gHist[gHistTop] = gPend; gHistTop = (gHistTop + 1) % NHIST; if (gHistN < NHIST) gHistN++;
	gRedoN = 0;   // a new edit drops the redo trail
}
static void histUndo(int redo) {
	int* n = redo ? &gRedoN : &gHistN; int* top = redo ? &gRedoTop : &gHistTop; Song* from = redo ? gRedoH : gHist;
	int* n2 = redo ? &gHistN : &gRedoN; int* top2 = redo ? &gHistTop : &gRedoTop; Song* to = redo ? gHist : gRedoH;
	gPendOn = 0;
	if (!*n) { toast(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO", 0); return; }
	to[*top2] = gSong; *top2 = (*top2 + 1) % NHIST; if (*n2 < NHIST) (*n2)++;
	*top = (*top + NHIST - 1) % NHIST; (*n)--;
	int pat = gSong.curPat; gSong = from[*top]; gSong.curPat = pat;
	toast(redo ? "REDO" : "UNDO", 0); gChanged = 1;
}
static const char *gNote1, *gNote2;
void uiNotice(const char* a, const char* b) { gNote1 = a; gNote2 = b; }
static float gFlash[NTRK], gFlashTap; static int gMidiLit; static float gMidiLitT[2];
static float gLvl[NTRK], gLvlL, gLvlR, gPeakHold[NTRK], gPeakT[NTRK];   // meters: 0..1 on a -48..0 dB scale
static float dbNorm(float p) {   // peak -> 0..1 for -48..0 dB (log2 from the float's bits, no libm)
	if (p < 0.004f) return 0;
	union { float f; u32 u; } v; v.f = p; float l2 = (float)((int)((v.u >> 23) & 255) - 127); v.u = (v.u & 0x007FFFFF) | 0x3F800000; float m = v.f;
	l2 += (m - 1.f) * (1.3466f - 0.3466f * (m - 1.f));   // log2 of the mantissa, close enough for a meter
	float db = 6.0206f * l2; return db <= -48.f ? 0 : db >= 0 ? 1 : (db + 48.f) / 48.f;
}
static void meterTick(float dt) {   // instant rise, ~30 dB/s fall, peak hold for 1 s
	for (int t = 0; t < NTRK; t++) { float n = dbNorm(gMeter[t]); gMeter[t] = 0;
		gLvl[t] = n > gLvl[t] ? n : gLvl[t] - dt * 0.65f; if (gLvl[t] < 0) gLvl[t] = 0;
		if (n >= gPeakHold[t]) { gPeakHold[t] = n; gPeakT[t] = 1.f; } else if ((gPeakT[t] -= dt) <= 0) gPeakHold[t] -= dt * 0.65f; if (gPeakHold[t] < 0) gPeakHold[t] = 0; }
	float l = dbNorm(gMeterL), r = dbNorm(gMeterR); gMeterL = gMeterR = 0;
	gLvlL = l > gLvlL ? l : gLvlL - dt * 0.65f; gLvlR = r > gLvlR ? r : gLvlR - dt * 0.65f; if (gLvlL < 0) gLvlL = 0; if (gLvlR < 0) gLvlR = 0;
}
static u32 meterCol(float n, u32 c) { return n > 0.94f ? 0xEF4444 : n > 0.82f ? 0xFFD23F : c; }   // -3 dB red, -9 dB yellow

static u32* FB; static int FW;

// ---------------------------------------------------------------- drawing
static inline u32 mix(u32 a, u32 b, float t) {
	if (t <= 0) return a;
	if (t >= 1) return b;
	int r = (int)(((a >> 16) & 255) + ((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
	int g = (int)(((a >> 8) & 255) + ((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
	int bl = (int)((a & 255) + ((int)(b & 255) - (int)(a & 255)) * t);
	return (u32)(r << 16 | g << 8 | bl);
}
// step backgrounds by position in the bar: warm Ulm graphite with beat starts subtly lifted
static u32 stepTint(u32 base, int k) {
	int q = (k >> 2) & 3, first = (k & 3) == 0;
	if (first) return mix(base, 0xE8E5DD, 0.055f);
	if (q & 1) return mix(base, 0xE8E5DD, 0.02f);
	return base;
}
static void rect(int x, int y, int w, int h, u32 c) {
	if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
	if (x + w > FW) w = FW - x;
	if (y + h > SCRH) h = SCRH - y;
	for (int j = 0; j < h; j++) { u32* p = FB + (y + j) * FW + x; for (int i = 0; i < w; i++) p[i] = c; }
}
static void frame(int x, int y, int w, int h, u32 c) { rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c); }
static inline void pset(int x, int y, u32 c) { if (x >= 0 && x < FW && y >= 0 && y < SCRH) FB[y * FW + x] = c; }
static int slen(const char* s) { int n = 0; while (s[n]) n++; return n; }
static inline u32 blend4(u32 bg, u32 fg, int a) {   // 16-level AA blend: a = 1..15 coverage, integer only
	if (a >= 15) return fg;
	a++;   // 2..15 -> weight out of 16
	u32 rb = (((fg & 0xFF00FF) * a + (bg & 0xFF00FF) * (16 - a)) >> 4) & 0xFF00FF;
	u32 g = (((fg & 0x00FF00) * a + (bg & 0x00FF00) * (16 - a)) >> 4) & 0x00FF00;
	return rb | g;
}
static inline int uiGlyphIdx(unsigned char ch) {
	if (ch >= 'a' && ch <= 'z') ch -= 32;   // all UI text in capitals (reads best at 7 px)
	if (ch >= 32 && ch <= 126) return (int)(ch - 32);
	if (ch == 0x0E) return 95;   // eighth note icon for BPM
	return 0;
}
static int uiTextW(const char* s, const UiGlyph* gtab, int nGlyph, int tight) {
	int w = 0;
	for (; *s; s++) {
		int idx = uiGlyphIdx((unsigned char)*s);
		if (idx >= nGlyph) idx = 0;
		int adv = gtab[idx].adv;
		if (tight && adv > 2) adv--;
		w += adv;
	}
	return w > 0 ? w - (tight ? 0 : 1) : 0;
}
static void uiDrawText(int x, int y, const char* s, u32 c, const UiGlyph* gtab, const u8* gdata, int nGlyph, int tight, int xMax) {
	for (; *s; s++) {
		int idx = uiGlyphIdx((unsigned char)*s);
		if (idx >= nGlyph) idx = 0;
		const UiGlyph* g = &gtab[idx];
		int adv = g->adv;
		if (tight && adv > 2) adv--;
		if (xMax >= 0 && x + g->xo + g->w > xMax) break;
		if (g->w && g->h) {
			const u8* src = gdata + g->off;
			int gx = x + g->xo, gy = y + g->yo;
			int bit = 0;
			for (int r = 0; r < g->h; r++) {
				int py = gy + r;
				for (int col = 0; col < g->w; col++) {
					int a = (src[bit >> 1] >> ((bit & 1) ? 0 : 4)) & 15;
					bit++;
					if (a) {
						int px = gx + col;
						if (px >= 0 && px < FW && py >= 0 && py < SCRH) {
							FB[py * FW + px] = blend4(FB[py * FW + px], c, a);
						}
					}
				}
			}
		}
		x += adv;
	}
}
static int textW(const char* s) { return uiTextW(s, FUI_SM_GLYPH, 96, 0); }
static void text(int x, int y, const char* s, u32 c) { uiDrawText(x, y, s, c, FUI_SM_GLYPH, FUI_SM_DATA, 96, 0, -1); }
static void text7(int x, int y, const char* s, u32 c) { uiDrawText(x, y, s, c, FUI_SM_GLYPH, FUI_SM_DATA, 96, 0, -1); }
static void text7C(int cx, int y, const char* s, u32 c) { text7(cx - textW(s) / 2, y, s, c); }
static void textFitC(int cx, int y, int maxW, const char* s, u32 c) {
	int w = textW(s);
	if (w <= maxW) { text7(cx - w / 2, y, s, c); return; }
	int tw = uiTextW(s, FUI_SM_GLYPH, 96, 1);
	if (tw <= maxW) { uiDrawText(cx - tw / 2, y, s, c, FUI_SM_GLYPH, FUI_SM_DATA, 96, 1, -1); return; }
	int x0 = cx - maxW / 2;
	uiDrawText(x0, y, s, c, FUI_SM_GLYPH, FUI_SM_DATA, 96, 1, x0 + maxW);
}
static void textC(int cx, int y, const char* s, u32 c) { text(cx - textW(s) / 2, y, s, c); }
static void textN(int x, int y, const char* s, int maxc, u32 c) { char b[64]; int i = 0; for (; s[i] && i < maxc && i < 63; i++) b[i] = s[i]; b[i] = 0; text(x, y, b, c); }
static void text7N(int x, int y, const char* s, int maxc, u32 c) {   // proportional text, truncating cleanly at a word boundary
	char b[64]; int n = slen(s);
	if (n <= maxc) { text7(x, y, s, c); return; }
	int cut = maxc - 2; if (cut > 61) cut = 61;
	int sp = cut; while (sp > cut - 12 && sp > 0 && s[sp] != ' ') sp--;
	if (sp > 0 && s[sp] == ' ') cut = sp;
	for (int i = 0; i < cut; i++) b[i] = s[i];
	b[cut] = '.'; b[cut + 1] = '.'; b[cut + 2] = 0;
	text7(x, y, b, c);
}
static void lineV(int x, int y0, int y1, u32 c) { if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } for (int y = y0; y <= y1; y++) pset(x, y, c); }

// cheap Ulm drawing helpers: 1 px drop shadow, white control label box, crisp display font, fast ~78% dark blend, isometric butter logo
static int textFitW(const char* s, int maxW) {
	int w = textW(s);
	if (w <= maxW) return w;
	int tw = uiTextW(s, FUI_SM_GLYPH, 96, 1);
	return tw > maxW ? maxW : tw;
}
static void rrect(int x, int y, int w, int h, u32 c);
static void rframe(int x, int y, int w, int h, u32 c);
static void lbox(int cx, int y, int maxW, const char* s, int strike);
static void recessedFrame(int x, int y, int w, int h);
static void srect(int x, int y, int w, int h, u32 c) {   // rounded rect with 1 px drop shadow underneath
	if (w > 2 && h > 0) rect(x + 1, y + h, w - 2, 1, C_SHAD);
	rrect(x, y, w, h, c);
}
static inline u32 lit(int fr, int fg, int fb, int l, int hh) {   // face colour x light map (128 = 1.0) + additive highlight
	int r = fr * l / 128 + hh, g = fg * l / 128 + hh, b = fb * l / 128 + hh;
	return (u32)((r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b));
}
static inline int slice9(int i, int w, int C) { return i < C ? i : i >= w - C ? i - (w - C) + C + 1 : C; }
// sculpted keycap from 9-slice light maps (tools/gen_sprites.py -> btn3d.h): A coverage, S drop shadow, L / H light; draws h + 2 rows (shadow)
static void sculpt9(int x, int y, int w, int h, u32 face, const u8* A, const u8* S, const u8* L, const u8* H, int C) {
	int N = 2 * C + 1, fr = (face >> 16) & 255, fg = (face >> 8) & 255, fb = face & 255;
	for (int j = 0; j < h + 2; j++) {
		int yy = y + j; if (yy < 0 || yy >= SCRH) continue;
		int sj = slice9(j, h, C), row = sj * N;
		u32* p = FB + yy * FW;
		for (int i = 0; i < w; i++) {
			int xx = x + i; if (xx < 0 || xx >= FW) continue;
			int si = slice9(i, w, C), k = row + si;
			if (sj == C && si == C && i < w - C) {   // flat face run: one colour up to the right edge zone
				u32 c = lit(fr, fg, fb, L[k], H[k]);
				int e = x + w - C; if (e > FW) e = FW; for (; xx < e; xx++) p[xx] = c;
				i = e - x - 1; continue;
			}
			int a = A[k], sh = S[k]; if (!a && !sh) continue;
			u32 bg = p[xx]; int br = (bg >> 16) & 255, bgg = (bg >> 8) & 255, bb = bg & 255;
			if (sh) { br += (5 - br) * sh / 255; bgg += (4 - bgg) * sh / 255; bb += (4 - bb) * sh / 255; }
			if (a) { u32 c = lit(fr, fg, fb, L[k], H[k]); br += ((int)((c >> 16) & 255) - br) * a / 255; bgg += ((int)((c >> 8) & 255) - bgg) * a / 255; bb += ((int)(c & 255) - bb) * a / 255; }
			p[xx] = (u32)(br << 16 | bgg << 8 | bb);
		}
	}
}
static void btn3d(int x, int y, int w, int h, u32 face, u32 edge) {   // sculpted keycap button
	// Raised when its face is the plain button black, latched / pushed in (no shadow, 1 px lower) for any lit or confirm face.
	// The usual button outline is replaced by the cap's own bevel; an accent outline (selected, armed, confirm) is drawn on top.
	if (w < SP_BTN_N || h < SP_BTN_N) { srect(x, y, w, h, face); rframe(x, y, w, h, edge); return; }
	int dn = face != C_BTN;
	if (dn) sculpt9(x, y, w, h, face, SP_BTN_DN_A, SP_BTN_DN_S, SP_BTN_DN_L, SP_BTN_DN_H, SP_BTN_C);
	else sculpt9(x, y, w, h, face, SP_BTN_UP_A, SP_BTN_UP_S, SP_BTN_UP_L, SP_BTN_UP_H, SP_BTN_C);
	if (edge != C_BTNE) rframe(x, y + dn, w, h - dn, edge);
}
static void cap3d(int x, int y, int w, int h, u32 face) {   // raised sculpted cap in any face colour (fader caps, crossfader handle)
	if (h >= SP_BTN_N && w >= SP_BTN_N) sculpt9(x, y, w, h, face, SP_BTN_UP_A, SP_BTN_UP_S, SP_BTN_UP_L, SP_BTN_UP_H, SP_BTN_C);
	else if (h >= SP_FCAP_N && w >= SP_FCAP_N) sculpt9(x, y, w, h, face, SP_FCAP_A, SP_FCAP_S, SP_FCAP_L, SP_FCAP_H, SP_FCAP_C);
	else srect(x, y, w, h, face);
}
// milled fader channel: walls lit from the top-left; the floor shows the level fill from fillY down (fillY >= y + h: no fill)
static void slot3d(int x, int y, int w, int h, u32 floor, int fillY, u32 fill) {
	if (w < SP_SLOT_N || h < SP_SLOT_N) { rect(x, y, w, h, floor); if (fillY < y + h) rect(x, fillY, w, y + h - fillY, fill); return; }
	enum { C = SP_SLOT_C, N = SP_SLOT_N };
	int r0 = (floor >> 16) & 255, g0 = (floor >> 8) & 255, b0 = floor & 255, r1 = (fill >> 16) & 255, g1 = (fill >> 8) & 255, b1 = fill & 255;
	for (int j = 0; j < h; j++) {
		int yy = y + j; if (yy < 0 || yy >= SCRH) continue;
		int sj = slice9(j, h, C), f = yy >= fillY;
		u32* p = FB + yy * FW;
		for (int i = 0; i < w; i++) {
			int xx = x + i; if (xx < 0 || xx >= FW) continue;
			int k = sj * N + slice9(i, w, C);
			p[xx] = f ? lit(r1, g1, b1, SP_SLOT_L[k], SP_SLOT_H[k]) : lit(r0, g0, b0, SP_SLOT_L[k], SP_SLOT_H[k]);
		}
	}
}

// ---------------------------------------------------------------- LCD
// Amber backlit STN LCD: bezel, backlight gradient, faint row grid, glass glare, unlit "ghost" segments behind every digit.
#define LCD_BG0  0x241A09   // backlight, top
#define LCD_BG1  0x1A1307   // backlight, bottom
#define LCD_ON   0xFFB23E   // lit segment
#define LCD_DIM  0xC98A2E   // lit legend text (secondary)
static u32 lcdGhost(void) { return mix(LCD_BG0, LCD_ON, 0.09f); }
static void lcdPanel(int x, int y, int w, int h) {
	for (int j = 1; j < h - 1; j++) {
		int yy = y + j; if (yy < 0 || yy >= SCRH) continue;
		u32 c = mix(LCD_BG0, LCD_BG1, (float)j / (float)h);
		if (j == 1) c = mix(c, 0x000000, 0.45f); else if (j == 2) c = mix(c, 0x000000, 0.2f);   // glass depth under the top bezel
		else if (!(j & 1)) c = mix(c, 0x000000, 0.07f);   // STN row grid
		u32* p = FB + yy * FW;
		for (int i = 1; i < w - 1; i++) {
			int xx = x + i; if (xx < 0 || xx >= FW) continue;
			int g = i + 2 * j - w / 3;   // diagonal glass glare band toward the top-left
			p[xx] = g > 0 && g < 10 ? mix(c, 0xFFE2B0, 0.05f) : c;
		}
	}
	rect(x + 1, y + 1, 1, h - 2, mix(LCD_BG0, 0x000000, 0.4f));
	frame(x, y, w, h, 0x0A0908);
	recessedFrame(x - 1, y - 1, w + 2, h + 2);
}
// 7-segment glyphs: bits a b c d e f g (a = top, clockwise, g = middle); 0 = not a 7-seg glyph
static int seg7Bits(char ch) {
	static const unsigned char D[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
	if (ch >= '0' && ch <= '9') return D[ch - '0'];
	switch (ch) {
	case 'A': return 0x77; case 'B': case 'b': return 0x7C; case 'C': return 0x39; case 'c': return 0x58; case 'D': case 'd': return 0x5E;
	case 'E': return 0x79; case 'F': return 0x71; case 'G': return 0x3D; case 'H': return 0x76; case 'h': return 0x74; case 'I': return 0x06;
	case 'J': return 0x1E; case 'L': return 0x38; case 'N': case 'n': return 0x54; case 'O': return 0x3F; case 'o': return 0x5C; case 'P': return 0x73;
	case 'R': case 'r': return 0x50; case 'S': return 0x6D; case 'T': case 't': return 0x78; case 'U': return 0x3E; case 'u': return 0x1C;
	case 'Y': case 'y': return 0x6E; case '-': return 0x40; case '_': return 0x08; case ' ': return 0x100;
	}
	return 0;
}
static void seg7(int x, int y, int bits, int dw, int dh, int t, u32 c) {   // one digit cell dw x dh, segment thickness t, chamfered ends
	int m = (dh - t) / 2, hl = dw - 2;
	for (int s = 0; s < 7; s++) {
		if (!(bits & (1 << s))) continue;
		if (s == 0 || s == 3 || s == 6) {   // horizontal: a d g
			int sy = s == 0 ? y : s == 3 ? y + dh - t : y + m;
			for (int r = 0; r < t; r++) { int in = t > 1 ? (r == t / 2 ? 0 : 1) : 0; rect(x + 1 + in, sy + r, hl - 2 * in, 1, c); }
		} else {   // vertical: b c e f
			int sx = (s == 1 || s == 2) ? x + dw - t : x, top = (s == 1 || s == 5);
			int sy = top ? y + 1 : y + m + 1, len = top ? m : dh - m - 2;
			if (t == 1) { sy = top ? y + 1 : y + m + 1; len = top ? m - 1 : dh - m - 2; }
			for (int r = 0; r < t; r++) { int in = t > 1 ? (r == t / 2 ? 0 : 1) : 0; rect(sx + r, sy + in, 1, len - 2 * in, c); }
		}
	}
}
static int lcdCanSeg(const char* s) { for (; *s; s++) if (*s != '.' && !seg7Bits(*s)) return 0; return 1; }
// 7-seg string: cells of dw x dh with gap; '.' lights the previous digit's point. Returns the drawn width.
static int lcdSegW(const char* s, int dw, int gap) { int n = 0; for (; *s; s++) if (*s != '.') n++; return n ? n * (dw + gap) - gap : 0; }
static void lcdSeg(int x, int y, const char* s, int dw, int dh, int t, int gap, u32 on, int ghost) {
	u32 gc = lcdGhost();
	for (; *s; s++) {
		if (*s == '.') { rect(x - gap + (gap > 1 ? gap / 2 - 1 : 0), y + dh - t, t, t, on); continue; }
		if (ghost) seg7(x, y, 0x7F, dw, dh, t, gc);
		int b = seg7Bits(*s); if (b & 0x7F) seg7(x, y, b & 0x7F, dw, dh, t, on);
		x += dw + gap;
	}
}
static void lcdReadout(int cx, int y, int maxW, const char* s) {   // small 11 px LCD value window (slider readouts): 3 ghost digits
	char b[8]; int n = 0; while (s[n] && n < 7) { b[n] = s[n]; n++; } b[n] = 0;
	if (!lcdCanSeg(b)) { lbox(cx, y, maxW, s, 0); return; }
	int cells = n < 3 ? 3 : n, w = cells * 6 + 3;
	if (w > maxW) w = maxW;
	int x = cx - w / 2;
	lcdPanel(x, y, w, 11);
	char pad[12]; int k = 0; for (; k < cells - n; k++) pad[k] = ' '; for (int q = 0; q < n; q++) pad[k++] = b[q]; pad[k] = 0;   // right-aligned
	lcdSeg(x + 2, y + 1, pad, 5, 9, 1, 1, LCD_ON, 1);
}
static void lbox(int cx, int y, int maxW, const char* s, int strike) {   // white label box inside control area only
	int tw = textFitW(s, maxW - 4);
	int bw = tw + 6;
	if (bw < 14) bw = 14;
	if (bw > maxW) bw = maxW;
	int bx = cx - bw / 2;
	srect(bx, y, bw, 11, C_LBOX);
	textFitC(cx, y + 2, bw - 2, s, C_DARK);
	if (strike) rect(bx + 2, y + 5, bw - 4, 1, C_DARK);
}
static void text2xC(int cx, int y, const char* s, u32 c, int maxW) {   // crisp 14 px Helvetica Neue display value for top-screen overlay
	int w = uiTextW(s, FUI_LG_GLYPH, 95, 0);
	if (w <= maxW) { uiDrawText(cx - w / 2, y, s, c, FUI_LG_GLYPH, FUI_LG_DATA, 95, 0, -1); return; }
	int tw = uiTextW(s, FUI_LG_GLYPH, 95, 1);
	if (tw <= maxW) { uiDrawText(cx - tw / 2, y, s, c, FUI_LG_GLYPH, FUI_LG_DATA, 95, 1, -1); return; }
	textFitC(cx, y + 4, maxW, s, c);
}
static void blendDarkRect(int x, int y, int w, int h) {   // ~78% #0E0D0C overlay (integer shifts only: cheap on Old 2DS)
	int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
	int x1 = x + w > FW ? FW : x + w, y1 = y + h > SCRH ? SCRH : y + h;
	for (int j = y0; j < y1; j++) {
		int skip = (j == y || j == y + h - 1) ? 1 : 0;
		u32* p = FB + j * FW;
		for (int i = x0 + skip; i < x1 - skip; i++) {
			u32 d = p[i];
			int r = (((int)((d >> 16) & 255) * 56) >> 8) + 11;
			int g = (((int)((d >> 8) & 255) * 56) >> 8) + 10;
			int b = (((int)(d & 255) * 56) >> 8) + 9;
			p[i] = (u32)((r << 16) | (g << 8) | b);
		}
	}
}

// top-screen value overlay (Rule 7): centred ~150x60 semi-transparent box while changing a value, hides ~0.6 s after
static char gValOvrNm[20], gValOvrVal[20];
static u32 gValOvrCol;
static float gValOvrT;
static void valOvrShow(const char* nm, const char* val, u32 col) {
	mm_str(gValOvrNm, sizeof(gValOvrNm), nm ? nm : "", 0, 0);
	mm_str(gValOvrVal, sizeof(gValOvrVal), val ? val : "", 0, 0);
	gValOvrCol = col;
	gValOvrT = 0.6f;
}
static void texRect(int x, int y, int w, int h, const u32* pal) {   // seamless 64x64 matte powder-coat background fill (fast on Old 2DS)
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > FW) w = FW - x;
	if (y + h > SCRH) h = SCRH - y;
	for (int j = 0; j < h; j++) {
		u32* p = FB + (y + j) * FW + x;
		const u8* row = SP_TEX_PX + (((y + j) & 63) << 6);
		for (int i = 0; i < w; i++) p[i] = pal[row[(x + i) & 63]];
	}
}
static void blitSprite(int x, int y, int w, int h, const u8* px, const u32* pal) {   // fast clipped palette-indexed blit (0 = transparent)
	int x0 = x < 0 ? -x : 0, y0 = y < 0 ? -y : 0;
	int x1 = x + w > FW ? FW - x : w, y1 = y + h > SCRH ? SCRH - y : h;
	for (int j = y0; j < y1; j++) {
		u32* dst = FB + (y + j) * FW + x;
		const u8* src = px + j * w;
		for (int i = x0; i < x1; i++) {
			u8 k = src[i];
			if (k) dst[i] = pal[k];
		}
	}
}
static void drawButterLogo(int x, int y) {
	blitSprite(x, y, SP_LOGO_W, SP_LOGO_H, SP_LOGO_PX, SP_LOGO_PAL);
}

static void toast(const char* a, const char* b) { mm_str(gToast, sizeof(gToast), a, b, 0); gToastT = 1.6f; }

// ---------------------------------------------------------------- slider model: what the 16 sliders are on this page
// returns a pointer to the 0..1 value (or 0 for a button / empty), its label, help and positions
typedef struct { float* v; const char* name; const char* help; int steps; int kind; int idx; int locked; } Slot;   // kind 0 track, 1 master, 2 step, 3 level, 4 button, 9 a lock
static float gStepVal[8];   // step edit values as 0..1, synced both ways with the step: VEL NUDGE RATCH PROB COND
static float gLockVal[NP];  // what the TONE / SHAPE knobs show in step edit: the lock, or the track's own value
static const char* SK_N[8] = {"VEL", "NUDGE", "ROLL", "PROB", "COND", "NOTE", "SLIDE", "GATE"};
static const char* SK_H[8] = {"STEP VELOCITY (PAD UP / DOWN)", "NUDGE: EARLY / LATE (PAD SIDEWAYS)", "ROLL: REPEATS IN THE STEP (1-8)", "PROBABILITY: HOW OFTEN IT PLAYS", "CONDITION: 1:2 = 1ST OF EVERY 2 ...", "NOTE: THE STEP'S PITCH (C4 = AS TUNED)", "SLIDE: GLIDE INTO THIS NOTE (303)", "GATE: NOTE-OFF TIME (-- = THE TRACK'S)"};
static const char* BTN[4] = {"CLEAR", "COPY", "PASTE", "DONE"};

static void pitchName(int t, int note, char* o);
static Step* editStep(void) { return gEdit >= 0 ? &gSong.pat[gSong.curPat].s[gTrk][gEdit] : 0; }
static void stepToVals(void) {
	Step* s = editStep(); if (!s) return;
	gStepVal[0] = (float)(s->vel - 1) / 126.f; gStepVal[1] = ((float)s->nudge + 60.f) / 120.f;
	gStepVal[2] = (float)(((s->ratchet & RATCH_CNT) ? (s->ratchet & RATCH_CNT) : 1) - 1) / 7.f;
	gStepVal[3] = s->chance <= 100 ? (float)s->chance / 100.f : 1.f;
	gStepVal[4] = s->chance > 100 ? (float)(s->chance - 100) / (float)NCOND : 0.f;
	gStepVal[5] = s->note ? (float)(s->note - 23) / 61.f : 0.f; gStepVal[6] = s->slide ? 1.f : 0.f; gStepVal[7] = (float)(s->gate & STEP_GATE) / 32.f;
}
static void valsToStep(void) {
	Step* s = editStep(); if (!s) return;
	s->vel = (u8)(1 + (int)(gStepVal[0] * 126.f + 0.5f)); s->nudge = (s8)((int)(gStepVal[1] * 120.f + 0.5f) - 60);
	s->ratchet = (u8)((s->ratchet & 0xF0) | (1 + (int)(gStepVal[2] * 7.f + 0.5f)));
	int c = (int)(gStepVal[4] * (float)NCOND + 0.5f);
	s->chance = (u8)(c > 0 ? 100 + c : (int)(gStepVal[3] * 100.f + 0.5f));
	{ int k = (int)(gStepVal[5] * 61.f + 0.5f); s->note = (u8)(k ? 23 + k : 0); } s->slide = gStepVal[6] > 0.5f; s->gate = (u8)((s->gate & STEP_CLR) | (int)(gStepVal[7] * 32.f + 0.5f));   // NOTE: OFF, C1 .. C6
}

static Slot slotP(int pg, int i) {
	Slot s = {0, "", "", 0, 0, 0, 0};
	if (pg == PG_STEP) {
		if (i < 8) { s.v = &gStepVal[i]; s.name = SK_N[i]; s.help = SK_H[i]; s.steps = i == 2 ? 8 : i == 4 ? NCOND + 1 : i == 5 ? 62 : i == 6 ? 2 : i == 7 ? 33 : 0; s.kind = 2; s.idx = i; }
		else if (i >= 8) { s.kind = 4; s.idx = (i - 8) / 2; s.name = BTN[(i - 8) / 2]; }
		return s;
	}
	if (pg == PG_SEQ && (i == 5 || i == 6)) { int p = i == 5 ? P_LEN : P_RATE; s.v = &gSong.p[gTrk][p]; s.name = PINFO[p].name; s.help = PINFO[p].help; s.steps = PINFO[p].steps; s.kind = 0; s.idx = p; return s; }   // LEN and RATE here too
	if (pg <= PG_SEQ && !PINFO[pBase(pg) + i].name[0]) return s;   // an empty slot
	if (pg == PG_SEQ && i >= 8) return s;   // SEQ: one row
	if (gEdit >= 0 && SOUNDPG(pg)) {   // step edit: every sound knob sets a lock for the step
		int p = pBase(pg) + i; Lock* L = engLockFind(gSong.curPat, gTrk, gEdit, p);
		gLockVal[p] = L ? (float)L->val / 255.f : gSong.p[gTrk][p];
		s.v = &gLockVal[p]; s.name = PINFO[p].name; s.help = L ? "LOCKED ON THIS STEP (HOLD THE KNOB = UNLOCK)" : "TURN TO LOCK IT TO THIS STEP"; s.steps = PINFO[p].steps; s.kind = 9; s.idx = p; s.locked = L != 0;
		return s;
	}
	if (pg == PG_KITS || pg == PG_SONG) return s;
	if (pg == PG_LINK) {
		if (i == 0) { s.v = &gLinkV[0]; s.name = "LINK"; s.help = "HOST: SYRUP FOLLOWS  JOIN: FOLLOW SYRUP"; s.steps = 5; s.kind = 5; s.idx = 0; }
		if (i == 1) { s.v = &gLinkV[1]; s.name = "DELAY"; s.help = "LINK DELAY: + PLAYS LATER, - SOONER"; s.kind = 5; s.idx = 1; }
		if (i == 2) { s.v = &gLinkV[2]; s.name = "MIDI"; s.help = gMidiPortN > 2 ? "MIDI: WI-FI (RTP-MIDI / UDP) OR THE IR ADAPTER" : "MIDI: THE BROWSER'S MIDI DEVICES"; s.steps = gMidiPortN; s.kind = 5; s.idx = 2; }
		if (i == 3) { s.v = &gLinkV[3]; s.name = "IN"; s.help = "MIDI IN CHANNEL: NOTES PLAY THE TRACKS"; s.steps = 18; s.kind = 5; s.idx = 3; }
		if (i == 4) { s.v = &gLinkV[4]; s.name = "OUT"; s.help = "MIDI OUT CHANNEL: THE SEQUENCER'S HITS"; s.steps = 17; s.kind = 5; s.idx = 4; }
		if (i == 5) { s.v = &gLinkV[5]; s.name = "NOTES"; s.help = "GM, C1 ROW, OR CH 1-8 (CHROMATIC)"; s.steps = 3; s.kind = 5; s.idx = 5; }
		if (i == 6) { s.v = &gLinkV[6]; s.name = "CLOCK"; s.help = "MIDI CLOCK: SEND IT, OR FOLLOW IT"; s.steps = 3; s.kind = 5; s.idx = 6; }
		return s;
	}
	if (pg == PG_MASTER) {   // the mixer: one tall fader per track
		if (i < 8) { s.v = &gSong.p[i][P_LEVEL]; s.name = gSong.name[i]; s.help = "LEVEL (HOLD THE TRACK BUTTON = MUTE)"; s.kind = 3; s.idx = i; }
		return s;
	}
	if (pg == PG_EFX) {   // the two effect slots; and each track's output
		static char nm[NFX][8];
		if (i < 8) { engFxName(i, nm[i]); s.v = &gSong.fx[i]; s.name = nm[i]; s.help = i == FX_E1T || i == FX_E2T ? "EFFECT: CHORUS FLANGER PHASER RING CRUSH ISOLATE VINYL WOW COMP AUTOPAN" : "THIS EFFECT'S KNOB (TRACKS USE IT WITH BUS = EFX)"; s.steps = i == FX_E1T || i == FX_E2T ? NEFX : 0; s.kind = 10; s.idx = i; }
		else { s.v = &gSong.p[i - 8][P_BUS]; s.name = gSong.name[i - 8]; s.help = "BUS: DIRECT, EFX 1, EFX 2"; s.steps = 3; s.kind = 11; s.idx = i - 8; }
		return s;
	}
	if (pg == PG_MFX) {   // the sidechain compressor and the master filter; and each track's sidechain key
		static char nm[4][8];
		if (i < 4) { engFxName(FX_SCD + i, nm[i]); s.v = &gSong.fx[FX_SCD + i]; s.name = nm[i]; s.help = i == 0 ? "SIDECHAIN DEPTH: HOW FAR THE KEYS DUCK THE REST" : i == 1 ? "SIDECHAIN RELEASE" : i == 2 ? "MASTER FILTER: LEFT = LOW-PASS, RIGHT = HIGH-PASS" : "MASTER FILTER RESONANCE"; s.kind = 10; s.idx = FX_SCD + i; }
		else if (i >= 8) { s.v = &gSong.p[i - 8][P_SCK]; s.name = gSong.name[i - 8]; s.help = "SC KEY: THIS TRACK DUCKS EVERYTHING ELSE"; s.kind = 12; s.idx = i - 8; }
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
	int p = pBase(pg) + i;
	s.v = &gSong.p[gTrk][p]; s.name = PINFO[p].name; s.help = PINFO[p].help; s.steps = PINFO[p].steps; s.kind = 0; s.idx = p;
	return s;
}
static int gSelPage;   // the page of the knob last touched (the knob strip holds three)
static Slot slot(int i) { return slotP(gPage, i); }
static Slot selSlot(void) { return slotP(gSelPage, gSel); }

static void slotFmt(const Slot* s, char* o) {
	o[0] = 0;
	if (!s->v) return;
	gFmtTrk = gTrk;
	if (s->kind == 0 || s->kind == 3 || s->kind == 6) engFmtParam(s->kind == 3 ? P_LEVEL : s->kind == 6 ? P_SEND : s->idx, *s->v, o, 12);
	else if (s->kind == 1) engFmtMaster(s->idx, *s->v, o, 12);
	else if (s->kind == 7) engFmtColor(s->idx, *s->v, o, 12);
	else if (s->kind == 8) engFmtDrive(*s->v, o, 12);
	else if (s->kind == 10) engFmtFx(s->idx, *s->v, o);
	else if (s->kind == 11) engFmtParam(P_BUS, *s->v, o, 12);
	else if (s->kind == 12) engFmtParam(P_SCK, *s->v, o, 12);
	else if (s->kind == 5 && s->idx >= 2) {
		int c;
		switch (s->idx) {
		case 2: mm_str(o, 12, gMidiPortNames[gMidiPort], 0, 0); break;
		case 3: c = gSong.opt[OPT_MIN]; if (c > 16) mm_str(o, 12, "OFF", 0, 0); else if (c == 16) mm_str(o, 12, "OMNI", 0, 0); else mm_itoa(c + 1, o); break;
		case 4: c = gSong.opt[OPT_MOUT]; if (c > 15) mm_str(o, 12, "OFF", 0, 0); else mm_itoa(c + 1, o); break;
		case 5: mm_str(o, 12, MAP_N[gSong.opt[OPT_MAP] % 3], 0, 0); break;
		default: mm_str(o, 12, CLK_N[gSong.opt[OPT_CLK] % 3], 0, 0);
		}
	}
	else if (s->kind == 5) { if (s->idx == 0) mm_str(o, 12, LINK_N[gLinkMode], 0, 0); else { int ms = (int)(gLinkV[1] * 200.f + 0.5f) - 100; int k = 0; if (ms > 0) o[k++] = '+'; k += mm_itoa(ms, o + k); o[k++] = 'M'; o[k++] = 'S'; o[k] = 0; } }
	else if (s->kind == 9) engFmtParam(s->idx, *s->v, o, 12);
	else if (s->kind == 2) {
		Step* st = editStep(); if (!st) return;
		switch (s->idx) {
		case 0: mm_itoa(st->vel, o); break;
		case 1: { int k = 0; if (st->nudge > 0) o[k++] = '+'; mm_itoa((int)(st->nudge * 100 / 133), o + k); break; }
		case 2: { int k = mm_itoa(st->ratchet & RATCH_CNT, o); o[k++] = 'X'; o[k] = 0; break; }
		case 3: if (st->chance > 100) mm_str(o, 12, "--", 0, 0); else { int k = mm_itoa(st->chance, o); o[k++] = '%'; o[k] = 0; } break;
		case 5: if (st->note) pitchName(gTrk, st->note, o); else mm_str(o, 12, "--", 0, 0); break;
		case 6: mm_str(o, 12, st->slide ? "ON" : "OFF", 0, 0); break;
		case 7: if (st->gate & STEP_GATE) fmtGate(st->gate & STEP_GATE, o); else mm_str(o, 12, "--", 0, 0); break;
		default: mm_str(o, 12, st->chance > 100 ? COND_NAMES[(st->chance - 101) % NCOND] : "OFF", 0, 0);
		}
	}
}
static float quant(float v, int steps) { if (steps < 2) return v; int i = (int)(v * (float)(steps - 1) + 0.5f); return (float)i / (float)(steps - 1); }
static void slotSet(const Slot* s, float v) {
	if (!s->v) return;
	v = v < 0 ? 0 : v > 1 ? 1 : v;
	*s->v = v;
	if (s->kind == 2) { if (s->idx == 3) gStepVal[4] = 0; valsToStep();   // turning PROB drops the condition
		if (s->idx == 5 && !gPlaying) { Step* st = editStep(); if (st && st->note) { engAuditionNote(gTrk, (float)st->vel / 127.f, st->note, 0); engNoteOff(gTrk); } } }
	if (s->kind == 9) { if (!engLockSet(gSong.curPat, gTrk, gEdit, s->idx, v)) toast("LOCKS FULL (64 IN THIS PATTERN)", 0); }
	if (s->kind == 5 && s->idx >= 2) {
		int k = (int)(v * (float)(s->steps - 1) + 0.5f);
		if (s->idx == 2) { if (gMidiPortN < 2 && k) { k = 0; toast("MIDI: NOT ON THIS DEVICE", 0); } gMidiPort = k; gSong.opt[OPT_PORT] = (u8)k; }
		if (s->idx == 3) gSong.opt[OPT_MIN] = (u8)k;
		if (s->idx == 4) gSong.opt[OPT_MOUT] = (u8)k;
		if (s->idx == 5) gSong.opt[OPT_MAP] = (u8)k;
		if (s->idx == 6) gSong.opt[OPT_CLK] = (u8)k;
		gChanged = 1; return;
	}
	if (s->kind == 5) { if (s->idx == 0) { int m = (int)(gLinkV[0] * 4.f + 0.5f); if (!gLinkAvail && m) { m = 0; *s->v = 0; toast("LINK NEEDS A 3DS / 2DS", 0); } gLinkMode = m; } else gLinkOffsetMs = gLinkV[1] * 200.f - 100.f; return; }
	gChanged = 1;
}

// ---------------------------------------------------------------- bottom screen
#define STRIP_H 20
#define STEP_Y 21
#define STEP_H 38
#define STEP_W 19
static int gStepPg;   // which 16 steps the bottom row shows
#define SL_Y 62
#define SL_H 89

static void drawKits(void);
static void drawSong(void);
static void drawPads(void);
static int stepAt(int x, int y) { if (y < STEP_Y || y >= STEP_Y + STEP_H + 1 || x >= 16 * STEP_W) return -1; return gStepPg * 16 + x / STEP_W; }

// knobs: a ring of the value (270 degrees, from bottom left), a pointer, the value above and the name below
#define KN_Y 62
#define KN_H 77
#define SC_Y 217
static int stripN(void);   // pages on the strip: TONE SHAPE MIX FX COLOR (and STEP in front while editing a step)
#define NCOL (stripN() * 8)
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
static void drawKnob(const Slot* s, int x, int y, int sel, int row) {
	u32 col = s->kind == 1 ? C_AMBER : s->kind == 7 ? 0xE08A5A : s->kind == 10 ? 0xB98CFF : s->kind == 3 || s->kind == 6 || s->kind == 8 || s->kind == 11 || s->kind == 12 ? TCOL[s->idx] : s->kind == 2 ? C_WHITE : s->kind == 5 ? 0x00E5FF : TCOL[gTrk];
	if (row == 1 && s->kind != 6 && s->kind != 8 && s->kind != 3) col = mix(col, C_WHITE, 0.42f);   // the two rows in two shades (OP-1-style colour coding)
	if (s->kind == 9) col = s->locked ? C_WHITE : mix(C_BG, col, 0.45f);   // step edit: locked = white, the rest dimmed
	rect(x, y, 40, KN_H - 1, sel ? C_ROWSH : C_PANEL);
	if (!s->v) return;
	char val[16]; slotFmt(s, val);
	text7C(x + 20, y + 3, val, sel ? C_WHITE : C_TEXT);
	float v = *s->v; int off = s->kind == 2 && s->idx == 4 && v < 0.012f;   // no condition
	int cx = x + 20, cy = y + 36, lit = (int)(v * 100.f + 0.5f);
	for (int j = 0; j < 33; j++) for (int i = 0; i < 33; i++) {
		int dx = i - 16, dy = j - 16, r2 = dx * dx + dy * dy;
		if (r2 > 256) continue;
		if (r2 >= 132) { int a = gKA[j][i]; if (a < 0) continue; pset(cx + dx, cy + dy, !off && a <= lit ? col : C_LINE); }   // the ring
		else if (r2 <= 90) pset(cx + dx, cy + dy, r2 > 72 ? C_KNOBE : C_BTN);   // the cap
	}
	if (s->steps > 1 && s->steps <= 12) for (int k = 0; k < s->steps; k++) { float a = -2.3562f + 4.7124f * (float)k / (float)(s->steps - 1); pset(cx + (int)(mm_sin(a) * 18.5f), cy - (int)(mm_sin(a + 1.5708f) * 18.5f), C_DIM); }
	if (!off) { float a = -2.3562f + 4.7124f * v, sx = mm_sin(a), cy2 = -mm_sin(a + 1.5708f);
		for (int k = 2; k <= 8; k++) { int px = cx + (int)(sx * (float)k + (sx < 0 ? -0.5f : 0.5f)), py = cy + (int)(cy2 * (float)k + (cy2 < 0 ? -0.5f : 0.5f)); pset(px, py, C_WHITE); pset(px + 1, py, C_WHITE); } }
	char nm[8]; int k = 0; for (; s->name[k] && k < 5; k++) nm[k] = s->name[k]; nm[k] = 0;
	if (s->kind == 9 && s->locked) { rect(x + 2, y + KN_H - 15, 36, 11, C_WHITE); text7C(x + 20, y + KN_H - 13, nm, C_BG); }   // locked: inverted, like Elektron
	else text7C(x + 20, y + KN_H - 13, nm, sel ? C_AMBER : row ? mix(C_DIM, C_WHITE, 0.25f) : C_DIM);
}
static int stripPage(void) { return gPage < NSTRIP || gEdit >= 0; }
static int stripN(void) { return NSTRIP + (gEdit >= 0); }
static int stripPg(int k) { return gEdit >= 0 ? (k == 0 ? PG_STEP : k - 1) : k; }
static const char* stripName(int k) { int p = stripPg(k); return p == PG_STEP ? "STEP" : PG_NAME[p]; }
static void drawFader(int t, int x, int y, int sel) {   // MIX: a tall thick fader per track, with its hit light
	Slot s = slotP(PG_MASTER, t); int h = 2 * KN_H - 1, mut = engSilent(t); u32 c = mut ? C_DIM : TCOL[t];
	rect(x, y, 40, h, sel ? C_ROWSH : C_PANEL);
	char val[16]; slotFmt(&s, val); text7C(x + 20, y + 3, val, sel ? C_WHITE : C_TEXT);
	int ty = y + 14, th = h - 48, tx = x + 9, tw = 22;
	{   // MUTE (G = global, M = pattern) and SOLO
		int by = y + h - 31, pm = engMutedPat(t), gm = engMutedGlob(t), so = (gSolo >> t) & 1;
		btn3d(x + 2, by, 17, 14, gm ? C_AMBER : pm ? C_REC : C_BTN, gm ? C_WHITE : pm ? C_RECT : C_BTNE);
		text7C(x + 11, by + 4, gm ? "G" : "M", gm ? C_DARK : pm ? C_WHITE : C_DIM);
		btn3d(x + 21, by, 17, 14, so ? C_SOLO : C_BTN, so ? C_WHITE : C_BTNE); text7C(x + 30, by + 4, "S", so ? C_DARK : C_DIM);
	}
	for (int k = 0; k <= 4; k++) { int yy = ty + th - 3 - k * (th - 6) / 4; rect(tx - 5, yy, 4, 1, C_DIM); }
	int fh = (int)(*s.v * (float)(th - 6));
	slot3d(tx, ty, tw, th, C_BTN, fh > 0 ? ty + th - 3 - fh : ty + th, mix(C_BG, c, 0.5f));   // milled channel, level fill on its floor
	cap3d(tx - 2, ty + th - 7 - fh, tw + 4, 7, C_CAP); rect(tx, ty + th - 4 - fh, tw, 1, c);   // the sculpted cap
	{ int mh = (int)(gLvl[t] * (float)th), ph = (int)(gPeakHold[t] * (float)th); rect(x + 34, ty, 4, th, C_BTN); rect(x + 34, ty + th - mh, 4, mh, meterCol(gLvl[t], c)); if (ph > 0) rect(x + 34, ty + th - ph, 4, 1, C_WHITE); }   // level meter
	char nm[8]; int k = 0; for (; s.name[k] && k < 5; k++) nm[k] = s.name[k]; nm[k] = 0;
	text7C(x + 20, y + h - 12, nm, mut ? C_DIM : sel ? C_AMBER : C_DIM);
}
static void drawStrip(void) {   // the knob pages side by side, slid by the bar at the bottom
	for (int c = 0; c < NCOL; c++) {
		int x = (int)((float)c * 40.f - gScroll * 40.f);
		if (x <= -40 || x >= BOTW) continue;
		int pg = stripPg(c / 8), i = c % 8;
		if (pg == PG_MASTER) drawFader(i, x, KN_Y, gSel == i && gSelPage == pg);
		else if (pg == PG_STEP) {
			Slot sl = slotP(pg, i); drawKnob(&sl, x, KN_Y, gSel == i && gSelPage == pg, 0);
			if (!sl.v) rect(x, KN_Y, 40, KN_H - 1, C_PANEL);
			if (!(i & 1)) { int y = KN_Y + KN_H, b = i / 2, ok = !(b == 2 && !gCopyOk); rect(x, y, 80, KN_H - 1, C_PANEL);
				rect(x + 4, y + 12, 72, 50, ok ? mix(C_PANEL, C_AMBER, b == 3 ? 0.35f : 0.12f) : C_PANEL);
				frame(x + 4, y + 12, 72, 50, ok ? C_AMBER : C_LINE); textC(x + 40, y + 33, BTN[b], ok ? C_TEXT : C_DIM); }
		}
		else for (int r = 0; r < 2; r++) { Slot sl = slotP(pg, r * 8 + i); drawKnob(&sl, x, KN_Y + r * KN_H, gSel == r * 8 + i && gSelPage == pg, r); }
		if (i == 0 && c) rect(x, KN_Y, 1, 2 * KN_H - 1, C_AMBER);
	}
	// the bar: the pages' names, and the window you're looking at
	int y = SC_Y, h = SCRH - SC_Y, n = stripN(), tw = BOTW / n;
	rect(0, y, BOTW, h, C_BTN);
	for (int p = 0; p < n; p++) { int x0 = p * BOTW / n; if (p) rect(x0, y + 3, 1, h - 6, C_LINE); text7C(x0 + BOTW / n / 2, y + 8, stripName(p), C_DIM); }
	int tx = (int)(gScroll / (float)(NCOL - 8) * (float)(BOTW - tw));
	rect(tx, y + 1, tw, h - 2, C_ROWSH);
	rect(tx, y + 1, tw, 2, C_AMBER); rect(tx, y + h - 3, tw, 2, C_AMBER); rect(tx, y + 1, 2, h - 2, C_AMBER); rect(tx + tw - 2, y + 1, 2, h - 2, C_AMBER);
	text7C(tx + tw / 2, y + 8, stripName((int)(gScroll / 8.f + 0.5f)), C_WHITE);
}

// ---- the touch XY page: a big pad (Kaoss-style); each axis moves a target you pick, on every track (as much as its XY knob says)
#define XY_BTN_Y 216
static int gXYTouch; static float gXYtx, gXYty;
static void drawXY(void) {
	int x0 = 4, y0 = SL_Y + 2, w = BOTW - 8, h = XY_BTN_Y - y0 - 4;
	rect(0, SL_Y, BOTW, SCRH - SL_Y, C_BG);
	rect(x0, y0, w, h, C_BTN);
	for (int k = 1; k < 8; k++) { rect(x0 + k * w / 8, y0, 1, h, C_PANEL); rect(x0, y0 + k * h / 8, w, 1, C_PANEL); }
	rect(x0 + w / 2, y0, 1, h, C_LINE); rect(x0, y0 + h / 2, w, 1, C_LINE);
	frame(x0, y0, w, h, gXYTouch ? C_AMBER : C_LINE);
	int px = x0 + w / 2 + (int)(gXYx * (float)(w / 2 - 4)), py = y0 + h / 2 - (int)(gXYy * (float)(h / 2 - 4));
	rect(px - 5, py, 11, 1, C_AMBER); rect(px, py - 5, 1, 11, C_AMBER); frame(px - 3, py - 3, 7, 7, C_WHITE);
	text7(x0 + 4, y0 + 3, gXYTouch ? "" : "TOUCH: MOVE THE KIT", C_DIM);
	for (int a = 0; a < 2; a++) {
		int bx = a * 160 + 2; char l[24]; mm_str(l, 24, a ? "Y: " : "X: ", XYT_NAMES[gSong.xyTarget[a] % NXYT], 0);
		rect(bx, XY_BTN_Y, 156, 22, C_PANEL); frame(bx, XY_BTN_Y, 156, 22, C_AMBER); text7C(bx + 78, XY_BTN_Y + 7, l, C_TEXT);
	}
}

static void drawBottom(u32* bot) {
	FB = bot; FW = BOTW; rect(0, 0, BOTW, SCRH, C_BG);
	// track strip
	for (int t = 0; t < NTRK; t++) {
		int x = t * 40, sel = t == gTrk, mut = engSilent(t);
		u32 c = TCOL[t];
		rect(x, 0, 39, STRIP_H - 1, sel ? mix(C_BG, c, 0.45f) : mix(C_BG, c, 0.12f + gFlash[t] * 0.4f));
		if (sel) rect(x, STRIP_H - 3, 39, 2, c);
		char nm[8]; int k = 0; for (; gSong.name[t][k] && k < 5; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		text7C(x + 20, 5, nm, mut ? C_DIM : sel ? C_WHITE : C_TEXT);
		if (mut) rect(x + 2, 9, 35, 1, C_DIM);
	}
	// the selected track's steps, two rows of 16
	int len = engTrackLen(gTrk); const Step* st = gSong.pat[gSong.curPat].s[gTrk]; u32 c = TCOL[gTrk];
	if (gEdit >= 0) gStepPg = gEdit / 16;
	if (gStepPg * 16 >= len) gStepPg = 0;
	for (int k = 0; k < 16; k++) {
		int i = gStepPg * 16 + k, x = k * STEP_W, y = STEP_Y;
		if (i >= len) { rect(x + 1, y, STEP_W - 2, STEP_H, C_BG); continue; }
		u32 bg = stepTint(C_CELL, k);
		rect(x + 1, y, STEP_W - 2, STEP_H, bg);
		if (st[i].on) {
			float vv = (float)st[i].vel / 127.f; int h = 5 + (int)(vv * (STEP_H - 8));
			rect(x + 2, y + STEP_H - 1 - h, STEP_W - 4, h, mix(bg, c, 0.45f + 0.55f * vv));
			if ((st[i].ratchet & RATCH_CNT) > 1) for (int r = 0; r < (st[i].ratchet & RATCH_CNT); r++) rect(x + 3 + r * 4, y + 3, 2, 2, C_WHITE);
			int lk = engStepHasLocks(gSong.curPat, gTrk, i); for (int q = 0; q < NL; q++) lk |= st[i].lock[q] != 0;
			if (lk) { rect(x + STEP_W - 7, y + 2, 5, 5, C_WHITE); rect(x + STEP_W - 6, y + 3, 3, 3, C_BG); }
			if (st[i].chance > 100) { rect(x + 3, y + STEP_H - 6, STEP_W - 6, 3, C_AMBER); }   // a trig condition
			if (st[i].chance < 100) for (int yy = y + 1; yy < y + STEP_H - 1; yy += 2) rect(x + 2 + ((yy >> 1) & 1) * 8, yy, 7, 1, bg);
		}
		if (gPlaying && gPlayStep[gTrk] == i) frame(x + 1, y, STEP_W - 2, STEP_H, C_WHITE);
		if (i == gEdit) { frame(x, y - 1, STEP_W, STEP_H + 2, C_AMBER); frame(x + 1, y, STEP_W - 2, STEP_H, C_AMBER); }
	}
	{   // the page tab: 1 / 2 (only when the track is longer than 16)
		int x = 16 * STEP_W, on = len > 16; u32 pc = on ? C_AMBER : C_LINE;
		rect(x + 1, STEP_Y, BOTW - x - 1, STEP_H, on ? C_ROWSH : C_BG);
		char pg[2] = {(char)('1' + gStepPg), 0}; text7(x + 5, STEP_Y + 4, pg, on ? C_TEXT : C_DIM);
		if (on) { int np = (len + 15) / 16; for (int q = 0; q < np; q++) rect(x + 2 + (q % 4) * 4, STEP_Y + 15 + (q / 4) * 5, 3, 3, q == gStepPg ? pc : gPlaying && gPlayStep[gTrk] / 16 == q ? C_WHITE : C_LINE); }   // a dot a page (the playhead's in white)
	}
	rect(0, SL_Y - 2, BOTW, 1, C_LINE);
	if (stripPage()) drawStrip();
	if (gPage == PG_KITS && gEdit < 0) drawKits();
	if (gPage == PG_XY && gEdit < 0) drawXY();
	if (gPage == PG_SONG && gEdit < 0) drawSong();
	if (gPage == PG_PADS && gEdit < 0) drawPads();
	if (gPage == PG_LINK && gEdit < 0) {
		for (int i = 0; i < 7; i++) { Slot sl = slot(i); drawKnob(&sl, i * 40, KN_Y, gSel == i && gSelPage == gPage, 0); }
		int x = 6, y = KN_Y + KN_H + 4; u32 st = C_DIM; const char* l1 = gLinkMsg && gLinkMsg[0] ? gLinkMsg : "LINK OFF";
		if (gLinkMode) { int ok = gLinkMode == 1 || gLinkMode == 3 ? 1 : gLinkRx < 1.5f; st = ok ? 0x22C55E : C_AMBER; l1 = gLinkMsg && gLinkMsg[0] ? gLinkMsg : LINK_N[gLinkMode]; }
		rect(x, y + 1, 6, 6, st); textN(x + 12, y, l1, 36, C_TEXT);
		if (gLinkMode == 1) { char n[24], k[6]; mm_itoa(gLinkPeers, k); mm_str(n, 24, "FOLLOWERS: ", k, 0); text7(x + 12, y + 12, n, C_DIM); }
		else if (gLinkMode == 2 || gLinkMode == 4) text7(x + 12, y + 12, gLinkRx < 1.5f ? "SYNCED TO THE HOST" : "WAITING FOR THE HOST", C_DIM);
		else text7(x + 12, y + 12, "SYRUP ON ANOTHER 3DS: HOST, JOIN, IR", C_DIM);
		y += 28;
		{ u32 in = gMidiLit & 1 ? 0x22C55E : 0x16281C, out = gMidiLit & 2 ? 0xFFA62B : 0x2A2416;
		  rect(x, y + 1, 6, 6, gMidiPort ? 0x22C55E : C_DIM); textN(x + 12, y, gMidiPort ? (gMidiMsg && gMidiMsg[0] ? gMidiMsg : gMidiPortNames[gMidiPort]) : "MIDI OFF", 30, C_TEXT);
		  rect(268, y, 20, 9, in); text7(270, y + 1, "IN", C_BG); rect(292, y, 24, 9, out); text7(294, y + 1, "OUT", C_BG); }
		if (gMidiPort && gMidiAddr[0]) text7(x + 12, y + 12, gMidiAddr, C_DIM);
		static const char* H[] = {"GM DRUM NOTES, LIKE SYRUP. PROGRAM = PATTERN", "CC 16-23 LEVEL  24-31 TUNE  7 VOLUME", "CC 102-109 DECAY  110-117 DRUM LAYER"};
		for (int i = 0; i < 3; i++) text7(x, y + 26 + i * 11, H[i], C_DIM);
	}
}

// ---------------------------------------------------------------- top screen
#define ROW_Y 105
#define ROW_H 14
#define GRID_X 48
#define CELL_W 20


static void rrect(int x, int y, int w, int h, u32 c) { rect(x + 1, y, w - 2, 1, c); rect(x, y + 1, w, h - 2, c); rect(x + 1, y + h - 1, w - 2, 1, c); }   // 1 px rounded corners
static void rframe(int x, int y, int w, int h, u32 c) { rect(x + 1, y, w - 2, 1, c); rect(x + 1, y + h - 1, w - 2, 1, c); rect(x, y + 1, 1, h - 2, c); rect(x + w - 1, y + 1, 1, h - 2, c); }
static void dimRect(int x, int y, int w, int h) { for (int j = y; j < y + h && j < SCRH; j++) for (int i = x; i < x + w && i < FW; i++) { u32 c = FB[j * FW + i]; FB[j * FW + i] = mix(C_BTN, c, 0.28f); } }
static void pill(int x, int y, const char* k, const char* l, u32 kc) {   // a hardware key hint: [X PLAY]
	int kw = textW(k), lw = textW(l), w = kw + lw + 10;
	btn3d(x, y, w, 10, C_BTN, C_BTNE);
	text7(x + 3, y + 1, k, kc); text7(x + 6 + kw, y + 1, l, C_DIM);
}
static int drawPillW(const char* k, const char* l) { return textW(k) + textW(l) + 13; }
static void drawContext(int x, int y, int w, int h); static int cockFooter(int fy); static void cockHeaderLoc(char* out, int max); static void cockInit(void);
static void recessedFrame(int x, int y, int w, int h) {   // Braun Atelier smoked-acrylic recessed display bezel: dark inner top/left lip + subtle bottom/right catchlight
	rect(x, y, w, 1, 0x100F0E);
	rect(x, y, 1, h, 0x100F0E);
	rect(x + 1, y + h - 1, w - 1, 1, 0x3E3D38);
	rect(x + w - 1, y + 1, 1, h - 1, 0x3E3D38);
}
static void drawTop(u32* top) {
	FB = top; FW = TOPW; texRect(0, 0, TOPW, SCRH, SP_TEX_PANEL_PAL);
	// header (0..18): subtle Braun top chassis hairline, isometric butter logo, LED + play icon, REC badge, pattern, BPM, Track pill, Row > Section, grille, CPU
	rect(0, 0, TOPW, 1, 0x34332F);
	rect(0, 18, TOPW, 1, C_LINE);
	drawButterLogo(2, 0);
	if (gPlaying) {
		for (int k = 0; k < 7; k++) rect(35 + k, 5 + k / 2, 1, 8 - (k / 2) * 2, C_AMBER);
	} else if (gPaused) {   // PAUSED: amber bars (play resumes from here)
		rect(35, 5, 2, 8, C_AMBER); rect(39, 5, 2, 8, C_AMBER);
	} else {
		rect(35, 5, 7, 7, C_DIM);
	}
	int hx = 46;
	if (gRec) {
		srect(hx, 2, 26, 14, C_REC);
		text7C(hx + 13, 5, "REC", C_DARK);
		hx += 29;
	}
	char b[32], n[8]; mm_itoa(gSong.curPat + 1, n); mm_str(b, 32, "P", n, 0); text7(hx, 5, b, gPlaying ? C_WHITE : C_TEXT);
	hx += textW(b) + 6;
	if (gQueuedPat >= 0) { mm_itoa(gQueuedPat + 1, n); mm_str(b, 32, ">", n, 0); text7(hx, 5, b, C_AMBER); hx += textW(b) + 4; }
	{   // BPM on a little LCD: 3 ghost digits; the point lights while VariSpeed bends the tempo
		mm_itoa((int)engBpm(), n); int nl = slen(n); char d[8]; int k = 0; for (; k < 3 - nl; k++) d[k] = ' '; for (int q = 0; q < nl && k < 6; q++) d[k++] = n[q];
		if (gVari != 1.f) d[k++] = '.';
		d[k] = 0;
		int cells = nl > 3 ? nl : 3, w = cells * 6 + 3; lcdPanel(hx, 3, w, 12); lcdSeg(hx + 2, 5, d, 5, 8, 1, 1, LCD_ON, 1);
		text7(hx + w + 3, 5, "\x0e", C_DIM); hx += w + 3 + textW("\x0e") + 6; }
	if (gFill) { srect(43, 2, 34, 14, C_AMBER); text7C(60, 5, "FILL", C_DARK); }
	{   // active track pill + active Row > Section badge + Braun perforated stereo grille + CPU
		char l[48], n2[6]; mm_itoa(gTrk + 1, n2); mm_str(l, 48, "0", n2, " "); int k = slen(l); for (int q = 0; gSong.name[gTrk][q] && q < 5; q++) l[k++] = gSong.name[gTrk][q]; l[k] = 0;
		int w = textW(l) + 10; srect(hx, 2, w, 14, TCOL[gTrk]); text7(hx + 5, 5, l, C_DARK); hx += w + 5;
		cockHeaderLoc(l, 48);
		w = textW(l) + 10; btn3d(hx, 2, w, 14, C_BTN, C_BTNE); rect(hx + 1, 14, w - 2, 2, C_AMBER); text7(hx + 5, 4, l, C_WHITE); hx += w;
		int cpu = (int)(gCpuLoad * 100.f + 0.5f); mm_itoa(cpu, n2); mm_str(b, 32, n2, "%", 0);
		int cw1 = textW("CPU "), cw2 = textW(b);
		int cx0 = TOPW - 5 - cw1 - cw2;
		int rightLim = gMasterMute ? cx0 - 50 : cx0 - 8;
		if (rightLim - hx >= 24) {   // Braun T3 / Atelier perforated stereo speaker grille micro-dots in open header space
			int gx0 = hx + 10, gx1 = rightLim - 4;
			for (int gy = 4; gy <= 12; gy += 4) for (int gx = gx0; gx <= gx1; gx += 4) rect(gx, gy, 2, 2, 0x161513);
		}
		if (cx0 > hx + 4) { text7(cx0, 5, "CPU ", C_DIM); text7(cx0 + cw1, 5, b, cpu > 85 ? C_REC : cpu > 65 ? C_AMBER : C_TEXT); }
		if (gMasterMute && cx0 - 46 > hx + 4) { srect(cx0 - 46, 2, 42, 14, C_REC); text7C(cx0 - 25, 5, "MUTED", C_DARK); }
	}
	// Top-mid (19..103): Left context telemetry (waveform+filter / structure / WT / mod / EFX) + Right 4x5 2D compass minimap
	drawContext(0, 19, TOPW, 84);
	rect(0, 104, TOPW, 1, C_LINE);
	// Lower half (105..216): 8-track x 16-step live timeline (32 steps when any active clip is longer than 16) with accent playhead + velocity-height hits
	int NV = 16;
	for (int t = 0; t < NTRK; t++) {
		int cp = engActivePat(t);
		int cl = cp >= 0 ? engClipLen(cp, t) : engTrackLen(t);
		if (cl > 16) NV = 32;
	}
	int CW = 16 * CELL_W / NV;
	for (int t = 0; t < NTRK; t++) {
		int cp = engActivePat(t);
		int clipStop = (gClipMode && cp < 0);
		int y = ROW_Y + t * ROW_H, sel = t == gTrk, mut = engSilent(t) || clipStop;
		int len = clipStop ? engTrackLen(t) : engClipLen(cp, t);
		u32 c = TCOL[t];
		if (sel) rect(0, y, TOPW, ROW_H - 1, C_ROWSH);
		rect(2, y + 1, 2, ROW_H - 3, (gSolo >> t) & 1 ? C_SOLO : engMutedGlob(t) ? C_AMBER : clipStop ? C_LINE : mut ? C_REC : c);
		if (gClipMode) {
			char tn[2] = {clipStop ? '-' : (char)('1' + cp), 0};
			text7(5, y + 3, tn, clipStop ? C_DIM : C_AMBER);
		} else {
			char tn[2] = {(char)('1' + t), 0};
			text7(5, y + 3, tn, mut ? C_DIM : c);
		}
		char nm[8]; int k = 0; for (; gSong.name[t][k] && k < 5; k++) nm[k] = gSong.name[t][k]; nm[k] = 0;
		textFitC(30, y + 3, 35, nm, mut ? C_DIM : sel ? C_WHITE : C_TEXT);
		if (mut && !clipStop) rect(13, y + 6, 33, 1, C_DIM);   // muted: struck through (readable, and not colour alone)
		int ps = gPlaying ? gPlayStep[t] : 0;
		if (sel && gEdit >= 0) ps = gEdit;
		int base = len > NV ? (ps / NV) * NV : 0;
		const Step* st = clipStop ? 0 : gSong.pat[cp].s[t];
		for (int i = 0; i < NV; i++) {
			int si = base + i, x = GRID_X + i * CW, cw = CW - 1, ch = ROW_H - 1;
			if (clipStop || si >= len) { rect(x, y, cw, ch, C_BG); continue; }
			u32 bg = stepTint(C_ROWSH, i);
			int head = gPlaying && gPlayStep[t] == si;
			if (cw >= 8) { rect(x + 1, y + ch, cw - 2, 1, C_SHAD); rrect(x, y, cw, ch, bg); }
			else rect(x, y, cw, ch, bg);
			const Step* s = &st[si];
			if (s->on == STEP_LOCK || s->on == STEP_KILL) rect(x + 1, y + ch - 2, cw - 2, 2, s->on == STEP_KILL ? C_REC : C_AMBER);   // LOCK: amber bar; KILL: red
			else if (s->on) {
				float vv = (float)s->vel / 127.f; int nx = (int)((float)s->nudge * (float)CW / 266.f);
				int vh = 3 + (int)(vv * (float)(ch - 3));
				u32 fc = mut ? mix(bg, c, 0.28f) : c;
				int fx = x + 1 + nx, fw = cw - 2;
				if (fx < x) fx = x;
				if (fx + fw > x + cw) fw = x + cw - fx;
				if (fw > 0) rect(fx, y + ch - vh, fw, vh, fc);
				if (fw > 0 && (pstep(gSong.p[t][P_CLR], 2) ^ ((s->gate & STEP_CLR) != 0))) rect(fx, y + ch - vh, fw, 2, C_WHITE);   // COLOR plays on this hit (live ^ step)
				int lk = engStepHasLocks(cp, t, si); for (int q = 0; q < NL; q++) lk |= s->lock[q] != 0;
				if (lk) rect(x + cw - (CW >= 16 ? 5 : 4) + nx, y + 2, 3, 3, C_WHITE);
				if ((s->ratchet & RATCH_CNT) > 1) for (int r = 0; r < (s->ratchet & RATCH_CNT) && r < (CW >= 16 ? 4 : 2); r++) rect(x + (CW >= 16 ? 3 : 2) + nx + r * 3, y + ch - 3, 2, 1, C_DARK);
				if (s->chance > 100) rect(x + 1 + nx, y + ch - 2, cw - 2, 1, C_AMBER);
				if (s->note && CW >= 16) { char nn[6]; pitchName(t, s->note, nn); int q = 0; while (nn[q] && !(nn[q] >= '0' && nn[q] <= '9') && nn[q] != '-') q++; nn[q] = 0; text7C(x + cw / 2 + nx, y + 3, nn, C_DARK);
					if (s->slide) rect(x - 2, y + ch / 2, 4, 1, C_WHITE); }
				if (s->slide && CW < 16) rect(x - 2, y + ch / 2, 4, 1, C_WHITE);
			}
			if (head) frame(x, y, cw, ch, C_AMBER);
			if (sel && si == gEdit) frame(x, y, cw, ch, C_WHITE);
		}
		if (!clipStop && len > NV) { char pg[4] = {(char)('1' + base / NV), '/', (char)('0' + (len + NV - 1) / NV), 0}; text7(GRID_X + 16 * CELL_W + 2, y + 3, pg, C_DIM); }
		{ int mx = TOPW - 6, mt = ROW_H - 3, mh = (int)(gLvl[t] * (float)mt); rect(mx, y + 1, 4, mt, C_BG); rect(mx, y + 1 + mt - mh, 4, mh, meterCol(gLvl[t], c)); }
	}
	// footer (218..239): live parameter help / toast / Syrup key-hint pills + compact master scope
	int fy = 218; rect(0, 217, TOPW, 1, C_LINE); texRect(0, fy, TOPW, SCRH - fy, SP_TEX_PANEL_PAL);
	if (gNote1) { text7N(5, fy + 2, gNote1, 44, C_REC); text7N(5, fy + 12, gNote2, 44, C_TEXT); }
	else if (gToastT > 0) { text7N(5, fy + 2, gToast, 44, C_AMBER); }
	if (!gNote1 && !cockFooter(fy)) {
		if (gSel >= 0) {
			Slot s = selSlot(); char v[16]; slotFmt(&s, v); char l[64]; mm_str(l, 64, s.name, " ", v);
			if (gToastT <= 0) text7N(5, fy + 2, l, 44, C_AMBER);
			text7N(5, fy + 12, s.help, 44, C_DIM);
		}
		else { if (gToastT <= 0) { char l[48]; mm_str(l, 48, gSong.name[gTrk], " - ", gEdit >= 0 ? "STEP EDIT" : PG_NAME[gPage]); text7(5, fy + 2, l, C_AMBER); }
			int px = 5; pill(px, fy + 11, "B", "BACK", C_CYAN); px += drawPillW("B", "BACK"); pill(px, fy + 11, "SEL", "MENU", C_GREEN); }
	}
	{   // compact live master scope on the right (recessed smoked-acrylic Braun window)
		int x0 = 326, y0 = 220, w = 70, h = 18; lcdPanel(x0, y0, w, h);   // LCD scope: ghost graticule, lit amber trace
		for (int q = 1; q < 4; q++) rect(x0 + w * q / 4, y0 + 3, 1, h - 5, lcdGhost());
		rect(x0 + 2, y0 + h / 2, w - 4, 1, lcdGhost());
		int wp = gScopeW, py = -1;
		for (int i = 0; i < w - 4; i++) {
			float v = gScope[(wp - (w - 4) + i) & 255];
			int yy = y0 + h / 2 - (int)(v * 14.f);
			if (yy < y0 + 1) yy = y0 + 1;
			if (yy > y0 + h - 2) yy = y0 + h - 2;
			if (py >= 0) lineV(x0 + 2 + i, py, yy, LCD_ON);
			py = yy;
		}
	}
	if (gMenu) {   // the menu is open: show contextual top-screen card
		int x0 = 64, y0 = 50, w = 272, h = 92; dimRect(0, 19, TOPW, 192); srect(x0, y0, w, h, C_BG); rframe(x0, y0, w, h, C_AMBER);
		if (gMenu == 7 || gMenu == 8) {
			text7C(x0 + w / 2, y0 + 10, "SD LIBRARY", C_AMBER);
			textC(x0 + w / 2, y0 + 26, "PATCH / KIT / PAT / EFX", C_WHITE);
			text7C(x0 + w / 2, y0 + 48, "L/R: TAB   A: LOAD   X: SAVE", C_TEXT);
			text7C(x0 + w / 2, y0 + 64, "SAVED UNDER /3DS/BUTTER/", C_DIM);
			text7C(x0 + w / 2, y0 + 78, "SELECT+L UNDOES ANY LOAD", C_DIM);
		} else {
			text7C(x0 + w / 2, y0 + 10, "SESSION", C_DIM); textC(x0 + w / 2, y0 + 26, gSong.title[0] ? gSong.title : "UNTITLED", C_WHITE);
			char l[40], a[6]; if (gSong.slot) { mm_itoa(gSong.slot, a); mm_str(l, 40, "SLOT ", a, 0); } else mm_str(l, 40, "NOT SAVED TO A SLOT YET", 0, 0); text7C(x0 + w / 2, y0 + 48, l, C_TEXT);
			text7C(x0 + w / 2, y0 + 64, "(IT ALSO SAVES ITSELF AS YOU GO)", C_DIM);
			mm_itoa((int)engBpm(), a); mm_str(l, 40, a, " BPM", 0); text7C(x0 + w / 2, y0 + 78, l, C_DIM);
		}
	}
	{ int cb = engCountBeat(); if (cb > 0) {   // the count-in, big over the grid
		char cn[4]; mm_itoa(cb, cn); int x0 = 150, y0 = 60, w = 100, h = 48;
		srect(x0, y0, w, h, 0x3A1712); rframe(x0, y0, w, h, C_REC); text7C(x0 + w / 2, y0 + 8, "COUNT-IN", C_WHITE);
		for (int k = 0; k < 4; k++) { int bx = x0 + 14 + k * 19; rect(bx, y0 + 24, 15, 15, 4 - k <= cb ? C_REC : 0x26120E); }
		text7C(x0 + w / 2, y0 + 28, cn, C_WHITE); } }
	if (gValOvrT > 0 && !gMenu && engCountBeat() <= 0) {   // Rule 7: centred semi-transparent value overlay on TOP screen
		int w = 152, h = 60, x0 = (TOPW - w) / 2, y0 = (SCRH - h) / 2;
		rect(x0 + 2, y0 + h + 1, w - 4, 2, C_SHAD);
		lcdPanel(x0, y0, w, h);   // backlit LCD: legend line in dim amber, the value in big 7-segment digits with their unlit ghosts
		rect(x0 + 4, y0 + 5, 5, 5, gValOvrCol);   // the track / source LED
		textFitC(x0 + w / 2, y0 + 5, w - 24, gValOvrNm, LCD_DIM);
		{ const char* v = gValOvrVal; char num[20], unit[20]; int k = 0, u = 0;
		  while (v[k] && k < 19 && ((v[k] >= '0' && v[k] <= '9') || v[k] == '.' || v[k] == '-' || (v[k] == ' ' && k == 0))) { num[k] = v[k]; k++; } num[k] = 0;
		  while (v[k + u] && u < 19) { unit[u] = v[k + u]; u++; } unit[u] = 0;
		  if (!k && lcdCanSeg(v)) { mm_str(num, 20, v, 0, 0); unit[0] = 0; k = slen(num); }
		  int dw = 13, dh = 26, gap = 4, nw = lcdSegW(num, dw, gap), uw = unit[0] ? textW(unit) + 3 : 0;
		  if (k && nw + uw <= w - 14) { int x = x0 + (w - nw - uw) / 2; lcdSeg(x, y0 + 20, num, dw, dh, 3, gap, LCD_ON, 1); if (uw) text7(x + nw + 3, y0 + 20 + dh - 7, unit, LCD_ON); }
		  else text2xC(x0 + w / 2, y0 + 28, v, LCD_ON, w - 14); }
	}
}

// ---------------------------------------------------------------- kits and beats (KITS page)
static int gKitSel = 0, gBeatSel = -1;
static void markTake(void); static float gMarkFlash;
static void kitLoad(int k) {   // the sounds change; the steps, lengths, rates and pattern volumes stay
	for (int t = 0; t < NTRK; t++) {
		float len = gSong.p[t][P_LEN], rate = gSong.p[t][P_RATE], pv = gSong.p[t][P_PATVOL], exi = gSong.p[t][P_EXINIT], seq[16], cln[3];
		mm_cpy(seq, &gSong.p[t][P_DIR], sizeof(seq));   // (and the SEQ settings, BUS, SC, SC.RCV, M.NOTE)
		cln[0] = gSong.p[t][P_SN3]; cln[1] = gSong.p[t][P_SN4]; cln[2] = gSong.p[t][P_SN5];
		if (k == 0) engKitPreset(&gSong, t, t);
		else { for (int i = 0; i < NP; i++) gSong.p[t][i] = KIT_P[k - 1][t][i]; mm_str(gSong.name[t], 8, KIT_TRACK[k - 1][t], 0, 0); }
		gSong.p[t][P_LEN] = len; gSong.p[t][P_RATE] = rate; mm_cpy(&gSong.p[t][P_DIR], seq, sizeof(seq));
		gSong.p[t][P_SN3] = cln[0]; gSong.p[t][P_SN4] = cln[1]; gSong.p[t][P_SN5] = cln[2];
		if (exi > 0.5f) { gSong.p[t][P_PATVOL] = pv; gSong.p[t][P_EXINIT] = 1.f; }
	}
	gKitSel = k; toast("KIT: ", k ? KIT_NAMES[k - 1] : "BUTTER"); gChanged = 1; markTake(); gMarkFlash = 0;
}
static void beatLoad(int b) {   // into the pattern you're on, with its swing (the sounds and BPM stay)
	const BeatDef* d = &BEATS[b]; Pattern* p = &gSong.pat[gSong.curPat];
	for (int t = 0; t < NTRK; t++) {
		int len = d->len[t]; gSong.p[t][P_LEN] = (float)(len - 1) / (NSTEP - 1);
		gSong.p[t][P_RATE] = (float)(d->rate[t] == 0.5f ? 9 : d->rate[t] == 2.f ? 5 : 7) / (float)(NRATE - 1);   // 1/32, 1/8, else 1/16
		for (int i = 0; i < NSTEP; i++) {
			Step* st = &p->s[t][i]; mm_set(st, 0, sizeof(*st)); st->vel = 100; st->ratchet = 1; st->chance = 100;
			if (i < 16 && d->note[t][i]) { st->note = d->note[t][i] & 127; st->slide = d->note[t][i] >> 7; }
			char c = i < len ? d->row[t][i] : '.';
			if (c == '.' || !c) continue;
			st->on = 1;
			switch (c) { case 'X': st->vel = 127; break; case 'o': st->vel = 78; break; case 'g': st->vel = 46; break;
				case '2': case '3': case '4': st->ratchet = (u8)(c - '0'); st->vel = 96; break; case '?': st->chance = 50; st->vel = 96; break; default: st->vel = 108; }
		}
	}
	gSong.nlocks[gSong.curPat] = 0;   // a new beat starts without locks
	gSong.m[M_SWING] = d->swing;
	gBeatSel = b; char n[4]; mm_itoa(gSong.curPat + 1, n); toast(d->name, " > PAT "); { int k = slen(gToast); mm_str(gToast + k, 8, n, 0, 0); }
	gChanged = 1;
}

#define KB_Y (SL_Y + 19)
#define BB_Y (SL_Y + 89)
#define KT_H 18   // the KITS top row (page, RIFF, UNDO, REDO): a fingertip-sized row
static int gKitPg, gBeatPg;
static int kitsHit(int x, int y, int* kind) {   // which KITS page button is at x, y
	int nkp = (NKIT + 21) / 21, nbp = (NBEAT + 19) / 20;
	if (y >= SL_Y && y < SL_Y + KT_H && x >= 200) { *kind = 7; return x >= 260; }   // UNDO, REDO
	if (y >= SL_Y && y < SL_Y + KT_H && x >= 138) { *kind = 17; return 0; }   // RIFF
	if (y >= SL_Y && y < SL_Y + KT_H && x >= 36 && x < 104 && nkp > 1) { *kind = 18; return x >= 70 ? 1 : 0; }   // KITS page
	if (y >= BB_Y - 13 && y < BB_Y && x >= 254 && nbp > 1) { *kind = 18; return x >= 286 ? 3 : 2; }   // BEATS page
	if (y >= KB_Y && y < KB_Y + 57) { int i = gKitPg * 21 + ((y - KB_Y) / 19) * 7 + x / 45; if (x / 45 < 7 && i <= NKIT) { *kind = 5; return i; } }
	if (y >= BB_Y && y < BB_Y + 88) { int i = gBeatPg * 20 + ((y - BB_Y) / 22) * 5 + x / 64; if (x / 64 < 5 && i < NBEAT) { *kind = 6; return i; } }
	return -1;
}
static void drawKits(void) {
	int nkp = (NKIT + 21) / 21, nbp = (NBEAT + 19) / 20;
	if (gKitPg >= nkp) gKitPg = 0;
	if (gBeatPg >= nbp) gBeatPg = 0;
	rect(0, SL_Y, BOTW, SCRH - SL_Y, C_BG);
	text7(4, SL_Y + 6, "KITS", C_DIM);
	if (nkp > 1) { char pg[8] = {'<', ' ', (char)('1' + gKitPg), '/', (char)('0' + nkp), ' ', '>', 0};
		rect(38, SL_Y, 62, KT_H, C_ELEV); frame(38, SL_Y, 62, KT_H, C_AMBER); text7C(69, SL_Y + 5, pg, C_TEXT); }
	rect(138, SL_Y, 58, KT_H, mix(C_PANEL, 0xFF5FA8, 0.35f)); frame(138, SL_Y, 58, KT_H, 0xFF5FA8); text7(153, SL_Y + 5, "RIFF", C_WHITE);
	frame(200, SL_Y, 58, KT_H, gHistN ? C_AMBER : C_LINE); text7(215, SL_Y + 5, "UNDO", gHistN ? C_TEXT : C_DIM);
	frame(260, SL_Y, 58, KT_H, gRedoN ? C_AMBER : C_LINE); text7(275, SL_Y + 5, "REDO", gRedoN ? C_TEXT : C_DIM);
	for (int k = 0; k < 21; k++) {
		int i = gKitPg * 21 + k; if (i > NKIT) break;
		int x = (k % 7) * 45 + 3, y = KB_Y + (k / 7) * 19, on = i == gKitSel;
		rect(x, y, 43, 17, on ? mix(C_BG, C_AMBER, 0.45f) : C_PANEL); frame(x, y, 43, 17, on ? C_AMBER : C_LINE);
		textFitC(x + 21, y + 5, 41, i ? KIT_NAMES[i - 1] : "BUTTER", on ? C_WHITE : C_TEXT);
	}
	text7(4, BB_Y - 10, "BEATS: TAP TO LOAD", C_DIM);
	if (nbp > 1) { char pg[8] = {'<', ' ', (char)('1' + gBeatPg), '/', (char)('0' + nbp), ' ', '>', 0};
		rect(256, BB_Y - 13, 62, 12, C_ELEV); frame(256, BB_Y - 13, 62, 12, C_AMBER); text7C(287, BB_Y - 11, pg, C_TEXT); }
	for (int k = 0; k < 20; k++) {
		int i = gBeatPg * 20 + k; if (i >= NBEAT) break;
		int x = (k % 5) * 64, y = BB_Y + (k / 5) * 22, on = i == gBeatSel;
		rect(x, y, 63, 20, on ? mix(C_BG, C_AMBER, 0.45f) : C_PANEL); frame(x, y, 63, 20, on ? C_AMBER : C_LINE);
		textFitC(x + 32, y + 6, 59, BEATS[i].name, on ? C_WHITE : C_TEXT);
	}
}


// ---------------------------------------------------------------- SONG (CyDrums' SONG and PERFORMANCE)
// SONG: patterns in order, each for a number of bars; ONCE or LOOP. DIR: each track's play order (FWD, REV,
// PING-PONG, RANDOM). PERFORMANCE (hold): STUTTER 1/4 .. 1/32 loops the last beat bit, RANDOM plays every track
// in random order, VARI bends the tempo -50% .. +100% and springs back.
#define SG_Y (SL_Y + 2)
#define SC_Y2 (SL_Y + 18)     // the chain: two rows of 8
#define SD_Y (SL_Y + 74)      // DIR
#define SP_Y (SL_Y + 98)      // PERFORMANCE
#define VW 208   // the VARI strip's width (MARK and REVERT beside it)
// REVERT (CyDrums + MOLD temp pattern): MARK keeps the sound AND current pattern (steps, locks, groove, arp, punch lane); REVERT puts it back after a performance
static struct {
	float p[NTRK][NP], m[NM], x[NX], dtype[NTRK], fx[16], mDrive, mBlend, fxDuck;
	int patIdx;
	Pattern pat;
	Lock locks[NLOCK];
	u8 nlocks, patMute, caExcl, autoFill, smoothMask, brainMask;
	s8 brainRoot;
	u8 groove[NTRK], arpMode[NTRK], arpRate[NTRK], arpSpan[NTRK], eucPulses[NTRK], eucRot[NTRK];
	u8 punchLane[NSTEP];
} gMark; static int gMarkSet;
static void markTake(void) {
	int cp = gSong.curPat % NPAT;
	mm_cpy(gMark.p, gSong.p, sizeof(gMark.p)); mm_cpy(gMark.m, gSong.m, sizeof(gMark.m));
	mm_cpy(gMark.x, gSong.x, sizeof(gMark.x)); mm_cpy(gMark.dtype, gSong.dtype, sizeof(gMark.dtype));
	mm_cpy(gMark.fx, gSong.fx, sizeof(gMark.fx));
	gMark.mDrive = gSong.mDrive; gMark.mBlend = gSong.mBlend; gMark.fxDuck = gSong.fxDuck;
	gMark.patIdx = cp;
	mm_cpy(&gMark.pat, &gSong.pat[cp], sizeof(Pattern));
	mm_cpy(gMark.locks, gSong.locks[cp], sizeof(gMark.locks));
	gMark.nlocks = gSong.nlocks[cp]; gMark.patMute = gSong.patMute[cp]; gMark.brainRoot = gSong.brainRoot[cp];
	gMark.caExcl = gSong.caExcl; gMark.autoFill = gSong.autoFill; gMark.smoothMask = gSong.smoothMask; gMark.brainMask = gSong.brainMask;
	mm_cpy(gMark.groove, gSong.groove, sizeof(gMark.groove));
	mm_cpy(gMark.arpMode, gSong.arpMode, sizeof(gMark.arpMode));
	mm_cpy(gMark.arpRate, gSong.arpRate, sizeof(gMark.arpRate));
	mm_cpy(gMark.arpSpan, gSong.arpSpan, sizeof(gMark.arpSpan));
	mm_cpy(gMark.eucPulses, gSong.eucPulses, sizeof(gMark.eucPulses));
	mm_cpy(gMark.eucRot, gSong.eucRot, sizeof(gMark.eucRot));
	mm_cpy(gMark.punchLane, gSong.punchLane[cp], sizeof(gMark.punchLane));
	gMarkSet = 1; gMarkFlash = 0.3f;
}
static void markRevert(void) {
	if (!gMarkSet) { toast("REVERT: MARK FIRST", 0); return; }
	int cp = gMark.patIdx % NPAT;
	histBegin();
	mm_cpy(gSong.p, gMark.p, sizeof(gMark.p)); mm_cpy(gSong.m, gMark.m, sizeof(gMark.m));
	mm_cpy(gSong.x, gMark.x, sizeof(gMark.x)); mm_cpy(gSong.dtype, gMark.dtype, sizeof(gMark.dtype));
	mm_cpy(gSong.fx, gMark.fx, sizeof(gMark.fx));
	gSong.mDrive = gMark.mDrive; gSong.mBlend = gMark.mBlend; gSong.fxDuck = gMark.fxDuck;
	mm_cpy(&gSong.pat[cp], &gMark.pat, sizeof(Pattern));
	mm_cpy(gSong.locks[cp], gMark.locks, sizeof(gMark.locks));
	gSong.nlocks[cp] = gMark.nlocks; gSong.patMute[cp] = gMark.patMute; gSong.brainRoot[cp] = gMark.brainRoot;
	gSong.caExcl = gMark.caExcl; gSong.autoFill = gMark.autoFill; gSong.smoothMask = gMark.smoothMask; gSong.brainMask = gMark.brainMask;
	mm_cpy(gSong.groove, gMark.groove, sizeof(gMark.groove));
	mm_cpy(gSong.arpMode, gMark.arpMode, sizeof(gMark.arpMode));
	mm_cpy(gSong.arpRate, gMark.arpRate, sizeof(gMark.arpRate));
	mm_cpy(gSong.arpSpan, gMark.arpSpan, sizeof(gMark.arpSpan));
	mm_cpy(gSong.eucPulses, gMark.eucPulses, sizeof(gMark.eucPulses));
	mm_cpy(gSong.eucRot, gMark.eucRot, sizeof(gMark.eucRot));
	mm_cpy(gSong.punchLane[cp], gMark.punchLane, sizeof(gMark.punchLane));
	__sync_synchronize();
	gChanged = 1; toast("RELOADED THE MARK (SEL+L: UNDO)", 0);
}
static const char* DIR_N[NDIR] = {"FWD", "REV", "PING", "PP2", "RND", "STUT", "DRNK", "SKIP", "CONV"};
static int songHit(int x, int y, int* kind) {
	if (y >= SG_Y && y < SG_Y + 14) { *kind = 20; return x / 64; }   // SONG ON, END, ADD, DEL, CLEAR
	if (y >= SC_Y2 && y < SC_Y2 + 52) { int i = ((y - SC_Y2) / 26) * 8 + x / 40; *kind = 21; return i * 2 + ((y - SC_Y2) % 26 >= 14); }   // an entry: top = pattern, bottom = bars
	if (y >= SD_Y && y < SD_Y + 20) { *kind = 22; return x / 40; }
	if (y >= SP_Y && y < SP_Y + 40) { *kind = 23; return x / 64; }   // STUTTER 1/4 1/8 1/16 1/32, RANDOM
	if (y >= SP_Y + 44) { if (x >= VW) { *kind = x >= VW + 56 ? 27 : 26; return 0; } *kind = 24; return 0; }   // VARI, MARK, REVERT
	return -1;
}
static void drawSong(void) {
	rect(0, SL_Y, BOTW, SCRH - SL_Y, C_BG);
	Song* S = &gSong; static const char* TB[5] = {"SONG", "END", "ADD", "DEL", "CLEAR"};
	for (int b = 0; b < 5; b++) {
		int x = b * 64 + 1, on = b == 0 && S->songOn; char l[16];
		if (b == 0) mm_str(l, 16, "SONG ", S->songOn ? "ON" : "OFF", 0); else if (b == 1) mm_str(l, 16, "END ", S->chainLoop ? "LOOP" : "ONCE", 0); else mm_str(l, 16, TB[b], b == 2 ? " P" : 0, 0);
		if (b == 2) { char n[4]; mm_itoa(S->curPat + 1, n); int k = slen(l); mm_str(l + k, 8, n, 0, 0); }
		rect(x, SG_Y, 62, 14, on ? mix(C_PANEL, C_AMBER, 0.5f) : C_PANEL); frame(x, SG_Y, 62, 14, on ? C_AMBER : C_LINE); text7C(x + 31, SG_Y + 4, l, on ? C_WHITE : C_TEXT);
	}
	for (int i = 0; i < 16; i++) {
		int x = (i % 8) * 40 + 1, y = SC_Y2 + (i / 8) * 26, here = S->songOn && gPlaying && i == gSongIdx;
		if (i >= S->chainN) { rect(x, y, 38, 24, C_BG); if (i == S->chainN) text7C(x + 19, y + 9, "+", C_DIM); continue; }
		rect(x, y, 38, 24, here ? mix(C_PANEL, C_AMBER, 0.4f) : C_PANEL); frame(x, y, 38, 24, here ? C_WHITE : C_LINE);
		char a[8], b2[8]; mm_itoa(S->chainPat[i] % NPAT + 1, a); char p[8]; mm_str(p, 8, "P", a, 0); text7C(x + 19, y + 3, p, C_TEXT);
		int bars = S->chainRep[i] + 1; mm_itoa(bars, b2); char bb[10]; mm_str(bb, 10, "x", b2, 0); text7C(x + 19, y + 14, bb, C_DIM);
		if (here) { int w = 34 * (gSongRep + 1) / bars; rect(x + 2, y + 22, w, 1, C_WHITE); }
	}
	if (S->chainN > 16) { char n[8]; mm_itoa(S->chainN - 16, n); char l[16]; mm_str(l, 16, "+", n, " MORE"); text7(250, SC_Y2 + 54, l, C_DIM); }
	text7(4, SD_Y - 10, "DIR (TAP: FWD REV PING PP2 RND STUT DRNK SKIP CONV)", C_DIM);
	for (int t = 0; t < NTRK; t++) { int x = t * 40 + 1, d = pstep(S->p[t][P_DIR], NDIR); u32 c = TCOL[t];
		rect(x, SD_Y, 38, 20, d ? mix(C_PANEL, c, 0.35f) : C_PANEL); frame(x, SD_Y, 38, 20, mix(C_LINE, c, 0.6f)); text7C(x + 19, SD_Y + 6, DIR_N[d], d ? C_WHITE : C_TEXT); }
	static const char* PB[5] = {"1/4", "1/8", "1/16", "1/32", "RANDOM"}; static const float SL[4] = {4, 2, 1, 0.5f};
	for (int b = 0; b < 5; b++) { int x = b * 64 + 1, on = b < 4 ? gStutLen == SL[b] : gPerfRand;
		rect(x, SP_Y, 62, 40, on ? 0xC8462A : mix(C_PANEL, 0xC8462A, 0.15f)); frame(x, SP_Y, 62, 40, on ? 0xFF6A40 : C_LINE);
		text7C(x + 31, SP_Y + 10, b < 4 ? "STUTTER" : "HOLD", on ? C_WHITE : C_DIM); text7C(x + 31, SP_Y + 22, PB[b], on ? C_WHITE : C_TEXT); }
	{ int y = SP_Y + 44, h = SCRH - y - 2; rect(1, y, VW - 2, h, C_PANEL); frame(1, y, VW - 2, h, C_LINE);
	  int cx = 1 + (VW - 2) / 3; rect(cx, y + 2, 1, h - 4, C_DIM);   // as set: a third of the way (-50% .. +100%)
	  float v = gVari; int px = v < 1.f ? 1 + (int)((v - 0.5f) / 0.5f * (float)(cx - 1)) : cx + (int)((v - 1.f) * (float)(VW - 2 - cx));
	  rect(px - 3, y + 2, 7, h - 4, gVari != 1.f ? C_AMBER : C_TEXT);
	  char l[24]; int pc = (int)((gVari - 1.f) * 100.f + (gVari >= 1 ? 0.5f : -0.5f)); int k = 0; mm_str(l, 24, "VARI ", 0, 0); k = slen(l); if (pc > 0) l[k++] = '+'; k += mm_itoa(pc, l + k); l[k++] = '%'; l[k] = 0;
	  text7(8, y + h / 2 - 3, l, C_TEXT);
	  for (int b = 0; b < 2; b++) { int x = VW + b * 56, w = 54, on = b == 0 && gMarkFlash > 0;   // MARK, REVERT
		rect(x, y, w, h, on ? mix(C_PANEL, 0x00E5FF, 0.5f) : b ? mix(C_PANEL, 0x00E5FF, 0.2f) : C_PANEL); frame(x, y, w, h, 0x00E5FF);
		text7C(x + w / 2, y + h / 2 - 3, b ? "REVERT" : "MARK", C_WHITE); } }
}
static void songTouch(int kind, int i, int down, int x) {   // kind 23 / 24 act while held; the rest on release
	Song* S = &gSong; static const float SL[4] = {4, 2, 1, 0.5f};
	if (kind == 23) { if (i < 4) gStutLen = down ? SL[i] : 0; else gPerfRand = down; return; }
	if (kind == 26) { if (!down) { markTake(); toast("MARKED: REVERT COMES BACK TO THIS", 0); } return; }
	if (kind == 27) { if (!down) markRevert(); return; }
	if (kind == 24) { if (!down) { gVari = 1.f; return; } int cx = 1 + (VW - 2) / 3; float v = x < cx ? 0.5f + 0.5f * (float)(x - 1) / (float)(cx - 1) : 1.f + (float)(x - cx) / (float)(VW - 2 - cx); gVari = v < 0.5f ? 0.5f : v > 2.f ? 2.f : v; return; }
	if (down) return;
	if (kind == 20) {
		if (i == 0) { S->songOn ^= 1; toast(S->songOn ? "SONG ON: PLAY STARTS AT THE TOP OF THE SONG" : "SONG OFF", 0); }
		if (i == 1) S->chainLoop ^= 1;
		if (i == 2) { if (S->chainN < NCHAIN) { S->chainPat[S->chainN] = (u8)S->curPat; S->chainRep[S->chainN] = 0; S->chainN++; } else toast("SONG IS FULL (32)", 0); }
		if (i == 3 && S->chainN) S->chainN--;
		if (i == 4) { S->chainN = 0; toast("SONG CLEARED", 0); }
	}
	if (kind == 21) { int e = i / 2;
		if (e == S->chainN && e < NCHAIN) { S->chainPat[e] = (u8)S->curPat; S->chainRep[e] = 0; S->chainN++; }   // the + box adds
		else if (e < S->chainN) { if (i & 1) S->chainRep[e] = (u8)((S->chainRep[e] + 1) % 16); else S->chainPat[e] = (u8)((S->chainPat[e] + 1) % NPAT); }
	}
	if (kind == 22) { int d = (pstep(S->p[i][P_DIR], NDIR) + 1) % NDIR; S->p[i][P_DIR] = (float)d / (float)(NDIR - 1);
		toast(S->name[i], d == DIR_REV ? " BACKWARDS" : d == DIR_PING ? " PING-PONG" : d == DIR_PING2 ? " PING-PONG (ENDS TWICE)" : d == DIR_DRUNK ? " DRUNK WALK" : d == DIR_SKIP ? " ODDS THEN EVENS" : d == DIR_CONV ? " OUTSIDE IN" : d == DIR_RND ? " RANDOM ORDER" : d == DIR_STUT ? " STUT: HOLD A STEP" : " FORWARD"); }
	gChanged = 1;
}

// ---------------------------------------------------------------- PADS: 16 levels, REC, NOTE REPEAT, TC, TAP
static double flr(double x) { long i = (long)x; return (double)i > x ? (double)(i - 1) : (double)i; }
static long rnd(double x) { return (long)flr(x + 0.5); }
static double nowPos16(void) { double p = engPos16(); return p < 0 ? p : p - (double)gUiLatency * (double)engBpm() * 4.0 / 60.0; }   // what you heard when you hit
// put a hit into the pattern, MPC-style: swing taken out, then pulled toward the TC grid by the strength
static void recHit(int t, double pos16, float vel, int lockPar, float lockVal, int exact) {
	if (!gRec || pos16 < 0) return;
	double rm = engTrackRate(t), p = pos16 / rm, sw = gSong.m[M_SWING] * 0.5;
	long k = (long)flr(p), best = k; double bd = 1e9;
	for (long s2 = k - 1; s2 <= k + 1; s2++) { double ex = (double)s2 + ((s2 & 1) ? sw : 0), d = p - ex; d = d < 0 ? -d : d; if (d < bd) { bd = d; best = s2; } }
	double m = (double)best + (p - ((double)best + ((best & 1) ? sw : 0)));   // musical (unswung) position
	if (!exact && gSong.tc != TC_OFF) { double g = TC_GRID[gSong.tc] / rm, q = (double)rnd(m / g) * g; m += (q - m) * (double)gSong.tcStrength / 100.0; }
	long st = rnd(m); double nud = m - (double)st; if (nud > 0.45) nud = 0.45; if (nud < -0.45) nud = -0.45;
	int len = engTrackLen(t), si = (int)(((st % len) + len) % len);
	Step* s = &gSong.pat[gSong.curPat].s[t][si];
	int v = (int)(vel * 127.f + 0.5f); v = v < 1 ? 1 : v > 127 ? 127 : v;
	if (!s->on || v > s->vel) s->vel = (u8)v;
	s->on = 1; s->nudge = (s8)(int)(nud * 133.3); s->ratchet = 1; s->chance = 100;
	if (lockPar >= 0) engLockSet(gSong.curPat, t, si, lockPar, lockVal);
	if (gRecNote) { s->note = (u8)gRecNote; s->slide = (u8)gRecSlide; }
	gChanged = 1;
}
static int padNote(int i) { return engScaleNote(gSong.opt[OPT_SCALE], gSong.opt[OPT_KEY] % 12, gSong.opt[OPT_OCT], i); }
static void pitchName(int t, int note, char* o) {   // what a note on track t sounds as (60 = the track's TUNE)
	int m = (int)(24.f + gSong.p[t][P_TUNE] * 72.f + 0.5f) + (note ? note - 60 : 0); m = m < 0 ? 0 : m > 127 ? 127 : m; engNoteName(m, o);
}
static void noteHit(int t, int note, int slide, float vel) {   // a pad in NOTES mode
	engAuditionNote(t, vel, note, slide);
	gRecNote = note; gRecSlide = slide; recHit(t, nowPos16(), vel, -1, 0, 0); gRecNote = 0;
}
static float padLevel(int i, int* par, float* val) {   // pad 0..15 -> the velocity, or a parameter value
	*par = LV_P[gLvMode];
	if (gLvMode == 0) return (float)(i + 1) / 16.f;
	if (gLvMode == LV_NOTES) { *par = -1; return 0.8f; }
	if (gLvMode == 1) { float v = gSong.p[gTrk][P_TUNE] + (float)(i - 8) / 72.f; *val = v < 0 ? 0 : v > 1 ? 1 : v; }   // -8..+7 semitones
	else *val = (float)i / 15.f;
	return 0.85f;
}
// a hit from a pad, a track button, A or TAP: plays now, records if REC, starts NOTE REPEAT if RPT
static void liveHit(int t, float vel, int par, float val) {
	gOvrPar[t] = par; gOvrVal[t] = val; engAudition(t, vel);
	double p = nowPos16(); recHit(t, p, vel, par, val, 0);
	if (gRpt && p >= 0) { float g = gSong.tc != TC_OFF ? TC_GRID[gSong.tc] : 1.f; gRptG16 = g; gRptVel[t] = vel; gRptFrom[t] = engPos16() + g * 0.5; gRptMask |= 1u << t; }
}
static void liveRelease(int t) { gRptMask &= ~(1u << t); gOvrPar[t] = -1; }
int gTiltMode; float gTiltAmt = 0.75f;
static float gTiltX, gTiltY;
void uiTilt(float x, float y) {
	if (x < -1.f) x = -1.f;
	if (x > 1.f) x = 1.f;
	if (y < -1.f) y = -1.f;
	if (y > 1.f) y = 1.f;
	gTiltX += (x - gTiltX) * 0.25f;
	gTiltY += (y - gTiltY) * 0.25f;
	if (!gTiltMode) return;
	float ax = gTiltX < 0 ? -gTiltX : gTiltX;
	float ay = gTiltY < 0 ? -gTiltY : gTiltY;
	float mag = ax > ay ? ax : ay;
	if (gTiltMode == 1) {   // PRESS: tilt magnitude drives active track pressure
		float pr = (mag - 0.12f) / 0.88f;
		if (pr < 0.f) pr = 0.f;
		pr *= gTiltAmt;
		if (pr > 1.f) pr = 1.f;
		gPress[gTrk] = pr;
	} else if (gTiltMode == 2) {   // MFILT: forward/back tilt sweeps master filter
		float mf = gTiltY * gTiltAmt;
		if (mf < -1.f) mf = -1.f;
		if (mf > 1.f) mf = 1.f;
		gPerfFilt = mf;
	} else if (gTiltMode == 3) {   // XY: 2D console tilt steers XY pad
		float xx = gTiltX * gTiltAmt, yy = gTiltY * gTiltAmt;
		gXYx = xx < -1.f ? -1.f : xx > 1.f ? 1.f : xx;
		gXYy = yy < -1.f ? -1.f : yy > 1.f ? 1.f : yy;
	}
}
void uiTapHit(float vel) {   // the platform heard a tap (shake sensor or mic)
	if (!gTapSrc) return;
	histBegin();
	gFlashTap = 1.f; liveHit(gTrk, vel < 0.1f ? 0.1f : vel > 1 ? 1 : vel, -1, 0); gOvrPar[gTrk] = -1;
}
static u32 gMutSeed = 0x2545F491;
static float mrand(void) { gMutSeed ^= gMutSeed << 13; gMutSeed ^= gMutSeed >> 17; gMutSeed ^= gMutSeed << 5; return (float)(gMutSeed & 0xFFFFFF) / 16777216.f; }
// RIFF: a bassline generator, 303-style. A 4- or 8-step motif in the pads' KEY and SCALE (CHROMATIC picks a dark one),
// root-heavy with octave jumps, accents and slides, then repeated with a few changes. Goes on the 303 track
// (the selected one if it has the 303 up, else the first that does). SELECT undoes it.
static void selectTrack(int t);
static void riffGen(void) {
	int t = gTrk; if (gSong.p[t][P_BASS] < 0.01f) for (int k = 0; k < NTRK; k++) if (gSong.p[k][P_BASS] >= 0.01f) { t = k; break; }
	histBegin();
	gMutSeed ^= (u32)engSampleClock() * 2654435761u; mrand();
	static const u8 DARK[6] = {2, 4, 11, 3, 9, 10};   // MINOR PHRYG ACID DORIAN PENT MIN BLUES
	int sc = gSong.opt[OPT_SCALE] % NSCALE; if (!sc) sc = DARK[(int)(mrand() * 6.f) % 6];
	int key = gSong.opt[OPT_KEY] % 12, n = 0; while (engScaleNote(sc, 0, 5, n + 1) < 72) n++; n++;   // notes per octave
	int len = engTrackLen(t), M = len >= 16 ? (mrand() < 0.6f ? 8 : 4) : len;
	float dens = 0.55f + mrand() * 0.3f, slideP = 0.12f + mrand() * 0.2f, accP = 0.18f + mrand() * 0.18f, octP = 0.12f + mrand() * 0.18f;
	Step* row = gSong.pat[gSong.curPat].s[t];
	Step mot[8]; mm_set(mot, 0, sizeof(mot));
	for (int i = 0; i < M; i++) {
		Step* st = &mot[i];
		st->on = i == 0 || mrand() < dens;
		float r = mrand(); int deg = r < 0.38f ? 0 : r < 0.5f ? n : 1 + (int)(mrand() * (float)(n - 1));   // the root most, the octave next
		int note = engScaleNote(sc, key, 5, deg);
		if (deg == 0 && mrand() < octP) note += 12; else if (mrand() < octP * 0.3f) note -= 12;
		st->note = (u8)note; st->vel = mrand() < accP ? 127 : 88;
		st->slide = i > 0 && mot[i - 1].on && st->on && mrand() < slideP;
	}
	for (int i = 0; i < len; i++) {
		Step* st = &row[i]; Step src = mot[i % M];
		if (i >= M && mrand() < 0.16f) {   // the repeats: now and then a different note, or a rest / a new hit
			if (mrand() < 0.5f) src.on = src.on ? STEP_OFF : STEP_TRIG; else { int deg = (int)(mrand() * (float)(n + 1)); src.note = (u8)engScaleNote(sc, key, 5, deg); }
			if (src.on && i > 0 && !row[i - 1].on) src.slide = 0;
		}
		mm_set(st, 0, sizeof(*st)); st->on = src.on; st->vel = src.vel ? src.vel : 88; st->ratchet = 1; st->chance = 100; st->note = src.note; st->slide = src.on ? src.slide : 0;
	}
	for (int i = 0; i < len; i++) engLockClear(gSong.curPat, t, i, -1);
	gChanged = 1; selectTrack(t);
	{ static const char* KN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; char m[40]; mm_str(m, 40, "RIFF: ", KN[key], " "); toast(m, SCALE_NAMES[sc]); }
	if (gSong.p[t][P_BASS] < 0.01f) toast("RIFF: TURN UP 303 (DRUM PAGE) TO HEAR IT AS BASS", 0);
	if (!gPlaying) engTransport(1);
}
void uiShake(float amt) {   // a sustained shake: the selected track mutates, as much as you shook (SELECT undoes it)
	if (!gMutate) return;
	histBegin();   // so SELECT undoes the mutation
	amt = amt < 0.2f ? 0.2f : amt > 1 ? 1 : amt;
	int t = gTrk, len = engTrackLen(t); Step* row = gSong.pat[gSong.curPat].s[t];
	for (int i = 0; i < len; i++) {   // the steps: a few flip, velocities wander, the odd ratchet
		Step* st = &row[i];
		if (mrand() < 0.12f * amt) { st->on = st->on ? STEP_OFF : STEP_TRIG; if (st->on) { if (!st->vel) st->vel = 100; st->ratchet = 1; if (!st->chance) st->chance = 100; } }
		if (st->on) { int v = st->vel + (int)((mrand() - 0.5f) * 60.f * amt); st->vel = (u8)(v < 20 ? 20 : v > 127 ? 127 : v);
			if (mrand() < 0.05f * amt) st->ratchet = (u8)((st->ratchet & 0xF0) | ((st->ratchet & RATCH_CNT) == 1 ? 2 : 1)); }
	}
	static const int MP[9] = {P_POS, P_SCAN, P_FM, P_TUNE, P_DECAY, P_SHAPE, P_COLOR, P_NDEC, P_DROP};   // the sound, around where it is
	for (int k = 0; k < 9; k++) { float sp = MP[k] == P_TUNE ? 0.06f : 0.35f, v = gSong.p[t][MP[k]] + (mrand() - 0.5f) * sp * amt; gSong.p[t][MP[k]] = v < 0 ? 0 : v > 1 ? 1 : v; }
	if (mrand() < 0.15f * amt) gSong.p[t][P_TABLE] = (float)(int)(mrand() * NTAB) / (NTAB - 1);
	gChanged = 1; toast("MUTATED ", gSong.name[t]);
	{ int k = slen(gToast); mm_str(gToast + k, 20, " (FUNC: UNDO)", 0, 0); }
}
static void applyTC(void) {   // TC on what's already in the pattern (hold the TC button)
	if (gSong.tc == TC_OFF) { toast("TC IS OFF", 0); return; }
	Pattern* pat = &gSong.pat[gSong.curPat]; double str = (double)gSong.tcStrength / 100.0;
	for (int t = 0; t < NTRK; t++) {
		int len = engTrackLen(t); double g = TC_GRID[gSong.tc] / engTrackRate(t);
		for (int i = 0; i < len; i++) { Step* s = &pat->s[t][i]; if (!s->on) continue;
			double m = (double)i + (double)s->nudge / 133.3, q = (double)rnd(m / g) * g; m += (q - m) * str;
			long ns = rnd(m); double nud = m - (double)ns; int ni = (int)(((ns % len) + len) % len);
			if (ni != i && !pat->s[t][ni].on) {   // moves to a free step (its locks go with it)
				pat->s[t][ni] = *s; mm_set(s, 0, sizeof(*s)); s->vel = 100; s->ratchet = 1; s->chance = 100; s = &pat->s[t][ni];
				Lock* L = gSong.locks[gSong.curPat]; for (int k = 0; k < gSong.nlocks[gSong.curPat]; k++) if (L[k].trk == t && L[k].step == i) L[k].step = (u8)ni;
			} else nud = m - (double)i;
			if (nud > 0.45) nud = 0.45;
			if (nud < -0.45) nud = -0.45;
			s->nudge = (s8)(int)(nud * 133.3);
		}
	}
	gChanged = 1; toast("TC APPLIED: ", TC_NAMES[gSong.tc]);
}
#define PAD_W 60
#define PAD_H 36
#define PB_Y 208
static int gNoteHold;   // NOTES pad latch: keeps note/chord sounding after lifting stylus
static int padsHit(int x, int y, int* kind) {
	if (y >= PB_Y) { *kind = 13; return x / 80; }          // REC, RPT, TC, STR
	if (x >= 4 * PAD_W) { *kind = 14; int b = (y - SL_Y) / 24; return b > 5 ? 5 : b < 0 ? 0 : b; }   // MODE, TAP, SENS, SHAKE, CLICK, COUNT
	int col = x / PAD_W, row = 3 - (y - SL_Y) / PAD_H; if (row < 0) row = 0; if (row > 3) row = 3;
	*kind = 12; return row * 4 + col;   // pad 1 is bottom left, like an MPC
}
static void drawPads(void) {
	rect(0, SL_Y, BOTW, SCRH - SL_Y, C_BG);
	u32 c = TCOL[gTrk];
	for (int i = 0; i < 16; i++) {
		int x = (i % 4) * PAD_W + 1, y = SL_Y + (3 - i / 4) * PAD_H + 1, down = i == gPadDown, par; float val = 0, vel = padLevel(i, &par, &val);
		float lv = gLvMode == 0 ? vel : (float)i / 15.f;
		rect(x, y, PAD_W - 2, PAD_H - 2, down ? c : mix(C_PANEL, c, 0.12f + 0.3f * lv));
		frame(x, y, PAD_W - 2, PAD_H - 2, down ? C_WHITE : mix(C_LINE, c, 0.5f));
		char l[12]; if (gLvMode == LV_NOTES) pitchName(gTrk, padNote(i), l); else if (gLvMode == 0) mm_itoa((int)(vel * 127.f + 0.5f), l); else if (gLvMode == 1) { int k = 0, sm = i - 8; if (sm > 0) l[k++] = '+'; mm_itoa(sm, l + k); } else engFmtParam(par, val, l, 12);
		text7C(x + PAD_W / 2 - 1, y + 13, l, down ? C_BG : C_TEXT);
		char pn[4]; mm_itoa(i + 1, pn); text7(x + 2, y + 2, pn, down ? C_BG : C_DIM);
	}
	const char* RB[6] = {"MODE", "TAP", "SENS", "SHAKE", "CLICK", "COUNT"}; char v3[6][12];
	mm_str(v3[0], 12, LV_N[gLvMode], 0, 0); mm_str(v3[1], 12, gTapAvail ? TAP_N[gTapSrc] : "3DS", 0, 0); { int k = mm_itoa((int)(gTapSens * 100.f + 0.5f), v3[2]); v3[2][k++] = '%'; v3[2][k] = 0; }
	mm_str(v3[3], 12, !gTapAvail ? "3DS" : gMutate ? "MUTATE" : "OFF", 0, 0);
	mm_str(v3[4], 12, CLICK_N[gSong.opt[OPT_CLICK] % 3], 0, 0); mm_str(v3[5], 12, COUNT_N[gSong.opt[OPT_COUNT] % 3], 0, 0);
	int notes = gLvMode == LV_NOTES;
	if (notes) {   // CyDrums' PAD page: SCALE, KEY, OCTAVE, LEGATO
		RB[1] = "SCALE"; mm_str(v3[1], 12, SCALE_NAMES[gSong.opt[OPT_SCALE] % NSCALE], 0, 0);
		RB[3] = "LEGATO"; mm_str(v3[3], 12, gSong.opt[OPT_LEGATO] ? "ON" : "OFF", 0, 0);
	}
	for (int b = 0; b < 6; b++) { int x = 4 * PAD_W + 2, y = SL_Y + b * 24 + 1, w = BOTW - x - 2;
		if (notes && b == 2) {   // KEY | OCT, side by side
			static const char* KN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
			char ov[6]; int k = 0, oc = gSong.opt[OPT_OCT] - 5; if (oc > 0) ov[k++] = '+'; mm_itoa(oc, ov + k);
			for (int h = 0; h < 2; h++) { int hx = x + h * (w / 2); rect(hx, y, w / 2 - 1, 22, C_PANEL); frame(hx, y, w / 2 - 1, 22, C_LINE);
				text7C(hx + w / 4, y + 2, h ? "OCT" : "KEY", C_DIM); text7C(hx + w / 4, y + 12, h ? ov : KN[gSong.opt[OPT_KEY] % 12], C_TEXT); }
			continue;
		}
		if (notes && b == 3) {   // LEG | HOLD, side by side
			for (int h = 0; h < 2; h++) {
				int hx = x + h * (w / 2), on = h ? gNoteHold : gSong.opt[OPT_LEGATO];
				rect(hx, y, w / 2 - 1, 22, on ? mix(C_PANEL, h ? C_CYAN : C_AMBER, 0.35f) : C_PANEL);
				frame(hx, y, w / 2 - 1, 22, on ? (h ? C_CYAN : C_AMBER) : C_LINE);
				text7C(hx + w / 4, y + 2, h ? "HOLD" : "LEG", C_DIM);
				text7C(hx + w / 4, y + 12, on ? "ON" : "OFF", C_TEXT);
			}
			continue;
		}
		u32 fc = b == 1 && gFlashTap > 0 ? mix(C_PANEL, C_AMBER, gFlashTap) : (b == 3 && (notes ? gSong.opt[OPT_LEGATO] : gMutate)) || (b == 4 && gSong.opt[OPT_CLICK]) || (b == 5 && gSong.opt[OPT_COUNT]) ? mix(C_PANEL, C_AMBER, 0.3f) : C_PANEL;
		rect(x, y, w, 22, fc); frame(x, y, w, 22, C_LINE); text7C(x + 38, y + 2, RB[b], C_DIM); text7C(x + 38, y + 12, v3[b], C_TEXT); }
	const char* BB[4] = {"REC", "RPT", "TC", "STR"}; char vb[4][12];
	mm_str(vb[0], 12, gRec ? "ON" : "OFF", 0, 0); mm_str(vb[1], 12, gRpt ? "ON" : "OFF", 0, 0); mm_str(vb[2], 12, TC_NAMES[gSong.tc], 0, 0);
	{ int k = mm_itoa(gSong.tcStrength, vb[3]); vb[3][k++] = '%'; vb[3][k] = 0; }
	for (int b = 0; b < 4; b++) { int x = b * 80 + 1, on = (b == 0 && gRec) || (b == 1 && gRpt);
		u32 fc = on ? (b == 0 ? 0x3A1712 : mix(C_BTN, C_AMBER, 0.35f)) : C_BTN;
		rect(x, PB_Y, 78, SCRH - PB_Y - 1, fc); frame(x, PB_Y, 78, SCRH - PB_Y - 1, b == 0 && gRec ? 0xEF4444 : C_AMBER);
		char l[24]; mm_str(l, 24, BB[b], " ", vb[b]); text7C(x + 39, PB_Y + 11, l, C_TEXT); }
}

// ---------------------------------------------------------------- input
static void closeStep(void);
static void selectTrack(int t) { gTrk = (t + NTRK) % NTRK; gStepPg = 0; gValOvrT = 0; closeStep(); }
static float gScrollKeep;
static void openStep(int i) {
	Step* s = &gSong.pat[gSong.curPat].s[gTrk][i]; if (!s->on) { s->on = 1; if (!s->vel) s->vel = 100; if (!(s->ratchet & RATCH_CNT)) s->ratchet |= 1; }
	if (gEdit < 0) { gScrollKeep = gPage < NSTRIP ? gScrollT : 0; if (gPage >= NSTRIP) gPage = PG_TONE; gScroll = gScrollT = 0; }   // the strip opens on STEP
	gEdit = i; gSel = -1; stepToVals(); gChanged = 1;
}
static void closeStep(void) { if (gEdit < 0) return; gEdit = -1; gScroll = gScrollT = gScrollKeep; gSel = -1; }

static void buttonPress(int b) {
	Step* s = editStep(); if (!s) return;
	if (b == 0) {
		histBegin();
		s->vel = 100; s->nudge = 0; s->ratchet = 1; s->chance = 100; s->note = 0; s->slide = 0; s->gate = 0;
		mm_set(s->lock, 0, NL); engLockClear(gSong.curPat, gTrk, gEdit, -1);
		stepToVals(); toast("STEP CLEARED", 0);
	} else if (b == 1) {
		gClip = *s; gCopyOk = 1;
		for (int p = 0; p < NP; p++) { Lock* L = engLockFind(gSong.curPat, gTrk, gEdit, p); gClipLock[p] = L ? L->val : -1; }
		toast("STEP COPIED", 0);
	} else if (b == 2 && gCopyOk) {
		histBegin();
		*s = gClip;
		if (s->on == STEP_OFF) s->on = STEP_TRIG;   // preserve STEP_TRIG / STEP_LOCK / STEP_KILL
		engLockClear(gSong.curPat, gTrk, gEdit, -1);
		for (int p = 0; p < NP; p++) if (gClipLock[p] >= 0) engLockSet(gSong.curPat, gTrk, gEdit, p, (float)gClipLock[p] / 255.f);
		__sync_synchronize();
		stepToVals(); toast("STEP PASTED", 0);
	} else if (b == 3) closeStep();
	gChanged = 1;
}

static int gTouchPage, gScrollDrag;
// drag across the steps: they turn on with a velocity ramp that follows the finger (moving up = louder, down = softer)
static int gRamp, gRampDir, gVelDrag; static Step gRampWas[NSTEP];
static void rampTo(int x, int y) {
	Step* row = gSong.pat[gSong.curPat].s[gTrk]; int len = engTrackLen(gTrk);
	int s0 = gTouchIdx, base = (s0 / 16) * 16, cx = x < 0 ? 0 : x > 16 * STEP_W - 1 ? 16 * STEP_W - 1 : x, s1 = base + cx / STEP_W;
	if (s0 >= len) return;
	if (s1 >= len) s1 = len - 1;
	mm_cpy(row, gRampWas, sizeof(gRampWas));   // the steps as they were, then the ramp over them (dragging back undoes)
	float rise = (float)(gTouchY0 - y) / 70.f; rise = rise < -1 ? -1 : rise > 1 ? 1 : rise;
	float lo = 127.f - 100.f * (rise < 0 ? -rise : rise);
	float v0 = rise > 0.08f ? lo : rise < -0.08f ? 127.f : 100.f, v1 = rise > 0.08f ? 127.f : rise < -0.08f ? lo : 100.f;   // flat drag: paints at 100
	int n = s1 > s0 ? s1 - s0 : s0 - s1, d = s1 >= s0 ? 1 : -1;
	for (int k = 0; k <= n; k++) {
		Step* st = &row[s0 + k * d]; float f = n ? (float)k / (float)n : 1.f;
		st->on = 1; st->vel = (u8)(v0 + (v1 - v0) * f + 0.5f); if (!(st->ratchet & RATCH_CNT)) st->ratchet |= 1; if (!st->chance) st->chance = 100;
	}
	gRampDir = rise > 0.08f ? 1 : rise < -0.08f ? -1 : 0; gChanged = 1;
}
static void touchScroll(int x) {   // the bar: the window follows the finger
	int tw = BOTW * 8 / NCOL; float f = (float)(x - tw / 2) / (float)(BOTW - tw); f = f < 0 ? 0 : f > 1 ? 1 : f;
	gScrollT = gScroll = f * (float)(NCOL - 8); gScrollDrag = 1;
}
static void touchXY(int x, int y) {
	int x0 = 4, y0 = SL_Y + 2, w = BOTW - 8, h = XY_BTN_Y - y0 - 4;
	float fx = ((float)(x - x0) / (float)w) * 2.f - 1.f, fy = 1.f - ((float)(y - y0) / (float)h) * 2.f;
	gXYtx = fx < -1 ? -1 : fx > 1 ? 1 : fx; gXYty = fy < -1 ? -1 : fy > 1 ? 1 : fy;
}
static void touchDown(int x, int y) {
	gTouchX0 = x; gTouchY0 = y; gTouchLastY = y; gTouchT = 0; gTouchMoved = 0; gTouchKind = 0;
	if (y < STRIP_H) { gTouchKind = 1; gTouchIdx = x / 40; if (gRec || gRpt) { liveHit(gTouchIdx, 0.85f, -1, 0); gTouchKind = 15; } return; }
	if (y >= STEP_Y && y < STEP_Y + STEP_H && x >= 16 * STEP_W) { int np = (engTrackLen(gTrk) + 15) / 16; if (np > 1) { gStepPg = (gStepPg + 1) % np; gEdit = -1; } return; }
	int si = stepAt(x, y);
	if (si >= 0 && gPlaying && gEdit < 0 && pstep(gSong.p[gTrk][P_DIR], NDIR) == DIR_STUT && si < engTrackLen(gTrk)) { gTouchKind = 25; gTouchIdx = si; gStutStep[gTrk] = si; return; }   // STUT: it repeats while held
	if (si >= 0) { gTouchKind = 2; gTouchIdx = si; gRamp = 0; gVelDrag = 0; mm_cpy(gRampWas, gSong.pat[gSong.curPat].s[gTrk], sizeof(gRampWas)); return; }
	if (y >= SL_Y && gPage == PG_KITS && gEdit < 0) { int k = 0, i = kitsHit(x, y, &k); if (i >= 0) { gTouchKind = k; gTouchIdx = i; } return; }
	if (y >= SL_Y && gPage == PG_PADS && gEdit < 0) {
		int k = 0, i = padsHit(x, y, &k); gTouchKind = k; gTouchIdx = i;
		if (k == 12 && gLvMode == LV_NOTES) { gPadDown = i; noteHit(gTrk, padNote(i), 0, 0.8f); }
		else if (k == 12) { int par; float val = 0, vel = padLevel(i, &par, &val); gPadDown = i; liveHit(gTrk, vel, par, val); }
		return;
	}
	if (y >= SL_Y && gPage == PG_SONG && gEdit < 0) { int k = 0, i = songHit(x, y, &k); if (i >= 0) { gTouchKind = k; gTouchIdx = i; songTouch(k, i, 1, x); } return; }
	if (y >= SL_Y && gPage == PG_XY && gEdit < 0) {
		if (y >= XY_BTN_Y) { gTouchKind = 10; gTouchIdx = x >= 160; return; }
		gTouchKind = 11; gXYTouch = 1; touchXY(x, y); return;
	}
	if (y >= KN_Y) {
		if (stripPage()) {
			if (y >= SC_Y) { gTouchKind = 8; touchScroll(x); return; }
			int c = (int)(((float)x + gScroll * 40.f) / 40.f); if (c < 0) c = 0; if (c >= NCOL) c = NCOL - 1;
			int pg = stripPg(c / 8), i = c % 8, r = (y - KN_Y) / KN_H; if (r > 1) r = 1; if (pg == PG_MASTER) r = 0;
			if (pg == PG_MASTER && y >= KN_Y + 2 * KN_H - 1 - 31 && y < KN_Y + 2 * KN_H - 1 - 17) {   // MIX: the M / S buttons under a fader
				int xin = (int)((float)x + gScroll * 40.f) % 40; gTouchKind = 16; gTouchIdx = i * 2 + (xin >= 20); return;
			}
			if (pg == PG_STEP && r == 1) { gTouchKind = 4; gTouchIdx = i / 2; return; }
			Slot s = slotP(pg, r * 8 + i); if (!s.v) return;
			gTouchKind = 3; gTouchIdx = r * 8 + i; gTouchPage = pg; gSel = gTouchIdx; gSelPage = gTouchPage; return;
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
		if (s.kind == 2 && s.idx == 5) d *= 0.3f;   // NOTE: a semitone every few pixels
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
	if (gTouchKind == 11) touchXY(x, y);
	if (gTouchKind == 24) songTouch(24, 0, 1, x);
	if (gTouchKind == 25) { int si = stepAt(x, STEP_Y + 2); if (si >= 0 && si < engTrackLen(gTrk)) gStutStep[gTrk] = si; }   // slide along: that step
	if (gTouchKind == 12 && gLvMode == LV_NOTES && x < 4 * PAD_W && y >= SL_Y && y < PB_Y) {   // slide the finger to another pad: the next note (LEGATO: glides there)
		int k = 0, i = padsHit(x, y, &k); if (k == 12 && i != gPadDown) { gPadDown = i; noteHit(gTrk, padNote(i), gSong.opt[OPT_LEGATO] != 0, 0.8f); }
	}
	if (gTouchKind == 13 && gTouchIdx == 2 && !gTouchMoved && gTouchT >= 0.5f) { applyTC(); gTouchKind = 0; }   // hold TC: apply it to the pattern
	if (gTouchKind == 3 && !gTouchMoved && gTouchT >= 0.5f) {   // hold a locked knob: unlock it
		Slot s = slotP(gTouchPage, gTouchIdx); if (s.kind == 9 && s.locked) { engLockClear(gSong.curPat, gTrk, gEdit, s.idx); toast("UNLOCKED ", s.name); gChanged = 1; gTouchKind = 0; } }
	if (gTouchKind == 2 && gEdit < 0 && !gRamp && !gVelDrag && (dy > 6 || dy < -6) && dy * dy > 4 * dx * dx && gTouchIdx < engTrackLen(gTrk)) gVelDrag = 1;   // straight up / down: this step's velocity
	if (gTouchKind == 2 && gVelDrag) {
		Step* st = &gSong.pat[gSong.curPat].s[gTrk][gTouchIdx]; const Step* was = &gRampWas[gTouchIdx];
		int v0 = was->on ? was->vel : 100, v = v0 + (gTouchY0 - y) * 3 / 2; v = v < 1 ? 1 : v > 127 ? 127 : v;
		if (!st->on) { st->on = 1; if (!(st->ratchet & RATCH_CNT)) st->ratchet |= 1; if (!st->chance) st->chance = 100; }
		if (st->vel != v) { st->vel = (u8)v; gChanged = 1; char n[8]; mm_itoa(v, n); toast("VELOCITY ", n); }
	}
	if (gTouchKind == 2 && gEdit < 0 && !gVelDrag && (gRamp || (dx > 13 || dx < -13))) { gRamp = 1; rampTo(x, y); }
	if (gTouchKind == 2 && !gRamp && !gTouchMoved && gTouchT >= 0.35f && gEdit != gTouchIdx && gTouchIdx < engTrackLen(gTrk)) { openStep(gTouchIdx); gTouchKind = 0; }
	if (gTouchKind == 1 && !gTouchMoved && gTouchT >= 0.45f) { togglePatMute(gTouchIdx); gTouchKind = 0; }
	if (gTouchKind == 16 && !(gTouchIdx & 1) && !gTouchMoved && gTouchT >= 0.4f) { toggleGlobMute(gTouchIdx / 2); gTouchKind = 0; }
}
static void touchUp(void) {
	if (gTouchKind == 1) { selectTrack(gTouchIdx); engAudition(gTrk, 0.9f); }
	else if (gTouchKind == 2 && gVelDrag) gVelDrag = 0;
	else if (gTouchKind == 2 && gRamp) { toast(gRampDir > 0 ? "VELOCITY RAMP UP" : gRampDir < 0 ? "VELOCITY RAMP DOWN" : "STEPS PAINTED", 0); gRamp = 0; }
	else if (gTouchKind == 2) {
		int i = gTouchIdx;
		if (i < engTrackLen(gTrk)) {
			if (gEdit >= 0) { if (i == gEdit) closeStep(); else openStep(i); }
			else { Step* s = &gSong.pat[gSong.curPat].s[gTrk][i]; s->on = s->on ? STEP_OFF : STEP_TRIG; if (s->on) { if (!s->vel) s->vel = 100; if (!(s->ratchet & RATCH_CNT)) s->ratchet |= 1; if (!gPlaying) engAudition(gTrk, (float)s->vel / 127.f); } gChanged = 1; }
		}
	}
	else if (gTouchKind == 8) { gScrollDrag = 0; gScrollT = (float)(int)(gScroll + 0.5f); }   // settles on a whole column
	else if (gTouchKind == 5) kitLoad(gTouchIdx);
	else if (gTouchKind == 6) beatLoad(gTouchIdx);
	else if (gTouchKind == 7) histUndo(gTouchIdx);
	else if (gTouchKind == 10) { gSong.xyTarget[gTouchIdx] = (u8)((gSong.xyTarget[gTouchIdx] + 1) % NXYT); gChanged = 1; }
	else if (gTouchKind == 11) gXYTouch = 0;   // springs back
	else if (gTouchKind == 12) { liveRelease(gTrk); if (gLvMode == LV_NOTES && !gNoteHold) engNoteOff(gTrk); gPadDown = -1; }
	else if (gTouchKind == 15) { liveRelease(gTouchIdx); selectTrack(gTouchIdx); }
	else if (gTouchKind == 17) riffGen();
	else if (gTouchKind == 18) {
		int nkp = (NKIT + 21) / 21, nbp = (NBEAT + 19) / 20;
		if (gTouchIdx < 2) gKitPg = (gKitPg + (gTouchIdx ? 1 : nkp - 1)) % nkp;
		else gBeatPg = (gBeatPg + (gTouchIdx == 3 ? 1 : nbp - 1)) % nbp;
	}
	else if (gTouchKind == 25) { for (int t = 0; t < NTRK; t++) gStutStep[t] = -1; }
	else if ((gTouchKind >= 20 && gTouchKind <= 24) || gTouchKind == 26 || gTouchKind == 27) songTouch(gTouchKind, gTouchIdx, 0, gTouchX0);
	else if (gTouchKind == 16) {   // MIX: MUTE (tap=pattern, hold=global) / SOLO
		int t = gTouchIdx / 2;
		if (gTouchIdx & 1) { gSolo ^= (u8)(1 << t); toast(gSong.name[t], (gSolo >> t) & 1 ? " SOLO" : " SOLO OFF"); }
		else togglePatMute(t);
	}
	else if (gTouchKind == 13) {
		if (gTouchIdx == 0) { gRec ^= 1; toast(gRec ? "REC: HITS GO INTO THE PATTERN" : "REC OFF", 0); }
		if (gTouchIdx == 1) { gRpt ^= 1; toast(gRpt ? "NOTE REPEAT: HOLD A PAD" : "NOTE REPEAT OFF", 0); }
		if (gTouchIdx == 2 && gTouchT < 0.5f) { gSong.tc = (u8)((gSong.tc + 1) % NTC); gChanged = 1; }
		if (gTouchIdx == 3) { static const u8 ST[6] = {50, 60, 70, 80, 90, 100}; int k = 0; while (k < 6 && ST[k] <= gSong.tcStrength) k++; gSong.tcStrength = ST[k % 6]; gChanged = 1; }
	}
	else if (gTouchKind == 14) {
		if (gTouchIdx == 0) gLvMode = (gLvMode + 1) % 5;
		if (gLvMode == LV_NOTES && gTouchIdx >= 1 && gTouchIdx <= 3) {   // NOTES: SCALE, KEY | OCT, LEGATO
			u8* o = gSong.opt;
			if (gTouchIdx == 1) { o[OPT_SCALE] = (u8)((o[OPT_SCALE] + 1) % NSCALE); toast("SCALE: ", SCALE_NAMES[o[OPT_SCALE]]); }
			if (gTouchIdx == 2 && gTouchX0 < 4 * PAD_W + (BOTW - 4 * PAD_W) / 2) o[OPT_KEY] = (u8)((o[OPT_KEY] + 1) % 12);
			else if (gTouchIdx == 2) o[OPT_OCT] = (u8)(o[OPT_OCT] >= 7 ? 3 : o[OPT_OCT] + 1);   // -2 .. +2 octaves
			if (gTouchIdx == 3 && gTouchX0 < 4 * PAD_W + (BOTW - 4 * PAD_W) / 2) {
				o[OPT_LEGATO] ^= 1;
				toast(o[OPT_LEGATO] ? "LEGATO: SLIDE ACROSS THE PADS TO GLIDE" : "LEGATO OFF", 0);
			} else if (gTouchIdx == 3) {
				gNoteHold ^= 1;
				if (!gNoteHold) engNoteOff(gTrk);
				toast(gNoteHold ? "HOLD: NOTES LATCH UNTIL RELEASED" : "HOLD OFF", 0);
			}
			gChanged = 1; gTouchIdx = -1;
		}
		if (gTouchIdx == 1) { if (!gTapAvail) toast("TAP: ON THE 3DS / 2DS", 0); else { gTapSrc = (gTapSrc + 1) % 3; toast("TAP: ", gTapSrc == 1 ? "HIT THE CONSOLE" : gTapSrc == 2 ? "TAP THE MIC (HEADPHONES HELP)" : "OFF"); } }
		if (gTouchIdx == 2) { gTapSens += 0.25f; if (gTapSens > 1.01f) gTapSens = 0.25f; }
		if (gTouchIdx == 3) { if (!gTapAvail) toast("SHAKE: ON THE 3DS / 2DS", 0); else { gMutate ^= 1; toast(gMutate ? "SHAKE THE CONSOLE TO MUTATE THE TRACK" : "SHAKE TO MUTATE OFF", 0); } }
		if (gTouchIdx == 4) { gSong.opt[OPT_CLICK] = (u8)((gSong.opt[OPT_CLICK] + 1) % 3); gChanged = 1; toast("CLICK: ", gSong.opt[OPT_CLICK] == 1 ? "WHILE RECORDING" : gSong.opt[OPT_CLICK] == 2 ? "ALWAYS" : "OFF"); }
		if (gTouchIdx == 5) { gSong.opt[OPT_COUNT] = (u8)((gSong.opt[OPT_COUNT] + 1) % 3); gChanged = 1; toast("COUNT-IN: ", gSong.opt[OPT_COUNT] ? "REC + PLAY COUNTS IN FIRST" : "OFF"); }
	}
	else if (gTouchKind == 4) buttonPress(gTouchIdx);
	gTouchKind = 0;
}

static void transport(void) {   // PLAY / STOP; with REC on, PLAY counts in first (COUNT)
	if (gPlaying || gPaused || engCountBeat()) { engTransport(0); return; }   // X: stop (and from a pause: back to the top)
	if (gRec && gSong.opt[OPT_COUNT]) engCountIn(gSong.opt[OPT_COUNT]); else engTransport(1);
}
void uiInit(void) { gTrk = 0; gPage = 0; gEdit = -1; gSel = -1; knobTable(); markTake(); gMarkFlash = 0; cockInit(); }


// ---------------------------------------------------------------- START menu: sessions
// START opens it (and it's there when Molasses starts). CONTINUE, NEW, SAVE, SAVE AS, LOAD, RENAME, DELETE, QUIT.
// Sessions are whole songs (patterns, kits, effects, song) in 16 slots; the working song still saves itself as you go.
__attribute__((weak)) int platSessRead(int slot, void* buf, int max) { (void)slot; (void)buf; (void)max; return 0; }
__attribute__((weak)) int platSessWrite(int slot, const void* buf, int len) { (void)slot; (void)buf; (void)len; return 0; }
__attribute__((weak)) int platSessTitle(int slot, char* t) { (void)slot; t[0] = 0; return 0; }
__attribute__((weak)) int platSessDelete(int slot) { (void)slot; return 0; }
__attribute__((weak)) int platTextInput(const char* hint, char* buf, int max) { (void)hint; (void)buf; (void)max; return 0; }
__attribute__((weak)) int platWavList(int idx, char* name32) { (void)idx; name32[0] = 0; return 0; }
__attribute__((weak)) int platWavRead(int idx, void* buf, int max) { (void)idx; (void)buf; (void)max; return 0; }
__attribute__((weak)) int platExportOpen(const char* name) { (void)name; return 0; }
__attribute__((weak)) int platExportWrite(const void* buf, int len) { (void)buf; (void)len; return 0; }
__attribute__((weak)) int platExportClose(void) { return 0; }
__attribute__((weak)) int platLibList(int kind, int idx, char* name32, int* tagOut) {
	(void)kind; (void)idx;
	if (name32) name32[0] = 0;
	if (tagOut) *tagOut = 0;
	return 0;
}
__attribute__((weak)) int platLibRead(int kind, int idx, void* buf, int max) { (void)kind; (void)idx; (void)buf; (void)max; return 0; }
__attribute__((weak)) int platLibWrite(int kind, const char* filename, const void* buf, int len) { (void)kind; (void)filename; (void)buf; (void)len; return 0; }
__attribute__((weak)) int platLibDelete(int kind, int idx) { (void)kind; (void)idx; return 0; }
int gCanQuit, gQuit;
enum { MN_OFF, MN_MAIN, MN_LOAD, MN_SAVE, MN_DEL, MN_EXP, MN_WAV, MN_LIB, MN_LIBTAG };
static int gMenuSel, gMenuConfirm = -1, gMenuTop;
static int gWavSlot, gWavN;
static char gWavNames[64][32];
static u8 gWavBuf[262144];   // 256 KB scratch for loading SD .wav wavetables & SD library items
static int gLibKind, gLibTagFilter = -1, gLibRawN, gLibViewN, gLibDelConfirm = -1;
static char gLibNames[64][20];
static int gLibTags[64], gLibMap[64];
static char gSessT[NSESS + 1][16]; static int gSessHas[NSESS + 1];
static const char* MENU_N[8] = {"CONTINUE", "NEW SESSION", "SAVE", "SAVE AS", "LOAD", "RENAME", "DELETE", "QUIT"};
static const char* EXP_N[8] = {"EXPORT MIX (2 BARS)", "EXPORT MIX (4 BARS)", "EXPORT TRACK STEM (2B)", "RESAMPLE > USER 1", "SD .WAV > USER 1", "SD .WAV > USER 2", "SD .WAV > USER 3", "SD .WAV > USER 4"};
#define MN_N (gCanQuit ? 8 : 7)
static void wavScan(void) {
	gWavN = 0;
	while (gWavN < 64 && platWavList(gWavN, gWavNames[gWavN])) { gWavNames[gWavN][31] = 0; gWavN++; }
}
#define LIST_LIB 7
static int libDefaultTag(int t) {
	static const u8 DT[NTRK] = {PTAG_KICK, PTAG_SNARE, PTAG_CLAP, PTAG_HAT, PTAG_HAT, PTAG_BASS, PTAG_PERC, PTAG_SYNTH};
	return DT[t % NTRK];
}
static void libRebuildView(void) {
	gLibViewN = 0;
	for (int i = 0; i < gLibRawN; i++) {
		if (gLibKind == LIB_PATCH && gLibTagFilter >= 0 && gLibTags[i] != gLibTagFilter) continue;
		gLibMap[gLibViewN++] = i;
	}
	if (gMenuSel >= gLibViewN) gMenuSel = gLibViewN > 0 ? gLibViewN - 1 : 0;
	if (gMenuSel < 0) gMenuSel = 0;
	if (gMenuTop > gMenuSel) gMenuTop = gMenuSel;
	if (gMenuSel >= gMenuTop + LIST_LIB) gMenuTop = gMenuSel - LIST_LIB + 1;
	if (gMenuTop < 0) gMenuTop = 0;
	gLibDelConfirm = -1;
}
static void libScan(void) {
	gLibRawN = 0;
	while (gLibRawN < 64) {
		char nm[32]; int tg = 0;
		if (!platLibList(gLibKind, gLibRawN, nm, &tg)) break;
		nm[19] = 0;
		mm_str(gLibNames[gLibRawN], 20, nm, 0, 0);
		gLibTags[gLibRawN] = tg >= 0 && tg < NPTAG ? tg : 0;
		gLibRawN++;
	}
	libRebuildView();
}
static void libSanitize(const char* src, char* out, int max) {
	int k = 0;
	for (int i = 0; src[i] && k < max - 1; i++) {
		char c = src[i];
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') out[k++] = c;
		else if (c >= 'a' && c <= 'z') out[k++] = (char)(c - 32);
		else if (c == ' ') out[k++] = '_';
	}
	if (!k) { out[k++] = 'I'; out[k++] = 'T'; out[k++] = 'E'; out[k++] = 'M'; }
	out[k] = 0;
}
static void libSaveItem(int tag) {
	char nm[16];
	nm[0] = 0;
	if (gLibKind == LIB_PATCH) {
		mm_str(nm, 16, gSong.name[gTrk][0] ? gSong.name[gTrk] : PTAG_NAMES[tag % NPTAG], 0, 0);
	} else if (gLibKind == LIB_KIT) {
		mm_str(nm, 16, gSong.title[0] ? gSong.title : "MY KIT", 0, 0);
	} else if (gLibKind == LIB_PAT) {
		char pn[4] = {'P', (char)('1' + gSong.curPat), 0};
		mm_str(nm, 16, gSong.title[0] ? gSong.title : "PAT ", pn, 0);
	} else {
		mm_str(nm, 16, "EFX CHAIN", 0, 0);
	}
	static const char* const HINTS[NLIB] = {"PATCH NAME", "KIT NAME", "PATTERN NAME", "EFX CHAIN NAME"};
	if (!platTextInput(HINTS[gLibKind], nm, 15)) { gMenu = MN_LIB; return; }
	for (int i = 0; nm[i]; i++) if (nm[i] >= 'a' && nm[i] <= 'z') nm[i] = (char)(nm[i] - 32);
	if (!nm[0]) mm_str(nm, 16, LIB_NAMES[gLibKind], 0, 0);
	char fn[24];
	libSanitize(nm, fn, 20);
	int idx = gLibKind == LIB_PATCH ? gTrk : gLibKind == LIB_PAT ? gSong.curPat : 0;
	int n = engLibPack(gLibKind, idx, nm, tag, gWavBuf, (int)sizeof(gWavBuf));
	if (n > 0 && platLibWrite(gLibKind, fn, gWavBuf, n)) {
		if (gLibKind == LIB_PATCH && gLibTagFilter >= 0 && gLibTagFilter != tag) gLibTagFilter = tag;
		gMenu = MN_LIB;
		libScan();
		toast("SAVED: ", nm);
	} else {
		gMenu = MN_LIB;
		toast("COULDN'T SAVE (SD CARD?)", 0);
	}
}
static void libLoadItem(int viewIdx) {
	if (viewIdx < 0 || viewIdx >= gLibViewN) { toast("NO FILE SELECTED", 0); return; }
	int raw = gLibMap[viewIdx];
	int n = platLibRead(gLibKind, raw, gWavBuf, (int)sizeof(gWavBuf));
	int idx = gLibKind == LIB_PATCH ? gTrk : gLibKind == LIB_PAT ? gSong.curPat : 0;
	histBegin();
	if (n > 0 && engLibApply(gLibKind, idx, gWavBuf, n)) {
		gChanged = 1;
		if (gLibKind == LIB_PATCH) engAudition(gTrk, 0.9f);
		if (gLibKind == LIB_KIT) gKitSel = -1;
		if (gLibKind == LIB_PAT) { gEdit = -1; gStepPg = 0; }
		toast("LOADED: ", gLibNames[raw]);
		gMenu = MN_OFF;
	} else {
		toast("COULDN'T LOAD FILE", 0);
	}
}
static void libDeleteItem(int viewIdx) {
	if (viewIdx < 0 || viewIdx >= gLibViewN) return;
	if (gLibDelConfirm != viewIdx) {
		gLibDelConfirm = viewIdx;
		toast("TAP DEL AGAIN TO DELETE", 0);
		return;
	}
	int raw = gLibMap[viewIdx];
	if (platLibDelete(gLibKind, raw)) {
		libScan();
		toast("DELETED", 0);
	} else {
		toast("COULDN'T DELETE", 0);
	}
}
static int expWriteCb(const void* buf, int len, void* ctx) { (void)ctx; return platExportWrite(buf, len); }
static void expMakeName(char* out, int max, const char* suf) {
	int k = 0;
	const char* src = gSong.title[0] ? gSong.title : "BUTTER";
	for (int i = 0; src[i] && k < 10; i++) {
		char c = src[i];
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') out[k++] = c;
		else if (c >= 'a' && c <= 'z') out[k++] = (char)(c - 32);
		else if (c == ' ') out[k++] = '_';
	}
	if (!k) { out[k++] = 'B'; out[k++] = 'T'; out[k++] = 'R'; }
	out[k] = 0;
	mm_str(out + k, max - k, suf, ".WAV", 0);
}
static void doWavExport(int bars, int soloTrk) {
	char fn[32], suf[8];
	if (soloTrk >= 0) { suf[0] = '_'; suf[1] = 'T'; suf[2] = (char)('1' + soloTrk); suf[3] = 0; }
	else { suf[0] = '_'; suf[1] = (char)('0' + bars); suf[2] = 'B'; suf[3] = 0; }
	expMakeName(fn, 32, suf);
	if (!platExportOpen(fn)) { toast("EXPORT: SD CARD NOT AVAILABLE", 0); return; }
	int ok = engExportWav(bars, soloTrk, expWriteCb, 0);
	ok &= platExportClose();
	if (ok) { toast("EXPORTED: ", fn); gMenu = MN_OFF; }
	else toast("WAV EXPORT FAILED", 0);
}
static void doResampleUser(int slot) {
	if (engResampleUserTable(slot)) {
		gSong.p[gTrk][P_TABLE] = (float)(NTAB9 + slot) / (float)(NTAB - 1);
		char n[4] = {(char)('1' + slot), 0};
		toast("RESAMPLED > USER ", n);
		gChanged = 1;
	} else toast("RESAMPLE: PLAY AUDIO FIRST", 0);
}
static void sessScan(void) { for (int k = 1; k <= NSESS; k++) { gSessT[k][0] = 0; gSessHas[k] = platSessTitle(k, gSessT[k]); gSessT[k][15] = 0; } }
static void sessName(int k, char* o) {   // "03 NAME" / "03 UNTITLED" / "03 ---"
	char n[4] = {(char)('0' + k / 10), (char)('0' + k % 10), ' ', 0};
	mm_str(o, 24, n, gSessHas[k] ? (gSessT[k][0] ? gSessT[k] : "UNTITLED") : "- EMPTY -", 0);
}
static void sessSave(int k) {
	gSong.slot = (u8)k;
	if (platSessWrite(k, &gSong, (int)sizeof(Song))) { char n[24]; sessName(k, n); sessScan(); sessName(k, n); toast("SAVED: ", n); gMenu = MN_OFF; gChanged = 1; }
	else toast("COULDN'T SAVE (IS THE SD CARD IN?)", 0);
}
static void sessLoad(int k) {
	static Song tmp; mm_set(&tmp, 0, sizeof(tmp));
	int n = platSessRead(k, &tmp, (int)sizeof(Song));
	if (!engSongValid(&tmp, n)) { toast("THAT SLOT IS EMPTY", 0); return; }
	engTransport(0); histBegin();
	mm_set(&gSong, 0, sizeof(gSong)); mm_cpy(&gSong, &tmp, (u32)n);
	engSongFix(); engClipInit(); gSong.slot = (u8)k;
	gEdit = -1; gStepPg = 0; gKitSel = -1; markTake(); gMarkFlash = 0;
	char nm[24]; sessName(k, nm); toast("LOADED: ", nm); gMenu = MN_OFF; gChanged = 1;
}
static void sessNew(void) {
	engTransport(0); histBegin(); engSongDefault(&gSong);
	// a clean INIT session: the default kit and mixer, every pattern empty (no steps, locks, notes), no song chain, untitled
	for (int p = 0; p < NPAT; p++) {
		for (int t = 0; t < NTRK; t++) for (int i = 0; i < NSTEP; i++) {
			Step* st = &gSong.pat[p].s[t][i]; mm_set(st, 0, sizeof(Step)); st->vel = 100; st->ratchet = 1; st->chance = 100;
		}
		gSong.nlocks[p] = 0; gSong.patMute[p] = 0;
	}
	gSong.chainN = 0; gSong.songOn = 0; gSong.mute = 0; gSong.curPat = 0; gSong.title[0] = 0; gSong.slot = 0;
	engSongFix(); engClipInit();
	gEdit = -1; gStepPg = 0; gKitSel = 0; markTake(); gMarkFlash = 0; toast("NEW SESSION: BLANK (FUNC: UNDO)", 0); gMenu = MN_OFF; gChanged = 1;
}
static void sessDemo(void) {
	engTransport(0); histBegin(); engSongDemo(&gSong); engSongFix(); engClipInit();
	gEdit = -1; gStepPg = 0; gKitSel = -1; markTake(); gMarkFlash = 0; toast("DEMO: DUB BUTTER (X TO PLAY)", 0); gMenu = MN_OFF; gChanged = 1;
}
static void sessRename(void) {
	char b[16]; mm_str(b, 16, gSong.title, 0, 0);
	if (platTextInput("SESSION NAME", b, 15)) { for (int i = 0; b[i]; i++) if (b[i] >= 'a' && b[i] <= 'z') b[i] -= 32; mm_str(gSong.title, 16, b, 0, 0); gChanged = 1; toast("NAME: ", gSong.title[0] ? gSong.title : "UNTITLED"); }
	else toast("RENAME: NO KEYBOARD HERE", 0);
}
void uiMenu(void);
#define LIST_N 8   // slots shown at a time (the list scrolls)
static void menuOpen(int m) {
	gMenu = m;
	gValOvrT = 0;
	gMenuSel = (m == MN_MAIN || m == MN_EXP || m == MN_WAV || m == MN_LIB) ? 0 : m == MN_LIBTAG ? (gLibTagFilter >= 0 ? gLibTagFilter : libDefaultTag(gTrk)) : (gSong.slot ? gSong.slot - 1 : 0);
	gMenuConfirm = -1;
	gLibDelConfirm = -1;
	gMenuTop = gMenuSel < LIST_N ? 0 : gMenuSel - LIST_N + 1;
	if (m == MN_LOAD || m == MN_SAVE || m == MN_DEL) sessScan();
	if (m == MN_WAV) wavScan();
	if (m == MN_LIB) libScan();
}
static void openWavPicker(int slot) { gWavSlot = slot & 3; menuOpen(MN_WAV); }
static void menuPick(int i) {   // a choice on the main menu, export menu, wav picker, or a session slot
	if (gMenu == MN_MAIN) {
		switch (i) {
		case 0: gMenu = MN_OFF; break;
		case 1: if (gMenuConfirm == 1) { sessNew(); } else { gMenuConfirm = 1; toast("NEW: TAP AGAIN TO START OVER", 0); } return;
		case 2: if (gSong.slot) sessSave(gSong.slot); else menuOpen(MN_SAVE); return;
		case 3: menuOpen(MN_SAVE); return;
		case 4: menuOpen(MN_LOAD); return;
		case 5: sessRename(); return;
		case 6: menuOpen(MN_DEL); return;
		case 7: if (gCanQuit) { if (gMenuConfirm == 7) gQuit = 1; else { gMenuConfirm = 7; toast("QUIT: TAP AGAIN (THE SONG IS SAVED)", 0); } } return;
		}
		return;
	}
	if (gMenu == MN_EXP) {
		switch (i) {
		case 0: doWavExport(2, -1); return;
		case 1: doWavExport(4, -1); return;
		case 2: doWavExport(2, gTrk); return;
		case 3: doResampleUser(0); gMenu = MN_OFF; return;
		case 4: case 5: case 6: case 7: openWavPicker(i - 4); return;
		}
		return;
	}
	if (gMenu == MN_WAV) {
		if (i < 0 || i >= gWavN) { toast("PUT .WAV IN /3DS/BUTTER/WAVETABLES", 0); return; }
		int n = platWavRead(i, gWavBuf, (int)sizeof(gWavBuf));
		if (n > 0 && engUserTableFromWav(gWavSlot, gWavBuf, n)) {
			gSong.p[gTrk][P_TABLE] = (float)(NTAB9 + gWavSlot) / (float)(NTAB - 1);
			char tag[12] = {'U', 'S', 'E', 'R', ' ', (char)('1' + gWavSlot), ':', ' ', 0};
			toast(tag, gWavNames[i]);
			gChanged = 1; gMenu = MN_OFF;
		} else toast("COULDN'T LOAD WAV (PCM/FLOAT)", 0);
		return;
	}
	if (gMenu == MN_LIB) {
		libLoadItem(i);
		return;
	}
	if (gMenu == MN_LIBTAG) {
		if (i >= 0 && i < NPTAG) libSaveItem(i);
		return;
	}
	int k = i + 1;
	if (gMenu == MN_LOAD) { if (gSessHas[k]) sessLoad(k); else toast("THAT SLOT IS EMPTY", 0); return; }
	if (gMenu == MN_SAVE) { if (gSessHas[k] && gMenuConfirm != i && k != gSong.slot) { gMenuConfirm = i; toast("TAP AGAIN TO SAVE OVER IT", 0); return; } sessSave(k); return; }
	if (gMenu == MN_DEL) { if (!gSessHas[k]) return; if (gMenuConfirm != i) { gMenuConfirm = i; toast("TAP AGAIN TO DELETE IT", 0); return; }
		platSessDelete(k); if (gSong.slot == k) gSong.slot = 0; sessScan(); gMenuConfirm = -1; toast("DELETED", 0); }
}
#define MB_X 8
#define MB_W 262
#define MB_Y 34
#define MB_H 22
// the right side: UP, OK, DOWN (hold an arrow and it repeats)
#define RC_X 276
#define RC_W 42
#define RU_Y 24
#define RU_H 76
#define RO_Y (RU_Y + RU_H + 4)
#define RO_H 36
#define RD_Y (RO_Y + RO_H + 4)
#define RD_H 76
static int menuHit(int x, int y) {
	if (x >= RC_X) { if (y >= RU_Y && y < RU_Y + RU_H) return -3; if (y >= RO_Y && y < RO_Y + RO_H) return -5; if (y >= RD_Y && y < RD_Y + RD_H) return -4; return -1; }
	if (gMenu == MN_MAIN || gMenu == MN_EXP) {
		if (x < MB_X || x >= MB_X + MB_W || y < MB_Y) return -1;
		int i = (y - MB_Y) / (MB_H + 2);
		int lim = gMenu == MN_MAIN ? MN_N : 8;
		return i < lim ? i : -1;
	}
	if (gMenu == MN_LIB) {
		if (y >= 4 && y < 22 && x >= MB_X && x < MB_X + MB_W) {
			int k = (x - MB_X) / 66;
			if (k >= 0 && k < NLIB) return -10 - k;
		}
		if (gLibKind == LIB_PATCH && y >= 24 && y < 42 && x >= MB_X && x < MB_X + MB_W) {
			int j = (x - MB_X) / 29;
			if (j >= 0 && j <= NPTAG) return -20 - j;
		}
		if (y >= 212 && y < 236 && x >= MB_X && x < MB_X + MB_W) {
			if (x < MB_X + 66) return -2;
			if (x < MB_X + 192) return -6;
			return -7;
		}
		if (y >= 44 && y < 44 + LIST_LIB * 23 && x >= MB_X && x < MB_X + MB_W) {
			int i = gMenuTop + (y - 44) / 23;
			return i < gLibViewN ? i : -1;
		}
		return -1;
	}
	if (gMenu == MN_LIBTAG) {
		if (y >= 212 && x < 110) return -2;
		if (y >= 32 && y < 32 + 4 * 42 && x >= MB_X && x < MB_X + MB_W) {
			int col = (x - MB_X) / 132;
			int row = (y - 32) / 42;
			if (col >= 0 && col < 2 && row >= 0 && row < 4) return row * 2 + col;
		}
		return -1;
	}
	if (y >= SCRH - 24 && x < 100) return -2;   // BACK
	if (gMenu == MN_LOAD && y >= SCRH - 24 && x >= MB_X + 102 && x < MB_X + MB_W) return -8;   // DEMO SESSION
	if (y < 24 || y >= 24 + LIST_N * 23 || x >= MB_X + MB_W) return -1;
	int i = gMenuTop + (y - 24) / 23;
	int lim = gMenu == MN_WAV ? gWavN : NSESS;
	return i < lim ? i : -1;
}
static void menuMove(int dir) {   // up / down: the selection, the list following it
	int n = gMenu == MN_MAIN ? MN_N : gMenu == MN_EXP ? 8 : gMenu == MN_WAV ? (gWavN > 0 ? gWavN : 1) : gMenu == MN_LIB ? (gLibViewN > 0 ? gLibViewN : 1) : gMenu == MN_LIBTAG ? NPTAG : NSESS;
	gMenuSel = (gMenuSel + dir + n) % n; gMenuConfirm = -1; gLibDelConfirm = -1;
	if (gMenu == MN_LIB) {
		if (gMenuSel < gMenuTop) gMenuTop = gMenuSel;
		if (gMenuSel >= gMenuTop + LIST_LIB) gMenuTop = gMenuSel - LIST_LIB + 1;
	} else if (gMenu != MN_MAIN && gMenu != MN_EXP && gMenu != MN_LIBTAG) {
		if (gMenuSel < gMenuTop) gMenuTop = gMenuSel;
		if (gMenuSel >= gMenuTop + LIST_N) gMenuTop = gMenuSel - LIST_N + 1;
	}
}
void uiMenu(void) { menuOpen(MN_MAIN); }   // the platform opens it when Molasses starts
static int menuInput(const UiIn* in) {   // the menu takes all input while it's open
	u32 d = in->down;
	static int down = 0, hit = -1; static float held;
	if (in->touch && !down) { down = 1; held = 0; hit = menuHit(in->tx, in->ty);
		if (hit >= 0) {
			if (gMenuSel != hit) gLibDelConfirm = -1;
			gMenuSel = hit;
		}
		if (hit == -3 || hit == -4) menuMove(hit == -3 ? -1 : 1); }
	else if (in->touch && down && (hit == -3 || hit == -4)) {   // holding an arrow: it repeats
		float was = held; held += in->dt;
		if (held > 0.4f && (int)((held - 0.4f) / 0.09f) != (int)((was - 0.4f) / 0.09f)) menuMove(hit == -3 ? -1 : 1);
	}
	if (!in->touch && down) { down = 0;
		if (hit == -2) {
			if (gMenu == MN_WAV) menuOpen(MN_EXP);
			else if (gMenu == MN_LIBTAG) menuOpen(MN_LIB);
			else if (gMenu == MN_LIB) gMenu = MN_OFF;
			else menuOpen(MN_MAIN);
		}
		else if (hit == -5) menuPick(gMenuSel);
		else if (hit == -6 && gMenu == MN_LIB) {
			if (gLibKind == LIB_PATCH) menuOpen(MN_LIBTAG);
			else libSaveItem(0);
		}
		else if (hit == -7 && gMenu == MN_LIB) libDeleteItem(gMenuSel);
		else if (hit == -8 && gMenu == MN_LOAD) sessDemo();
		else if (hit <= -10 && hit > -10 - NLIB && gMenu == MN_LIB) {
			gLibKind = -10 - hit;
			gMenuSel = 0; gMenuTop = 0;
			libScan();
		}
		else if (hit <= -20 && hit >= -20 - NPTAG && gMenu == MN_LIB) {
			int j = -20 - hit;
			gLibTagFilter = j == 0 ? -1 : j - 1;
			gMenuSel = 0; gMenuTop = 0;
			libRebuildView();
		}
		else if (hit >= 0 && hit == menuHit(in->tx, in->ty)) menuPick(hit);
		hit = -1; }
	if (gMenu == MN_LIB) {
		if (d & K_L) { gLibKind = (gLibKind + NLIB - 1) % NLIB; gMenuSel = 0; gMenuTop = 0; libScan(); }
		if (d & K_R) { gLibKind = (gLibKind + 1) % NLIB; gMenuSel = 0; gMenuTop = 0; libScan(); }
		if (d & K_X) {
			if (gLibKind == LIB_PATCH) menuOpen(MN_LIBTAG);
			else libSaveItem(0);
		}
		if (gLibKind == LIB_PATCH && (d & (K_DLEFT | K_DRIGHT))) {
			int cur = gLibTagFilter + 1;
			cur = (cur + ((d & K_DRIGHT) ? 1 : NPTAG)) % (NPTAG + 1);
			gLibTagFilter = cur - 1;
			gMenuSel = 0; gMenuTop = 0;
			libRebuildView();
		}
	}
	if (gMenu == MN_LOAD && (d & K_X)) sessDemo();
	if (d & K_DDOWN) menuMove(1);
	if (d & K_DUP) menuMove(-1);
	if (gMenu != MN_MAIN && gMenu != MN_LIB && gMenu != MN_LIBTAG && (d & (K_DLEFT | K_DRIGHT))) menuMove(d & K_DLEFT ? -LIST_N : LIST_N);
	if (gMenu == MN_LIBTAG && (d & (K_DLEFT | K_DRIGHT))) menuMove(d & K_DLEFT ? -1 : 1);
	if (d & K_A) menuPick(gMenuSel);
	if (d & K_B) {
		if (gMenu == MN_MAIN || gMenu == MN_EXP || gMenu == MN_LIB) gMenu = MN_OFF;
		else if (gMenu == MN_WAV) menuOpen(MN_EXP);
		else if (gMenu == MN_LIBTAG) menuOpen(MN_LIB);
		else menuOpen(MN_MAIN);
	}
	if (d & K_START) gMenu = MN_OFF;
	return gChanged;
}
static void drawArrow(int cx, int cy, int up, u32 c) { for (int r = 0; r < 12; r++) { int w = r * 2 + 1, y = up ? cy - 6 + r : cy + 6 - r; rect(cx - r, y, w, 1, c); } }
static void drawMenuSide(void) {   // UP, OK, DOWN on the right
	static const int Y[3] = {RU_Y, RO_Y, RD_Y}, H[3] = {RU_H, RO_H, RD_H};
	for (int b = 0; b < 3; b++) {
		btn3d(RC_X, Y[b], RC_W, H[b], C_BTN, b == 1 ? C_AMBER : C_BTNE);
		if (b == 1) rect(RC_X + 1, Y[b] + H[b] - 3, RC_W - 2, 2, C_AMBER);
		if (b == 1) text7C(RC_X + RC_W / 2, Y[b] + H[b] / 2 - 3, "OK", C_WHITE); else drawArrow(RC_X + RC_W / 2, Y[b] + H[b] / 2, b == 0, C_TEXT);
	}
}
static void drawMenu(u32* bot) { (void)bot;
	texRect(0, 0, BOTW, SCRH, SP_TEX_PANEL_PAL);
	drawMenuSide();
	if (gMenu == MN_MAIN) {
		text7C(MB_X + MB_W / 2, 10, "BUTTER", C_AMBER);
		char t[40]; mm_str(t, 40, gSong.title[0] ? gSong.title : "UNTITLED", 0, 0);
		if (gSong.slot) { char n[8]; n[0] = ' '; n[1] = '('; n[2] = (char)('0' + gSong.slot / 10); n[3] = (char)('0' + gSong.slot % 10); n[4] = ')'; n[5] = 0; int k = slen(t); mm_str(t + k, 40 - k, n, 0, 0); }
		text7C(MB_X + MB_W / 2, 21, t, C_DIM);
		for (int i = 0; i < MN_N; i++) {
			int y = MB_Y + i * (MB_H + 2), sel = i == gMenuSel, conf = i == gMenuConfirm;
			u32 bg = conf ? 0x3A1712 : C_BTN;
			btn3d(MB_X, y, MB_W, MB_H, bg, conf ? C_REC : C_BTNE);
			if (sel) rect(MB_X + 1, y + MB_H - 3, MB_W - 2, 2, C_AMBER);
			const char* l = MENU_N[i]; char b[32];
			if (i == 2 && gSong.slot) { char n[4] = {(char)('0' + gSong.slot / 10), (char)('0' + gSong.slot % 10), 0}; mm_str(b, 32, "SAVE TO ", n, 0); l = b; }
			if (conf) l = i == 1 ? "TAP AGAIN: START OVER" : "TAP AGAIN: QUIT";
			text7C(MB_X + MB_W / 2, y + 7, l, sel || conf ? C_WHITE : C_TEXT);
		}
		text7C(MB_X + MB_W / 2, SCRH - 12, "START: CLOSE   B: BACK", C_DIM);
		return;
	}
	if (gMenu == MN_EXP) {
		text7C(MB_X + MB_W / 2, 10, "WAV EXPORT & SD TABLES", C_AMBER);
		text7C(MB_X + MB_W / 2, 21, "/3DS/BUTTER/EXPORTS & WAVETABLES", C_DIM);
		for (int i = 0; i < 8; i++) {
			int y = MB_Y + i * (MB_H + 2), sel = i == gMenuSel;
			rect(MB_X, y, MB_W, MB_H, sel ? mix(C_PANEL, C_AMBER, 0.45f) : C_PANEL);
			frame(MB_X, y, MB_W, MB_H, sel ? C_AMBER : C_LINE);
			text7C(MB_X + MB_W / 2, y + 7, EXP_N[i], sel ? C_WHITE : C_TEXT);
		}
		text7C(MB_X + MB_W / 2, SCRH - 12, "A: PICK   B: CLOSE", C_DIM);
		return;
	}
	if (gMenu == MN_WAV) {
		char hd2[32] = {'L', 'O', 'A', 'D', ' ', '.', 'W', 'A', 'V', ' ', '>', ' ', 'U', 'S', 'E', 'R', ' ', (char)('1' + gWavSlot), 0};
		text7C(MB_X + MB_W / 2, 8, hd2, C_AMBER);
		if (gWavN == 0) {
			text7C(MB_X + MB_W / 2, 92, "NO .WAV FILES FOUND", C_TEXT);
			text7C(MB_X + MB_W / 2, 108, "PUT .WAV FILES IN", C_DIM);
			text7C(MB_X + MB_W / 2, 122, "/3DS/BUTTER/WAVETABLES/", C_AMBER);
		} else {
			for (int r = 0; r < LIST_N; r++) {
				int i = gMenuTop + r;
				if (i >= gWavN) break;
				int x = MB_X, y = 24 + r * 23, w = MB_W - 6, sel = i == gMenuSel;
				rect(x, y, w, 21, sel ? mix(C_PANEL, C_AMBER, 0.45f) : C_PANEL);
				frame(x, y, w, 21, sel ? C_AMBER : C_LINE);
				textN(x + 8, y + 7, gWavNames[i], 30, sel ? C_WHITE : C_TEXT);
			}
			if (gWavN > LIST_N) {
				int ty = 24, th = LIST_N * 23 - 2, bh = th * LIST_N / gWavN;
				if (bh < 12) bh = 12;
				int by = ty + (th - bh) * gMenuTop / (gWavN - LIST_N);
				rect(MB_X + MB_W - 3, ty, 3, th, C_BG); rect(MB_X + MB_W - 3, by, 3, bh, C_AMBER);
			}
		}
		rect(MB_X, SCRH - 24, 96, 20, C_PANEL); frame(MB_X, SCRH - 24, 96, 20, C_LINE); text7C(MB_X + 48, SCRH - 18, "BACK (B)", C_TEXT);
		return;
	}
	if (gMenu == MN_LIB) {
		for (int k = 0; k < NLIB; k++) {
			int tx = MB_X + k * 66, on = (k == gLibKind);
			rrect(tx, 4, 64, 18, on ? C_AMBER : C_PANEL);
			rframe(tx, 4, 64, 18, on ? C_WHITE : C_LINE);
			text7C(tx + 32, 9, LIB_NAMES[k], on ? C_DARK : C_TEXT);
		}
		if (gLibKind == LIB_PATCH) {
			for (int j = 0; j <= NPTAG; j++) {
				int tx = MB_X + j * 29;
				int on = (j == 0 && gLibTagFilter < 0) || (j > 0 && gLibTagFilter == j - 1);
				u32 tc = j == 0 ? C_AMBER : TCOL[j - 1];
				rrect(tx, 24, 28, 17, on ? tc : C_PANEL);
				rframe(tx, 24, 28, 17, on ? C_WHITE : C_LINE);
				textFitC(tx + 14, 29, 24, j == 0 ? "ALL" : PTAG_SHORT[j - 1], on ? C_DARK : C_DIM);
			}
		} else {
			rrect(MB_X, 24, MB_W, 17, C_ELEV);
			rframe(MB_X, 24, MB_W, 17, C_LINE);
			if (gLibKind == LIB_KIT) text7C(MB_X + MB_W / 2, 29, "SD KITS: ALL 8 TRACK SOUNDS", C_DIM);
			else if (gLibKind == LIB_PAT) {
				char hd3[32], pn[4];
				mm_itoa(gSong.curPat + 1, pn);
				mm_str(hd3, 32, "SD PATTERNS (TARGET: P", pn, ")");
				text7C(MB_X + MB_W / 2, 29, hd3, C_DIM);
			} else text7C(MB_X + MB_W / 2, 29, "SD EFX: INSERTS, SENDS, COLOR & SC", C_DIM);
		}
		if (gLibViewN == 0) {
			static const char* const EMPTY_D[NLIB] = {"/3DS/BUTTER/PATCHES/", "/3DS/BUTTER/KITS/", "/3DS/BUTTER/PATTERNS/", "/3DS/BUTTER/EFX/"};
			text7C(MB_X + MB_W / 2, 94, "NO SAVED ITEMS YET", C_TEXT);
			text7C(MB_X + MB_W / 2, 110, "TAP SAVE BELOW TO STORE ON SD", C_DIM);
			text7C(MB_X + MB_W / 2, 126, EMPTY_D[gLibKind], C_AMBER);
		} else {
			for (int r = 0; r < LIST_LIB; r++) {
				int vi = gMenuTop + r;
				if (vi >= gLibViewN) break;
				int raw = gLibMap[vi];
				int x = MB_X, y = 44 + r * 23, w = MB_W - 6, sel = (vi == gMenuSel), conf = (vi == gLibDelConfirm);
				u32 bg = conf ? 0x3A1712 : C_BTN;
				btn3d(x, y, w, 21, bg, conf ? C_REC : C_BTNE);
				if (sel) rect(x + 1, y + 18, w - 2, 2, C_AMBER);
				if (gLibKind == LIB_PATCH) {
					int tg = gLibTags[raw] % NPTAG;
					rrect(x + 3, y + 3, 28, 15, TCOL[tg]);
					textFitC(x + 17, y + 7, 24, PTAG_SHORT[tg], C_DARK);
					textN(x + 36, y + 7, gLibNames[raw], 26, sel || conf ? C_WHITE : C_TEXT);
				} else {
					textN(x + 8, y + 7, gLibNames[raw], 30, sel || conf ? C_WHITE : C_TEXT);
				}
			}
			if (gLibViewN > LIST_LIB) {
				int ty = 44, th = LIST_LIB * 23 - 2, bh = th * LIST_LIB / gLibViewN;
				if (bh < 12) bh = 12;
				int by = ty + (th - bh) * gMenuTop / (gLibViewN - LIST_LIB);
				rect(MB_X + MB_W - 3, ty, 3, th, C_BG);
				rect(MB_X + MB_W - 3, by, 3, bh, C_AMBER);
			}
		}
		// Bottom bar: BACK | SAVE ... | DEL
		rrect(MB_X, 212, 64, 22, C_PANEL);
		rframe(MB_X, 212, 64, 22, C_LINE);
		text7C(MB_X + 32, 219, "BACK", C_TEXT);
		char sv[24];
		if (gLibKind == LIB_PATCH) { char tn[4]; mm_itoa(gTrk + 1, tn); mm_str(sv, 24, "SAVE T", tn, " PATCH"); }
		else if (gLibKind == LIB_KIT) mm_str(sv, 24, "SAVE KIT", 0, 0);
		else if (gLibKind == LIB_PAT) { char pn[4]; mm_itoa(gSong.curPat + 1, pn); mm_str(sv, 24, "SAVE P", pn, " PAT"); }
		else mm_str(sv, 24, "SAVE EFX", 0, 0);
		rrect(MB_X + 68, 212, 122, 22, mix(C_PANEL, C_AMBER, 0.35f));
		rframe(MB_X + 68, 212, 122, 22, C_AMBER);
		textFitC(MB_X + 129, 219, 114, sv, C_WHITE);
		btn3d(MB_X + 194, 212, 68, 22, gLibDelConfirm >= 0 ? 0x3A1712 : C_BTN, gLibViewN > 0 ? C_REC : C_LINE);
		text7C(MB_X + 228, 219, gLibDelConfirm >= 0 ? "SURE?" : "DEL", gLibViewN > 0 ? C_WHITE : C_DIM);
		return;
	}
	if (gMenu == MN_LIBTAG) {
		char hd4[32], tn[4];
		mm_itoa(gTrk + 1, tn);
		mm_str(hd4, 32, "PICK TAG FOR T", tn, " PATCH");
		text7C(MB_X + MB_W / 2, 12, hd4, C_AMBER);
		for (int i = 0; i < NPTAG; i++) {
			int x = MB_X + (i % 2) * 132, y = 32 + (i / 2) * 42, sel = (i == gMenuSel);
			rrect(x, y, 128, 38, sel ? mix(C_PANEL, TCOL[i], 0.4f) : C_PANEL);
			rframe(x, y, 128, 38, sel ? C_WHITE : TCOL[i]);
			rect(x + 2, y + 2, 5, 34, TCOL[i]);
			text7C(x + 66, y + 15, PTAG_NAMES[i], sel ? C_WHITE : C_TEXT);
		}
		rrect(MB_X, 212, 96, 22, C_PANEL);
		rframe(MB_X, 212, 96, 22, C_LINE);
		text7C(MB_X + 48, 219, "BACK (B)", C_TEXT);
		return;
	}
	const char* hd = gMenu == MN_LOAD ? "LOAD A SESSION" : gMenu == MN_SAVE ? "SAVE TO WHICH SLOT?" : "DELETE WHICH SESSION?";
	text7C(MB_X + MB_W / 2, 8, hd, gMenu == MN_DEL ? 0xFF6A40 : C_AMBER);
	for (int r = 0; r < LIST_N; r++) {
		int i = gMenuTop + r; if (i >= NSESS) break;
		int k = i + 1, x = MB_X, y = 24 + r * 23, w = MB_W - 6, sel = i == gMenuSel, conf = i == gMenuConfirm, cur = k == gSong.slot;
		u32 bg = conf ? 0x3A1712 : gSessHas[k] ? C_BTN : C_BG;
		btn3d(x, y, w, 21, bg, conf ? C_REC : cur ? C_CYAN : C_BTNE);
		if (sel) rect(x + 1, y + 18, w - 2, 2, C_AMBER);
		char n[24]; sessName(k, n); textN(x + 8, y + 7, n, 30, gSessHas[k] ? (sel || conf ? C_WHITE : C_TEXT) : C_DIM);
		if (cur) text7(x + w - 40, y + 7, "NOW", 0x00E5FF);
	}
	{ int ty = 24, th = LIST_N * 23 - 2, bh = th * LIST_N / NSESS, by = ty + (th - bh) * gMenuTop / (NSESS - LIST_N);   // where the list is
	  rect(MB_X + MB_W - 3, ty, 3, th, C_BG); rect(MB_X + MB_W - 3, by, 3, bh, C_AMBER); }
	rect(MB_X, SCRH - 24, 96, 20, C_PANEL); frame(MB_X, SCRH - 24, 96, 20, C_LINE); text7C(MB_X + 48, SCRH - 18, "BACK (B)", C_TEXT);
	if (gMenu == MN_LOAD) {
		int dx = MB_X + 102, dw = MB_W - 102;
		rect(dx, SCRH - 24, dw, 20, mix(C_PANEL, C_AMBER, 0.35f));
		frame(dx, SCRH - 24, dw, 20, C_AMBER);
		text7C(dx + dw / 2, SCRH - 18, "DEMO: DUB BUTTER (X)", C_WHITE);
	}
}

#include "cockpit.inc"

int uiUpdate(const UiIn* in) {
	float dt = in->dt; gTime += dt; gChanged = 0;
	histBegin();
	gLinkV[0] = (float)gLinkMode / 4.f;   // the platform can turn LINK off (no host found)
	if (gMidiPortN > 1) { int p = gSong.opt[OPT_PORT]; gMidiPort = p < gMidiPortN ? p : 0; }
	midiToSliders(); gRecOn = gRec;
	if (gMidiDirty) { gMidiDirty = 0; gChanged = 1; }
	{ int a = gMidiAct; gMidiAct = 0; for (int k = 0; k < 2; k++) { if (a >> k & 1) gMidiLitT[k] = 0.12f; else if (gMidiLitT[k] > 0) gMidiLitT[k] -= dt; } gMidiLit = (gMidiLitT[0] > 0) | (gMidiLitT[1] > 0) << 1; }
	{ static int rd; while (rd != gMidiLogW) { MidiHit hh = gMidiLog[rd & 63]; rd++; if (gRec && hh.at >= 0) recHit(hh.t, hh.at, hh.vel, -1, 0, 0); } }
	if (gMenu) { if (gToastT > 0) gToastT -= dt; return menuInput(in); }
	cockpitUpdate(in);   // the buttons (docs/UI.md), the cockpit's touch, or a browser page's
	while (gRptRd != gRptW) { RptHit hh = gRptLog[gRptRd & 63]; gRptRd++;
		if (gRec) { int par = gOvrPar[hh.t]; recHit(hh.t, hh.at, gRptVel[hh.t], par, gOvrVal[hh.t], 1); } }
	if (gFlashTap > 0) gFlashTap -= dt * 4.f;
	if (gMarkFlash > 0) gMarkFlash -= dt;
	meterTick(dt);
	// hit flashes
	for (int t = 0; t < NTRK; t++) { if (gHitFlash[t]) { gFlash[t] = 1; gHitFlash[t] = 0; } else gFlash[t] -= dt * 5.f; if (gFlash[t] < 0) gFlash[t] = 0; }
	if (gToastT > 0) gToastT -= dt;
	if (gValOvrT > 0) { gValOvrT -= dt; if (gValOvrT < 0) gValOvrT = 0; }
	if (!gScrollDrag) { float k = dt * 14.f; if (k > 1) k = 1; gScroll += (gScrollT - gScroll) * k; if (gScroll - gScrollT < 0.01f && gScrollT - gScroll < 0.01f) gScroll = gScrollT; }
	if (stripPage()) { int pg = stripPg((int)((gScrollDrag ? gScroll : gScrollT) / 8.f + 0.5f)); gPage = pg == PG_STEP ? PG_TONE : pg; }
	if (gEdit >= 0) stepToVals();
	{ int idle = !in->touch && !gTouchKind && in->sy < 0.25f && in->sy > -0.25f && !(gEdit >= 0 && (in->cx * in->cx + in->cy * in->cy) >= 0.02f);
	  if (idle) histEnd(); }
	return gChanged;
}

void uiDraw(u32* top, u32* bot) { drawTop(top); if (gMenu) { FB = bot; FW = BOTW; drawMenu(bot); } else if (gCock) drawCockpit(bot); else { drawBottom(bot); if (gBrowse) drawBrowse(); } }
