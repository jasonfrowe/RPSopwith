/* Our war, without a screen: a line for each step, as theirs.c's */
#include <stdio.h>
#include <stdlib.h>
#include "../../src/sim.c"
#include "keys.h"
void gfx_blast(uint8_t a,int16_t b,int16_t c){} void gfx_dug(int16_t a,uint8_t b){} void gfx_splash(uint8_t a){} void gfx_clear_fx(void){}
void sfx_play(uint8_t a,uint8_t b){} void sfx_stop(uint8_t a){} void engine_stop(void){} _Bool sfx_quiet;
/* The title's war, as the 6502 plays it: main.c's sim_hash after so many steps */
static int demo(int n){ uint32_t h=0; sim_start(DEMO,0); while(steps<n){ sim_step(0); for(int i=0;i<PLANES;i++) h=(h<<5|h>>27)^(uint16_t)o_x[i]^((uint32_t)(uint16_t)o_y[i]<<16); } printf("%08x\n",h); return 0; }
int main(int c,char**v){ if(c==2) return demo(atoi(v[1])); int seed=atoi(v[1]),m=atoi(v[2]),lv=atoi(v[3]),n=atoi(v[4]); rs=seed; sim_start(m,lv);
 for(int t=0;t<n;t++){ int q=nextkey(t); static const int od[4]={0,3,1,2};  sim_step(q); if(level_over)break;
  unsigned gs=0; for(int x=0;x<3000;x++) gs=gs*31+ground[x];
  printf("%d st%d x%d.%d y%d.%d a%d o%d v%d g%d f%d r%d b%d sc%d t%d c%d gr%x\n",t,o_state[0],o_x[0],o_lx[0],o_y[0],o_ly[0],o_angle[0],o_orient[0]&1,p_speed[0],p_accel[0],p_fuel[0],p_rounds,p_bombs,(int)score,targets_left+ours_left,crashes,gs);
  if(m==2) for(int i=1;i<4;i++) {int q=od[i];printf(" e%d %d,%d a%d",i,o_x[q],o_y[q],o_angle[q]);}; if(m==2)puts("");
 } }
