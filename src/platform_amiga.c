/* AmiFunFair native display. AGA hires and interlace use the same
 * dispatcher/mailbox design as AmiPool: immutable, triple-buffered frames,
 * with each laced frame held for a matched pair of fields. */
#include "game.h"
#include "render.h"
#include "hw.h"
#include "native_video.h"
#include "pointer.h"
#include "brand.h"
#define NBUF 3
#define COP_WORDS FAIR_COPPER_WORDS
#define COP_MEM (NBUF*2*COP_WORDS*2+192)
#define TOP 0x2c
static void *gfxbase,*old_view;
static u32 old_cop,old_lev3;
static u16 old_dmacon,old_intena,old_adkcon;
static int taken,aga,draw_buf,capacity;
static u32 screen_bytes,fast_bytes,ground_bytes;
static int frame_fast;
static void *screen_mem[NBUF],*chip_mem;
static u8 *screen[NBUF],*fast,*ground_mem,*plan_mem;
static u16 *cop[NBUF][2];
static u32 *null_sprite;
static u16 *mouse_sprite;
static volatile FairPointer mouse;
static volatile uint8_t held_keys[128];
static void sample_input_irq(void);
static void brand(void);
static int show_brand;
static volatile u16 *dispatch;
static volatile u32 *vbr;
static volatile FairFrames frames={-1,-1};
static volatile int buffer_detail[NBUF];
volatile u32 fair_vbl_ticks;
void *fair_get_vbr(void);
void fair_lev3(void);
void clear_fast_68k(void *p,uint32_t bytes);

void *memset(void *d,int c,unsigned long n){
 u8 *p=d;u32 v=(u8)c;v|=v<<8;v|=v<<16;
 while(n&&((u32)p&3)){*p++=(u8)c;n--;}
 while(n>=16){u32 *q=(u32 *)p;q[0]=q[1]=q[2]=q[3]=v;p+=16;n-=16;}
 while(n--)*p++=(u8)c;return d;
}
void *memcpy(void *d,const void *s,unsigned long n){
 u8 *p=d;const u8 *q=s;
 if(!(((u32)p|(u32)q)&3))while(n>=16){
  u32 *a=(u32 *)p;const u32 *b=(const u32 *)q;a[0]=b[0];a[1]=b[1];a[2]=b[2];a[3]=b[3];p+=16;q+=16;n-=16;
 }
 while(n--)*p++=*q++;return d;
}
int memcmp(const void *a,const void *b,unsigned long n){
 const u8 *p=a,*q=b;
 if(!(((u32)p|(u32)q)&3))while(n>=4){if(*(const u32 *)p!=*(const u32 *)q)break;p+=4;q+=4;n-=4;}
 while(n--){if(*p!=*q)return (int)*p-*q;p++;q++;}return 0;
}
static long file_call(long offset,long first,long second){
 long regs[14]={0,first,second};
 return os_call(DOSBase,offset,regs);
}
int platform_file(void *data,uint32_t bytes,int action){
 enum { DOS_CLOSE=-36,DOS_DELETE=-72,DOS_RENAME=-78 };
 const char *name="SYS:AmiFunFair.save",*temporary="SYS:AmiFunFair.tmp",*backup="SYS:AmiFunFair.bak";
 long file,count,closed;
 int previous;
 if(action==2){
  file=dos_open(name,MODE_OLDFILE);
  if(!file)file=dos_open(backup,MODE_OLDFILE);
  if(!file)return 0;
  count=dos_read(file,data,bytes);
  dos_close(file);
  return count==(long)bytes;
 }
 file=dos_open(temporary,MODE_NEWFILE);
 if(!file)return 0;
 count=dos_write(file,data,bytes);
 closed=file_call(DOS_CLOSE,file,0);
 if(count!=(long)bytes||!closed){file_call(DOS_DELETE,(long)temporary,0);return 0;}
 file=dos_open(name,MODE_OLDFILE);
 previous=file!=0;
 if(previous){
  dos_close(file);file_call(DOS_DELETE,(long)backup,0);
  if(!file_call(DOS_RENAME,(long)name,(long)backup))return 0;
 }
 if(file_call(DOS_RENAME,(long)temporary,(long)name))return 1;
 if(previous)file_call(DOS_RENAME,(long)backup,(long)name);
 return 0;
}
/* To the Shell, or from Workbench in a requester. */
static void say(const char *text){
 static u32 ask[5];long r[14]={0};void *lib;
 if(!WBenchMsg){os_print(text,str_len(text));os_print("\n",1);return;}
 lib=os_openlib("intuition.library",36);if(!lib)return;
 ask[0]=20;ask[2]=(u32)"AmiFunFair";ask[3]=(u32)text;ask[4]=(u32)"OK";
 r[9]=(long)ask;os_call(lib,-588,r);os_closelib(lib);        /* EasyRequestArgs */
}
static u32 tod_b(void){u32 hi=CIAB_TODHI,mid=CIAB_TODMID,lo=CIAB_TODLO;return (hi<<16)|(mid<<8)|lo;}
uint32_t plat_lines(void){static u32 last,high;u32 now=tod_b();if(now<last)high+=1UL<<24;last=now;return high+now;}
static int vpos(void){return (int)((REGL(VPOSR)>>8)&0x1ff);}
static void wait_blit(void){(void)REG(DMACONR);while(REG(DMACONR)&0x4000);}
static void copy_plan(void *dest,const void *src,uint32_t bytes,int row_bytes){
 enum { BLTAPT=0x050, BLTAMOD=0x064 };
 if(frame_fast){memcpy(dest,src,bytes);return;}
 wait_blit();
 REG(BLTCON0)=0x09f0;REG(BLTCON1)=0;
 REG(BLTAFWM)=0xffff;REG(BLTALWM)=0xffff;
 REG(BLTAMOD)=0;REG(BLTDMOD)=0;
 REGL(BLTAPT)=(u32)src;REGL(BLTDPT)=(u32)dest;
 REG(BLTSIZE)=(u16)(((bytes/row_bytes)<<6)|(row_bytes/2));
 wait_blit();
}
/* IRQ runs even while the CPU is drawing a slow hires frame. It never waits
 * for a field or a blit and never changes a frame that is being rendered. */
