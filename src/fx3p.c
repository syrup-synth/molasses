// Effects ported to plain C from open-source projects. All MIT licensed; the notices are in THIRD_PARTY_NOTICES.md.
//
// - Reverb and ensemble: Mutable Instruments Rings (rings/dsp/fx/reverb.h, ensemble.h, fx_engine.h),
//   Copyright 2014 Emilie Gillet. The same reverb runs in Elements and Clouds. Changes: float delay memory,
//   the LFOs in Hz at any sample rate, written out as plain C.
// - TapeHack2 and DeRez: Airwindows, Copyright (c) 2018 Chris Johnson. Changes: one sample at a time, single
//   precision, no dither; DeRez's bit-reduction loop replaced by the same rounding done in one step, and its rate
//   step held to one sample at most (at 32 kHz the original's step went past 1 and ran away).
// - Overdrive and Wavefolder: DaisySP, Copyright (c) 2020 Electrosmith, Corp. (SoftClip from Mutable's stmlib).
#include "fx3p.h"
#include "engine.h"

static float SRf = 32728.f, gOver = 32728.f / 44100.f;
static inline int flo(float x) { int i = (int)x; return (float)i > x ? i - 1 : i; }
static inline float softLimit(float x) { return x * (27.f + x * x) / (27.f + 9.f * x * x); }
static inline float softClip(float x) { return x < -3.f ? -1.f : x > 3.f ? 1.f : softLimit(x); }

// ================================================================ Mutable Instruments reverb (Rings / Elements)
#define RV_SIZE 65536   // room for the lines at up to ~96 kHz
static float rvBuf[RV_SIZE];
static int rvW, rvBase[10], rvN, rvL[10];   // rvL: RVL scaled to the running sample rate
static float rvMod1 = 6261.f, rvMod2 = 4460.f, rvDep1 = 50.f, rvDep2 = 40.f;
static const int RVL[10] = {150, 214, 319, 527, 2182, 2690, 4501, 2525, 2197, 6312};   // ap1..4, dap1a, dap1b, del1, dap2a, dap2b, del2
enum { AP1, AP2, AP3, AP4, DAP1A, DAP1B, DEL1, DAP2A, DAP2B, DEL2 };
static float rvAcc, rvPrev, rvLp1, rvLp2, rvLfo[2], rvLfoPh[2], rvLfoF[2];
static float rvTime = 0.7f, rvDiff = 0.625f, rvLpK = 0.7f;
static int rvClearPos;
#define RVAT(line, off) rvBuf[(rvW + rvBase[line] + (off)) & (RV_SIZE - 1)]
static inline void rvRead(int line, int off, float scale) { float r = off < 0 ? RVAT(line, rvL[line] - 1) : RVAT(line, off); rvPrev = r; rvAcc += r * scale; }
static inline void rvWrite(int line, float scale) { RVAT(line, 0) = rvAcc; rvAcc *= scale; }
static inline void rvWriteAP(int line, float scale) { rvWrite(line, scale); rvAcc += rvPrev; }
static inline void rvInterp(int line, float off, float scale) {
	int i = (int)off; float f = off - (float)i, a = RVAT(line, i), b = RVAT(line, i + 1), x = a + (b - a) * f;
	rvPrev = x; rvAcc += x * scale;
}
void mrvInit(float sr) {
	SRf = sr; gOver = sr / 44100.f; rvBase[0] = 0;
	float k = sr / 32728.f; if (k > 2.9f) k = 2.9f;   // the lengths are tuned at the 3DS rate: the same room at 44.1 / 48 kHz
	for (int i = 0; i < 10; i++) rvL[i] = (int)((float)RVL[i] * k + 0.5f);
	for (int i = 1; i < 10; i++) rvBase[i] = rvBase[i - 1] + rvL[i - 1] + 1;
	rvMod1 = 6261.f * k; rvMod2 = 4460.f * k; rvDep1 = 50.f * k; rvDep2 = 40.f * k;
	mm_set(rvBuf, 0, sizeof(rvBuf)); rvW = 0; rvN = 0; rvLp1 = rvLp2 = 0; rvClearPos = RV_SIZE;
	rvLfoPh[0] = rvLfoPh[1] = 0; rvLfoF[0] = 0.5f / sr * 32.f; rvLfoF[1] = 0.3f / sr * 32.f; rvLfo[0] = rvLfo[1] = 1.f;
}
void mrvPanic(void) {
	rvLp1 = rvLp2 = 0;
	rvClearPos = 0;   // incrementally zero rvBuf in small slices (no RT spike) while outputting silence
}
void mrvSet(float time, float diffusion, float lp) { rvTime = time; rvDiff = diffusion; rvLpK = lp; }
void mrvProcess(float in, float* outL, float* outR) {
	if (rvClearPos < RV_SIZE) {
		int end = rvClearPos + 64;
		if (end > RV_SIZE) end = RV_SIZE;
		for (int i = rvClearPos; i < end; i++) rvBuf[i] = 0.f;
		rvClearPos = end;
		*outL = 0.f; *outR = 0.f;
		return;
	}
	const float kap = rvDiff, klp = rvLpK, krt = rvTime;
	if (--rvW < 0) rvW += RV_SIZE;
	if ((rvW & 31) == 0) for (int k = 0; k < 2; k++) { rvLfoPh[k] += rvLfoF[k]; if (rvLfoPh[k] >= 1.f) rvLfoPh[k] -= 1.f; rvLfo[k] = mm_sin(rvLfoPh[k] * 6.2831853f + 1.5707963f); }
	float apout, wet;
	rvAcc = 0; rvPrev = 0;
	rvAcc += in * 0.2f + 1e-18f;   // Rings' input gain (+ a tiny DC: the tank's tail never reaches denormals)
	rvRead(AP1, -1, kap); rvWriteAP(AP1, -kap);
	rvRead(AP2, -1, kap); rvWriteAP(AP2, -kap);
	rvRead(AP3, -1, kap); rvWriteAP(AP3, -kap);
	rvRead(AP4, -1, kap); rvWriteAP(AP4, -kap);
	apout = rvAcc;
	// left half of the tank
	rvAcc = apout;
	rvInterp(DEL2, rvMod1 + rvDep1 * rvLfo[1], krt);
	rvLp1 += klp * (rvAcc - rvLp1); rvAcc = rvLp1;
	rvRead(DAP1A, -1, -kap); rvWriteAP(DAP1A, kap);
	rvRead(DAP1B, -1, kap); rvWriteAP(DAP1B, -kap);
	rvWrite(DEL1, 2.f);
	wet = rvAcc; rvAcc = 0; *outL = wet;
	// right half
	rvAcc = apout;
	rvInterp(DEL1, rvMod2 + rvDep2 * rvLfo[0], krt);
	rvLp2 += klp * (rvAcc - rvLp2); rvAcc = rvLp2;
	rvRead(DAP2A, -1, kap); rvWriteAP(DAP2A, -kap);
	rvRead(DAP2B, -1, -kap); rvWriteAP(DAP2B, kap);
	rvWrite(DEL2, 2.f);
	wet = rvAcc; rvAcc = 0; *outR = wet;
}

