/* Start the GBA version as a flash cartridge might.
 *   coldstart GBAROM OUTPREFIX MODE [KEYS HELD AT THE START, hex; Select is 4]
 * MODE: clean     as emulators do, all memory empty
 *       dirty     random memory and registers; display, DMA, timers, sound and interrupts left on
 *       slowcart  wrong data from the cartridge whenever the fast timing is set
 * It goes through the menus, saves pictures, and says how much stack was used.
 * KEEP=1 keeps the save file OUTPREFIX.sav that is there.
 * gcc -O2 -o coldstart coldstart.c -lmgba */
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/config.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/arm/arm.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
static void lg(struct mLogger*l,int cat,enum mLogLevel lv,const char*f,va_list a){ if(lv&(mLOG_FATAL|mLOG_ERROR|mLOG_GAME_ERROR)){static int n; if(n++<8){vprintf(f,a);puts("");}} }
static struct mLogger L={.log=lg};
static struct GBA*G; static uint32_t (*l32)(struct ARMCore*,uint32_t,int*); static uint32_t (*lm)(struct ARMCore*,uint32_t,int,enum LSMDirection,int*); static long bad;
static int fast(uint32_t a){ return a>=0x08000000&&a<0x0e000000&&(G->memory.io[0x204>>1]&0x1c)!=0; }
static uint32_t my32(struct ARMCore*c,uint32_t a,int*w){ uint32_t x=l32(c,a,w); if(fast(a)&&!(++bad%5))x^=0x00400000; return x; }
static uint32_t mym(struct ARMCore*c,uint32_t a,int m,enum LSMDirection d,int*w){ int f=fast(a); uint32_t r=lm(c,a,m,d,w); if(f&&(++bad%3==0))c->gprs[3]^=0x10; return r; }
int main(int c,char**v){ mLogSetDefaultLogger(&L); struct mCore*k=mCoreFind(v[1]); k->init(k); mCoreInitConfig(k,NULL); struct mCoreOptions o={.useBios=false,.skipBios=true,.volume=256,.sampleRate=32768,.audioBuffers=1024,.logLevel=mLOG_FATAL|mLOG_ERROR|mLOG_GAME_ERROR}; mCoreConfigLoadDefaults(&k->config,&o); mCoreConfigSetDefaultValue(&k->config,"idleOptimization","ignore"); mCoreLoadConfig(k);
  color_t*b=calloc(256*256,4); k->setVideoBuffer(k,b,256); if(!mCoreLoadFile(k,v[1]))return 1; { char s[300]; snprintf(s,300,"%s.sav",v[2]); struct VFile*f=VFileOpen(s,O_CREAT|O_RDWR|(getenv("KEEP")?0:O_TRUNC)); k->loadSave(k,f);} k->reset(k); struct GBA*g=k->board; int hold=c>4?strtol(v[4],0,16):0;
  if(!strcmp(v[3],"dirty")){ srand(7); 
    for(unsigned a=0;a<0x40000;a+=4)k->rawWrite32(k,0x02000000+a,-1,rand()*2654435761u); for(unsigned a=0;a<0x7f00;a+=4)k->rawWrite32(k,0x03000000+a,-1,rand()*2654435761u);
    k->busWrite16(k,0x04000000,0x0080); for(unsigned a=0;a<0x18000;a+=4)k->busWrite32(k,0x06000000+a,rand()*2654435761u); for(unsigned a=0;a<0x400;a+=4){k->busWrite32(k,0x05000000+a,rand()*2654435761u);k->busWrite32(k,0x07000000+a,rand()*2654435761u);}
    static const struct{unsigned a,x;}io[]={{0x08,0x1f4f},{0x0a,0x1c43},{0x0c,0x5fc1},{0x0e,0x4002},{0x10,77},{0x12,33},{0x28,0x1234},{0x40,0x20c0},{0x42,0x1080},{0x44,0x2060},{0x46,0x3070},{0x48,0x3f12},{0x4a,0x2f3f},{0x4c,0x3333},{0x50,0x3fff},{0x52,0x0808},{0x54,0x000c},
      {0x84,0x80},{0x80,0xff77},{0x82,0xbb0e},{0x88,0x4200},{0x62,0xf7c0},{0x64,0x8400},{0x68,0xf780},{0x6c,0x8300},{0x70,0x00e0},{0x78,0xf700},{0x7c,0x8022},
      {0x100,0xff00},{0x102,0xc0},{0x104,0xfc00},{0x106,0xc0},{0x108,0xf000},{0x10a,0xc3},{0x10c,0},{0x10e,0xc0},
      {0xb0,0},{0xb2,0x0200},{0xb4,0x14},{0xb6,0x0400},{0xb8,2},{0xba,0xa240}, /* a DMA0 to the scroll registers at the end of each line */
      {0x132,0xc3ff},{0x204,0x4014},{0x200,0x3fff},{0x04,0x5038},{0x00,0x7f44},{0x208,1}};
    for(int i=0;i<sizeof io/sizeof*io;i++)k->busWrite16(k,0x04000000+io[i].a,io[i].x);
    struct ARMCore*cpu=g->cpu; for(int i=0;i<13;i++)cpu->gprs[i]=rand()*2654435761u; for(int i=0;i<6;i++){cpu->bankedRegisters[i][0]=rand()*2654435761u;cpu->bankedRegisters[i][1]=rand()*2654435761u;} cpu->gprs[13]=0x02020000;  
    /* the menu's own interrupt handler: gone, points into RAM that is now random; as loaders do, start with a jump */
  }
  G=g; if(!strcmp(v[3],"slowcart")){ l32=g->cpu->memory.load32; lm=g->cpu->memory.loadMultiple; g->cpu->memory.load32=my32; g->cpu->memory.loadMultiple=mym; }
  for(unsigned a=0x03007400;a<0x03007fa0;a+=4)k->rawWrite32(k,a,-1,0x5a5aa5a5);
  int fr=0; char n[300]; double pw=0; for(;fr<1500;fr++){ int key=fr<700?0:fr%80<5?((fr/80)%3==0?8:1):0; k->setKeys(k,fr<40?hold:key); k->runFrame(k); if(fr==250||fr==620||fr==1100||fr==1499||fr==30){ snprintf(n,300,"%s_%04d.ppm",v[2],fr); FILE*q=fopen(n,"wb"); fprintf(q,"P6 240 160 255\n"); for(int y=0;y<160;y++)for(int x=0;x<240;x++)fwrite(&b[y*256+x],1,3,q); fclose(q);} }
  printf("%s %s: waitcnt %04x pc %08x sp %08x\n",v[1],v[3],k->busRead16(k,0x04000204),g->cpu->gprs[15],g->cpu->gprs[13]); if(getenv("SAVEOUT")){FILE*q=fopen(getenv("SAVEOUT"),"wb"); for(int a=0;a<0x2000;a++)fputc(k->rawRead8(k,0x0e000000+a,-1),q); fclose(q);} {unsigned lo1=0,lo2=0; for(unsigned a=0x03007400;a<0x03007c80&&!lo1;a+=4)if(k->rawRead32(k,a,-1)!=0x5a5aa5a5)lo1=a; for(unsigned a=0x03007c80;a<0x03007fa0&&!lo2;a+=4)if(k->rawRead32(k,a,-1)!=0x5a5aa5a5)lo2=a; printf("  stack used: main %d of 2176, interrupts %d of 800 bytes; wrong reads given %ld\n",0x03007c80-lo1,0x03007fa0-lo2,bad);} return 0; }