void fair_vblank(void){
 int field,shown;
 fair_vbl_ticks++;
 pointer_sample(&mouse,REG(JOY0DAT),(!(CIAA_PRA&0x40)?1:0)|(!(REG(POTGOR)&0x400)?2:0));
 pointer_sprite_move(mouse_sprite,mouse.x,mouse.y);
 if(vpos()>=24){sample_input_irq();return;}
 shown=frames.display;
 field=fair_select(&frames,REG(VPOSR),shown>=0&&buffer_detail[shown]==DETAIL_LACE);
 shown=frames.display;
 if(shown>=0)fair_dispatch_target(dispatch,(u32)cop[shown][buffer_detail[shown]==DETAIL_LACE?field:0]);
 sample_input_irq();
}
void platform_shutdown(void){
 int i;
 if(taken){
  wait_blit();REG(INTENA)=0x7fff;REG(DMACON)=0x7fff;REG(INTREQ)=0x7fff;
  vbr[27]=old_lev3;os_cacheclear();
  REGL(COP1LC)=old_cop;REG(COPJMP1)=0;
  REG(ADKCON)=0x8000|old_adkcon;REG(DMACON)=0x8000|old_dmacon;REG(INTENA)=0x8000|old_intena;
  gfx_loadview(gfxbase,old_view);gfx_waittof(gfxbase);gfx_waittof(gfxbase);
  os_permit();gfx_disownblitter(gfxbase);taken=0;
 }
 scene_cache_bind(0,0);topdown_cache_bind(0,0,0);
 if(plan_mem)os_free(plan_mem,fair_modes[DETAIL_NORMAL].bytes);plan_mem=0;
 if(ground_mem)os_free(ground_mem,ground_bytes);ground_mem=0;
 if(fast)os_free(fast,fast_bytes);fast=0;
 for(i=0;i<NBUF;i++){if(screen_mem[i])os_free(screen_mem[i],screen_bytes+8);screen_mem[i]=0;}
 if(chip_mem)os_free(chip_mem,COP_MEM);chip_mem=0;
 if(gfxbase)os_closelib(gfxbase);gfxbase=0;
}
static u8 *reserve_fast(u32 *size){
 u8 *p;
 while(*size>=40000){p=os_alloc(*size,MEMF_FAST|MEMF_CLEAR);if(p)return p;*size/=2;}
 *size=0;return 0;
}
int platform_init(void){
 int i,k;u8 *p;
 gfxbase=os_openlib("graphics.library",33);if(!gfxbase){say("AmiFunFair needs a newer graphics.library.");return 0;}
 aga=(REG(0x07c)&255)==0xf8;vbr=fair_get_vbr();
 chip_mem=os_alloc(COP_MEM,MEMF_CHIP|MEMF_CLEAR);
 if(!chip_mem){say("AmiFunFair needs more chip memory.");platform_shutdown();return 0;}
 /* Try the largest supported allocation before takeover; all detail changes
  * then reuse the buffers, so a failed allocation cannot blank the game. */
 for(capacity=aga?DETAIL_LACE:DETAIL_NORMAL;capacity>=DETAIL_NORMAL;capacity--){
  screen_bytes=(u32)fair_modes[capacity].bytes;
  for(i=0;i<NBUF;i++){
   screen_mem[i]=os_alloc(screen_bytes+8,MEMF_CHIP|MEMF_CLEAR);
   if(!screen_mem[i])break;
   screen[i]=(u8 *)(((u32)screen_mem[i]+7)&~7UL);
  }
  if(i==NBUF)break;
  for(k=0;k<i;k++){os_free(screen_mem[k],screen_bytes+8);screen_mem[k]=0;}
 }
 if(capacity<DETAIL_NORMAL){say("AmiFunFair needs about 125K of free chip memory.");platform_shutdown();return 0;}
 fair_detail_mask=(1u<<(capacity+1))-1;
 if(!(fair_detail_mask&(1u<<fair_requested_detail)))fair_requested_detail=DETAIL_NORMAL;
 fair_detail=fair_requested_detail;
 fast_bytes=screen_bytes;fast=reserve_fast(&fast_bytes);
 ground_bytes=screen_bytes;ground_mem=reserve_fast(&ground_bytes);scene_cache_bind(ground_mem,ground_bytes);
 /* Normal detail fits the classic blitter's 1023-row limit as five stacked planes. */
 plan_mem=os_alloc(fair_modes[DETAIL_NORMAL].bytes,MEMF_CHIP);
 if(plan_mem)topdown_cache_bind(plan_mem,fair_modes[DETAIL_NORMAL].bytes,copy_plan);
 p=(u8 *)(((u32)chip_mem+7)&~7UL);
 for(i=0;i<NBUF;i++)for(k=0;k<2;k++){cop[i][k]=(u16 *)(p+(i*2+k)*COP_WORDS*2);}
 dispatch=(volatile u16 *)(p+NBUF*2*COP_WORDS*2);null_sprite=(u32 *)(p+NBUF*2*COP_WORDS*2+32);
 memset((void *)held_keys,0,sizeof(held_keys));
 mouse_sprite=(u16 *)(p+NBUF*2*COP_WORDS*2+64);{static int again;if(again)pointer_resume(&mouse);else pointer_init(&mouse);again=1;}pointer_sprite_init(mouse_sprite);fair_hardware_pointer=1;
 /* Black behind the start-up screen: -1 has each list made again, in the game's
  * colours, with the first picture that uses it. */
 static const uint32_t black[32];const uint32_t *pens=show_brand?black:fair_palette;
 for(i=0;i<NBUF;i++){
  buffer_detail[i]=show_brand?-1:fair_detail;fair_native_copper(cop[i][0],(u32)screen[i],(u32)null_sprite,(u32)mouse_sprite,fair_detail,0,aga,pens);fair_native_copper(cop[i][1],(u32)screen[i],(u32)null_sprite,(u32)mouse_sprite,fair_detail,1,aga,pens);
 }
 draw_buf=0;frames.display=1;frames.pending=-1;fair_dispatch_init(dispatch,(u32)cop[1][0]);
 fair_dispatch_pointer(dispatch,(u32)mouse_sprite);
 old_view=*(void **)((u8 *)gfxbase+34);old_cop=*(u32 *)((u8 *)gfxbase+38);
 gfx_loadview(gfxbase,0);gfx_waittof(gfxbase);gfx_waittof(gfxbase);gfx_ownblitter(gfxbase);os_forbid();
 old_dmacon=REG(DMACONR);old_intena=REG(INTENAR);old_adkcon=REG(ADKCONR);
 REG(INTENA)=0x7fff;REG(INTREQ)=0x7fff;REG(DMACON)=0x7fff;REG(POTGO)=0xff00;
 old_lev3=vbr[27];vbr[27]=(u32)fair_lev3;os_cacheclear();taken=1;
 REGL(COP1LC)=(u32)dispatch;REG(COPJMP1)=0;
 for(i=0;i<8;i++)REGL(SPR0PT+i*4)=(u32)(i==6?(void *)mouse_sprite:(void *)null_sprite);
 REG(DMACON)=DMAF_SETCLR|DMAF_DMAEN|DMAF_BPLEN|DMAF_COPEN|DMAF_BLTEN|DMAF_SPREN;
 REG(INTENA)=0xc020;
 if(show_brand){show_brand=0;brand();}
 return 1;
}
static void clear_display(void){
 const FairDetail *d=&fair_modes[fair_detail];
 if(frame_fast)clear_fast_68k(fast,(u32)d->bytes);
 else{
  int rows=d->h*5;u8 *dest=screen[draw_buf];
  wait_blit();REG(BLTCON0)=0x0100;REG(BLTCON1)=0;REG(BLTDMOD)=0;
  /* BLTSIZE is at most 1023 rows: a 400-line five-plane screen needs chunks. */
  while(rows){int n=rows>1000?1000:rows;REGL(BLTDPT)=(u32)dest;REG(BLTSIZE)=(u16)((n<<6)|(d->bpr/2));wait_blit();dest+=n*d->bpr;rows-=n;}
 }
}
int platform_begin(struct surf *s){
 const FairDetail *d;
 if(fair_detail_mask&(1u<<fair_requested_detail))fair_detail=fair_requested_detail;
 d=&fair_modes[fair_detail];frame_fast=fast&&(fast_bytes>=(u32)d->bytes);
 r_setup_planar(frame_fast?fast:screen[draw_buf],d->bpr,d->plane_bytes,d->w,d->h,clear_display);
 s->buf=0;s->w=d->w;s->h=d->h;s->planes=frame_fast?fast:screen[draw_buf];s->bpr=d->bpr;s->psize=d->plane_bytes;s->pens=0;
 return 1;
}
void platform_end(void){
 const FairDetail *d=&fair_modes[fair_detail];
 if(frame_fast){const u32 *src=(const u32 *)fast;u32 *dst=(u32 *)screen[draw_buf],n=(u32)d->bytes/16;
  while(n--){dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];dst[3]=src[3];src+=4;dst+=4;}
 }
 /* The copper programs depend on the buffer's address and detail only. */
 if(buffer_detail[draw_buf]!=fair_detail){
  fair_native_copper(cop[draw_buf][0],(u32)screen[draw_buf],(u32)null_sprite,(u32)mouse_sprite,fair_detail,0,aga,fair_palette);
  if(fair_detail==DETAIL_LACE)
   fair_native_copper(cop[draw_buf][1],(u32)screen[draw_buf],(u32)null_sprite,(u32)mouse_sprite,fair_detail,1,aga,fair_palette);
 }
 /* Metadata is committed before publishing the buffer to the IRQ. */
 REG(INTENA)=0x0020;buffer_detail[draw_buf]=fair_detail;
 draw_buf=fair_publish(&frames,draw_buf);REG(INTENA)=0x8020;
}

