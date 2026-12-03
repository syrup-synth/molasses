// Effects ported from open-source projects (MIT; see THIRD_PARTY_NOTICES.md):
//   Mutable Instruments (Emilie Gillet): the Rings / Elements reverb and the Rings ensemble
//   Airwindows (Chris Johnson): TapeHack2 (tape saturation) and DeRez (sample rate and bit reduction)
//   DaisySP (Electrosmith): Overdrive and Wavefolder
// Plain C, no libc, float buffers.
#ifndef MOLASSES_FX3P_H
#define MOLASSES_FX3P_H

void mrvInit(float sr);
void mrvPanic(void);
void mrvSet(float time, float diffusion, float lp);              // Rings ranges: time 0..~0.99, diffusion ~0.625, lp ~0.7
void mrvProcess(float in, float* outL, float* outR);             // one sample in (the send), the wet out

void ensInit(float sr);
void ensProcess(float* l, float* r, float amount, float depth);  // in place, one stereo sample

void derezProcess(float* l, float* r, float rate, float bits);   // rate, bits 0..1 (0 = off)
void tapeProcess(float* l, float* r, float drive);               // drive 0..1 (0 = off)
void tapeProcessBlock(float* l, float* r, int n, float drive);   // block version (hoists per-sample divides)
void fx3pReset(void);                                            // reset small scalar states (no large memset)

void odGains(float drive, float* pre, float* post);              // DaisySP overdrive: drive 0..1 -> its gains
float odRun(float x, float pre, float post);
float odRunA(float x, float pre, float post, float* x1);        // the same, anti-aliased (ADAA): x1 is per-instance state
float foldProcessA(float x, float gain, float* x1);
float foldProcess(float x, float gain);                          // DaisySP wavefolder
float tapeSat(float x);                                          // Airwindows' sine-series saturation (one sample)

#endif
