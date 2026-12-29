/* Play a route of findroute.c on the original, then on the GBA version.
 *   WIDEADR=0x(wide) playroute GBCROM GBAROM (wramx) (vram) LEVEL(hex) ROUTE OUTPREFIX SHOT_EVERY
 * (name): address of that symbol in build/dkcgbc.elf, as nm prints it.
 * It compares the Kong and the camera at every turn, whether the level gets
 * cleared, and the whole 240x160 picture with everything that the original
 * showed at the same place of the level. Pictures that differ much are saved.
 * It also reports accesses that only an emulator allows (strict.h).
 * gcc -O2 -o playroute playroute.c -lmgba -lm */
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/config.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gb/gb.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void lg(struct mLogger*l,int cat,enum mLogLevel lv,const char*f,va_list a){}
static struct mLogger L={.log=lg};
static struct side{struct mCore*c; color_t*buf; int gba; long frames; int cx,cy,room,pcx,pcy,proom,qx,qy; uint32_t full[240*160];} S[2];
static uint32_t WX,GV,WD; static int wx,wy,wm,won,nx,ny;
static uint32_t map(struct side*s,unsigned a){ if(!s->gba)return a; if(a>=0xff00)return 0x03007300+(a&255); if(a>=0xd000)return WX+0x1000+(a&0xfff); if(a>=0xc000)return 0x03006000+(a&0xfff); if(a>=0xa000)return 0x0e000000+(a&0x1fff); abort(); }
static unsigned rd(struct side*s,unsigned a){return s->c->rawRead8(s->c,map(s,a),a>=0xa000&&a<0xc000&&!s->gba?0:-1)&255;}
static void wr(struct side*s,unsigned a,unsigned v){s->c->rawWrite8(s->c,map(s,a),a>=0xa000&&a<0xc000&&!s->gba?0:-1,v);}
static unsigned r2(struct side*s,unsigned a){return rd(s,a)|rd(s,a+1)<<8;}
#define CNT(s) r2(s,0xc336)
static void cam(struct side*s){ s->qx=s->pcx;s->qy=s->pcy;s->pcx=s->cx;s->pcy=s->cy;s->proom=s->room; s->cx=(short)r2(s,0xff89); s->cy=(short)r2(s,0xff8b); s->room=rd(s,0xff84)==0x40&&!(rd(s,0xc443)&0x0a)?(int)r2(s,0xc449):-1; }
static void frame(struct side*s){ cam(s); if(s->gba){ won=s->c->rawRead32(s->c,WD,-1); wx=nx;wy=ny;nx=s->c->rawRead32(s->c,WD+8,-1); ny=s->c->rawRead32(s->c,WD+12,-1); wm=s->c->rawRead32(s->c,WD+16,-1); }
  if(!s->gba){ s->c->runFrame(s->c); }
  else { struct GBA*g=s->c->board; int got=0,v,p=(g->video.vcount-152+228)%228; if(p>200)p=0;
    for(;;){ s->c->runLoop(s->c); v=g->video.vcount; int q=(v-152+228)%228; if(q<p)break; p=q; if(v>=160&&!got){got=1; for(int y=0;y<160;y++)for(int x=0;x<240;x++)s->full[y*240+x]=s->buf[y*256+x]&0xffffff;} } }
  s->frames++; }
