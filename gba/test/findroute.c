/* Find a way through a level, on the original game: Go-Explore. It keeps a save
 * state for every new place and plays random moves from there.
 *   findroute GBCROM x LEVEL(hex) SECONDS OUT [SEED]
 * OUT gets a byte of buttons for every pass of the game's main loop, for playroute.
 * No route is found every time: try other seeds. Settings, in the environment:
 *   EX, EY  the level's exit (dw x, y, ObjInit_LevelExit_* in the object lists)
 *   PHASE=1 the time counts as part of a place; needed where things move
 *   WATER=1 vertical levels: distances to the exit go round the walls
 *   BS=slot bosses: the object slot whose BOSS_HITS counts (24-27); 99 for King K. Rool
 *   G=16    size of a place in pixels (24; 16 is better for bosses)
 *   GND=1, SURV=30, RIDE=7, FW=2, TW=600   moving platforms: keep places where the
 *           Kong stands and is still there SURV passes later, RIDE in 10 tries stand
 *           still, FW is the worth of fuel, TW of having both Kongs
 *   PART=file  if none is found, write the way to the best place, and pictures of it
 * gcc -O2 -o findroute findroute.c -lmgba -lm */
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
static int EWATER=0,G=24,phase=0,BS=0;
static int FW=1,TW=60,EX=0,EY=0,surv=24,gnd=0; static int krool(void); static int fuel(void);
#define HITS (BS==99?krool():BS&&R(0xc800+BS*64)?R(0xc82e +BS*64)&15:0)

