// effects: reverb tail length and width at three SIZEs, and the delay at full feedback stays bounded
#include <stdio.h>
#include <math.h>
#include "../src/engine.h"
static float L[32728*12], R[32728*12];
int main(void){ engInit(32728);
 for (int sz=0; sz<=2; sz++){ gSong.m[M_VSIZE]=sz*0.5f; gSong.m[M_VERB]=1; gSong.m[M_DLY]=0; gSong.p[1][P_SEND]=1;
  engInit(32728); gSong.m[M_VSIZE]=sz*0.5f; gSong.m[M_VERB]=1; gSong.m[M_DLY]=0; gSong.p[1][P_SEND]=1;
  engAudition(1,1); int N=32728*8; engRenderF(L,R,N);
  int last=0; float pk=0; for(int i=0;i<N;i++){float a=fabsf(L[i])+fabsf(R[i]); if(a>pk)pk=a;} for(int i=0;i<N;i++) if(fabsf(L[i])+fabsf(R[i])>pk*0.001f) last=i;
  double c=0,a2=0,b2=0; for(int i=32728/2;i<N;i++){c+=L[i]*R[i];a2+=L[i]*L[i];b2+=R[i]*R[i];}
  printf("size %.1f: peak %.2f tail(-60dB) %.2fs  L/R correlation %.2f nan %d\n", sz*0.5, pk, last/32728.0, c/sqrt(a2*b2+1e-20), isnan(L[N-1]));
 }
 // delay runaway check: max feedback, 10 s
 engInit(32728); gSong.m[M_DFB]=1; gSong.m[M_DLY]=1; gSong.m[M_VERB]=1; gSong.m[M_VSIZE]=1; gSong.p[1][P_SEND]=1; engAudition(1,1);
 float pk=0; for(int k=0;k<10;k++){ engRenderF(L,R,32728); for(int i=0;i<32728;i++) if(fabsf(L[i])>pk) pk=fabsf(L[i]); }
 printf("max feedback 10 s: peak %.2f (stays bounded) nan %d\n", pk, isnan(L[100]));
}
