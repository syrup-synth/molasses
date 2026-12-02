// MIDI on the 3DS, the way Syrup does it.
// WI-FI: Network MIDI / RTP-MIDI (AppleMIDI sessions: macOS Audio MIDI Setup, iOS apps, rtpMIDI on Windows) on UDP
// 5004 / 5005, and plain MIDI bytes on UDP 5008 (Syrup's FM-1 LINK and friends). Out: the session's peer, and
// the same bytes broadcast to 5008 on the local network. Each outgoing message waits until its sample is heard.
// IR: the Syrup IR-MIDI adapter (raw MIDI over IrDA at 115200), in only. It can't share the IR port with LINK IR.
#include <3ds.h>
#include <malloc.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../../src/engine.h"
#include "../../src/ui.h"
#include "midi.h"

#define DSPRATE 32728.f
static Thread gThr;
static volatile int gRun, gCur;
static u32* gSocMem; static u32* gIrMem;
static char gMsg[48];

// raw MIDI byte stream -> messages: running status, real-time anywhere, sysex skipped (Syrup's parser)
typedef struct { u8 run, cur, need, nd, sysex, d[2]; } MidiIn;
static int midiLen(u8 st) {
	if (st >= 0xF8) return 0;
	switch (st & 0xF0) { case 0xC0: case 0xD0: return 1; case 0xF0: return st == 0xF2 ? 2 : (st == 0xF1 || st == 0xF3) ? 1 : 0; default: return 2; }
}
static void midiByte(MidiIn* m, u8 b) {
	if (b >= 0xF8) { engMidiIn(b, 0, 0); return; }
	if (b == 0xF0) { m->sysex = 1; m->cur = 0; m->nd = 0; return; }
	if (b == 0xF7) { m->sysex = 0; return; }
	if (m->sysex) { if (!(b & 0x80)) return; m->sysex = 0; }
	if (b & 0x80) {
		int k = midiLen(b); m->nd = 0; m->run = b < 0xF0 ? b : 0;
		if (!k) { engMidiIn(b, 0, 0); m->cur = 0; return; }
		m->cur = b; m->need = (u8)k; return;
	}
	if (!m->cur) { if (!m->run) return; m->cur = m->run; m->need = (u8)midiLen(m->run); m->nd = 0; }
	m->d[m->nd++] = b;
	if (m->nd >= m->need) { engMidiIn(m->cur, m->d[0], m->need > 1 ? m->d[1] : 0); m->nd = 0; if (m->cur >= 0xF0) m->cur = 0; }
}

// ---- AppleMIDI / RTP-MIDI
static u32 gSsrc = 0x4D4F4C41;   // "MOLA"
static int gUd = -1; static int gPeerOk; static struct sockaddr_in gPeer; static char gPeerName[24];
static u64 netNow(void) { return osGetTime() * 10; }   // 100 us units
static void amReply(int s, struct sockaddr_in* a, const u8* pk, int n) {
	if (n < 4) return;
	if (pk[2] == 'I' && pk[3] == 'N' && n >= 16) {   // invitation: accept
		if (s == gUd) { gPeer = *a; gPeerOk = 1; }
		u8 r[32] = {0xFF, 0xFF, 'O', 'K'}; memcpy(r + 4, pk + 4, 8); r[12] = gSsrc >> 24; r[13] = gSsrc >> 16; r[14] = gSsrc >> 8; r[15] = gSsrc; memcpy(r + 16, "Molasses 3DS", 13);
		sendto(s, r, 29, 0, (struct sockaddr*)a, sizeof(*a));
		if (n > 16) snprintf(gPeerName, sizeof(gPeerName), "%.20s", (const char*)pk + 16);
	} else if (pk[2] == 'C' && pk[3] == 'K' && n >= 36) {   // clock sync: answer counts 0 and 1
		u8 r[36]; memcpy(r, pk, 36); r[4] = gSsrc >> 24; r[5] = gSsrc >> 16; r[6] = gSsrc >> 8; r[7] = gSsrc;
		u64 t = netNow(); int cnt = pk[8]; if (cnt > 1) return;
		int off = cnt == 0 ? 20 : 28; r[8] = cnt + 1;
		for (int j = 0; j < 8; j++) r[off + j] = (u8)(t >> (56 - 8 * j));
		sendto(s, r, 36, 0, (struct sockaddr*)a, sizeof(*a));
	} else if (pk[2] == 'B' && pk[3] == 'Y') { gPeerName[0] = 0; gPeerOk = 0; }
}
static void rtpMidi(const u8* p, int n) {
	if (n < 13 || (p[0] & 0xC0) != 0x80) return;
	int i = 12; u8 f = p[i]; int len = f & 15; i++;
	if (f & 0x80) { if (i >= n) return; len = len << 8 | p[i]; i++; }
	int end = i + len; if (end > n) end = n;
	u8 run = 0; int first = 1;
	while (i < end) {
		if (!first || (f & 0x20)) { while (i < end && (p[i] & 0x80)) i++; i++; }   // delta time
		first = 0; if (i >= end) break;
		u8 st = p[i];
		if (st == 0xF0 || st == 0xF7) { i++; while (i < end && !(p[i] & 0x80)) i++; if (i < end && (p[i] == 0xF7 || p[i] == 0xF0)) i++; continue; }
		if (st & 0x80) { i++; if (st < 0xF0) run = st; } else st = run;
		if (!st) break;
		int k = midiLen(st); if (i + k > end) break;
		if ((k > 0 && (p[i] & 0x80)) || (k > 1 && (p[i + 1] & 0x80))) break;
		engMidiIn(st, k > 0 ? p[i] : 0, k > 1 ? p[i + 1] : 0); i += k;
	}
}
static void rtpSend(u8 st, u8 a, u8 b) {
	if (!gPeerOk || gUd < 0) return;
	static u16 seq = 0; u32 ts = (u32)netNow();
	int L = st >= 0xF8 || st == 0xFA || st == 0xFC ? 1 : (st & 0xE0) == 0xC0 ? 2 : 3;
	u8 r[16] = {0x80, 0x61, (u8)(seq >> 8), (u8)seq, (u8)(ts >> 24), (u8)(ts >> 16), (u8)(ts >> 8), (u8)ts, (u8)(gSsrc >> 24), (u8)(gSsrc >> 16), (u8)(gSsrc >> 8), (u8)gSsrc, (u8)L, st, a, b};
	seq++; sendto(gUd, r, 13 + L, 0, (struct sockaddr*)&gPeer, sizeof(gPeer));
}
static int udpOpen(int port) {
	int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return -1;
	struct sockaddr_in a; memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = INADDR_ANY;
	if (bind(s, (struct sockaddr*)&a, sizeof(a)) < 0) { close(s); return -1; }
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	return s;
}