// ================================================================ Mutable Instruments ensemble (Rings)
#define EN_SIZE 4096
static float enBuf[EN_SIZE], enSin[4097], enPh1, enPh2, enInc1, enInc2, enScale = 1.f;
static int enW, enSinReady;
#define ENAT(base, off) enBuf[(enW + (base) + (off)) & (EN_SIZE - 1)]
static inline float enInterp(int base, float off) { int i = (int)off; float f = off - (float)i, a = ENAT(base, i), b = ENAT(base, i + 1); return a + (b - a) * f; }
void ensInit(float sr) {
	mm_set(enBuf, 0, sizeof(enBuf)); enW = 0; enPh1 = enPh2 = 0;
	if (!enSinReady) {
		for (int i = 0; i <= 4096; i++) enSin[i] = mm_sin(6.2831853f * (float)i / 4096.f);
		enSinReady = 1;
	}
	enInc1 = 1.57e-05f * 48000.f / sr; enInc2 = 1.37e-04f * 48000.f / sr;   // Rings' rates (written for 48 kHz)
	enScale = sr / 48000.f;
	if (enScale > 1.5f) enScale = 1.5f;
}
void ensProcess(float* l, float* r, float amount, float depth) {
	if (--enW < 0) enW += EN_SIZE;
	const int LB = 0, RB = 2048;
	float dry = 1.f - amount * 0.5f, d = depth * 128.f * enScale, ctr = 1024.f * enScale;
	enPh1 += enInc1; if (enPh1 >= 1.f) enPh1 -= 1.f;
	enPh2 += enInc2; if (enPh2 >= 1.f) enPh2 -= 1.f;
	int p1 = (int)(enPh1 * 4096.f), p2 = (int)(enPh2 * 4096.f);
	float a = d, b = d * 0.1f;
	float m1 = enSin[p1 & 4095] * a + enSin[p2 & 4095] * b;
	float m2 = enSin[(p1 + 1365) & 4095] * a + enSin[(p2 + 1365) & 4095] * b;
	float m3 = enSin[(p1 + 2730) & 4095] * a + enSin[(p2 + 2730) & 4095] * b;
	ENAT(LB, 0) = *l; ENAT(RB, 0) = *r;
	float wl = (enInterp(LB, m1 + ctr) + enInterp(LB, m2 + ctr) + enInterp(RB, m3 + ctr)) * 0.33f;
	float wr = (enInterp(RB, m1 + ctr) + enInterp(RB, m2 + ctr) + enInterp(LB, m3 + ctr)) * 0.33f;
	*l = wl * amount + *l * dry; *r = wr * amount + *r * dry;
}