/* Read at PAL/NTSC VBlank rate, even when a 3D frame takes many fields. */
static void sample_input_irq(void){
 if(CIAA_ICR&8){
  uint8_t v=(uint8_t)~CIAA_SDR,cra=CIAA_CRA;int code=((v>>1)|(v<<7))&255;
  int line=vpos(),changes=0;
  CIAA_CRA=cra|0x40;
  /* Three line edges guarantee more than the keyboard's 85 us ACK. */
  while(changes<3){int n=vpos();if(n!=line){line=n;changes++;}}
  CIAA_CRA=cra&~0x40;held_keys[code&127]=!(code&128);
  if(!(code&128))pointer_key(&mouse,code);
 }
}
static int raw_key(int code){switch(code){
 case 0x45:return KEY_ESC;case 0x13:return KEY_ROTATE;case 0x31:return KEY_BACKROTATE;
 case 0x40:return KEY_PAUSE;case 0x25:case 0x50:return KEY_HELP;case 0x59:return KEY_QUIT;
 case 0x34:return KEY_VIEW;case 0x37:return KEY_MAP;case 0x17:return KEY_REPORT;
 case 0x21:case 0x54:return KEY_SAVE;case 0x28:case 0x55:return KEY_LOAD;case 0x42:return KEY_TAB;case 0x22:return KEY_DETAIL;
 case 0x4f:return KEY_LEFT;case 0x4e:return KEY_RIGHT;case 0x4c:return KEY_UP;case 0x4d:return KEY_DOWN;
 case 0x10:return KEY_ORBIT_L;case 0x12:return KEY_ORBIT_R;
 case 0x0c:case 0x5e:return KEY_ZOOM_IN;case 0x0b:case 0x4a:return KEY_ZOOM_OUT;
 default:return KEY_NONE;
}}
void platform_input(Input *in){
 PointerEvent e;int got;static uint32_t repeat_at;
 REG(INTENA)=0x0020;
 in->mx=mouse.x;in->my=mouse.y;in->held=mouse.buttons&1;in->rheld=!!(mouse.buttons&2);got=pointer_pop(&mouse,&e);
 REG(INTENA)=0x8020;
 if(got){
  if(e.type==POINTER_KEY)in->key=raw_key(e.key);
  else{in->mx=e.x;in->my=e.y;in->left=e.type==POINTER_LEFT;in->right=e.type==POINTER_RIGHT;}
 }
 if(!in->key&&platform_ms()>=repeat_at){
  static const uint8_t repeat_keys[]={0x4f,0x4e,0x4c,0x4d,0x10,0x12,0x0c,0x5e,0x0b,0x4a};int i;
  for(i=0;i<10;i++)if(held_keys[repeat_keys[i]]){in->key=raw_key(repeat_keys[i]);break;}
  repeat_at=platform_ms()+90;
 }
}
uint32_t platform_ms(void){uint32_t n=plat_lines();return (n/125)*8+(n%125)*64/1000;}
/* The boingball.uk screen, for two and a half seconds or until a key or
 * button: on the game's own display, with a copper list of its own. */
