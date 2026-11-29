#include "park.h"
#include <string.h>
const ItemDef catalogue[ITEM_COUNT]={
 {"Bouncy Castle",RIDES,3,3,16,8,3500,25,2},
 {"Ghost Train",RIDES,5,4,25,16,12000,65,4},
 {"Wooden Mine Coaster",RIDES,8,5,48,24,48000,180,6},
 {"Corkscrew",RIDES,7,5,55,24,65000,240,7},
 {"Mini Mouse",RIDES,5,4,32,12,22000,90,4},
 {"Ice Cream",STANDS,2,2,8,8,1500,18,2},
 {"Candy Floss",STANDS,2,2,8,8,1200,15,2},
 {"Toilets",STANDS,2,3,14,12,2500,30,0},
 {"Coffee Shop",STANDS,3,2,9,8,2800,22,3},
 {"Fish and Chips",STANDS,3,2,12,10,3200,28,4},
 {"Tea Cups",RIDES,3,3,19,12,6500,35,3},
 {"Pirate Ship",RIDES,4,3,28,16,14000,65,4},
 {"Jets and Planes",RIDES,4,4,22,12,9000,45,3},
 {"Dodgem Cars",RIDES,4,4,28,16,11500,55,4},
 {"Horse Carousel",RIDES,4,4,24,16,9500,40,3},
 {"Helter Skelter",RIDES,3,3,20,8,5500,25,2},
 {"Railway",RIDES,7,5,26,24,18000,75,3},
 {"Ski Jump",RIDES,4,4,30,16,15500,70,4},
 {"Twister",RIDES,4,4,32,18,16500,80,4},
 {"Waltzer",RIDES,4,4,29,16,13000,60,4},
 {"Amusements",RIDES,4,3,24,16,10500,50,3}
};
const char *const guest_thoughts[THOUGHT_COUNT]={
 "Having a good time","I am hungry","I am thirsty","I need a toilet",
 "Queue is too long","That costs too much","The ride broke down","They sold out"
};
static int shop(const Attraction *a){return catalogue[a->type].group==STANDS&&a->type!=TOILETS;}
static int inside(int x,int y){return x>=1&&y>=1&&x<MAP-1&&y<MAP-1;}
int park_land(const Park *p,int x,int y){
 if(!inside(x,y))return 0;
 if(p->scenario==SEASIDE)return x<GATE_X+14;
 if(p->scenario==TOWN_SQUARE)return x>=GATE_X-8&&x<=GATE_X+8&&y>=GATE_Y-17;
 return 1;
}
static int abs_i(int x){return x<0?-x:x;}
static uint32_t random_p(Park *p){p->rng=p->rng*1664525u+1013904223u;return p->rng;}
void park_message(Park *p,const char *s){int i=0;while(s[i]&&i<99){p->message[i]=s[i];i++;}p->message[i]=0;}
void park_init(Park *p,int d){
 int y;memset(p,0,sizeof(*p));p->difficulty=(uint8_t)(d<0?0:d>2?2:d);
 p->cash=p->difficulty==0?500000:p->difficulty==1?250000:100000;
 p->selected=p->pending=p->guest_selected=-1;p->rating=70;p->buy_type=-1;p->hover_x=p->hover_y=-1;
 p->ticket=10;p->park_open=1;p->rng=0xaff2026;p->day=1;p->speed=1;
 p->camera_x=GATE_X*64+32;p->camera_y=(GATE_Y-14)*64+32;p->camera_yaw=CAMERA_STRAIGHT;p->camera_distance=2400;
 for(y=GATE_Y-5;y<=GATE_Y;y++)p->paths[y][GATE_X]=1;
 park_connect(p);park_message(p,"Welcome! Choose Rides or Stands below.");
}
void park_dimensions(int t,int r,int *w,int *h){
 *w=catalogue[t].w;*h=catalogue[t].h;if(r&1){int z=*w;*w=*h;*h=z;}
}
static int body_at(const Park *p,int x,int y){
 int i,w,h;for(i=0;i<MAX_ITEMS;i++)if(p->items[i].used){
  const Attraction *a=&p->items[i];park_dimensions(a->type,a->rotation,&w,&h);
  if(x>=a->x&&x<a->x+w&&y>=a->y&&y<a->y+h)return i;
 }return -1;
}
int park_at(const Park *p,int x,int y){
 int i=body_at(p,x,y);if(i>=0)return i;
 for(i=0;i<MAX_ITEMS;i++)if(p->items[i].used&&
  ((p->items[i].ex==x&&p->items[i].ey==y)||(p->items[i].xx==x&&p->items[i].xy==y)))return i;
 return -1;
}
int park_can_place(const Park *p,int t,int x,int y,int rot){
 int xx,yy,w,h;if(t<0||t>=ITEM_COUNT)return 0;park_dimensions(t,rot,&w,&h);
 if(!park_land(p,x,y)||!park_land(p,x+w-1,y+h-1))return 0;
 for(yy=y;yy<y+h;yy++)for(xx=x;xx<x+w;xx++)
  if(p->paths[yy][xx]||p->trees[yy][xx]||park_at(p,xx,yy)>=0||(yy>=GATE_Y-1&&abs_i(xx-GATE_X)<=2))return 0;
 return 1;
}
void park_cancel(Park *p){
 if(p->pending>=0){Attraction *a=&p->items[p->pending];
  p->cash+=catalogue[a->type].cost;p->spent-=catalogue[a->type].cost;
  memset(a,0,sizeof(*a));if(p->selected==p->pending)p->selected=-1;
  park_connect(p);
 }
 p->pending=-1;p->tool=SELECT;p->buy_type=-1;
 park_message(p,"Select an attraction, or choose a build tool.");
}
int park_choose(Park *p,int t){
 if(t<0||t>=ITEM_COUNT)return 0;park_cancel(p);
 if(!park_unlocked(p,t)){park_message(p,"This attraction needs research. Open the park report.");return 0;}
 if(p->cash<catalogue[t].cost){park_message(p,"Not enough cash for this item.");return 0;}
 p->buy_type=t;p->tool=BUILD;p->rotation=0;
 park_message(p,"Place footprint. R / Z rotate. Right click cancels.");return 1;
}
int park_gate_valid(const Park *p,int id,int x,int y){
 int w,h;const Attraction *a;if(!park_land(p,x,y)||id<0||id>=MAX_ITEMS)return 0;
 a=&p->items[id];park_dimensions(a->type,a->rotation,&w,&h);
 if(!((x==a->x-1||x==a->x+w)&&(y>=a->y&&y<a->y+h))&&
    !((y==a->y-1||y==a->y+h)&&(x>=a->x&&x<a->x+w)))return 0;
 if(park_at(p,x,y)>=0||p->trees[y][x]||(y==GATE_Y&&x==GATE_X))return 0;
 return 1;
}
int park_place(Park *p,int x,int y){
 int i;if(p->tool==BUILD){
  if(!park_can_place(p,p->buy_type,x,y,p->rotation)){park_message(p,"Footprint blocked or outside the park.");return 0;}
  if(p->cash<catalogue[p->buy_type].cost){park_message(p,"Not enough cash.");return 0;}
  for(i=0;i<MAX_ITEMS&&p->items[i].used;i++){}if(i==MAX_ITEMS){park_message(p,"Park attraction limit reached.");return 0;}
  {Attraction *a=&p->items[i];memset(a,0,sizeof(*a));
   a->used=1;a->type=(uint8_t)p->buy_type;a->x=(uint8_t)x;a->y=(uint8_t)y;
   a->rotation=(uint8_t)p->rotation;a->colour=(uint8_t)p->colour;a->speed=(uint8_t)p->speed;
   a->ex=a->ey=a->xx=a->xy=-1;a->condition=100;a->price=catalogue[a->type].price;a->open=1;
   if(shop(a))a->stock=a->stock_order=24;
   p->cash-=catalogue[a->type].cost;p->spent+=catalogue[a->type].cost;p->selected=i;
   if(catalogue[a->type].group==RIDES){p->pending=i;p->tool=ENTRANCE;park_message(p,"Place ENTRANCE beside the ride footprint.");}
   else {a->complete=1;p->tool=SELECT;p->buy_type=-1;park_message(p,"Stand built. Connect an adjacent path.");}
  }park_connect(p);return 1;
 }
 if(p->tool==ENTRANCE||p->tool==EXIT){
  Attraction *a=&p->items[p->pending];
  if(!park_gate_valid(p,p->pending,x,y)){park_message(p,"Choose a free tile beside the ride; gates must differ.");return 0;}
  if(p->tool==ENTRANCE){a->ex=(int8_t)x;a->ey=(int8_t)y;p->tool=EXIT;park_message(p,"Place EXIT beside the ride footprint.");}
  else {a->xx=(int8_t)x;a->xy=(int8_t)y;a->complete=1;p->pending=-1;p->tool=SELECT;p->buy_type=-1;
   park_message(p,"Ride built! Add paths to BOTH gates to open it.");}
  park_connect(p);return 1;
 }
 if(p->tool==PATH)return park_path(p,x,y);
 if(p->tool==QUEUE)return park_queue(p,x,y);
 if(p->tool==TREE)return park_tree(p,x,y);
 if(p->tool==ERASE)return park_remove(p,x,y);
 p->selected=park_at(p,x,y);return p->selected>=0;
}
static int paint_path(Park *p,int x,int y,int queue,int *changed){
 if(!park_land(p,x,y)||body_at(p,x,y)>=0||p->trees[y][x]||(queue&&x==GATE_X&&y==GATE_Y)){
  park_message(p,"Path tile blocked.");return 0;
 }
 if(p->paths[y][x]){
  if(queue)p->paths[y][x]=2;
  return 1;
 }
 if(p->cash<20){park_message(p,"A path costs 20.");return 0;}
 p->paths[y][x]=(uint8_t)(queue?2:1);p->cash-=20;p->spent+=20;*changed=1;
 return 1;
}
int park_path(Park *p,int x,int y){
 int changed=0,ok=paint_path(p,x,y,0,&changed);
 if(changed)park_connect(p);
 return ok;
}
int park_queue(Park *p,int x,int y){
 int changed=0,ok=paint_path(p,x,y,1,&changed);
 if(changed)park_connect(p);
 return ok;
}
void park_path_stroke(Park *p,int x,int y,int end_x,int end_y,int queue){
 int changed=0,dx=abs_i(end_x-x),dy=abs_i(end_y-y),error=dx-dy;
 int sx=x<end_x?1:-1,sy=y<end_y?1:-1;
 /* Walk a four-connected line so a quick diagonal drag still connects. */
 while(paint_path(p,x,y,queue,&changed)&&(x!=end_x||y!=end_y)){
  if(x!=end_x&&(y==end_y||error>=0)){x+=sx;error-=dy;}
  else{y+=sy;error+=dx;}
 }
 if(changed)park_connect(p);
}
int park_unlocked(const Park *p,int type){
 int tier=type==CORKSCREW?2:type==WOODEN||type==MOUSE||type==RAILWAY||type==TWISTER?1:0;
 return !p->scenario||p->research>=tier;
}
int park_research(Park *p){
 if(!p->scenario||p->research>=2||p->research_days||p->cash<1200)return 0;
 p->research_days=1;p->cash-=1200;p->spent+=1200;p->daily_net-=1200;
 return 1;
}
int park_tree(Park *p,int x,int y){
 if(!park_land(p,x,y)||park_at(p,x,y)>=0||p->paths[y][x]||p->trees[y][x]||p->cash<50)return 0;
 p->trees[y][x]=1;p->cash-=50;p->spent+=50;return 1;
}
int park_remove(Park *p,int x,int y){
 int id;if(!inside(x,y)||(x==GATE_X&&y==GATE_Y))return 0;
 id=park_at(p,x,y);if(id>=0){
  if(p->pending>=0)return 0;
  p->cash+=catalogue[p->items[id].type].cost/2;p->items[id].used=0;p->selected=-1;
  for(int i=0;i<MAX_GUESTS;i++)if(p->guests[i].used){
   Guest *g=&p->guests[i];
   if(g->target==id){g->target=-1;g->wait=g->riding=0;}
   if(g->complaint_item==id+1)g->complaint_item=0;
  }
  park_message(p,"Attraction sold for half its purchase price.");
 }else if(p->trees[y][x])p->trees[y][x]=0;else p->paths[y][x]=0;
 park_connect(p);return 1;
}
void park_connect(Park *p){
 uint16_t queue[MAP*MAP],dist[MAP][MAP];int head=0,tail=0,i,x,y,d,w,h;
 static const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
 memset(p->reachable,0,sizeof(p->reachable));queue[tail++]=GATE_Y*MAP+GATE_X;p->reachable[GATE_Y][GATE_X]=1;
 while(head<tail){int cell=queue[head++];x=cell%MAP;y=cell/MAP;
  for(d=0;d<4;d++){int nx=x+dx[d],ny=y+dy[d];
   if(inside(nx,ny)&&p->paths[ny][nx]&&!p->reachable[ny][nx]){p->reachable[ny][nx]=1;queue[tail++]=(uint16_t)(ny*MAP+nx);}
  }
 }
 for(i=0;i<MAX_ITEMS;i++)if(p->items[i].used){Attraction *a=&p->items[i];a->connected=0;if(!a->complete)continue;
  if(catalogue[a->type].group==RIDES){
   a->connected=(uint8_t)(a->ex>=0&&a->xx>=0&&p->reachable[(int)a->ey][(int)a->ex]&&p->reachable[(int)a->xy][(int)a->xx]);
  }else{park_dimensions(a->type,a->rotation,&w,&h);
   for(y=a->y-1;y<=a->y+h;y++)for(x=a->x-1;x<=a->x+w;x++)
    if(inside(x,y)&&((x==a->x-1||x==a->x+w)^(y==a->y-1||y==a->y+h))&&p->reachable[y][x])a->connected=1;
  }
 }
 /* Multi-source BFS for stands, a single entrance source for each ride.
  * Guests follow these fields without a path search every frame. */
 for(i=0;i<=MAX_ITEMS;i++){
  Attraction *a=i<MAX_ITEMS?&p->items[i]:0;
  uint8_t (*step)[MAP]=p->routes[i];
  if(a&&!a->used)continue;
  memset(step,0,MAP*MAP);
  if(a&&!a->connected)continue;
  memset(dist,255,sizeof(dist));
  head=tail=0;
  if(!a){dist[GATE_Y][GATE_X]=0;step[GATE_Y][GATE_X]=ROUTE_GOAL;queue[tail++]=GATE_Y*MAP+GATE_X;}
  else if(catalogue[a->type].group==RIDES){dist[(int)a->ey][(int)a->ex]=0;step[(int)a->ey][(int)a->ex]=ROUTE_GOAL;queue[tail++]=(uint16_t)(a->ey*MAP+a->ex);}
  else {park_dimensions(a->type,a->rotation,&w,&h);
   for(y=a->y-1;y<=a->y+h;y++)for(x=a->x-1;x<=a->x+w;x++)
    if(inside(x,y)&&p->reachable[y][x]&&((x==a->x-1||x==a->x+w)^(y==a->y-1||y==a->y+h))){dist[y][x]=0;step[y][x]=ROUTE_GOAL;queue[tail++]=(uint16_t)(y*MAP+x);}
  }
  while(head<tail){
   int cell=queue[head++],next;
   x=cell%MAP;y=cell/MAP;next=dist[y][x]+1;
   for(d=0;d<4;d++){
    int nx=x+dx[d],ny=y+dy[d];
    if(!inside(nx,ny)||!p->reachable[ny][nx])continue;
    if(dist[ny][nx]==65535){
     dist[ny][nx]=(uint16_t)next;queue[tail++]=(uint16_t)(ny*MAP+nx);
    }
    /* Keep every shortest exit, so seeded tie-breaking stays the same. */
    if(dist[ny][nx]==next)step[ny][nx]|=(uint8_t)(1u<<((d+2)&3));
   }
  }
 }
}
int park_hire(Park *p,int mechanic){
 uint8_t *n=mechanic?&p->mechanics:&p->security;
 if(*n>=20||p->cash<500){park_message(p,"Hiring costs 500; maximum 20 per role.");return 0;}
 (*n)++;p->cash-=500;p->spent+=500;park_message(p,mechanic?"Mechanic hired. Repairs rides and reduces wear.":"Security hired. Reduces daily theft losses.");return 1;
}
int park_active(const Park *p){int n=0,i;for(i=0;i<MAX_GUESTS;i++)n+=p->guests[i].used!=0;return n;}
static int available(const Attraction *a){
 return a->used&&a->open&&a->connected&&a->condition>10;
}
static int desired(const Guest *g,const Attraction *a){
 if(a->type==TOILETS)return g->toilet>=24?70+g->toilet:0;
 if(a->type==COFFEE)return g->thirst>=20?60+g->thirst:0;
 if(shop(a))return g->hunger>=20?60+g->hunger:0;
 return 10+catalogue[a->type].appeal/6-a->queue_length;
}
static void complaint(Guest *g,int thought,int item){
 g->complaint_item=(uint8_t)(item+1);
 g->thought=(uint8_t)thought;g->mood=(uint8_t)(g->mood>8?g->mood-8:0);
}
static void tally_rating(Park *p){
 int i,count=0,sum=0;
 for(i=0;i<MAX_GUESTS;i++)if(p->guests[i].used){count++;sum+=p->guests[i].mood;}
 if(count)p->rating=(uint8_t)(sum/count);
}
static void next_day(Park *p){
 int i,cost=250*p->security+350*p->mechanics;
 for(i=0;i<MAX_ITEMS;i++)if(p->items[i].used&&p->items[i].complete){
  Attraction *a=&p->items[i];
  int bill=a->open?catalogue[a->type].upkeep:0;
  if(a->open)a->condition=(uint8_t)(a->condition>4+p->difficulty?a->condition-4-p->difficulty:0);
  if(catalogue[a->type].group==RIDES&&p->mechanics)
   a->condition=(uint8_t)(a->condition+p->mechanics*12>100?100:a->condition+p->mechanics*12);
  if(shop(a)&&a->stock<a->stock_order&&p->cash>=a->stock_order-a->stock){
   bill+=a->stock_order-a->stock;a->stock=a->stock_order;
  }
  cost+=bill;a->last_sales=a->daily_sales;a->daily_sales=0;
  a->last_net=a->daily_net-bill;a->daily_net=0;
 }
 cost+=(park_active(p)*(3+p->difficulty*2))/(1+p->security*3);
 p->cash-=cost;p->spent+=cost;p->last_net=p->daily_net-cost;p->daily_net=0;
 if(p->day<3)p->weekend_net+=p->last_net;
 p->day++;
 tally_rating(p);
 if(p->scenario&&!p->result&&p->day==3){
  p->result=p->weekend_net>0&&p->rating>=65&&p->arrivals>=24?1:2;
  p->report=REPORT_RESULTS;
 }
 if(p->research_days&&!--p->research_days){p->research++;park_message(p,"Research complete. New rides are available.");}
 else park_message(p,"New day. Yesterday's results are in the park report.");
}
static void serve(Park *p,Guest *g,Attraction *a){
 int is_ride=catalogue[a->type].group==RIDES;
 int ride_speed=a->speed?a->speed:1;
 g->wallet-=a->price;g->wait=0;g->thought=HAPPY;g->complaint_item=0;
 g->mood=(uint8_t)(g->mood>91?100:g->mood+9);
 a->visitors++;a->daily_sales++;a->income+=a->price;a->daily_net+=a->price;
 p->cash+=a->price;p->earned+=a->price;p->daily_net+=a->price;
 if(shop(a)){a->stock--;if(a->type==COFFEE)g->thirst=0;else g->hunger=0;}
 else if(a->type==TOILETS)g->toilet=0;
 g->riding=(uint16_t)(is_ride?180/ride_speed:30);
 if(is_ride){
  if(a->visitors%4==0)a->condition=(uint8_t)(a->condition>ride_speed?a->condition-ride_speed:0);
  g->x=g->nx=(uint8_t)a->xx;g->y=g->ny=(uint8_t)a->xy;
 }
}
static int queue_tiles(const Park *p,const Attraction *a,int index,int *wx,int *wy){
 static const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
 int slots=4;
 if(!inside(a->ex,a->ey)||p->paths[a->ey][a->ex]!=2)return slots;
 for(int d=0;d<4;d++)for(int n=1;n<=4;n++){
  int x=a->ex+dx[d]*n,y=a->ey+dy[d]*n;
  if(!inside(x,y)||p->paths[y][x]!=2)break;
  if(index>=slots&&index<slots+3){
   int offset=(index-slots-1)*18;
   *wx=x*64+32+dx[d]*offset;*wy=y*64+32+dy[d]*offset;
   return slots+3;
  }
  slots+=3;
 }
 return slots;
}
int park_status(const Park *p,const Attraction *a){
 if(!a->complete||!a->open||!a->connected)return STATUS_OK;
 if(catalogue[a->type].group==RIDES){
  if(a->condition<=10)return STATUS_BROKEN;
  if(a->queue_length>=queue_tiles(p,a,-1,0,0))return STATUS_QUEUE_FULL;
  if(a->condition<=25)return STATUS_WORN;
 }else if(shop(a)&&!a->stock)return STATUS_SOLD_OUT;
 return STATUS_OK;
}
void park_queue_position(const Park *p,const Attraction *a,int index,int *wx,int *wy){
 *wx=a->ex*64+32+(index%2?16:-16);
 *wy=a->ey*64+32+(index&2?16:-16);
 queue_tiles(p,a,index,wx,wy);
}
void park_tick(Park *p){
 static const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
 uint8_t seats[MAX_ITEMS]={0},next_guest[MAX_ITEMS],choices[MAX_ITEMS];
 int choice_count=0;
 int i,j,d,appeal=0;
 if(p->paused||!p->started||p->report==REPORT_RESULTS)return;
 p->ticks++;
 if(p->ticks%DAY_TICKS==0){next_day(p);if(p->report==REPORT_RESULTS)return;}
 if(p->ticks%120==0)for(i=0;i<MAX_ITEMS;i++)if(p->items[i].used&&p->items[i].repair){
  Attraction *a=&p->items[i];
  if(p->mechanics&&p->cash>=25){
   p->cash-=25;p->spent+=25;p->daily_net-=25;a->daily_net-=25;
   a->condition=(uint8_t)(a->condition>79?100:a->condition+20);
  }
  a->repair=0;
  break;
 }
 if(p->park_open&&p->ticks%32==0){
  for(i=0;i<MAX_ITEMS;i++)if(available(&p->items[i]))appeal+=catalogue[p->items[i].type].appeal;
  if(appeal&&p->ticket<=12+appeal/8-p->difficulty*2)for(i=0;i<MAX_GUESTS;i++)if(!p->guests[i].used){
   Guest *g=&p->guests[i];memset(g,0,sizeof(*g));g->used=1;g->x=g->nx=GATE_X;g->y=g->ny=GATE_Y;
   g->target=-1;g->colour=(uint8_t)(random_p(p)%6);g->wallet=(uint8_t)(35+(random_p(p)%26));g->mood=72;
   g->thirst=(uint8_t)(random_p(p)%22);g->hunger=(uint8_t)(random_p(p)%22);
   p->cash+=p->ticket;p->earned+=p->ticket;p->daily_net+=p->ticket;p->arrivals++;break;
  }
 }
 memset(next_guest,255,sizeof(next_guest));
 for(i=0;i<MAX_ITEMS;i++){
  p->items[i].queue_length=0;
  if(available(&p->items[i]))choices[choice_count++]=(uint8_t)i;
 }
 for(i=0;i<MAX_GUESTS;i++)if(p->guests[i].used&&p->guests[i].target>=0){
  Guest *g=&p->guests[i];int id=g->target;
  if(g->riding)seats[id]++;
  if(g->wait){
   p->items[id].queue_length++;
   if(next_guest[id]==255||g->wait>p->guests[next_guest[id]].wait)next_guest[id]=(uint8_t)i;
  }
 }
 for(i=0;i<MAX_GUESTS;i++)if(p->guests[i].used){Guest *g=&p->guests[i];
  g->age++;if(g->age>1800||!p->park_open||g->mood<16)g->leaving=1;
  if(g->age%64==0){
   if(g->hunger<100)g->hunger+=4;
   if(g->thirst<100)g->thirst+=5;
   if(g->toilet<100)g->toilet+=3;
   if(g->toilet>=45)complaint(g,NEED_TOILET,-1);
   else if(g->thirst>=45)complaint(g,THIRSTY,-1);
   else if(g->hunger>=45)complaint(g,HUNGRY,-1);
  }
  if(g->riding){g->riding--;if(!g->riding)g->target=-1;continue;}
  if(g->progress){g->progress--;if(!g->progress){g->x=g->nx;g->y=g->ny;}continue;}
  if(!p->reachable[g->y][g->x]||(g->leaving&&g->x==GATE_X&&g->y==GATE_Y)){
   g->used=0;if(p->guest_selected==i)p->guest_selected=-1;continue;
  }
  if(g->target>=0){
   Attraction *a=&p->items[(int)g->target];
   int thought=!available(a)?BROKEN_RIDE:a->price>g->wallet||a->price>catalogue[a->type].price+3?TOO_EXPENSIVE:
     shop(a)&&!a->stock?SOLD_OUT:g->wait>180?LONG_QUEUE:HAPPY;
   if(g->leaving||thought!=HAPPY){
    if(!g->leaving)complaint(g,thought,g->target);
    g->wait=0;g->target=-1;
   }
  }
  if(g->target<0&&!g->leaving){
   int rejected=HAPPY,rejected_item=-1,best=0;
   if(choice_count){
    int start=(int)((random_p(p)>>16)%choice_count);
    for(j=0;j<choice_count;j++){
     int index=start+j,k,score;Attraction *a;
     if(index>=choice_count)index-=choice_count;
     k=choices[index];a=&p->items[k];score=desired(g,a);
     if(score<=best||!available(a))continue;
     if(a->price>g->wallet||a->price>catalogue[a->type].price+3){rejected=TOO_EXPENSIVE;rejected_item=k;continue;}
     if(shop(a)&&!a->stock){rejected=SOLD_OUT;rejected_item=k;continue;}
     best=score;g->target=(int8_t)k;
    }
   }
   if(g->target<0){if(rejected!=HAPPY)complaint(g,rejected,rejected_item);g->leaving=1;}
  }
  {int route=g->leaving?MAX_ITEMS:g->target;
   unsigned step=p->routes[route][g->y][g->x];
   if(step==ROUTE_GOAL&&!g->leaving){
    Attraction *a=&p->items[route];
    int ride=catalogue[a->type].group==RIDES;
    if(seats[route]<catalogue[a->type].capacity&&(next_guest[route]==255||next_guest[route]==i)){
     serve(p,g,a);seats[route]++;
    }else if(!g->wait&&ride&&a->queue_length>=queue_tiles(p,a,-1,0,0)){
     complaint(g,LONG_QUEUE,route);g->target=-1;g->leaving=1;
    }else{
     if(!g->wait)a->queue_length++;
     g->wait++;
    }
    continue;
   }
   d=(int)(random_p(p)>>16)&3;
   for(j=0;j<4;j++){
    int dir=(d+j)&3,nx=g->x+dx[dir],ny=g->y+dy[dir];
    if((step&(1u<<dir))||(!step&&inside(nx,ny)&&p->routes[route][ny][nx])){
     g->nx=(uint8_t)nx;g->ny=(uint8_t)ny;g->progress=8;break;
    }
   }
  }
 }
 if(p->ticks%80==0)tally_rating(p);
}
static int demo_path(Park *p,int x,int y){return park_path(p,x+GATE_X-16,y+GATE_Y-30);}
static int demo_place(Park *p,int x,int y){return park_place(p,x+GATE_X-16,y+GATE_Y-30);}
static int demo_tree(Park *p,int x,int y){return park_tree(p,x+GATE_X-16,y+GATE_Y-30);}
void park_demo(Park *p){
 /* Optional showcase, built through the same purchase and gate validation. */
 int x,y;park_init(p,0);p->started=1;
 for(x=4;x<=27;x++)demo_path(p,x,23);
 for(y=4;y<=28;y++)demo_path(p,16,y);
 for(x=3;x<=28;x++)demo_path(p,x,12);
 park_choose(p,WOODEN);demo_place(p,5,6);demo_place(p,6,11);demo_place(p,7,11);
 demo_path(p,6,11);demo_path(p,7,11);
 park_choose(p,CAROUSEL);demo_place(p,20,18);demo_place(p,20,22);demo_place(p,21,22);
 demo_path(p,20,22);demo_path(p,21,22);
 park_choose(p,PIRATE);demo_place(p,8,19);demo_place(p,8,22);demo_place(p,9,22);
 demo_path(p,8,22);demo_path(p,9,22);
 park_choose(p,TEACUPS);demo_place(p,21,8);demo_place(p,21,11);demo_place(p,22,11);
 demo_path(p,21,11);demo_path(p,22,11);
 park_choose(p,ICECREAM);demo_place(p,17,14);
 park_choose(p,CHIPS);demo_place(p,13,19);
 for(x=3;x<28;x+=3){demo_tree(p,x,25);demo_tree(p,x,3);}
 park_hire(p,0);park_hire(p,1);p->selected=-1;park_message(p,"AmiFunFair showcase. Build your own fair from the bar.");
}