// what the engine sends, held until it's heard
#define PQ 256
static struct { unsigned long long at; u8 st, a, b; } gPend[PQ]; static int gPendN;
static void outPump(int ub) {
	u8 st, a, b; unsigned long long at;
	while (gPendN < PQ && engMidiOut(&st, &a, &b, &at)) { gPend[gPendN].at = at; gPend[gPendN].st = st; gPend[gPendN].a = a; gPend[gPendN].b = b; gPendN++; }
	unsigned long long heard = engSampleClock(), lag = (unsigned long long)(gUiLatency * DSPRATE); heard = heard > lag ? heard - lag : 0;
	int keep = 0;
	for (int i = 0; i < gPendN; i++) {
		if (gPend[i].at > heard) { gPend[keep++] = gPend[i]; continue; }
		st = gPend[i].st; a = gPend[i].a; b = gPend[i].b;
		rtpSend(st, a, b);
		if (ub >= 0) {   // plain bytes to 5008 on the local network (another console's Syrup / Molasses)
			int L = st >= 0xF8 || st == 0xFA || st == 0xFC ? 1 : (st & 0xE0) == 0xC0 ? 2 : 3; u8 m[3] = {st, a, b};
			struct sockaddr_in bc; memset(&bc, 0, sizeof(bc)); bc.sin_family = AF_INET; bc.sin_port = htons(5008); bc.sin_addr.s_addr = (u32)gethostid() | htonl(0xFFu);
			sendto(ub, m, L, 0, (struct sockaddr*)&bc, sizeof(bc));
		}
	}
	gPendN = keep;
}

