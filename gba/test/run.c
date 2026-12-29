/* Run a GBA or GBC ROM in mGBA without a window, with the buttons from a script.
 *
 *   gcc -O2 -w run.c -o run -lmgba          (Debian/Ubuntu: libmgba-dev)
 *   ./run ROM SCRIPT PREFIX [AUDIO.raw [SAVE.sav]]
 *
 * Script lines, in order of frame:
 *   F keys        hold these buttons (hex: 1 A, 2 B, 4 Select, 8 Start,
 *                 10 Right, 20 Left, 40 Up, 80 Down)
 *   F S           screenshot PREFIX_F.ppm
 *   F D addr n    print n bytes of memory
 *   F P addr v    poke a byte
 *   F R           print the CPU's registers
 *   F F n         sample the program counter for n frames ("PC ..." lines)
 *   F Q           quit
 * AUDIO.raw: 16-bit stereo, 32768 Hz. CH=0..3 in the environment: one Game Boy
 * sound channel only. In the GBA version $C000 is at $03006000 and $FF00 at
 * $03007300 (link.ld).
 */
#include <mgba/flags.h>            /* struct mCore depends on it: without it CH= crashes */
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/config.h>
#include <mgba-util/vfs.h>
#include <mgba/core/blip_buf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <stdarg.h>
static int logs;
static void lg(struct mLogger*l,int cat,enum mLogLevel lv,const char*f,va_list a){ if((lv&3)&&logs<30){logs++;fprintf(stderr,"[log %d] ",lv);vfprintf(stderr,f,a);fprintf(stderr,"\n");} }
static struct mLogger L={.log=lg};
#include "strict.h"
int main(int c,char**v){
  mLogSetDefaultLogger(&L);
  struct mCore*core=mCoreFind(v[1]); if(!core){puts("nocore");return 1;}
  core->init(core); mCoreInitConfig(core,NULL); mCoreConfigSetDefaultValue(&core->config,"idleOptimization","ignore");
  struct mCoreOptions o={.useBios=false,.skipBios=true,.volume=0x100,.sampleRate=32768,.audioBuffers=1024}; mCoreConfigLoadDefaults(&core->config,&o); 
  mCoreConfigSetDefaultValue(&core->config,"sgb.borders","0"); mCoreLoadConfig(core);
  unsigned w=256,h=256; color_t*buf=calloc(w*h,4); core->setVideoBuffer(core,buf,w);
  if(!mCoreLoadFile(core,v[1])){puts("noload");return 1;}
  core->reset(core); core->desiredVideoDimensions(core,&w,&h);
  core->setAudioBufferSize(core,2048); FILE*au=c>4?fopen(v[4],"wb"):0;
  if(au){blip_set_rates(core->getAudioChannel(core,0),core->frequency(core),32768);blip_set_rates(core->getAudioChannel(core,1),core->frequency(core),32768);}
  struct VFile*sv=c>5?VFileOpen(v[5],O_CREAT|O_RDWR):0; if(sv){core->loadSave(core,sv);core->reset(core);}
  int gba=w==240; if(gba)strict_watch(core);      /* reports accesses that only an emulator allows */
  if(getenv("CH"))for(int i=0;i<4;i++)core->enableAudioChannel(core,i,i==atoi(getenv("CH")));
  FILE*s=fopen(v[2],"r"); char line[256]; int fr=0;
  while(fgets(line,256,s)){ int f;char a[32]="",b[32]="",d[32]=""; if(sscanf(line,"%d %31s %31s %31s",&f,a,b,d)<2)continue;
    while(fr<f){core->runFrame(core);fr++; if(au){static int16_t b2[4096];int n=blip_samples_avail(core->getAudioChannel(core,0)); if(n>2048)n=2048; n=blip_read_samples(core->getAudioChannel(core,0),b2,n,1);blip_read_samples(core->getAudioChannel(core,1),b2+1,n,1);fwrite(b2,4,n,au);}}
    if(a[0]=='S'){char n[300];snprintf(n,300,"%s_%05d.ppm",v[3],f);FILE*q=fopen(n,"wb");fprintf(q,"P6 %u %u 255\n",w,h);for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){fwrite(&buf[y*256+x],1,3,q);}fclose(q);}
    else if(a[0]=='Q')break;
    else if(a[0]=='P'){ core->rawWrite8(core,strtoul(b,0,16),-1,strtoul(d,0,16)); }
    else if(a[0]=='R'){const char*N[]={"r0","r1","r2","r3","r4","r5","r6","r7","r8","r9","r10","r11","r12","sp","lr","pc"};printf("%d",f);for(int i=0;i<16;i++){uint32_t x=0;core->readRegister(core,N[i],&x);printf(" %s=%x",N[i],x);}puts("");}
    else if(a[0]=='F'){int n=atoi(b);int st=core->frameCounter(core);int k=0;while((int)core->frameCounter(core)<st+n){core->step(core);if(++k%53==0){uint32_t x=0;core->readRegister(core,"pc",&x);printf("PC %x\n",x);}}fr+=n;}
    else if(a[0]=='D'){unsigned ad=strtoul(b,0,16),n=strtoul(d,0,0);printf("%d %08x:",f,ad);for(unsigned i=0;i<n;i++)printf(" %02x",core->rawRead8(core,ad+i,-1));puts("");}
    else core->setKeys(core,strtoul(a,0,16)); }
  if(gba)strict_report();
  core->unloadROM(core); core->deinit(core); return 0;}