// ================================================================ Airwindows DeRez
static float drIncA = 1.f, drIncB, drPos, drHeldL, drHeldR, drLastL, drLastR;
static inline float drQuant(float x, float inc) {   // DeRez's loop, in one step: rounds away from zero to a multiple of inc
	if (x > 0) { int k = (int)(x / inc); if ((float)k * inc < x) k++; return (float)k * inc; }
	if (x < 0) { int k = (int)(-x / inc); if ((float)k * inc < -x) k++; return -(float)k * inc; }
	return 0;
}
void derezProcess(float* l, float* r, float rate, float bits) {
	float A = 1.f - rate * 0.85f, B = 1.f - bits * 0.8f;   // knob 0 = DeRez's A, B at 1 (clean)
	float targetA = A * A * A + 0.0005f; if (targetA > 1.f) targetA = 1.f;
	float soften = (1.f + targetA) * 0.5f;
	float targetB = (1.f - B) * (1.f - B) * (1.f - B) * (1.f / 3.f);
	targetA /= gOver; if (targetA > 1.f) targetA = 1.f;   // below 44.1 kHz the original steps past a whole sample and runs away
	float inL = *l, inR = *r;
	drIncA = (drIncA * 999.f + targetA) * 0.001f;
	drIncB = (drIncB * 999.f + targetB) * 0.001f;
	drPos += drIncA;
	float oL = drHeldL, oR = drHeldR;
	if (drPos > 1.f) {
		drPos -= 1.f;
		drHeldL = drLastL * drPos + inL * (1.f - drPos); oL = oL * (1.f - soften) + drHeldL * soften;
		drHeldR = drLastR * drPos + inR * (1.f - drPos); oR = oR * (1.f - soften) + drHeldR * soften;
	}
	if (drIncB > 0.0005f) { oL = drQuant(oL, drIncB) * (1.f - drIncB); oR = drQuant(oR, drIncB) * (1.f - drIncB); }
	drLastL = inL; drLastR = inR;
	*l = oL; *r = oR;
}

// ================================================================ Airwindows TapeHack2 (the 2-sample "spacing" path: 32-48 kHz)
static float thAvgL[2], thAvgR[2], thPostL[2], thPostR[2], thLastL, thLastR; static int thPos;
float tapeSat(float x) {   // Airwindows' degenerate Taylor series for sin(): soft, warm, and it never folds over
	if (x > 2.305929f) x = 2.305929f; else if (x < -2.305929f) x = -2.305929f;
	float x2 = x * x, e = x * x2;
	x -= e * (1.f / 6.f); e *= x2; x += e * (1.f / 69.f); e *= x2; x -= e * (1.f / 2530.08f); e *= x2; x += e * (1.f / 224985.6f); e *= x2; x -= e * (1.f / 9979200.f);
	return x;
}
void tapeProcessBlock(float* l, float* r, int n, float drive) {
	if (drive <= 0.001f) return;
	float gain = (0.1f + drive * 0.25f) * 10.f;
	float wet = drive * 5.f > 1.f ? 1.f : drive * 5.f;
	float dry = 1.f - wet;
	float ogw = (0.9239f / (1.f + (gain - 1.f) * 0.3f)) * wet;   // Airwindows' output trim + make-down, hoisted per block
	float slK = 0.12f * gOver;
	for (int i = 0; i < n; i++) {
		float dl = l[i], dr = r[i], xl = dl * gain, xr = dr * gain;
		int p = thPos & 1;
		thAvgL[p] = xl; thAvgR[p] = xr;
		float darkL = (thAvgL[0] + thAvgL[1]) * 0.5f, darkR = (thAvgR[0] + thAvgR[1]) * 0.5f;
		float sL = (thLastL - xl) < 0 ? xl - thLastL : thLastL - xl; sL *= slK; if (sL > 1.f) sL = 1.f;
		sL = 1.f - (1.f - sL) * (1.f - sL);
		float sR = (thLastR - xr) < 0 ? xr - thLastR : thLastR - xr; sR *= slK; if (sR > 1.f) sR = 1.f;
		sR = 1.f - (1.f - sR) * (1.f - sR);
		xl = xl * (1.f - sL) + darkL * sL; thLastL = darkL;
		xr = xr * (1.f - sR) + darkR * sR; thLastR = darkR;
		xl = tapeSat(xl); xr = tapeSat(xr);
		thPostL[p] = xl; thPostR[p] = xr; thPos++;
		darkL = (thPostL[0] + thPostL[1]) * 0.5f; darkR = (thPostR[0] + thPostR[1]) * 0.5f;
		xl = xl * (1.f - sL) + darkL * sL; xr = xr * (1.f - sR) + darkR * sR;
		l[i] = xl * ogw + dl * dry; r[i] = xr * ogw + dr * dry;
	}
}
void tapeProcess(float* l, float* r, float drive) {
	tapeProcessBlock(l, r, 1, drive);
}
void fx3pReset(void) {
	drIncA = 1.f; drIncB = 0; drPos = 0; drHeldL = drHeldR = drLastL = drLastR = 0;
	thAvgL[0] = thAvgL[1] = thAvgR[0] = thAvgR[1] = 0;
	thPostL[0] = thPostL[1] = thPostR[0] = thPostR[1] = 0;
	thLastL = thLastR = 0; thPos = 0;
	enPh1 = enPh2 = 0;
}