static void wifiMain(void* arg) {
	(void)arg;
	gSocMem = (u32*)memalign(0x1000, 0x100000);
	if (!gSocMem || R_FAILED(socInit(gSocMem, 0x100000))) { free(gSocMem); gSocMem = NULL; snprintf(gMsg, sizeof gMsg, "NO WI-FI"); gMidiMsg = gMsg; return; }
	struct in_addr ip; ip.s_addr = gethostid();
	snprintf(gMidiAddr, sizeof gMidiAddr, "%s  RTP 5004  UDP 5008", inet_ntoa(ip));
	int uc = udpOpen(5004), ud = udpOpen(5005), ur = udpOpen(5008); gUd = ud;
	int ub = socket(AF_INET, SOCK_DGRAM, 0); if (ub >= 0) { int on = 1; setsockopt(ub, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on)); }
	snprintf(gMsg, sizeof gMsg, uc < 0 || ud < 0 ? "WI-FI: PORT 5004 BUSY" : "WI-FI MIDI: READY"); gMidiMsg = gMsg;
	MidiIn raw; memset(&raw, 0, sizeof raw);
	int hadPeer = 0;
	while (gRun) {
		int idle = 1; u8 pk[512]; struct sockaddr_in from; socklen_t fl;
		for (int u = 0; u < 2; u++) {
			int us = u ? ud : uc; if (us < 0) continue;
			for (int t = 0; t < 8; t++) {
				fl = sizeof(from); int k = recvfrom(us, pk, sizeof(pk), 0, (struct sockaddr*)&from, &fl);
				if (k <= 0) break;
				idle = 0;
				if (k >= 4 && pk[0] == 0xFF && pk[1] == 0xFF) amReply(us, &from, pk, k);
				else if (u) rtpMidi(pk, k);
			}
		}
		if (ur >= 0) for (int t = 0; t < 16; t++) {
			fl = sizeof(from); int k = recvfrom(ur, pk, sizeof(pk), 0, (struct sockaddr*)&from, &fl);
			if (k <= 0) break;
			if (from.sin_addr.s_addr == (u32)gethostid()) continue;   // our own broadcast
			idle = 0;
			if (k >= 3 && pk[0] == 'S' && pk[1] == 'L' && pk[2] == 1) {   // FM-1 LINK timed records: 4-byte time + a message
				int i = 3; while (i + 5 <= k) { i += 4; u8 st = pk[i]; if (!(st & 0x80)) break; int n = midiLen(st); if (i + 1 + n > k) break; engMidiIn(st, n > 0 ? pk[i + 1] : 0, n > 1 ? pk[i + 2] : 0); i += 1 + n; }
			} else if (!(k >= 2 && pk[0] == 'S' && pk[1] == 'L')) for (int i = 0; i < k; i++) midiByte(&raw, pk[i]);
		}
		outPump(ub);
		if (gPeerOk != hadPeer || (gPeerOk && gPeerName[0] && !strstr(gMsg, gPeerName))) { hadPeer = gPeerOk; snprintf(gMsg, sizeof gMsg, gPeerOk ? "SESSION: %s" : "WI-FI MIDI: READY", gPeerName); gMidiMsg = gMsg; }
		if (idle) svcSleepThread(1000000);   // 1 ms
	}
	if (uc >= 0) close(uc); if (ud >= 0) close(ud); if (ur >= 0) close(ur); if (ub >= 0) close(ub);
	gUd = -1; gPeerOk = 0; gPeerName[0] = 0; gPendN = 0;
	socExit(); free(gSocMem); gSocMem = NULL;
}

static void irMain(void* arg) {
	(void)arg; MidiIn m; memset(&m, 0, sizeof m);
	while (gRun) {
		u8 b[1]; u32 n = 0;
		if (R_SUCCEEDED(iruRecvData(b, 1, 0, &n, true)) && n == 1) midiByte(&m, b[0]);
		else svcSleepThread(1000000);
		{ u8 st, a, c; unsigned long long at; while (engMidiOut(&st, &a, &c, &at)) {} }   // (IR is in only)
	}
}

static void midiStop(void) {
	gRun = 0;
	if (gCur == 2 && gIrMem) { iruExit(); free(gIrMem); gIrMem = NULL; }   // releases a waiting receive
	if (gThr) { threadJoin(gThr, 2000000000ULL); threadFree(gThr); gThr = NULL; }
	gCur = 0; gMidiAddr[0] = 0;
}
static void midiStart(int want) {
	gCur = want; gRun = 1;
	if (want == 1) { gMsg[0] = 0; gMidiMsg = "WI-FI: CONNECTING"; gThr = threadCreate(wifiMain, NULL, 0x4000, 0x2C, -2, false); }
	else if (want == 2) {
		if (gLinkMode == 3 || gLinkMode == 4) { gMidiMsg = "IR IS IN USE BY LINK"; gCur = 0; gRun = 0; gMidiPort = 0; gSong.opt[OPT_PORT] = 0; return; }
		gIrMem = (u32*)memalign(0x1000, 0x1000);
		if (!gIrMem || R_FAILED(iruInit(gIrMem, 0x1000))) { free(gIrMem); gIrMem = NULL; gMidiMsg = "INFRARED NOT AVAILABLE"; gCur = 0; gRun = 0; gMidiPort = 0; gSong.opt[OPT_PORT] = 0; return; }
		IRU_SetBitRate(3);   // 115200
		gMidiMsg = "IR MIDI: POINT THE ADAPTER AT THE 3DS";
		gThr = threadCreate(irMain, NULL, 0x2000, 0x2C, -2, false);
	}
}

void midiInit(void) { gMidiPortN = 3; gMidiPortNames[1] = "WI-FI"; gMidiPortNames[2] = "IR"; }
void midiTick(void) {
	if (gMidiPort != gCur) { midiStop(); if (gMidiPort) midiStart(gMidiPort); else gMidiMsg = ""; }
	if (!gCur) { u8 st, a, b; unsigned long long at; while (engMidiOut(&st, &a, &b, &at)) {} }   // nothing to send to
}
void midiExit(void) { midiStop(); }
