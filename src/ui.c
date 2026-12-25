#include "game.h"
#include "fixmath.h"
#include "render.h"
extern const uint8_t font8[64][8];
/* UI/input use a stable 320x200 logical layout in every native mode. */
static void ui_rect(const struct surf *s,int x,int y,int w,int h,int col){
 int sx=s->w/SCREEN_W,sy=s->h/SCREEN_H;
 if(!s->pens&&s->buf==V.buf&&s->planes==V.planes)r_rect(x*sx,y*sy,w*sx,h*sy,col);
 else surf_rect(s,x*sx,y*sy,w*sx,h*sy,col);
}
static void ui_frame(const struct surf *s,int x,int y,int w,int h,int col){
 ui_rect(s,x,y,w,1,col);ui_rect(s,x,y+h-1,w,1,col);
 ui_rect(s,x,y,1,h,col);ui_rect(s,x+w-1,y,1,h,col);
}
static void ui_pixel(const struct surf *s,int x,int y,int col){ui_rect(s,x,y,1,1,col);}
static void cycle_detail(Park *p){
 int mode=fair_cycle_detail();
 if(fair_detail_mask==1)park_message(p,"Normal only: hires needs AGA and enough chip RAM.");
 else park_message(p,mode==DETAIL_NORMAL?"Detail: NORMAL 320x200.":mode==DETAIL_HIRES?"Detail: HIRES 640x200.":"Detail: HIRES LACED 640x400.");
}

static void cycle_view(Park *p){
 p->view_2d=!p->view_2d;
 park_message(p,p->view_2d?"2D top-down view. V returns to 3D.":"3D view. V switches to fast 2D view.");
}
/* ---- the menus along the top ---------------------------------------------
 * Left click one, or hold the right button on it and let go on a row. */
enum { M_NEW=1,M_SAVE,M_LOAD,M_QUIT,M_VIEW,M_NEAR,M_FAR,M_TURN,M_DETAIL,M_MAP,M_REPORT,M_PAUSE,M_SPEED,M_GATE,M_HELP };
typedef struct { const char *name;int x,w;struct {const char *name,*key;int what;} row[6]; } Menu;
static const Menu menus[3]={
 {"FILE",0,32,{{"NEW PARK","",M_NEW},{"SAVE","S",M_SAVE},{"LOAD","L",M_LOAD},{"QUIT","F10",M_QUIT}}},
 {"VIEW",32,32,{{"2D / 3D","V",M_VIEW},{"CLOSER","+",M_NEAR},{"FURTHER","-",M_FAR},{"TURN","Q E",M_TURN},{"DETAIL","D",M_DETAIL},{"MAP","M",M_MAP}}},
 {"PARK",64,32,{{"REPORT","I",M_REPORT},{"PAUSE","SPC",M_PAUSE},{"SPEED","",M_SPEED},{"ENTRY","",M_GATE},{"HANDBOOK","H",M_HELP}}}};