static void brand(void){
 u16 *list=os_alloc(FAIR_SKY_WORDS*2,MEMF_CHIP|MEMF_CLEAR);const uint8_t *r=brand_runs;
 static u32 pens[32];struct surf s={0};PointerEvent e;u32 until;int i,x,y;
 if(!list)return;
 for(i=0;i<BRAND_PENS;i++)pens[i+1]=brand_palette[i];
 pens[0]=brand_sky[0];
 s.w=320;s.h=200;s.planes=screen[0];s.bpr=fair_modes[DETAIL_NORMAL].bpr;s.psize=fair_modes[DETAIL_NORMAL].plane_bytes;
 for(y=0;y<BRAND_LINES;y++)for(x=0;x<320;){
  int pen=*r&31,n=pen?(*r>>5)+1:r[1];r+=pen?1:2;if(pen)surf_rect(&s,x,y,n,1,pen);x+=n;
 }
 fair_sky_copper(list,(u32)screen[0],(u32)null_sprite,(u32)null_sprite,DETAIL_NORMAL,0,aga,pens,brand_sky);
 REG(INTENA)=0x0020;frames.display=-1;frames.pending=-1;fair_dispatch_target(dispatch,(u32)list);fair_dispatch_pointer(dispatch,(u32)null_sprite);REG(INTENA)=0x8020;
 until=fair_vbl_ticks+125;
 while((long)(until-fair_vbl_ticks)>0&&!pointer_pop(&mouse,&e));
 REG(INTENA)=0x0020;frames.display=1;fair_dispatch_target(dispatch,(u32)cop[1][0]);fair_dispatch_pointer(dispatch,(u32)mouse_sprite);REG(INTENA)=0x8020;
 i=(int)fair_vbl_ticks+2;while((int)fair_vbl_ticks<i);           /* off the list before it goes */
 wait_blit();memset(screen[0],0,(u32)fair_modes[DETAIL_NORMAL].bytes);os_free(list,FAIR_SKY_WORDS*2);
}
/* Started from its icon: the ToolTypes 2D and 3D stand for the Shell's words. */
static int icon_view(int view){
 long r[14]={0};u8 *wb=WBenchMsg,*arg,*icon;void *lib;long old;
 if(!wb||*(long *)(wb+28)<1||!(lib=os_openlib("icon.library",36)))return view;
 arg=*(u8 **)(wb+36);
 r[1]=*(long *)arg;old=os_call(DOSBase,-126,r);                  /* CurrentDir */
 {long q[14]={0};q[8]=*(long *)(arg+4);icon=(u8 *)os_call(lib,-78,q);} /* GetDiskObject */
 if(icon){long types=*(long *)(icon+54);
  if(types){long q[14]={0};q[8]=types;q[9]=(long)"2D";if(os_call(lib,-96,q))view=1;q[9]=(long)"3D";if(os_call(lib,-96,q))view=0;}
  {long q[14]={0};q[8]=(long)icon;os_call(lib,-90,q);}
 }
 {long q[14]={0};q[1]=old;os_call(DOSBase,-126,q);}
 os_closelib(lib);return view;
}
/* Fixed showcase workload, including drawing and native presentation. */
static int benchmark(int view_2d){
 enum { FRAMES=32 };
 struct surf s;Input in={0};uint32_t start,elapsed;
 char line[80],*e;
 int i;
 park_demo(&fair_park);
 for(i=0;i<600;i++)park_tick(&fair_park);
 fair_park.view_2d=view_2d;
 if(!platform_init())return 20;
 platform_begin(&s);scene_draw(&fair_park,&s);ui_draw(&fair_park,&s,&in);platform_end();
 start=platform_ms();
 for(i=0;i<FRAMES;i++){
  park_tick(&fair_park);
  platform_begin(&s);scene_draw(&fair_park,&s);ui_draw(&fair_park,&s,&in);platform_end();
 }
 elapsed=platform_ms()-start;
 platform_shutdown();
 e=str_cat(line,view_2d?"BENCH2D frames=":"BENCH3D frames=");
 e=str_num(e,FRAMES);e=str_cat(e," ms=");e=str_num(e,elapsed);*e++='\n';
 os_print(line,e-line);
 return 0;
}
int main(void){
 if(cli_arglen>=7&&(cli_arglen==7||cli_args[7]<=' ')){
  if(!memcmp(cli_args,"BENCH2D",7))return benchmark(1);
  if(!memcmp(cli_args,"BENCH3D",7))return benchmark(0);
 }
 {
  /* 3D from a 68030 up. A 68020 needs over a second for a 3D picture, so it
   * starts on the 2D map; V changes at any time. */
  u16 cpu=*(u16 *)((u8 *)SysBase+296);int view=!(cpu&4);
  topdown_live=!!(cpu&8);                                          /* 68040 and 68060 */
  if(cli_arglen>=2&&cli_args[1]=='D'&&(cli_args[0]=='2'||cli_args[0]=='3'))view=cli_args[0]=='2';
  show_brand=1;
  return game_run(icon_view(view));
 }
}
