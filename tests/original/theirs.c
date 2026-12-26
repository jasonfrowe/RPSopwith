/* SDL Sopwith, without a screen: a line for each step. See compare.py */
#include <stdio.h>
#include <stdlib.h>
#include "sw.h"
#include "swinit.h"
#include "swmain.h"
#include "swmove.h"
#include "swcollsn.h"
#include "swsymbol.h"
#include "keys.h"
int main(int c,char**v){ int seed=atoi(v[1]),m=atoi(v[2]),lv=atoi(v[3]),n=atoi(v[4]); rs=seed;
 GenerateSymbols(); playmode=m==0?PLAYMODE_NOVICE:m==1?PLAYMODE_SINGLE:PLAYMODE_COMPUTER; gamenum=lv; swinitlevel();
 static const int map[8]={K_FLAPU,K_FLAPD,K_ACCEL,K_DEACC,K_FLIP,K_SHOT,K_BOMB,K_HOME};
 for(int t=0;t<n;t++){ int q=nextkey(t),w=0; for(int i=0;i<8;i++) if(q>>i&1) w|=map[i];
  latest_player_commands[0][countmove%MAX_NET_LAG]=w; swmove(); if(restart_flag) break; swcollsn();
  OBJECTS*o=consoleplayer; int st=o->ob_state==FLYING?0:o->ob_state==STALLED?1:o->ob_state==FALLING?2:o->ob_state==CRASHED?3:4;
  int up=0; for(int i=0;i<NUM_FACTIONS;i++) up+=numtarg[i];
  unsigned gs=0; for(int x=0;x<3000;x++) gs=gs*31+ground[x];
  printf("%d st%d x%d.%d y%d.%d a%d o%d v%d g%d f%d r%d b%d sc%d t%d c%d gr%x\n",t,st,o->ob_x,o->ob_lx>>8&255,o->ob_y,o->ob_ly>>8&255,o->ob_angle,o->ob_orient&1,o->ob_speed,o->ob_accel,o->ob_life,o->ob_rounds,o->ob_bombs,o->ob_score.score,up,o->ob_crashcnt,gs);
  if(m==2) for(int i=1;i<4;i++) printf(" e%d %d,%d a%d",i,planes[i]->ob_x,planes[i]->ob_y,planes[i]->ob_angle); if(m==2)puts("");
 } }