enum { MENU_W=92,ROW_H=11 };
static int menu_open=-1,menu_right,ask;                 /* ask: save first? then what */
static struct { int on,x,y,moved; } drag;               /* the right button's */
static int menu_rows(int m){int n=0;while(n<6&&menus[m].row[n].what)n++;return n;}
static int menu_at(int x,int y){if(y<VIEW_TOP)for(int m=0;m<3;m++)if(x>=menus[m].x&&x<menus[m].x+menus[m].w)return m;return -1;}
static int menu_row(int x,int y){
 if(menu_open<0||x<menus[menu_open].x||x>=menus[menu_open].x+MENU_W||y<VIEW_TOP+2)return -1;
 y=(y-VIEW_TOP-2)/ROW_H;return y<menu_rows(menu_open)?y:-1;
}
static int hit(int x,int y,int bx,int by,int w,int h){return x>=bx&&x<bx+w&&y>=by&&y<by+h;}
void ui_text(const struct surf *s,int x,int y,const char *str,int colour){
 static const uint8_t doubled[16]={0,3,12,15,48,51,60,63,192,195,204,207,240,243,252,255};
 int c,row,b,sx=s->w/SCREEN_W,sy=s->h/SCREEN_H;
 while(*str){c=(unsigned char)*str++;if(c>='a'&&c<='z')c-=32;
  if(c>=32&&c<=95){
   int px=x*sx,py=y*sy;
   if(s->planes&&px>=0&&py>=0&&px+6*sx<=s->w&&py+7*sy<=s->h){
    uint16_t masks[28];int nw=((px&15)+6*sx+15)/16,k=0,yy;
    for(row=0;row<7;row++){
     unsigned glyph=font8[c-32][row]&0xfc;
     uint32_t bits=sx==1?(uint32_t)glyph<<24:
         ((uint32_t)doubled[glyph>>4]<<24)|((uint32_t)doubled[glyph&15]<<16);
     bits>>=px&15;
     for(yy=0;yy<sy;yy++){masks[k++]=(uint16_t)(bits>>16);if(nw==2)masks[k++]=(uint16_t)bits;}
    }
    planar_words(s->planes+py*s->bpr+(px>>4)*2,s->bpr,s->psize,masks,7*sy,nw,s->pens?s->pens[colour]:colour);
   }else{
    for(row=0;row<7;row++)for(b=0;b<6;b++)if(font8[c-32][row]&(128>>b))ui_pixel(s,x+b,y+row,colour);
   }
  }x+=6;
 }
}
static void labelnum(const struct surf *s,int x,int y,const char *name,int v,int col){
 char b[60];char *e=str_cat(b,name);str_num(e,v);ui_text(s,x,y,b,col);
}
static void panel(const struct surf *s,int x,int y,int w,int h){
 ui_rect(s,x,y,w,h,1);ui_frame(s,x,y,w,h,3);ui_rect(s,x+1,y+1,w-2,1,18);
}
static void button(const struct surf *s,int x,int y,int w,int h,const char *name,int on,int disabled){
 ui_rect(s,x,y,w,h,on?28:2);ui_frame(s,x,y,w,h,on?18:3);
 ui_text(s,x+(w-str_len(name)*6)/2,y+(h-6)/2,name,disabled?22:on?5:4);
}
/* ---- the title page ------------------------------------------------------ */
enum { T_EASY,T_MEDIUM,T_HARD,T_SHOW,T_SEASIDE,T_TOWN,T_LOAD,T_HELP,T_QUIT,T_COUNT };
static const char *const title_names[T_COUNT]={"EASY 500000","MEDIUM 250000","HARD 100000","SHOWCASE","SEASIDE","TOWN SQUARE","LOAD PARK","HANDBOOK","QUIT"};
static void title_box(int i,int *x,int *y){*x=58+i%3*87;*y=139+i/3*20;}
static int title_at(int mx,int my){for(int i=0;i<T_COUNT;i++){int x,y;title_box(i,&x,&y);if(hit(mx,my,x,y,85,18))return i;}return -1;}
static void big_text(const struct surf *s,int x,int y,const char *str,int size,int colour){
 for(;*str;str++,x+=7*size)for(int row=0;row<7;row++)for(int b=0;b<6;){
  int g=font8[*str-32][row];if(!(g&(128>>b))){b++;continue;}
  int from=b;while(b<6&&(g&(128>>b)))b++;
  ui_rect(s,x+from*size,y+row*size,(b-from)*size,size,colour);}
}
void ui_title(Park *p){
 int view=p->view_2d;park_demo(p);for(int i=0;i<250;i++)park_tick(p);
 p->started=0;p->view_2d=view;p->selected=p->guest_selected=-1;p->camera_y=(GATE_Y-16)*64;p->camera_distance=1250;
 menu_open=-1;ask=0;fair_speed=1;
}
static void draw_title(const Park *p,const struct surf *s,const Input *in){
 int on=title_at(in->mx,in->my);(void)p;
 ui_rect(s,0,0,320,VIEW_TOP,1);ui_text(s,4,4,"BOINGBALL.UK",18);ui_text(s,298,4,FAIR_VERSION,22);
 big_text(s,58,24,"AMIFUNFAIR",3,1);big_text(s,56,22,"AMIFUNFAIR",3,5);
 ui_rect(s,0,VIEW_BOTTOM,320,SCREEN_H-VIEW_BOTTOM,1);ui_rect(s,0,VIEW_BOTTOM,320,1,18);
 ui_text(s,4,145,"NEW PARK",4);ui_text(s,4,165,"OR PLAY",4);ui_text(s,4,185,"OR",4);
 for(int i=0;i<T_COUNT;i++){int x,y;title_box(i,&x,&y);button(s,x,y,85,18,title_names[i],i==on,0);}
}
static void draw_menu_bar(const Park *p,const struct surf *s,const Input *in){
 for(int m=0;m<3;m++){if(m==menu_open)ui_rect(s,menus[m].x,0,menus[m].w,VIEW_TOP,28);ui_text(s,menus[m].x+4,4,menus[m].name,m==menu_open?5:18);}
 if(menu_open>=0){const Menu *m=&menus[menu_open];int n=menu_rows(menu_open),at=menu_row(in->mx,in->my);
  panel(s,m->x,VIEW_TOP,MENU_W,n*ROW_H+4);
  for(int i=0;i<n;i++){int y=VIEW_TOP+2+i*ROW_H,what=m->row[i].what;const char *name=m->row[i].name;char speed[12];
   if(i==at)ui_rect(s,m->x+2,y,MENU_W-4,ROW_H,28);
   if(what==M_VIEW)name=p->view_2d?"3D VIEW":"2D MAP VIEW";
   if(what==M_PAUSE&&p->paused)name="GO ON";
   if(what==M_SPEED){str_num(str_cat(speed,"SPEED X"),fair_speed);name=speed;}
   if(what==M_GATE)name=p->park_open?"CLOSE GATES":"OPEN GATES";
   ui_text(s,m->x+5,y+2,name,what==M_TURN&&p->view_2d?22:i==at?5:4);
   ui_text(s,m->x+MENU_W-4-str_len(m->row[i].key)*6,y+2,m->row[i].key,22);}
 }
 if(ask){
  panel(s,58,50,204,62);ui_text(s,67,58,ask==M_QUIT?"SAVE THE PARK BEFORE YOU GO?":"SAVE THIS PARK FIRST?",5);
  button(s,66,72,58,16,"SAVE",hit(in->mx,in->my,66,72,58,16),0);button(s,131,72,58,16,"DON'T",hit(in->mx,in->my,131,72,58,16),0);button(s,196,72,58,16,"CANCEL",hit(in->mx,in->my,196,72,58,16),0);
  ui_text(s,67,97,"THERE IS ONE SAVED PARK.",22);
 }
}
static void brief(const struct surf *s,int x,int y,const char *name,int max,int col){
 char b[64];int i=0;max=imin(max,(int)sizeof(b)-1);while(name[i]&&i<max){b[i]=name[i];i++;}b[i]=0;ui_text(s,x,y,b,col);
}
static int inspector(const Park *p){return p->tool==BUILD||p->selected>=0||p->guest_selected>=0;}
static int guest_at(const Park *p,int mx,int my){
 int best=-1,distance=25;
 if(!p->view_2d)return -1;
 for(int i=0;i<MAX_GUESTS;i++){
  const Guest *g=&p->guests[i];
  int sx,sy,t,dx,dy,d;
  if(!g->used||g->riding)continue;
  t=g->progress;
  topdown_project(p,(g->x*t+g->nx*(8-t))*8+32,(g->y*t+g->ny*(8-t))*8+32,&sx,&sy);
  dx=mx-sx;dy=my-sy;d=dx*dx+dy*dy;
  if(d<distance){distance=d;best=i;}
 }
 return best;
}
static void draw_map(const Park *p,const struct surf *s){
 panel(s,3,17,72,73);ui_text(s,8,22,"PARK MAP",5);ui_rect(s,7,31,64,54,11);
 for(int y=1;y<MAP-1;y++)for(int x=1;x<MAP-1;x++)
  if(p->paths[y][x])ui_pixel(s,70-x,31+y*54/MAP,p->paths[y][x]==2?18:24);
 for(int i=0;i<MAX_ITEMS;i++)if(p->items[i].used){
  const Attraction *a=&p->items[i];int w,h;
  park_dimensions(a->type,a->rotation,&w,&h);
  ui_rect(s,71-a->x-w,31+a->y*54/MAP,w,imax(1,h*54/MAP),park_status(p,a)==STATUS_OK?13:14);
 }
 ui_frame(s,iclamp(70-p->camera_x/64-3,7,64),iclamp(31+p->camera_y*54/(MAP*64)-3,31,78),7,7,5);
}
typedef struct { int thought,count,guest; } ComplaintRow;
static void complaint_rows(const Park *p,ComplaintRow rows[2]){
 int count[THOUGHT_COUNT]={0},guest[THOUGHT_COUNT]={0};
 for(int i=0;i<MAX_GUESTS;i++)if(p->guests[i].used&&p->guests[i].thought!=HAPPY){
  const Guest *g=&p->guests[i];
  if(!count[g->thought]||(!p->guests[guest[g->thought]].complaint_item&&g->complaint_item))
   guest[g->thought]=i;
  count[g->thought]++;
 }
 for(int n=0;n<2;n++){
  int best=HAPPY;
  for(int i=1;i<THOUGHT_COUNT;i++)if(count[i]>count[best])best=i;
  rows[n]=(ComplaintRow){best,count[best],guest[best]};
  count[best]=0;
 }
}
static void focus_complaint(Park *p,int guest,int item){
 park_cancel(p);
 p->selected=p->guest_selected=-1;
 if(item>=0&&item<MAX_ITEMS&&p->items[item].used){
  const Attraction *a=&p->items[item];int w,h;
  park_dimensions(a->type,a->rotation,&w,&h);
  p->camera_x=a->x*64+w*32;p->camera_y=a->y*64+h*32;p->selected=item;
  park_message(p,guest>=0?guest_thoughts[p->guests[guest].thought]:"Coaster wear is high. Hire a mechanic or close it.");
 }else if(guest>=0){
  const Guest *g=&p->guests[guest];
  p->camera_x=g->x*64+32;p->camera_y=g->y*64+32;p->guest_selected=guest;
  park_message(p,guest_thoughts[g->thought]);
 }
 p->view_2d=1;p->report=REPORT_CLOSED;
}
static void draw_results(const Park *p,const struct surf *s){
 int profit=p->weekend_net>0,attendance=p->arrivals>=24,mood=p->rating>=65;
 panel(s,54,17,212,115);
 ui_text(s,63,24,p->result==1?"WEEKEND GOAL MET":"WEEKEND GOAL MISSED",p->result==1?5:14);
 labelnum(s,63,42,"NET  > 0     ",p->weekend_net,profit?18:14);
 labelnum(s,63,55,"VISITS >= 24 ",p->arrivals,attendance?18:14);
 labelnum(s,63,68,"MOOD >= 65   ",p->rating,mood?18:14);
 ui_text(s,63,86,!profit?"CHECK PRICES AND DAILY COSTS":!attendance?"ADD OPEN, CONNECTED RIDES":
         !mood?"CHECK GUESTS AND FACILITIES":"ALL THREE TARGETS REACHED",4);
 button(s,63,106,66,19,"RETRY",0,0);button(s,137,106,120,19,"KEEP PLAYING",0,0);
}
static void draw_report(const Park *p,const struct surf *s){
 ComplaintRow rows[2];
 if(p->report==REPORT_RESULTS){draw_results(p,s);return;}
 complaint_rows(p,rows);
 panel(s,57,17,207,115);
 ui_text(s,64,22,p->scenario==SEASIDE?"SEASIDE WEEKEND":p->scenario==TOWN_SQUARE?"TOWN SQUARE":"PARK REPORT",5);
 labelnum(s,64,33,"TODAY NET ",p->daily_net,4);
 labelnum(s,64,43,"YESTERDAY ",p->last_net,4);
 labelnum(s,64,53,"HAPPINESS ",p->rating,18);
 labelnum(s,172,53,"VISITS ",p->arrivals,4);
 if(p->scenario){
  labelnum(s,64,63,"WEEKEND NET ",p->weekend_net,4);
  ui_text(s,64,73,p->result==1?"WEEKEND GOAL MET":p->result==2?"WEEKEND GOAL MISSED":"PROFIT / 24 VISITS / 65 HAPPY",p->result==2?14:5);
 }else ui_text(s,64,73,"MOST COMMON GUEST THOUGHTS",5);
 for(int n=0;n<2;n++)if(rows[n].count){
  ui_rect(s,63,82+n*11,194,10,2);
  brief(s,66,83+n*11,guest_thoughts[rows[n].thought],24,14);
  labelnum(s,217,83+n*11,"",rows[n].count,4);ui_text(s,247,83+n*11,">",5);
 }
 if(!rows[0].count){
  if(p->scenario==SEASIDE&&!p->ticks)button(s,63,83,194,17,"INSPECT WORN COASTER >",0,0);
  else ui_text(s,64,84,"NO GUEST COMPLAINTS",18);
 }
 if(p->scenario)button(s,64,106,130,19,p->research>=2?"ALL RIDES READY":p->research_days?"IN RESEARCH":"RESEARCH 1200",0,p->research_days||p->research>=2);
 button(s,203,106,54,19,p->scenario&&!p->ticks?"START":"CLOSE",0,0);
}
static void inspect_draw(Park *p,const struct surf *s){
 const Attraction *a=p->selected>=0?&p->items[p->selected]:0;
 int t=p->tool==BUILD?p->buy_type:a?a->type:0;
 if(p->guest_selected>=0){
  const Guest *g=&p->guests[p->guest_selected];
  panel(s,208,17,109,112);
  labelnum(s,214,23,"GUEST ",p->guest_selected+1,5);
  labelnum(s,214,36,"WALLET ",g->wallet,4);labelnum(s,214,48,"MOOD ",g->mood,5);
  labelnum(s,214,60,"HUNGER ",g->hunger,4);labelnum(s,214,72,"THIRST ",g->thirst,4);
  labelnum(s,214,84,"TOILET ",g->toilet,4);
  brief(s,214,99,guest_thoughts[g->thought],16,18);brief(s,214,110,guest_thoughts[g->thought]+imin(str_len(guest_thoughts[g->thought]),16),16,18);
  return;
 }
 panel(s,208,17,109,112);brief(s,213,23,catalogue[t].name,16,5);
 if(p->tool==BUILD){
  labelnum(s,214,36,"COST ",catalogue[t].cost,4);
  labelnum(s,214,47,"ROTATION ",p->rotation*90,18);
  button(s,213,58,47,12,"< Z",0,0);button(s,265,58,47,12,"R >",0,0);
  labelnum(s,214,75,"COLOUR ",p->colour+1,4);button(s,295,73,17,12,"+",0,0);
  labelnum(s,214,90,"SPEED ",p->speed,4);button(s,295,88,17,12,"+",0,0);
  ui_text(s,214,107,"CLICK TO PLACE",18);ui_text(s,214,118,"RMB CANCELS",23);
 }else if(a){
  labelnum(s,214,35,"PRICE ",a->price,4);button(s,274,32,17,12,"-",0,0);button(s,295,32,17,12,"+",0,0);
  button(s,213,48,59,12,a->open?"OPEN":"CLOSED",a->open,0);button(s,277,48,35,12,"SELL",0,0);
  if(catalogue[t].group==RIDES){
   labelnum(s,214,66,"SPEED ",a->speed,4);button(s,295,63,17,12,"+",0,0);
   labelnum(s,214,81,"WEAR ",100-a->condition,4);
   button(s,270,78,42,12,a->repair?"WAIT":"FIX",0,!p->mechanics);
   labelnum(s,214,94,"QUEUE ",a->queue_length,4);
   labelnum(s,214,105,"VISITS ",a->visitors,4);
  }else{
   labelnum(s,214,66,"STOCK ",a->stock,4);
   labelnum(s,214,79,"ORDER ",a->stock_order,4);
   if(t!=TOILETS){button(s,274,76,17,12,"-",0,0);button(s,295,76,17,12,"+",0,0);}
   labelnum(s,214,94,"SALES ",a->last_sales,4);
   labelnum(s,214,105,"NET ",a->last_net,4);
  }
  if(catalogue[t].group==STANDS&&t!=TOILETS&&!a->stock){ui_text(s,214,118,"SOLD OUT",14);return;}
  ui_text(s,214,118,!a->complete?"PLACE GATES":!a->connected?"NO PATH LINK":a->condition<=10?"BROKEN DOWN":"PATHS CONNECTED",a->connected?18:14);
 }
}
void ui_draw(Park *p,const struct surf *s,const Input *in){
 int i;char b[100];
 if(!p->started){draw_title(p,s,in);goto over;}
 ui_rect(s,0,0,320,14,1);labelnum(s,106,4,"CASH ",p->cash,p->cash<0?14:5);
 labelnum(s,190,4,"GUESTS ",park_active(p),4);
 if(p->paused)ui_text(s,268,4,"PAUSED",14);else labelnum(s,268,4,"DAY ",p->day,4);
 if(p->minimap&&p->started)draw_map(p,s);
 if(inspector(p)&&p->started)inspect_draw(p,s);
 if(p->report&&p->started)draw_report(p,s);
 ui_rect(s,0,137,320,15,1);
 {
  int length=str_len(p->message),split=imin(length,52);
  if(length>52){
   while(split>0&&p->message[split]!=' ')split--;
   if(!split)split=52;
  }
  brief(s,4,138,p->message,split,4);
  if(split<length)brief(s,4,145,p->message+split+(p->message[split]==' '),52,23);
 }
 panel(s,0,152,320,34);
 if(p->category==RIDES||p->category==STANDS){
  int list[ITEM_COUNT],n=0;
  for(i=0;i<ITEM_COUNT;i++)if(catalogue[i].group==p->category)list[n++]=i;
  if(p->page*3>=n)p->page=0;
  button(s,1,155,12,27,"<",0,0);button(s,307,155,12,27,">",0,0);
  for(i=0;i<3&&p->page*3+i<n;i++){int t=list[p->page*3+i],x=16+i*97,disabled=p->cash<catalogue[t].cost||!park_unlocked(p,t);
   ui_rect(s,x,155,94,27,p->buy_type==t?28:2);ui_frame(s,x,155,94,27,disabled?22:3);
   brief(s,x+3,158,catalogue[t].name,15,disabled?22:4);
   labelnum(s,x+3,170,"",catalogue[t].cost,disabled?22:5);
   b[0]=(char)('0'+catalogue[t].w);b[1]='X';b[2]=(char)('0'+catalogue[t].h);b[3]=0;ui_text(s,x+68,170,b,18);
  }
 }else if(p->category==STAFF){
  button(s,4,155,152,27,"SECURITY +",0,p->cash<500);button(s,163,155,152,27,"MECHANIC +",0,p->cash<500);
  labelnum(s,9,175,"HIRED ",p->security,5);labelnum(s,168,175,"HIRED ",p->mechanics,5);
 }else if(p->category==LANDSCAPE){
  button(s,4,155,75,27,"PATH 20",p->tool==PATH,0);button(s,82,155,75,27,"QUEUE 20",p->tool==QUEUE,0);
  button(s,161,155,75,27,"TREE 50",p->tool==TREE,0);button(s,240,155,75,27,"DEMOLISH",p->tool==ERASE,0);
 }else{
  labelnum(s,7,157,"ENTRY ",p->ticket,5);button(s,73,155,18,13,"-",0,0);button(s,94,155,18,13,"+",0,0);
  button(s,118,155,69,13,p->park_open?"PARK OPEN":"CLOSED",p->park_open,0);
  button(s,193,155,57,13,p->paused?"RESUME":"PAUSE",p->paused,0);
  {char speed[12];str_num(str_cat(speed,"SPEED X"),fair_speed);button(s,256,155,59,13,speed,fair_speed>1,0);}
  button(s,4,170,101,13,"PARK REPORT",0,0);button(s,109,170,101,13,"MAP",p->minimap,0);
  button(s,214,170,101,13,p->view_2d?"3D VIEW":"2D MAP VIEW",0,0);
 }
 button(s,0,186,56,14,"RIDES",p->category==RIDES,0);button(s,56,186,56,14,"STANDS",p->category==STANDS,0);
 button(s,112,186,56,14,"STAFF",p->category==STAFF,0);button(s,168,186,56,14,"PATHS",p->category==LANDSCAPE,0);
 button(s,224,186,56,14,"PARK",p->category==PARK_MENU,0);button(s,280,186,40,14,"HELP",0,0);
 draw_menu_bar(p,s,in);
over:
 if(p->show_help){
  panel(s,10,18,300,162);ui_text(s,82,27,"FAIRGROUND HANDBOOK",5);
  ui_text(s,18,43,"1. CHOOSE A RIDE OR STAND BELOW.",4);
  ui_text(s,18,55,"2. R / Z ROTATE; CLICK TO BUILD.",4);
  ui_text(s,18,67,"3. PLACE RIDE ENTRANCE, THEN EXIT.",4);
  ui_text(s,18,79,"4. PATH BOTH GATES TO THE FRONT GATE.",4);
  ui_text(s,18,91,"CLICK RIDES TO SET PRICE/COLOUR/SPEED.",18);
  ui_text(s,18,103,"HOLD RIGHT BUTTON AND DRAG: MOVE ROUND.",4);
  ui_text(s,18,115,"RIGHT CLICK: ZOOM IN OR OUT, OR CANCEL.",4);
  ui_text(s,18,127,"SPACE PAUSE. V 2D/3D. Q/E TURN. +/- ZOOM",4);
  ui_text(s,18,139,"STAFF: 500 HIRE; 250/350 DAILY WAGES.",23);
  ui_text(s,18,151,"RIDES WEAR OUT. MECHANICS REPAIR THEM.",23);
  ui_text(s,52,166,"CLICK/H RETURN. F10 QUITS.",5);
 }
 /* Software pointer is shared by SDL and the Amiga hardware platform. */
 if(!fair_hardware_pointer){
 for(i=0;i<9;i++){ui_pixel(s,in->mx,in->my+i,1);ui_pixel(s,in->mx+i/2,in->my+i,1);}
 for(i=0;i<7;i++)ui_pixel(s,in->mx+1,in->my+i,31);
 }
}
static void inspect_click(Park *p,int x,int y){
 Attraction *a=p->selected>=0?&p->items[p->selected]:0;
 if(p->tool==BUILD){
  if(hit(x,y,213,58,47,12))p->rotation=(p->rotation+3)&3;
  if(hit(x,y,265,58,47,12))p->rotation=(p->rotation+1)&3;
  if(hit(x,y,295,73,17,12))p->colour=(p->colour+1)%6;
  if(hit(x,y,295,88,17,12))p->speed=p->speed%3+1;
 }else if(a&&p->pending<0){
  if(hit(x,y,274,32,17,12)&&a->price)a->price--;
  if(hit(x,y,295,32,17,12)&&a->price<100)a->price++;
  if(hit(x,y,213,48,59,12))a->open=!a->open;
  if(hit(x,y,277,48,35,12))park_remove(p,a->x,a->y);
  if(catalogue[a->type].group==RIDES){
   if(hit(x,y,295,63,17,12))a->speed=a->speed%3+1;
   if(hit(x,y,270,78,42,12)){
    if(p->mechanics)a->repair=1;
    else park_message(p,"Hire a mechanic before requesting a repair.");
   }
  }else if(a->type!=TOILETS){
   if(hit(x,y,274,76,17,12)&&a->stock_order>=8)a->stock_order-=8;
   if(hit(x,y,295,76,17,12)&&a->stock_order<=88)a->stock_order+=8;
  }
 }
}
static void menu_do(Park *p,int what);
static void zoom_to(Park *p,int mx,int my){
 int x,y,near=p->camera_distance>1000;
 if(!scene_ground(p,mx,my,&x,&y))return;
 p->camera_distance=near?750:1900;
 if(near){p->camera_x=iclamp(x,0,MAP*64);p->camera_y=iclamp(y,0,MAP*64);}
}
/* The right button: hold it and the ground moves with the mouse; click it to
 * zoom in there, or out again. With something in hand, a click puts it down. */