void park_scenario(Park *p,int scenario){
 if(scenario==TOWN_SQUARE){
  park_init(p,2);p->cash=25000;p->started=1;
  for(int y=GATE_Y-14;y<=GATE_Y-5;y++){park_tree(p,GATE_X-8,y);park_tree(p,GATE_X+8,y);}
 }else{
  park_demo(p);p->cash=18000;p->ticket=14;p->security=p->mechanics=0;
  p->items[0].condition=19;p->items[0].speed=2;
  p->items[0].price=8;
  /* Start closer to the boardwalk and lay the first stretch of the coaster queue. */
  p->camera_x=(GATE_X-1)*64;p->camera_y=(GATE_Y-15)*64;
  p->paths[(int)p->items[0].ey][(int)p->items[0].ex]=2;
  park_queue(p,p->items[0].ex,p->items[0].ey+1);
  park_path_stroke(p,GATE_X+11,GATE_Y-7,GATE_X+13,GATE_Y-7,0);
 }
 p->scenario=(uint8_t)scenario;p->selected=-1;p->earned=p->spent=p->daily_net=0;
 p->report=REPORT_PARK;
 park_message(p,scenario==SEASIDE?"Seaside: the coaster is worn out. Check its marker or hire a mechanic.":"Town Square: space is tight. Leave room for paths and facilities.");
}

