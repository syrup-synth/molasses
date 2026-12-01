// SYRUP LINK on the 3DS: the same protocol as Syrup's LINK, so Molasses and Syrup on two consoles play as one.
// Local wireless (UDS, no router): the host broadcasts {'S' / 's', step mod 256, BPM} when each step starts, plus a
// heartbeat twice a second; joiners follow. Infrared: two bytes, 0xA0 | playing << 3 | step mod 8, then BPM - 40.
#include <3ds.h>
#include <malloc.h>
#include <string.h>
#include "../../src/engine.h"
#include "../../src/ui.h"
#include "link.h"

#define LINK_COMM 0x53595255   // Syrup's local wireless ID ("SYRU")
typedef struct { u8 magic, step; u16 bpm; } LinkPkt;

static int gCur = 0, gUp = 0;
static udsBindContext gBind;
static u32* gIrMem;
static Thread gIrThr;
static volatile int gIrQuit, gIrStep = -1, gIrBpm;

static void irRecvMain(void* a) {
	(void)a;
	while (!gIrQuit) {
		u8 b[2]; u32 n = 0;
		if (R_SUCCEEDED(iruRecvData(b, 2, 0, &n, true)) && n == 2 && (b[0] & 0xF0) == 0xA0) { gIrBpm = 40 + b[1]; gIrStep = b[0] & 15; }
		else svcSleepThread(2000000);
	}
}

static void linkStop(void) {
	if (gCur == 1 || gCur == 2) { if (gUp) { if (gCur == 1) udsDestroyNetwork(); else udsDisconnectNetwork(); udsUnbind(&gBind); } udsExit(); }
	gIrQuit = 1;
	if (gIrMem) { iruExit(); free(gIrMem); gIrMem = NULL; }   // shutting IR down releases a waiting receive
	if (gIrThr) { threadJoin(gIrThr, 1000000000ULL); threadFree(gIrThr); gIrThr = NULL; }
	gUp = 0; gLinkPeers = 0; gCur = 0;
}

static void linkStart(int want) {
	gCur = want; gLinkRx = 99.f;
	if (want == 1 || want == 2) {
		if (R_FAILED(udsInit(0x3000, NULL))) { gLinkMsg = "LOCAL WIRELESS NOT AVAILABLE"; gCur = 0; return; }
		udsNetworkStruct net;
		if (want == 1) {
			udsGenerateDefaultNetworkStruct(&net, LINK_COMM, 0, 4);
			if (R_SUCCEEDED(udsCreateNetwork(&net, "syrup", 5, &gBind, 1, UDS_DEFAULT_RECVBUFSIZE))) { gUp = 1; gLinkMsg = "HOSTING - SYRUP CAN JOIN"; }
			else gLinkMsg = "COULD NOT START HOSTING";
		} else {
			static u8 scan[0x4000]; udsNetworkScanInfo* nets = NULL; size_t total = 0;
			if (R_SUCCEEDED(udsScanBeacons(scan, sizeof(scan), &nets, &total, LINK_COMM, 0, NULL, false)) && total > 0 &&
				R_SUCCEEDED(udsConnectNetwork(&nets[0].network, "syrup", 5, &gBind, UDS_BROADCAST_NETWORKNODEID, UDSCONTYPE_Client, 1, UDS_DEFAULT_RECVBUFSIZE))) { gUp = 1; gLinkMsg = "JOINED - FOLLOWING THE HOST"; }
			else gLinkMsg = "NO HOST FOUND - SET JOIN AGAIN";
			free(nets);
		}
		if (!gUp) { udsExit(); }
	} else if (want == 3 || want == 4) {
		gIrMem = (u32*)memalign(0x1000, 0x1000);
		if (!gIrMem || R_FAILED(iruInit(gIrMem, 0x1000))) { gLinkMsg = "INFRARED NOT AVAILABLE"; free(gIrMem); gIrMem = NULL; gCur = 0; return; }
		gUp = 1;
		if (want == 4) { gIrQuit = 0; gIrThr = threadCreate(irRecvMain, NULL, 0x2000, 0x30, -2, false); gLinkMsg = "IR: FACE THE CONSOLES"; }
		else gLinkMsg = "IR: SENDING TEMPO";
	}
}

void linkInit(void) { gLinkAvail = 1; }

void linkTick(float dt) {
	static int asked = 0;
	if (gLinkMode != asked) {   // the LINK slider moved
		asked = gLinkMode; linkStop();
		if (asked) { linkStart(asked); if (!gUp) { gLinkMode = asked = 0; } }   // didn't come up: back to OFF (the message says why)
		else gLinkMsg = "";
	}
	gLinkRx += dt;
	if (!gUp) return;
	static int lastStep = -2; static float hb = 0;
	int stepNow = engStepNow(), send = 0;
	if (stepNow != lastStep && stepNow >= 0) send = 1;
	if ((hb -= dt) <= 0) { hb = 0.5f; send = 1; }   // tempo heartbeat
	lastStep = stepNow;
	int bpm = (int)engBpm();
	double off16 = -(double)gLinkOffsetMs / 1000.0 * (double)bpm * 4.0 / 60.0;
	if (gCur == 1 && send) { LinkPkt p = {(u8)(stepNow < 0 ? 's' : 'S'), (u8)(stepNow < 0 ? 0 : stepNow), (u16)bpm}; udsSendTo(UDS_BROADCAST_NETWORKNODEID, 1, UDS_SENDFLAG_Default, &p, sizeof(p)); }
	if (gCur == 3 && send) { u8 b[2] = {(u8)(0xA0 | (stepNow < 0 ? 0 : 8 | (stepNow & 7))), (u8)(bpm - 40)}; iruSendData(b, 2, false); }
	if (gCur == 2) {
		LinkPkt p; size_t got = 0; u16 src;
		while (R_SUCCEEDED(udsPullPacket(&gBind, &p, sizeof(p), &got, &src)) && got == sizeof(p)) {
			if (p.magic == 'S' || p.magic == 's') { gLinkRx = 0; engLinkFollow(p.magic == 's' ? -1 : p.step, 256, p.bpm, off16); }
			got = 0;
		}
	}
	if (gCur == 4 && gIrBpm) { int st = gIrStep; gIrStep = -1; gLinkRx = 0; engLinkFollow(st & 8 ? st & 7 : -1, 8, gIrBpm, off16); gIrBpm = 0; }
	if (gCur == 1) { udsConnectionStatus cs; if (R_SUCCEEDED(udsGetConnectionStatus(&cs))) gLinkPeers = cs.total_nodes > 0 ? cs.total_nodes - 1 : 0; }
}

void linkExit(void) { linkStop(); }