#include "strict.h"
static void open1(struct side*s,const char*f,int gba){ s->gba=gba; s->c=mCoreFind(f); s->c->init(s->c); mCoreInitConfig(s->c,NULL); mCoreConfigSetDefaultValue(&s->c->config,"idleOptimization","ignore"); struct mCoreOptions o={.useBios=false,.skipBios=true,.volume=0,.sampleRate=32768,.audioBuffers=1024}; mCoreConfigLoadDefaults(&s->c->config,&o); mCoreConfigSetDefaultValue(&s->c->config,"sgb.borders","0"); mCoreLoadConfig(s->c); s->buf=calloc(256*256,4); s->c->setVideoBuffer(s->c,s->buf,256); if(!mCoreLoadFile(s->c,f)){puts("noload");exit(1);} s->c->reset(s->c); }
static void start(struct side*s){ int ok=0; for(int k=0;k<12000&&ok<90;k++){ int t=k%80,key=k<400?0:t<5?((k/80)%3==0?8:1):0; int gs=rd(s,0xff84); if((gs==0x37||gs==0x49)&&rd(s,0xc336)){ok++;key=0;}else ok=0; s->c->setKeys(s->c,key); frame(s);} if(ok<90)puts("no map"); s->c->setKeys(s->c,0); unsigned c=CNT(s); while(CNT(s)==c)frame(s); }
/* panorama: up to 8 colours per place */
struct pan{int room; uint32_t (*c)[8]; } P[64]; static int np;
#define PW 8192
#define PH 1100
static uint32_t (*pan(int room,int mk))[8]{ for(int i=0;i<np;i++)if(P[i].room==room)return P[i].c; if(!mk||np>=64)return 0; P[np].room=room; P[np].c=malloc((size_t)PW*PH*32); memset(P[np].c,255,(size_t)PW*PH*32); return P[np++].c; }
static void ppm(const char*n,struct side*s){ FILE*q=fopen(n,"wb"); fprintf(q,"P6 240 160 255\n"); for(int i=0;i<240*160;i++)fwrite(&s->full[i],1,3,q); fclose(q); }
int main(int ac,char**v){ mLogSetDefaultLogger(&L); setvbuf(stdout,0,_IOLBF,0);
  open1(&S[0],v[1],0); open1(&S[1],v[2],1); strict_watch(S[1].c); WX=strtoul(v[3],0,16); WD=strtoul(getenv("WIDEADR"),0,16); int lvl=strtol(v[5],0,16); int every=atoi(v[8]); char n[300];
  static unsigned char in[400000]; FILE*f=fopen(v[6],"rb"); int nin=fread(in,1,sizeof in,f); fclose(f);
  if(getenv("STACK"))for(unsigned a=0x03007400;a<0x03007fa0;a+=4)S[1].c->rawWrite32(S[1].c,a,-1,0x5a5aa5a5); start(&S[0]); start(&S[1]); int file=rd(&S[0],0xc309)&3; for(unsigned a=0xa000;a<0xc000;a++){unsigned x=rd(&S[0],a); if(rd(&S[1],a)!=x)wr(&S[1],a,x);}
  for(int i=0;i<2;i++){ struct side*s=&S[i]; wr(s,0xc336,0);wr(s,0xc337,4);wr(s,0xc300,0x12);wr(s,0xc301,0x34);wr(s,0xc302,0x56);wr(s,0xc30f,2);wr(s,0xc30c,lvl);wr(s,0xc303,0x96);wr(s,0xc304,0x5f);wr(s,0xff84,0x16); s->frames=0; }
  /* original */
  static unsigned char pk[400000]; static struct{short x,y,cx,cy;unsigned char k,rs;unsigned short room;} T[400000]; int npk=0,t=0; static int off[2]; struct side*s=&S[0]; int won0=-1;
  while(t<nin+600){ int k=t<nin?in[t]:0; int play=rd(s,0xff84)==0x40; unsigned c0=CNT(s); s->c->setKeys(s->c,k); int fr=0; do{ frame(s); fr++; if(s->room>=0){ int sx=rd(s,0xff43),sy=rd(s,0xff42); int X0=s->cx,Y0=s->cy; int ex=(signed char)(sx-X0),ey=(signed char)(sy-Y0); if(ex||ey){ off[0]++; } else off[1]++; s->cx+=ex; s->cy+=ey; if(getenv("DBG")&&t>200&&t<210)printf("gbc t%d cam %d,%d scx off %d %d after %d\n",t,X0,Y0,ex,ey,(short)r2(s,0xff89)); uint32_t(*p)[8]=pan(s->room,1); if(p)for(int y=0;y<144;y++){int Y=s->cy+y; if(Y<0||Y>=PH)continue; for(int x=0;x<160;x++){int X=s->cx+x; if(X<0||X>=PW)continue; uint32_t c=s->buf[y*256+x]&0xffffff,*q=p[Y*PW+X]; for(int j=0;j<8;j++){ if(q[j]==c)break; if(q[j]==0xffffffff){q[j]=c;break;} } } } } }while(CNT(s)==c0&&fr<400); if(fr>=400){puts("GBC stuck");break;}
    int adv=(CNT(s)-c0)&15; while(adv-->0){ if(play){pk[npk]=k; T[npk].x=r2(s,0xc814);T[npk].y=r2(s,0xc81d);T[npk].cx=r2(s,0xff89);T[npk].cy=r2(s,0xff8b);T[npk].k=rd(s,0xc30f);T[npk].rs=rd(s,0xc300);T[npk].room=r2(s,0xc449);npk++;} t++; }
    if(won0<0&&(rd(s,0xb000+file*64+lvl)&7)){won0=t;printf("GBC: cleared at pass %d (%ld frames)\n",t,s->frames);} if(won0>=0&&rd(s,0xff84)==0x37&&t>won0+60)break; }
  printf("scroll reg differs %d same %d\n",off[0],off[1]); printf("GBC: end state %02x, %d play passes, %d rooms, sav %02x\n",rd(s,0xff84),npk,np,rd(s,0xb000+file*64+lvl));
  /* GBA */
  s=&S[1]; int pi=0,won1=-1,des=-1; t=0; long lf=0,nowide=0,narrow=0,unk=0,tot=0,badtot=0; int worst=0,shots=0; int hist[6]={0}; int lastshot=-999; long blackside=0;
  while(t<nin+900){ int play=rd(s,0xff84)==0x40; int k=play&&pi<npk?pk[pi]:0; unsigned c0=CNT(s); s->c->setKeys(s->c,k); int fr=0;
    do{ frame(s); fr++; if(s->proom>=0&&s->room==s->proom&&fr==1){ uint32_t(*p)[8]=pan(s->proom,0); if(p){ int bad=0,bu=0; lf++; if(!won)nowide++; if(wm>0)narrow++; for(int y=0;y<160;y++)for(int x=0;x<240;x++){ int X=wx+x,Y=wy+y; if(X<0||Y<0||X>=PW||Y>=PH||p[Y*PW+X][0]==0xffffffff){bu++;continue;} uint32_t c=s->full[y*240+x]; uint32_t*pp=p[Y*PW+X]; int j; for(j=0;j<8&&pp[j]!=c;j++); if(j==8&&pp[7]==0xffffffff)bad++; } tot+=240*160; unk+=bu; badtot+=bad; hist[bad<200?0:bad<1000?1:bad<2500?2:bad<5000?3:4]++; if(bad>1500&&t>lastshot+40&&shots<12){ snprintf(n,300,"%s_bad%05d_%d.ppm",v[7],t,bad); ppm(n,s); lastshot=t; shots++; } if(bad>worst)worst=bad; } } }while(CNT(s)==c0&&fr<400);
    if(fr>=400){puts("GBA stuck");break;}
    int adv=(CNT(s)-c0)&15; while(adv-->0){ if(play&&pi<npk){ if(des<0&&(T[pi].x!=(short)r2(s,0xc814)||T[pi].y!=(short)r2(s,0xc81d)||T[pi].cx!=(short)r2(s,0xff89)||T[pi].cy!=(short)r2(s,0xff8b)||T[pi].room!=r2(s,0xc449))&&adv==0){ des=pi; printf("GBA: differs at play pass %d of %d: x %d/%d y %d/%d cam %d,%d/%d,%d room %04x/%04x rng %02x/%02x\n",pi,npk,T[pi].x,(short)r2(s,0xc814),T[pi].y,(short)r2(s,0xc81d),T[pi].cx,T[pi].cy,(short)r2(s,0xff89),(short)r2(s,0xff8b),T[pi].room,r2(s,0xc449),T[pi].rs,rd(s,0xc300)); } pi++; } t++; if(every&&t%every==0){snprintf(n,300,"%s_%05d.ppm",v[7],t);ppm(n,s);} }
    if(won1<0&&(rd(s,0xb000+file*64+lvl)&7)){won1=t;printf("GBA: cleared at pass %d (%ld frames)\n",t,s->frames);} if(won1>=0&&rd(s,0xff84)==0x37&&t>won1+60)break; }
  if(getenv("SAVEOUT")){FILE*q=fopen(getenv("SAVEOUT"),"wb"); for(int a=0;a<0x8000;a++)fputc(a<0x2000?rd(s,0xa000+a):255,q); fclose(q);}
  snprintf(n,300,"%s_end.ppm",v[7]); ppm(n,s);
  if(getenv("STACK")){ struct mCore*k=s->c; unsigned a,b; for(a=0x03007400;a<0x03007c80&&k->rawRead32(k,a,-1)==0x5a5aa5a5;a+=4); for(b=0x03007c80;b<0x03007fa0&&k->rawRead32(k,b,-1)==0x5a5aa5a5;b+=4); printf("STACK main %d interrupts %d; waitcnt %04x\n",0x03007c80-a,0x03007fa0-b,k->busRead16(k,0x04000204)); }
  printf("RESULT level %02x: GBC %s GBA %s %s; end %02x sav %02x; level frames %ld, not wide %ld, narrow %ld; unknown %.0f%% wrong %.2f%% worst %d hist %d %d %d %d %d\n",lvl,won0>=0?"cleared":"NOT",won1>=0?"CLEARED":"NOT cleared",des<0?"identical play":"play differs",rd(s,0xff84),rd(s,0xb000+file*64+lvl),lf,nowide,narrow,100.*unk/(tot?tot:1),100.*badtot/(tot-unk?tot-unk:1),worst,hist[0],hist[1],hist[2],hist[3],hist[4]);
  strict_report(); return 0; }
