// Phase 3: EFX 1 / 2 (every type), BUS routing, the sidechain compressor, the master filter
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/engine.h"
static float L[1 << 17], R[1 << 17];
static int fails;
static void check(int ok, const char* what) { printf("%s: %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static const float SR = 32728;
static float rms(int a, int b) { double s = 0; for (int i = a; i < b; i++) s += L[i] * L[i] + R[i] * R[i]; return (float)sqrt(s / (2.0 * (b - a))); }
static float bright(int a, int b) { double s = 0, d = 0; for (int i = a + 1; i < b; i++) { double x = L[i] - L[i - 1]; d += x * x; s += L[i] * L[i]; } return (float)(d / (s + 1e-12)); }
static int broken(int n) { for (int i = 0; i < n; i++) if (L[i] != L[i] || R[i] != R[i] || fabsf(L[i]) > 2) return 1; return 0; }
static void play(int n) { engTransport(0); engRenderF(L, R, 40000); engTransport(1); engRenderF(L, R, n); }
int main(void) {
	gSong.magic = 0; engInit(SR); engSetBpm(120); float sps = SR * 60.f / 120.f / 4.f; int n = (int)(sps * 16);
	gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0; gSong.x[X_ENS] = 0; gSong.x[X_TAPE] = 0;
	for (int t = 0; t < NTRK; t++) gSong.p[t][P_SEND] = 0;
	check(gSong.fxSet && pstep(gSong.fx[FX_E1T], NEFX) == 0 && gSong.fx[FX_MFILT] == 0.5f, "defaults: effects off, filter open");
	play(n); float dry = rms(0, n), dryB = bright(0, n);
	// every effect type on EFX 1 with every track routed there
	for (int t = 0; t < NTRK; t++) gSong.p[t][P_BUS] = 0.5f;
	for (int ty = 1; ty < NEFX; ty++) {
		gSong.fx[FX_E1T] = (float)ty / (NEFX - 1); gSong.fx[FX_E1A] = 0.6f; gSong.fx[FX_E1B] = 0.7f; gSong.fx[FX_E1C] = 0.6f;
		if (ty == 6) { gSong.fx[FX_E1A] = 0; gSong.fx[FX_E1B] = 0.5f; gSong.fx[FX_E1C] = 0.5f; }   // ISOLATE: kill the lows
		play(n); float r = rms(0, n), b = bright(0, n); int bad = broken(n);
		printf("  %-8s level %.3f (dry %.3f) brightness %.3f (dry %.3f)%s\n", EFX_NAMES[ty], r, dry, b, dryB, bad ? "  BAD" : "");
		int ok = !bad && r > dry * 0.2f && r < dry * 3.f && (fabsf(r - dry) > dry * 0.01f || fabsf(b - dryB) > dryB * 0.02f);
		if (ty == 6) ok &= b > dryB * 1.3f;   // no lows: brighter
		check(ok, EFX_NAMES[ty]);
	}
	gSong.fx[FX_E1T] = 0; for (int t = 0; t < NTRK; t++) gSong.p[t][P_BUS] = 0;
	play(n); check(fabsf(rms(0, n) - dry) < dry * 0.01f, "EFX off / DIRECT: as before");
	// the sidechain: the kick keys, the hats duck on its beats
	memset(&gSong.pat[0], 0, sizeof(Pattern)); gSong.curPat = 0;
	for (int i = 0; i < 16; i++) { Step* s = &gSong.pat[0].s[3][i]; s->on = 1; s->vel = 100; s->ratchet = 1; s->chance = 100; }
	for (int i = 0; i < 16; i += 4) { Step* s = &gSong.pat[0].s[0][i]; s->on = 1; s->vel = 120; s->ratchet = 1; s->chance = 100; }
	gSong.mute = 0x01; play(n); float hatAlone = rms((int)(sps * 4), (int)(sps * 4.5f)); gSong.mute = 0;
	gSong.p[0][P_SCK] = 1; gSong.fx[FX_SCD] = 1; gSong.mute = 0; play(n);
	// measure the hats only: mute the kick's sound but keep its key
	float lvlKick = gSong.p[0][P_LEVEL]; gSong.p[0][P_LEVEL] = 0.0001f; play(n); float hatDucked = rms((int)(sps * 4), (int)(sps * 4.5f)); gSong.p[0][P_LEVEL] = lvlKick;
	printf("  hats on the kick: %.4f alone, %.4f ducked\n", hatAlone, hatDucked);
	check(hatDucked < hatAlone * 0.6f, "sidechain ducks the rest");
	// per-track sidechain ducking receive (P_SCDUCK): 0% makes track 3 immune while kick still keys
	gSong.p[3][P_SCDUCK] = 0.f; gSong.p[0][P_LEVEL] = 0.0001f; play(n);
	float hatImmune = rms((int)(sps * 4), (int)(sps * 4.5f));
	gSong.p[0][P_LEVEL] = lvlKick; gSong.p[3][P_SCDUCK] = 1.f; gSong.p[0][P_SCK] = 0;
	printf("  hats SC.RCV=0: %.4f (alone %.4f, ducked %.4f)\n", hatImmune, hatAlone, hatDucked);
	check(hatImmune > hatAlone * 0.9f && hatImmune > hatDucked * 1.5f, "per-track SC.RCV=0 bypasses sidechain ducking");
	// the master filter
	gSong.fx[FX_MFILT] = 0.15f; play(n); float lp = bright(0, n); gSong.fx[FX_MFILT] = 0.85f; play(n); float hp = bright(0, n); gSong.fx[FX_MFILT] = 0.5f; play(n); float off = bright(0, n);
	printf("  master filter brightness: LP %.3f, open %.3f, HP %.3f\n", lp, off, hp);
	check(lp < off * 0.5f && hp > off * 1.3f && !broken(n), "master filter");
	// 5 EFX bus routing topologies: SER chains INS 1 -> INS 2
	gSong.fx[FX_MFILT] = 0.5f;
	gSong.p[0][P_BUS] = 0.5f;   // track 0 -> EFX 1
	gSong.fx[FX_E1T] = 11.f / (NEFX - 1); gSong.fx[FX_E1A] = 0.8f; gSong.fx[FX_E1B] = 0.9f; gSong.fx[FX_E1C] = 0.8f;   // OVERDRIVE
	gSong.fx[FX_E2T] = 16.f / (NEFX - 1); gSong.fx[FX_E2A] = 0.15f; gSong.fx[FX_E2B] = 0.1f; gSong.fx[FX_E2C] = 0.f;   // LOW PASS
	gSong.mute = 0xFE;
	gSong.opt[OPT_EFXRT] = EFXRT_PAR; play(n); float parB = bright(0, n);
	gSong.opt[OPT_EFXRT] = EFXRT_SER; play(n); float serB = bright(0, n);
	printf("  INS 1 -> INS 2 brightness: PAR %.3f, SER %.3f\n", parB, serB);
	check(serB < parB * 0.5f && !broken(n), "EFX routing SER (INS 1 -> INS 2)");
	// PAR-M: reverb bypasses MFX filter; SPLIT: EFX 2 tracks skip reverb; Reverb LO CUT trims bass
	gSong.fx[FX_E1T] = 0; gSong.fx[FX_E2T] = 0; gSong.p[0][P_BUS] = 0; gSong.p[0][P_SEND] = 1.f;
	gSong.m[M_VERB] = 1.f; gSong.m[M_VSIZE] = 0.8f; gSong.fx[FX_MFILT] = 0.15f;
	gSong.opt[OPT_EFXRT] = EFXRT_PAR; engTransport(0); engRenderF(L, R, 60000); engAudition(0, 1.f); engRenderF(L, R, 40000); float tailParB = bright(18000, 38000);
	gSong.opt[OPT_EFXRT] = EFXRT_PAR_M; engRenderF(L, R, 60000); engAudition(0, 1.f); engRenderF(L, R, 40000); float tailParMB = bright(18000, 38000);
	printf("  reverb tail brightness under MFX LP: PAR %.4f, PAR-M %.4f\n", tailParB, tailParMB);
	check(tailParMB > tailParB * 2.f, "EFX routing PAR-M (reverb bypasses MFX)");
	gSong.fx[FX_MFILT] = 0.5f; gSong.p[0][P_BUS] = 1.f; gSong.m[M_VSIZE] = 0.35f;   // track 0 -> EFX 2
	gSong.opt[OPT_EFXRT] = EFXRT_SPLIT; engRenderF(L, R, 90000); engAudition(0, 1.f); engRenderF(L, R, 40000); float tailSplit = rms(22000, 38000);
	gSong.opt[OPT_EFXRT] = EFXRT_PAR; engRenderF(L, R, 90000); engAudition(0, 1.f); engRenderF(L, R, 40000); float tailWithRev = rms(22000, 38000);
	printf("  EFX 2 reverb tail: PAR %.4f, SPLIT %.5f\n", tailWithRev, tailSplit);
	check(tailWithRev > 0.01f && tailSplit < tailWithRev * 0.1f, "EFX routing SPLIT (INS 2 dry of reverb)");
	// Reverb LO CUT: removes sub-bass energy from reverb return
	gSong.p[0][P_BUS] = 0; gSong.opt[OPT_EFXRT] = EFXRT_PAR; gSong.m[M_VSIZE] = 0.8f;
	gSong.opt[OPT_RVLC] = 0; engRenderF(L, R, 60000); engAudition(0, 1.f); engRenderF(L, R, 40000); float revFull = rms(18000, 38000);
	gSong.opt[OPT_RVLC] = 100; engRenderF(L, R, 60000); engAudition(0, 1.f); engRenderF(L, R, 40000); float revCut = rms(18000, 38000);
	printf("  reverb LO CUT tail: OFF %.4f, MAX %.4f\n", revFull, revCut);
	check(revCut < revFull * 0.5f && !broken(40000), "reverb LO CUT");
	// Reverb PRE / POST mute (OPT_MUTE bit 1): PRE lets existing tail ring when SEND muted, POST kills wet return immediately
	gSong.opt[OPT_RVLC] = 0; gSong.m[M_VERB] = 1.f; gSong.m[M_VSIZE] = 0.85f; gSong.p[0][P_SEND] = 1.f;
	gSong.opt[OPT_MUTE] &= (u8)~2u; gMuteBus = 0;
	engRenderF(L, R, 60000); engAudition(0, 1.f); engRenderF(L, R, 6000);
	gMuteBus = 3; engRenderF(L, R, 34000); float revPre = rms(16000, 32000);
	gMuteBus = 0; gSong.opt[OPT_MUTE] |= 2u;
	engRenderF(L, R, 60000); engAudition(0, 1.f); engRenderF(L, R, 6000);
	gMuteBus = 3; engRenderF(L, R, 34000); float revPost = rms(16000, 32000);
	gMuteBus = 0; gSong.opt[OPT_MUTE] &= (u8)~2u;
	printf("  reverb MUTE tail: PRE %.4f, POST %.5f\n", revPre, revPost);
	check(revPre > 0.01f && revPost < revPre * 0.05f && !broken(34000), "reverb PRE/POST mute");
	// True 1-bar stereo audio-buffer Snip Loop (LENGTH 1/1..1/128, LOOP, DEPTH, BAL)
	gSong.m[M_VERB] = 0; gSong.m[M_DLY] = 0; gSong.p[0][P_SEND] = 0; gSong.p[0][P_DECAY] = 0.85f;
	engSetBpm(120); engTransport(0); gSnipOn = 0; gSnipDiv = 5; gSnipDepth = 1.f; gSnipBal = 1.f;
	engRenderF(L, R, 60000);
	engAudition(0, 1.f); engRenderF(L, R, 4091);   // capture 1/16 slice filled with sustained kick body
	gSnipOn = 1; engRenderF(L, R, 60000);          // keep looping well past the dry kick's end
	float snipFull = rms(40000, 58000);
	gSnipDepth = 0.1f; engRenderF(L, R, 20000);
	float snipGated = rms(4000, 18000);
	gSnipDepth = 1.f; gSnipBal = 0.f; engRenderF(L, R, 20000);   // D63: 100% dry
	float snipDry = rms(4000, 18000);
	gSnipBal = 1.f; gSnipDiv = 10; engRenderF(L, R, 16000);      // 1/128 micro-loop live switch
	int snipOk = !broken(16000);
	gSnipOn = 0; engRenderF(L, R, 60000);
	float snipOff = rms(40000, 58000);
	printf("  SNIP LOOP rms: full %.4f, gated %.4f, dry %.5f, off %.5f\n", snipFull, snipGated, snipDry, snipOff);
	check(snipFull > 0.03f && snipGated < snipFull * 0.6f && snipDry < 0.001f && snipOff < 0.001f && snipOk, "audio-buffer SNIP LOOP (capture, DEPTH, BAL, 1/128)");
	return fails != 0;
}