/* Versioned same-build save. Routes and connectivity are rebuilt from the map. */
static uint32_t save_hash(const uint8_t *data,size_t size){
 uint32_t hash=2166136261u;
 for(size_t i=0;i<size;i++)hash=(hash^data[i])*16777619u;
 return hash;
}
static void save_put(uint8_t *data,uint32_t value){
 for(int i=3;i>=0;i--){data[i]=(uint8_t)value;value>>=8;}
}
static uint32_t save_get(const uint8_t *data){
 uint32_t value=0;
 for(int i=0;i<4;i++)value=(value<<8)|data[i];
 return value;
}
void park_save_encode(const Park *p,uint8_t *data){
 memcpy(data,"AFS1",4);save_put(data+4,PARK_SAVE_BYTES);
 save_put(data+8,sizeof(Park));
 memcpy(data+16,p,offsetof(Park,reachable));
 memcpy(data+16+offsetof(Park,reachable),p->items,sizeof(Park)-offsetof(Park,items));
 save_put(data+12,save_hash(data+16,PARK_SAVE_BYTES-16));
}
int park_save_decode(Park *p,const uint8_t *data){
 Attraction a;
 Guest g;
 if(memcmp(data,"AFS1",4)||save_get(data+4)!=PARK_SAVE_BYTES||save_get(data+8)!=sizeof(Park)||
    save_get(data+12)!=save_hash(data+16,PARK_SAVE_BYTES-16))return 0;
 for(int i=0;i<MAX_ITEMS;i++){
  memcpy(&a,data+16+offsetof(Park,reachable)+i*sizeof(a),sizeof(a));
  if(a.used&&(a.type>=ITEM_COUNT||a.colour>=6||a.speed<1||a.speed>3||a.x>=MAP||a.y>=MAP||
     a.ex< -1||a.ey< -1||a.xx< -1||a.xy< -1||a.ex>=MAP||a.ey>=MAP||a.xx>=MAP||a.xy>=MAP||
     (a.complete&&catalogue[a.type].group==RIDES&&(a.ex<1||a.ey<1||a.xx<1||a.xy<1))))return 0;
 }
 for(int i=0;i<MAX_GUESTS;i++){
  memcpy(&g,data+16+offsetof(Park,reachable)+offsetof(Park,guests)-offsetof(Park,items)+i*sizeof(g),sizeof(g));
  if(g.used&&(g.x>=MAP||g.y>=MAP||g.nx>=MAP||g.ny>=MAP||g.target< -1||g.target>=MAX_ITEMS||
     g.thought>=THOUGHT_COUNT||g.colour>=6))return 0;
 }
 memcpy(p,data+16,offsetof(Park,reachable));
 memcpy(p->items,data+16+offsetof(Park,reachable),sizeof(Park)-offsetof(Park,items));
 p->selected=p->guest_selected=-1;
 for(int i=0;i<MAX_GUESTS;i++)p->guests[i].complaint_item=0;
 if(p->pending>=0&&p->pending<MAX_ITEMS&&p->items[p->pending].used)park_cancel(p);
 else{p->pending=-1;p->tool=SELECT;p->buy_type=-1;}
 p->category=PARK_MENU;p->page=p->show_help=p->save_action=0;
 if(p->camera_distance<550||p->camera_distance>3500)p->camera_distance=2400;
 park_connect(p);
 return 1;
}
