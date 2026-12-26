/* The same random hands for both games: PULL 1, PUSH 2, FASTER 4, SLOWER 8, FLIP 16, FIRE 32, BOMB 64, HOME 128 */
static unsigned rs; static unsigned rr(void){ rs = rs*1103515245u+12345u; return (rs>>16)&0x7fff; }
/* PULL 1 PUSH 2 FAST 4 SLOW 8 FLIP 16 FIRE 32 BOMB 64 HOME 128 */
static int hold, k;
static int nextkey(int t){ if(t==0){hold=0;k=0;} if(t<12) return t<5?4:1; if(hold--<=0){ hold=rr()%14; k=0; unsigned r=rr()%10; if(r<3)k|=1; else if(r<5)k|=2; if(rr()%5==0)k|=4; if(rr()%12==0)k|=8; if(rr()%4==0)k|=32; if(rr()%5==0)k|=64; if(rr()%14==0)k|=16; if(rr()%25==0){k=128;hold=60;} } int o=k; k&=~(16|128); return o; }
