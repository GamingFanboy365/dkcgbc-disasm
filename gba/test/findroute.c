/* Find a way through a level of the original game.
 *   findroute GBCROM - LEVEL(hex) SECONDS OUT [SEED]
 * It starts a new game, enters the level, and tries random buttons from the
 * places reached so far (a save state each) until the save file has the level
 * as cleared. OUT gets the buttons, a byte for each turn of the game's main
 * loop. gcc -O2 -o findroute findroute.c -lmgba -lm */
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/config.h>
#include <mgba/internal/gb/gb.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
static void lg(struct mLogger*l,int cat,enum mLogLevel lv,const char*f,va_list a){}
static struct mLogger L={.log=lg};
static struct mCore*c; static struct GB*g; static size_t SS; static uint8_t*W,*H,*SR;
#define R(a) ((a)>=0xff80?H[(a)-0xff80]:W[(a)-0xc000])
#define R2(a) (R(a)|R((a)+1)<<8)
static unsigned long frames; static color_t buf[256*256];
static int lvl,file;
static int pass(int keys,int lim){ unsigned c0=R2(0xc336); c->setKeys(c,keys); int k=0; do{ c->runFrame(c); k++; frames++; }while(R2(0xc336)==c0&&k<lim); return k; }
struct cell { uint32_t key; uint8_t*st; int parent; uint8_t*in; int nin,len; int visits,room,x,y; };
static struct cell*C; static int n; 
#define HS (1<<18)
static int hash[HS]; static int hits[HS];
static int find(uint32_t k){ unsigned h=(k*2654435761u)>>14; while(hash[h]>=0&&C[hash[h]].key!=k)h=(h+1)&(HS-1); return h; }
static int rooms[64],nr,rcount[64];
static int room(unsigned e){ for(int i=0;i<nr;i++)if(rooms[i]==(int)e)return i; if(nr<63){rooms[nr]=e; return nr++;} return 63; }
static uint64_t rs=88172645463325252ull; static unsigned rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return rs>>11; }
static void save(uint8_t*p){ c->saveState(c,p); memcpy(p+SS,SR,0x2000); }
static void load(const uint8_t*p){ c->loadState(c,p); memcpy(SR,p+SS,0x2000); }
static int won(void){ return SR[0x1000+file*64+lvl]&7; }
int main(int ac,char**v){
  mLogSetDefaultLogger(&L); lvl=strtol(v[3],0,16); int secs=atoi(v[4]); if(ac>6)rs^=(uint64_t)atoi(v[6])*0x9E3779B97F4A7C15ull;
  c=mCoreFind(v[1]); c->init(c); mCoreInitConfig(c,NULL); struct mCoreOptions o={.useBios=false,.skipBios=true,.volume=0,.sampleRate=32768,.audioBuffers=1024}; mCoreConfigLoadDefaults(&c->config,&o); mCoreConfigSetDefaultValue(&c->config,"sgb.borders","0"); mCoreLoadConfig(c);
  c->setVideoBuffer(c,buf,256); mCoreLoadFile(c,v[1]); c->reset(c); g=c->board; SS=c->stateSize(c);
  uint8_t*b0=malloc(SS); W=g->memory.wram; H=g->memory.hram; SR=g->memory.sram;
  { int ok=0; for(int k=0;k<12000&&ok<90;k++){ int t=k%80,key=k<400?0:t<5?((k/80)%3==0?8:1):0; int gs=R(0xff84); if((gs==0x37||gs==0x49)&&R(0xc336)){ok++;key=0;}else ok=0; c->setKeys(c,key); c->runFrame(c);} if(ok<90)puts("no map"); c->saveState(c,b0); W=g->memory.wram; H=g->memory.hram; SR=g->memory.sram; }
  c->loadState(c,b0); W=g->memory.wram; H=g->memory.hram; SR=g->memory.sram; g->video.frameskip=100000;
  c->setKeys(c,0); { unsigned c1=R2(0xc336); while(R2(0xc336)==c1)c->runFrame(c); }
  file=R(0xc309)&3; 
#define P(a,x) c->rawWrite8(c,a,-1,x)
  P(0xc336,0);P(0xc337,4);P(0xc300,0x12);P(0xc301,0x34);P(0xc302,0x56); P(0xc30f,2); P(0xc30c,lvl); P(0xc303,0x96); P(0xc304,0x5f); P(0xff84,0x16);
  C=calloc(400000,sizeof*C); memset(hash,255,sizeof hash);
  static uint8_t in[200000]; int nin=0;
  /* into the level */
  int t=0; for(;t<400;t++){ unsigned c0=R2(0xc336); pass(0,400); int adv=(R2(0xc336)-c0)&15; while(adv-->0)in[nin++]=0; if(R(0xff84)==0x40&&t>60)break; }
  if(won()){printf("level %02x: already won?? file %d\n",lvl,file);}
  int lives=R(0xc31d); 
  #define PX R2(0xc814)
  #define PY R2(0xc81d)
  struct cell z={0}; z.st=malloc(SS+0x2000); save(z.st); z.in=malloc(nin); memcpy(z.in,in,nin); z.nin=z.len=nin; z.parent=-1; z.room=room(R2(0xc449)); rcount[z.room]++; z.x=PX;z.y=PY; z.key=1; C[n++]=z; hash[find(1)]=0;
  time_t t0=time(0); long rolls=0; int win=-1; static uint8_t snap[4][400000]; if(SS+0x2000>400000){puts("big");return 1;} int bestx=0; long lastnew=0;
  size_t mem=0;
  while(time(0)-t0<secs&&win<0){
    /* choose: newest cells and little-used ones first */
    int best=0; double bs=-1; for(int k=0;k<24;k++){ int i=rnd()%n; if(k<8&&n>200)i=n-1-rnd()%200; double s=(1.0/(1+C[i].visits))*(1+2.0*i/n)/sqrt(sqrt(1+rcount[C[i].room]))*(0.5+(rnd()%1000)/1000.0); if(s>bs){bs=s;best=i;} }
    struct cell*e=&C[best]; e->visits++; load(e->st); rolls++; int room0=e->room; nin=0; int since=0;
    int cur=best; int curnin=0; int pend=0; uint32_t pk=0; int pn=0,px=0,py=0,pr=0,pt=0;
    int mode=rnd()%10; int nact=3+rnd()%8;
    for(int a=0;a<nact;a++){
      int d=rnd()%100, dir = mode<5 ? (d<78?0x10:d<86?0x20:d<92?0x80:d<96?0x40:0) : mode<7 ? (d<70?0x20:d<82?0x10:d<90?0x80:d<96?0x40:0) : (d<30?0x10:d<50?0x20:d<72?0x40:d<90?0x80:0);
      if(rnd()%12==0)dir|= dir&0x30 ? (rnd()&1?0x40:0x80) : (rnd()&1?0x10:0x20);
      int ap=rnd()%4, bp=rnd()%4, len=4+rnd()%(rnd()%3?26:70), at=rnd()%len, al=1+rnd()%24;
      for(int i=0;i<len;i++){
        int k=dir; if(ap==1&&i>=at&&i<at+al)k|=1; else if(ap==2&&i%16<3)k|=1; else if(ap==3&&i<al)k|=1; if(bp==1)k|=2; else if(bp==2&&i%20<4)k|=2;
        int st=R(0xff84); if(st!=0x40)k=0;
        unsigned c0=R2(0xc336); int fr=pass(k,400); int adv=(R2(0xc336)-c0)&15; if(fr>=400)goto dead; while(adv-->0&&nin<190000)in[nin++]=k;
        if(won()){ win=n; struct cell q={0}; q.parent=cur; q.nin=nin-curnin; q.in=malloc(q.nin); memcpy(q.in,in+curnin,q.nin); C[n++]=q; goto done; }
        if(R(0xc31d)!=lives && ((R(0xc31d)+0x100-lives)&0xff)>0x80)goto dead;
        if(R(0xff84)==0x40&&(R(0xc443)&0x46))goto dead;
        st=R(0xff84); if(st!=0x40){ if(st==0x37||st==0x49||st==0x3a)goto dead; i--; if(nin-curnin>3000)goto dead; if(st!=0x40){len=len; } continue; }
        if(pend&&nin-pt>=24){ pend=0; int h=find(pk); if(hash[h]<0&&n<390000){ struct cell q={0}; q.key=pk; q.st=malloc(SS+0x2000); if(!q.st)goto done; mem+=SS+0x2000; memcpy(q.st,snap[0],SS+0x2000); q.parent=cur; q.nin=pn-curnin; q.in=malloc(q.nin+1); memcpy(q.in,in+curnin,q.nin); q.room=pr; q.x=px;q.y=py; q.len=C[cur].len+q.nin; rcount[pr]++; hash[h]=n; C[n]=q; cur=n; curnin=pn; n++; lastnew=rolls; } }
        if(!pend&&(R(0xc443)&8)==0){ int r=room(R2(0xc449)); int x=PX,y=PY; uint32_t key=2+((uint32_t)r<<24|(R(0xc30f)&8?1u<<23:0)|(uint32_t)(x/24&0x7ff)<<8|(y/24&0xff)); if(hash[find(key)]<0){ pend=1; pk=key; pn=nin; pt=nin; px=x;py=y;pr=r; save(snap[0]); } }
      }
    }
    dead:;
    if(rolls%2000==0){ fprintf(stderr,"%02x t%ld rolls %ld cells %d rooms %d frames %lu mem %zuM\n",lvl,(long)(time(0)-t0),rolls,n,nr,frames,mem>>20); if(mem>(3200ul<<20))break; }
  }
  done:;
  printf("level %02x: %s in %lds, %d cells, %d rooms, %lu frames, %ld rolls;",lvl,win>=0?"CLEARED":"not cleared",(long)(time(0)-t0),n,nr,frames,rolls);
  for(int r=0;r<nr;r++){ int x0=99999,x1=0,y0=99999,y1=0; for(int i=0;i<n;i++)if(C[i].room==r&&C[i].st){ if(C[i].x<x0)x0=C[i].x; if(C[i].x>x1)x1=C[i].x; if(C[i].y<y0)y0=C[i].y; if(C[i].y>y1)y1=C[i].y; } printf(" %04x:%d x%d-%d y%d-%d",rooms[r],rcount[r],x0,x1,y0,y1); } puts("");
  if(win>=0){ int ch[100000],m=0; for(int i=win;i>=0;i=C[i].parent)ch[m++]=i; FILE*f=fopen(v[5],"wb"); int tot=0; while(m--){ fwrite(C[ch[m]].in,1,C[ch[m]].nin,f); tot+=C[ch[m]].nin; } fclose(f); printf("  path %d passes (%.0f s of play)\n",tot,tot/59.7); }
  return 0; }