static void right_button(Park *p,const Input *in){
 if(in->right&&!menu_right&&hit(in->mx,in->my,0,VIEW_TOP,SCREEN_W,VIEW_BOTTOM-VIEW_TOP)){drag.on=1;drag.moved=0;drag.x=in->mx;drag.y=in->my;}
 if(!drag.on)return;
 if(iabs(in->mx-drag.x)+iabs(in->my-drag.y)>=(drag.moved?1:4)){
  int x0,y0,x1,y1;drag.moved=1;
  if(scene_ground(p,drag.x,drag.y,&x0,&y0)&&scene_ground(p,in->mx,in->my,&x1,&y1)){
   p->camera_x=iclamp(p->camera_x+iclamp(x0-x1,-900,900),0,MAP*64);p->camera_y=iclamp(p->camera_y+iclamp(y0-y1,-900,900),0,MAP*64);}
  drag.x=in->mx;drag.y=in->my;
 }
 if(in->rheld)return;
 drag.on=0;if(drag.moved)return;
 if(p->tool!=SELECT||p->pending>=0||p->selected>=0||p->guest_selected>=0){park_cancel(p);p->selected=p->guest_selected=-1;}
 else zoom_to(p,drag.x,drag.y);
}
/* 1: the menus or the question took it. */
static int menu_input(Park *p,const Input *in){
 int m=menu_at(in->mx,in->my),r;
 if(ask){int what=ask;
  if(in->key==KEY_ESC||in->right||(in->left&&hit(in->mx,in->my,196,72,58,16))){ask=0;return 1;}
  if(in->left&&hit(in->mx,in->my,66,72,58,16)){ask=0;p->save_action=what==M_QUIT?DO_SAVE_QUIT:DO_SAVE_NEW;}
  if(in->left&&hit(in->mx,in->my,131,72,58,16)){ask=0;if(what==M_QUIT)p->save_action=DO_QUIT;else ui_title(p);}
  return 1;}
 if(menu_open<0){
  if(m<0||!(in->left||in->right))return 0;
  menu_open=m;menu_right=in->right;return 1;}
 if(m>=0&&m!=menu_open){menu_open=m;return 1;}
 r=menu_row(in->mx,in->my);
 if(menu_right?!in->rheld:in->left||in->right){
  int what=r>=0?menus[menu_open].row[r].what:0;
  if(menu_right&&m>=0){menu_right=0;return 1;}      /* let go on the bar: it stays */
  menu_open=-1;menu_right=0;if(what)menu_do(p,what);
 }else if(in->key==KEY_ESC)menu_open=-1,menu_right=0;
 return 1;
}
static void menu_do(Park *p,int what){
 switch(what){
  case M_NEW:case M_QUIT:park_cancel(p);ask=what;break;
  case M_SAVE:p->save_action=DO_SAVE;break;
  case M_LOAD:p->save_action=DO_LOAD;break;
  case M_VIEW:cycle_view(p);break;
  case M_NEAR:p->camera_distance=imax(550,p->camera_distance*3/4);break;
  case M_FAR:p->camera_distance=imin(3500,p->camera_distance*4/3);break;
  case M_TURN:if(p->view_2d)park_message(p,"The 2D map stays north up. Turn in the 3D view.");else p->camera_yaw=(p->camera_yaw+512)&4095;break;
  case M_DETAIL:cycle_detail(p);break;
  case M_MAP:p->minimap=!p->minimap;break;
  case M_REPORT:p->report=REPORT_PARK;break;
  case M_PAUSE:p->paused=!p->paused;break;
  case M_SPEED:fair_speed=fair_speed%4*2+(fair_speed==4);break;
  case M_GATE:p->park_open=!p->park_open;break;
  case M_HELP:p->show_help=1;break;
 }
}
void game_input(Park *p,const Input *in){
 int x,y,prev_x=p->hover_x,prev_y=p->hover_y;
 if(in->key==KEY_QUIT){if(!p->started||ask)p->save_action=DO_QUIT;else{menu_open=-1;p->show_help=0;ask=M_QUIT;}return;}
 if(p->started&&!p->show_help&&menu_input(p,in))return;
 if(in->key==KEY_LOAD){p->save_action=DO_LOAD;return;}
 if(in->key==KEY_SAVE&&p->started){p->save_action=DO_SAVE;return;}
 if(in->key==KEY_MAP&&p->started){p->minimap=!p->minimap;return;}
 if(in->key==KEY_REPORT&&p->started&&p->report!=REPORT_RESULTS){
  p->report=p->report?REPORT_CLOSED:REPORT_PARK;return;
 }
 if(p->report&&p->started){
  if(p->report==REPORT_RESULTS){
   if(in->left&&hit(in->mx,in->my,63,106,66,19)){int view=p->view_2d;park_scenario(p,p->scenario);p->view_2d=view;}
   else if(in->key==KEY_ESC||(in->left&&hit(in->mx,in->my,137,106,120,19)))p->report=REPORT_CLOSED;
   return;
  }
  if(in->key==KEY_PAUSE)p->paused=!p->paused;
  if(in->key==KEY_ESC||(in->left&&hit(in->mx,in->my,203,106,54,19)))p->report=REPORT_CLOSED;
  else if(in->left&&hit(in->mx,in->my,64,106,130,19)&&park_research(p))park_message(p,"Research funded. Check back tomorrow.");
  else if(in->left&&hit(in->mx,in->my,63,82,194,22)){
   ComplaintRow rows[2];int n=(in->my-82)/11;
   complaint_rows(p,rows);
   if(rows[n].count)focus_complaint(p,rows[n].guest,p->guests[rows[n].guest].complaint_item-1);
   else if(p->scenario==SEASIDE&&!p->ticks){
    p->paused=1;
    focus_complaint(p,-1,0);
    park_message(p,"Coaster wear is high. Hire a mechanic. Space starts the clock.");
   }
  }
  return;
 }
 if(in->key==KEY_VIEW){cycle_view(p);return;}
 if(in->key==KEY_DETAIL){cycle_detail(p);return;}
 if(in->key==KEY_HELP){p->show_help=!p->show_help;return;}
 if(p->show_help){if(in->left||in->key==KEY_ESC)p->show_help=0;return;}
 if(!p->started){
  int what=in->left?title_at(in->mx,in->my):-1,view=p->view_2d;
  if(what<0)return;
  if(what<=T_HARD){park_init(p,what);p->started=1;}
  else if(what==T_SHOW)park_demo(p);
  else if(what==T_SEASIDE)park_scenario(p,SEASIDE);
  else if(what==T_TOWN)park_scenario(p,TOWN_SQUARE);
  else if(what==T_LOAD)p->save_action=DO_LOAD;
  else if(what==T_HELP)p->show_help=1;
  else p->save_action=DO_QUIT;
  p->view_2d=view;return;
 }
 if(in->key==KEY_ESC){park_cancel(p);p->guest_selected=-1;}
 right_button(p,in);if(drag.on&&drag.moved)return;
 if(in->left&&p->minimap&&hit(in->mx,in->my,7,31,64,54)){
  p->camera_x=(70-in->mx)*64+32;p->camera_y=(in->my-31)*MAP*64/54;
  return;
 }
 if(in->key==KEY_ROTATE)p->rotation=(p->rotation+1)&3;
 if(in->key==KEY_BACKROTATE)p->rotation=(p->rotation+3)&3;
 {int side=(in->key==KEY_RIGHT)-(in->key==KEY_LEFT),forward=(in->key==KEY_UP)-(in->key==KEY_DOWN);
  int yaw=p->view_2d?CAMERA_STRAIGHT:p->camera_yaw;
  p->camera_x+=(icos(yaw)*side+isin(yaw)*forward)*64/16384;
  p->camera_y+=(-isin(yaw)*side+icos(yaw)*forward)*64/16384;
 }
 if(!p->view_2d&&in->key==KEY_ORBIT_L)p->camera_yaw=(p->camera_yaw-128)&4095;
 if(!p->view_2d&&in->key==KEY_ORBIT_R)p->camera_yaw=(p->camera_yaw+128)&4095;
 if(in->key==KEY_ZOOM_IN||in->wheel>0)p->camera_distance-=100;
 if(in->key==KEY_ZOOM_OUT||in->wheel<0)p->camera_distance+=100;
 p->camera_x=iclamp(p->camera_x,0,MAP*64);p->camera_y=iclamp(p->camera_y,0,MAP*64);
 p->camera_distance=iclamp(p->camera_distance,550,3500);
 if(in->key==KEY_PAUSE)p->paused=!p->paused;
 if(in->key==KEY_TAB){p->category=(p->category+1)%5;p->page=0;}
 p->hover_x=p->hover_y=-1;
 if(!(inspector(p)&&hit(in->mx,in->my,208,17,109,112))&&scene_pick(p,in->mx,in->my,&x,&y)){
  p->hover_x=x;p->hover_y=y;
  if(in->left||(in->held&&(p->tool==PATH||p->tool==TREE||p->tool==QUEUE))){
   if(p->tool==SELECT&&y>=GATE_Y-1&&x>=GATE_X-2&&x<=GATE_X+2){p->category=PARK_MENU;p->selected=-1;}
   else{
    p->guest_selected=p->tool==SELECT?guest_at(p,in->mx,in->my):-1;
    if(p->guest_selected>=0)p->selected=-1;
    else if(!in->left&&prev_x>=0&&prev_y>=0&&(p->tool==PATH||p->tool==QUEUE))
     park_path_stroke(p,prev_x,prev_y,x,y,p->tool==QUEUE);
    else park_place(p,x,y);
   }
  }
 }
 if(!in->left)return;x=in->mx;y=in->my;
 if(inspector(p)&&hit(x,y,208,17,109,112)){if(p->guest_selected<0)inspect_click(p,x,y);return;}
 if(y>=186){int c=x/56;if(c>=5){p->show_help=1;return;}
  p->category=c;p->page=0;p->guest_selected=-1;return;
 }
 if(y<152)return;
 if(p->category==RIDES||p->category==STANDS){int list[ITEM_COUNT],n=0,i;
  for(i=0;i<ITEM_COUNT;i++)if(catalogue[i].group==p->category)list[n++]=i;
  if(x<14){p->page=(p->page+(n+2)/3-1)%((n+2)/3);return;}
  if(x>=307){p->page=(p->page+1)%((n+2)/3);return;}
  i=p->page*3+(x-16)/97;if(x>=16&&i<n)park_choose(p,list[i]);
 }else if(p->category==STAFF){park_hire(p,x>=160);}
 else if(p->category==LANDSCAPE){park_cancel(p);p->selected=-1;p->tool=x<80?PATH:x<158?QUEUE:x<238?TREE:ERASE;
  park_message(p,p->tool==PATH?"Drag paths to connect rides and stands to the gate.":p->tool==QUEUE?"Lay blue queue tiles from a ride entrance.":p->tool==TREE?"Plant trees for 50 each.":"Click to sell a ride or remove a path/tree.");
 }else{
  if(hit(x,y,4,170,101,13))p->report=REPORT_PARK;
  if(hit(x,y,109,170,101,13))p->minimap=!p->minimap;
  if(hit(x,y,214,170,101,13))cycle_view(p);
  if(hit(x,y,73,155,18,13)&&p->ticket)p->ticket--;
  if(hit(x,y,94,155,18,13)&&p->ticket<100)p->ticket++;
  if(hit(x,y,118,155,69,13))p->park_open=!p->park_open;
  if(hit(x,y,193,155,57,13))p->paused=!p->paused;
  if(hit(x,y,256,155,59,13))menu_do(p,M_SPEED);
 }
}