struct cell { int hp,go; int two; uint32_t key; uint8_t*st; int parent; uint8_t*in; int nin,len; int visits,room,x,y; };
static struct cell*C; static int n; 
#define HS (1<<18)
static int hash[HS]; static int hits[HS];
static int find(uint32_t k){ unsigned h=(k*2654435761u)>>14; while(hash[h]>=0&&C[hash[h]].key!=k)h=(h+1)&(HS-1); return h; }
static int rooms[64],nr,rcount[64];
static int room(unsigned e){ for(int i=0;i<nr;i++)if(rooms[i]==(int)e)return i; if(nr<63){rooms[nr]=e; return nr++;} return 63; }
static uint64_t rs=88172645463325252ull; static unsigned rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return rs>>11; }
static int kred(void){ if(BS!=99)return 0; for(int i=1;i<32;i++)if(R(0xc800+i*64)&&R(0xc801+i*64)==10){ int h=R2(0xc802+i*64); if(h>=0x5141&&h<0x5440)return 1; } return 0; }
static int krool(void){ if(kred())return 8; for(int i=1;i<32;i++)if(R(0xc800+i*64)&&R(0xc801+i*64)==10){ int h=R2(0xc802+i*64); if(h>=0x4b87&&h<0x5090){int v=R(0xc82e +i*64); if(R(0xc310)&8)v++; return v>10?11:1+v;} if(h>=0x5090&&h<0x50f8)return 8; if(h>=0x50f8&&h<0x5141)return 12; } return 0; }
static int fuel(void){ if(!gnd)return 0; for(int i=1;i<32;i++)if(R(0xc800+i*64)&&R(0xc801+i*64)==10){int h=R2(0xc802+i*64); if(h>=26468&&h<26643)return R2(0xc830+i*64)&0xfff;} return 0; }
static void save(uint8_t*p){ c->saveState(c,p); memcpy(p+SS,SR,0x2000); }
static void load(const uint8_t*p){ c->loadState(c,p); memcpy(SR,p+SS,0x2000); g->video.frameskip=100000; g->video.frameskipCounter=100000; }
static int won(void){ return SR[0x1000+file*64+lvl]&7; }
/* distance to the exit through the open places of a vertical map, in steps of 8 pixels */
#define DW 256
#define DH 512
static int *D; static uint8_t *OPEN;
static int bodyfree(int x,int y){ return OPEN[y*DW+x]; }
static void flood(void){
  D=malloc(DW*DH*4); OPEN=calloc(DW*DH,1); int tb=H[6];
  const uint8_t*rom=g->memory.rom;
  for(int y=0;y<DH;y++)for(int x=0;x<DW;x++){ int row=y>>2,col=x>>2; int t=W[(row>=64?7:3)*0x1000+(row&63)*64+col]; int o=1;
    if(t){ int v=rom[tb*0x4000+(((x&3)*8+4)<<8|t)]; if(v&0x20)o=!(v&1); else o=(y&3)*8+4<(v&31); } OPEN[y*DW+x]=o; }
  for(int i=0;i<DW*DH;i++)D[i]=1<<28;
  static int q[DW*DH*16]; int qh=0,qt=0; static uint8_t inq[DW*DH];
  for(int u=0;u<6;u++){int e=(EY/8-u)*DW+EX/8; if(e>=0&&OPEN[e]){D[e]=0; q[qt++]=e; inq[e]=1;}}
  const int QN=DW*DH*16;
  while(qh!=qt){ int c0=q[qh]; qh=(qh+1)%QN; inq[c0]=0; int x=c0%DW,y=c0/DW; for(int d=0;d<4;d++){ int nx=x+(d==0)-(d==1),ny=y+(d==2)-(d==3); if(nx<0||ny<0||nx>=DW||ny>=DH)continue; int k=ny*DW+nx; 
      int w=8; for(int a=-1;a<2;a++)for(int b=-1;b<2;b++){int u=nx+a,v=ny+b; if(u<0||v<0||u>=DW||v>=DH||!OPEN[v*DW+u]){w=20;}} if(!OPEN[k])w=1500; if(D[c0]+w<D[k]){D[k]=D[c0]+w; if(!inq[k]){inq[k]=1;q[qt]=k;qt=(qt+1)%QN;}} } }
}
static void dump(const char*p){ FILE*f=fopen(p,"wb"); fprintf(f,"P6 %d %d 255\n",DW,DH); for(int i=0;i<DW*DH;i++){ int d=D[i]; unsigned char c[3]={OPEN[i]?(d<(1<<28)?255-(d/40)%200:120):0,OPEN[i]&&d<(1<<28)?200:0,OPEN[i]?(d<(1<<28)?0:200):0}; for(int k=0;k<n;k++); fwrite(c,1,3,f);} fclose(f);}
static int dist(int x,int y){ if((unsigned)y>=DH*8||(unsigned)x>=DW*8)return 900000; int b=1<<28; for(int dy=0;dy<4;dy++){ int yy=y/8-dy; if(yy<0)break; int v=D[yy*DW+x/8]; if(v<b)b=v; } return b>900000?900000:b; }
int main(int ac,char**v){
  mLogSetDefaultLogger(&L); lvl=strtol(v[3],0,16); int secs=atoi(v[4]); if(getenv("G"))G=atoi(getenv("G")); phase=getenv("PHASE")!=0; if(getenv("BS"))BS=atoi(getenv("BS")); EWATER=getenv("WATER")!=0; gnd=getenv("GND")!=0; if(getenv("FW"))FW=atoi(getenv("FW")); if(getenv("TW"))TW=atoi(getenv("TW")); if(getenv("SURV"))surv=atoi(getenv("SURV")); if(getenv("EX")){EX=atoi(getenv("EX"));EY=atoi(getenv("EY"));} if(ac>6)rs^=(uint64_t)atoi(v[6])*0x9E3779B97F4A7C15ull;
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
  struct cell z={0}; z.st=malloc(SS+0x2000); save(z.st); z.in=malloc(nin); memcpy(z.in,in,nin); z.nin=z.len=nin; z.parent=-1; z.room=room(R2(0xc449)); rcount[z.room]++; z.x=PX;z.y=PY;if(EWATER)flood(); z.go=EWATER?-dist(z.x,z.y):EX?-abs(z.x-EX):z.x; if(getenv("DUMP")){dump(getenv("DUMP"));} if(EWATER)fprintf(stderr,"start %d,%d dist %d\n",z.x,z.y,-z.go); z.key=1; C[n++]=z; hash[find(1)]=0;
  if(getenv("SLOTS")){ for(int q=0;q<atoi(getenv("SLOTS"));q++)pass(0,400); for(int i=1;i<32;i++)if(R(0xc800+i*64))printf(" [%d %02x:%04x 2e=%02x x%d y%d]",i,R(0xc801+i*64),R2(0xc802+i*64),R(0xc82e +i*64),R2(0xc814+i*64),R2(0xc81d+i*64)); puts(""); return 0; }
  time_t t0=time(0); long rolls=0; int win=-1; static uint8_t snap[4][400000]; if(SS+0x2000>400000){puts("big");return 1;} int bestx=0; long lastnew=0;
  size_t mem=0;
  while(time(0)-t0<secs&&win<0){
    /* choose: newest cells and little-used ones first */
    int best=0; double bs=-1; int dirn=BS?9:rnd()%10; int lastroom=C[n-1].room; for(int k=0;k<40;k++){ int i=rnd()%n; if(k<8&&n>200)i=n-1-rnd()%200; struct cell*q=&C[i]; double s=(BS?pow(5,q->hp):1)/(1+q->visits)*(q->two?2.0:1)/sqrt(sqrt(1+rcount[q->room]))*(0.5+(rnd()%1000)/1000.0);
      if(dirn<6)s=(q->go+(q->two?TW:0)-q->visits*(dirn<3?12:40)+(int)(rnd()%80))+1000000; else if(dirn==6&&!EWATER)s=(200000-q->y-q->visits*30+(int)(rnd()%60)); if(s>bs){bs=s;best=i;} }
    if(dirn<4&&n>50){ /* the furthest there is, less the often tried */ static int cache[64],cn; static long at=-1; if(at<0||rolls-at>20){at=rolls;cn=0; for(int k=0;k<64;k++){int bi=-1;double b2=-1e12; for(int i=0;i<n;i++){ if(C[i].visits>100000)continue; double sc=C[i].go+(C[i].two?TW:0)-C[i].visits*10.0; if(sc>b2){int dup=0; for(int z=0;z<cn;z++)if(cache[z]==i)dup=1; if(!dup){b2=sc;bi=i;}} } if(bi<0)break; cache[cn++]=bi; if(n>6000&&k>20)break; } } best=cache[rnd()%cn]; }
    struct cell*e=&C[best]; e->visits++; load(e->st); rolls++; int room0=e->room; nin=0; int since=0;
    static int p2,ph,pf; int cur=best; int curnin=0; int pend=0; uint32_t pk=0; int pn=0,px=0,py=0,pr=0,pt=0;
    int mode=BS?rnd()%7:rnd()%10; if(BS&&rnd()%3==0)mode=7; int nact=3+rnd()%8; int ride=getenv("RIDE")&&rnd()%10<atoi(getenv("RIDE"));
    for(int a=0;a<nact;a++){
      int d=rnd()%100, dir = mode<5 ? (d<78?0x10:d<86?0x20:d<92?0x80:d<96?0x40:0) : mode<7 ? (d<70?0x20:d<82?0x10:d<90?0x80:d<96?0x40:0) : (d<30?0x10:d<50?0x20:d<72?0x40:d<90?0x80:0);
      if(rnd()%12==0)dir|= dir&0x30 ? (rnd()&1?0x40:0x80) : (rnd()&1?0x10:0x20);
      int tap=0; if(ride){ if(rnd()%10<7)dir=0; else {dir=rnd()%5<3?0x10:0x20; tap=1;} } int ap=ride&&rnd()%10<5?0:rnd()%4, bp=rnd()%4, len=4+rnd()%(rnd()%3?26:70), al=1+rnd()%24; if(tap)len=3+rnd()%14; int at=rnd()%len;
      for(int i=0;i<len;i++){
        int k=dir; if(ap==1&&i>=at&&i<at+al)k|=1; else if(ap==2&&i%16<3)k|=1; else if(ap==3&&i<al)k|=1; if(bp==1)k|=2; else if(bp==2&&i%20<4)k|=2;
        int st=R(0xff84); if(st!=0x40)k=0;
        unsigned c0=R2(0xc336); int fr=pass(k,400); int adv=(R2(0xc336)-c0)&15; if(fr>=400)goto dead; while(adv-->0&&nin<190000)in[nin++]=k;
        if(won()){ win=n; struct cell q={0}; q.parent=cur; q.nin=nin-curnin; q.in=malloc(q.nin); memcpy(q.in,in+curnin,q.nin); C[n++]=q; goto done; }
        if(R(0xc31d)!=lives && ((R(0xc31d)+0x100-lives)&0xff)>0x80)goto dead;
        if(R(0xff84)==0x40&&(R(0xc443)&0x46))goto dead;
        st=R(0xff84); if(st!=0x40){ if(st==0x37||st==0x49||st==0x3a)goto dead; i--; if(nin-curnin>3000)goto dead; if(st!=0x40){len=len; } continue; }
        if(pend&&nin-pt>=surv){ pend=0; if(gnd&&(int)PY>py+70)continue; int h=find(pk); if(hash[h]<0&&n<390000){ struct cell q={0}; q.key=pk; q.st=malloc(SS+0x2000); if(!q.st)goto done; mem+=SS+0x2000; memcpy(q.st,snap[0],SS+0x2000); q.parent=cur; q.nin=pn-curnin; q.in=malloc(q.nin+1); memcpy(q.in,in+curnin,q.nin); q.room=pr; q.two=p2; q.go=EWATER?-dist(px,py):EX?-abs(px-EX)+pf*FW/2:px; q.hp=ph; q.x=px;q.y=py; q.len=C[cur].len+q.nin; rcount[pr]++; hash[h]=n; C[n]=q; cur=n; curnin=pn; n++; lastnew=rolls; } }
        if(!pend&&(R(0xc443)&8)==0&&(!gnd||R2(0xc802)==19199)){ int r=room(R2(0xc449)); int x=PX,y=PY; uint32_t key=2+((uint32_t)((BS?HITS:gnd?fuel()>>7:r)&15)<<28|(uint32_t)(R(0xc30f)&2)<<26|(R(0xc30f)&8?1u<<26:0)|(phase?(uint32_t)(R2(0xc336)>>5&3)<<24:0)|(uint32_t)((BS?((R2(0xc336)>>5&31)<<5|(kred()?R2(0xc336)>>10&31:x/G&31)):x/G)&0x3ff)<<8|(y/G&0xff)); if(hash[find(key)]<0){ pend=1; pk=key; pn=nin; pt=nin; px=x;py=y;pr=r;p2=R(0xc30f)&10?1:0;ph=HITS;pf=fuel(); save(snap[0]); } }
      }
    }
    dead:;
    if(rolls%2000==0){ if(EWATER){int bg=-1<<28,bi=0,un=0; for(int i=0;i<n;i++){if(C[i].st&&C[i].go>bg){bg=C[i].go;bi=i;} if(C[i].go<=-900000)un++;} fprintf(stderr,"best dist %d at %d,%d; %d of %d cells in walls\n",-bg,C[bi].x,C[bi].y,un,n);} fprintf(stderr,"%02x t%ld rolls %ld cells %d rooms %d frames %lu mem %zuM\n",lvl,(long)(time(0)-t0),rolls,n,nr,frames,mem>>20); if(mem>(3200ul<<20))break; }
  }
  done:;
  {int mh=0; for(int i=0;i<n;i++)if(C[i].hp>mh)mh=C[i].hp; printf("[hits %d] ",mh);} printf("level %02x: %s in %lds, %d cells, %d rooms, %lu frames, %ld rolls;",lvl,win>=0?"CLEARED":"not cleared",(long)(time(0)-t0),n,nr,frames,rolls);
  for(int r=0;r<nr;r++){ int x0=99999,x1=0,y0=99999,y1=0; for(int i=0;i<n;i++)if(C[i].room==r&&C[i].st){ if(C[i].x<x0)x0=C[i].x; if(C[i].x>x1)x1=C[i].x; if(C[i].y<y0)y0=C[i].y; if(C[i].y>y1)y1=C[i].y; } printf(" %04x:%d x%d-%d y%d-%d",rooms[r],rcount[r],x0,x1,y0,y1); } puts("");
  if(gnd&&getenv("FMAP")){ static int best[2][256],cnt[2][256]; for(int i=0;i<n;i++)if(C[i].st&&C[i].x<12000){ int f=(C[i].go+abs(C[i].x-EX))*2/FW,q=C[i].x/200,t=C[i].two; cnt[t][q]++; if(f>best[t][q])best[t][q]=f; } for(int t=0;t<2;t++){ printf("%s: ",t?"both":"one"); for(int q=20;q<50;q++)if(cnt[t][q])printf("%d:%d(%d) ",q*200,best[t][q],cnt[t][q]); puts(""); } }
  if(win<0&&getenv("PART")){ double b=-1e12; for(int i=0;i<n;i++)if(C[i].st){double q=BS?C[i].hp*1000.0+i*1e-4:C[i].go; if(q>b){b=q;win=i;}} v[5]=getenv("PART"); printf("part: x%d y%d hp%d\n",C[win].x,C[win].y,C[win].hp); if(C[win].st){ load(C[win].st); g->video.frameskip=0; g->video.frameskipCounter=0; for(int k=0;k<6;k++){ for(int j=0;j<(k?25:2);j++)pass(0,400); char nm[200]; sprintf(nm,"%s.%d.ppm",getenv("PART"),k); FILE*f=fopen(nm,"wb"); fprintf(f,"P6 160 144 255\n"); for(int y=0;y<144;y++)for(int x=0;x<160;x++){ unsigned p=buf[y*256+x]; unsigned char q[3]={p,p>>8,p>>16}; fwrite(q,1,3,f);} fclose(f);} } }
  if(win>=0){ int ch[100000],m=0; for(int i=win;i>=0;i=C[i].parent)ch[m++]=i; FILE*f=fopen(v[5],"wb"); int tot=0; while(m--){ fwrite(C[ch[m]].in,1,C[ch[m]].nin,f); tot+=C[ch[m]].nin; } fclose(f); printf("  path %d passes (%.0f s of play)\n",tot,tot/59.7); }
  return 0; }