// ================================================================ DaisySP Overdrive and Wavefolder
void odGains(float drive, float* pre, float* post) {   // DaisySP Overdrive::SetDrive (d in 0..1 so sq = d*(2-d) rises to 1)
	float d = drive < 0.05f ? 0.05f : drive > 1.f ? 1.f : drive;
	float d2 = d * d, ga = d * 0.5f, gb = d2 * d2 * d * 24.f;
	*pre = ga + (gb - ga) * d2;
	float sq = d * (2.f - d);
	*post = 1.f / softClip(0.33f + sq * (*pre - 0.33f));
}
float odRun(float x, float pre, float post) { return softClip(pre * x) * post; }
float foldProcess(float x, float gain) {
	x *= gain;
	int ft = flo((x + 1.f) * 0.5f);
	float sgn = (ft % 2 == 0) ? 1.f : -1.f;
	return sgn * (x - 2.f * (float)ft);
}

// ================================================================ the same two, anti-aliased (first-order ADAA)
// y = (F(x) - F(x1)) / (x - x1), F the shaper's antiderivative: the harmonics the shaper makes above Nyquist mostly
// stop folding back down, with no oversampling. Costs half a sample of delay. x1 holds the last input.
static float lnAcc(float x) {   // ln(x), x > 0, to ~1e-7: exponent split, then 2 atanh((m - 1) / (m + 1))
	union { float f; unsigned i; } u; u.f = x; int e = (int)((u.i >> 23) & 255) - 127; u.i = (u.i & 0x007FFFFFu) | 0x3F800000u;
	float m = u.f; if (m > 1.41421356f) { m *= 0.5f; e++; }
	float z = (m - 1.f) / (m + 1.f), z2 = z * z;
	return 2.f * z * (1.f + z2 * (1.f / 3.f + z2 * (1.f / 5.f + z2 * (1.f / 7.f + z2 * (1.f / 9.f))))) + (float)e * 0.69314718f;
}
static float softClipF(float x) {   // the antiderivative of softClip, 0 at 0
	float a = x < 0 ? -x : x;
	if (a < 3.f) return x * x * (1.f / 18.f) + (4.f / 3.f) * lnAcc(1.f + x * x * (1.f / 3.f));
	return a - 3.f + 0.5f + (4.f / 3.f) * 1.38629436f;   // F(3) = 1/2 + 4/3 ln 4
}
float odRunA(float x, float pre, float post, float* x1) {
	float u = pre * x, u1 = *x1, d = u - u1, y; *x1 = u;
	if (u >= 3.f && u1 >= 3.f) return post;   // both in the flat part (and big: no difference of large Fs)
	if (u <= -3.f && u1 <= -3.f) return -post;
	if (d > 1e-3f || d < -1e-3f) y = (softClipF(u) - softClipF(u1)) / d;
	else y = softClip((u + u1) * 0.5f);
	return y * post;
}
static float foldF(float x) {   // the antiderivative of the triangle fold (period 4, 0 at the odd integers)
	float t = x + 1.f; t -= 4.f * (float)flo(t * 0.25f); t -= 1.f;   // into [-1, 3)
	return t < 1.f ? 0.5f * t * t - 0.5f : 2.f * t - 0.5f * t * t - 1.5f;
}
float foldProcessA(float x, float gain, float* x1) {
	float u = x * gain, u1 = *x1, d = u - u1; *x1 = u;
	if (d > 1e-3f || d < -1e-3f) return (foldF(u) - foldF(u1)) / d;
	return foldProcess((u + u1) * 0.5f, 1.f);
}
