#include "game.h"
#include "fixmath.h"
#include "render.h"
#include <string.h>

/* Flat plan-view artwork. No polygon transforms, depth sort or 3D models. */
static const uint8_t icons[ITEM_COUNT][8]={
 {0xa5,0xff,0x81,0x99,0xbd,0xa5,0x81,0xff}, /* castle */
 {0x3c,0x7e,0xdb,0xff,0xe7,0xbd,0x99,0x81}, /* ghost */
 {0x7e,0xc3,0x81,0x99,0x81,0x81,0xc3,0x7e}, /* wooden */
 {0x7e,0xc3,0x99,0xa5,0xa5,0x99,0xc3,0x7e}, /* corkscrew */
 {0xff,0x81,0x9f,0x90,0xf9,0x09,0x81,0xff}, /* mouse */
 {0x18,0x3c,0x7e,0x7e,0x3c,0x3c,0x18,0x18}, /* ice cream */
 {0x3c,0x7e,0xff,0xff,0x7e,0x3c,0x18,0x18}, /* floss */
 {0x66,0x66,0x00,0xff,0x66,0x66,0x66,0x66}, /* toilets */
 {0x00,0x7e,0x43,0x43,0x7f,0x3c,0x00,0x7e}, /* coffee */
 {0x54,0x54,0x54,0x7e,0x7e,0x3c,0x3c,0x18}, /* chips */
 {0x3c,0x42,0x99,0xa5,0xa5,0x99,0x42,0x3c}, /* cups */
 {0x18,0x18,0x7e,0xff,0xff,0x7e,0x3c,0x00}, /* ship */
 {0x18,0x99,0x5a,0x3c,0xff,0x3c,0x5a,0x99}, /* jets */
 {0xff,0x81,0xb5,0xb5,0x81,0xad,0xad,0xff}, /* dodgems */
 {0x3c,0x7e,0xdb,0xff,0xff,0xdb,0x7e,0x3c}, /* carousel */
 {0x18,0x3c,0x7e,0x52,0x4a,0x52,0x4a,0x7e}, /* helter */
 {0x7e,0xc3,0x81,0x81,0x81,0x81,0xc3,0x7e}, /* railway */
 {0x3c,0x42,0x81,0xa5,0xa5,0x81,0x42,0x3c}, /* ski */
 {0x81,0x42,0x3c,0x7e,0x7e,0x3c,0x42,0x81}, /* twister */
 {0x3c,0x66,0xdb,0x99,0x99,0xdb,0x66,0x3c}, /* waltzer */
 {0xff,0x81,0xbd,0xa5,0xbd,0x81,0xa5,0xff}  /* amusements */
};
int topdown_live;
typedef struct { int cell,x,y; } PlanView;
static PlanView plan_view(const Park *p){
 int cell=iclamp(12000/p->camera_distance,3,24);
 PlanView v={cell,SCREEN_W/2+p->camera_x*cell/64,
             VIEW_TOP+(VIEW_BOTTOM-VIEW_TOP)*2/5-p->camera_y*cell/64};
 return v;
}
static int floor_div(int a,int b){return a<0?-((-a+b-1)/b):a/b;}
static void project(const PlanView *v,int wx,int wy,int *sx,int *sy){
 *sx=v->x-wx*v->cell/64;*sy=v->y+wy*v->cell/64;
}
void topdown_project(const Park *p,int wx,int wy,int *sx,int *sy){
 PlanView v=plan_view(p);project(&v,wx,wy,sx,sy);
}
int topdown_pick(const Park *p,int mx,int my,int *x,int *y){
 PlanView v;
 if(mx<0||mx>=SCREEN_W||my<VIEW_TOP||my>=VIEW_BOTTOM)return 0;
 v=plan_view(p);*x=floor_div(v.x-1-mx,v.cell);*y=floor_div(my-v.y,v.cell);
 return *x>=0&&*x<MAP&&*y>=0&&*y<MAP;
}
static void visible_window(const PlanView *v,MapWindow *b){
 b->x0=iclamp(floor_div(v->x-SCREEN_W,v->cell)-1,0,MAP);
 b->x1=iclamp(floor_div(v->x,v->cell)+2,0,MAP);
 b->y0=iclamp(floor_div(VIEW_TOP-v->y,v->cell)-1,0,MAP);
 b->y1=iclamp(floor_div(VIEW_BOTTOM-v->y,v->cell)+2,0,MAP);
}
void topdown_visible(const Park *p,MapWindow *b){
 PlanView v=plan_view(p);visible_window(&v,b);
}
static int visible(int x,int y,int w,int h){return x<SCREEN_W&&x+w>0&&y<VIEW_BOTTOM&&y+h>VIEW_TOP;}
static void rect(const struct surf *s,int x,int y,int w,int h,int colour){
 int x1=imin(x+w,SCREEN_W),y1=imin(y+h,VIEW_BOTTOM),sx=s->w/SCREEN_W,sy=s->h/SCREEN_H;
 x=imax(x,0);y=imax(y,VIEW_TOP);if(x1<=x||y1<=y)return;
 if(!s->pens&&s->buf==V.buf&&s->planes==V.planes)r_rect(x*sx,y*sy,(x1-x)*sx,(y1-y)*sy,colour);
 else surf_rect(s,x*sx,y*sy,(x1-x)*sx,(y1-y)*sy,colour);
}
static void frame(const struct surf *s,int x,int y,int w,int h,int colour){
 rect(s,x,y,w,1,colour);rect(s,x,y+h-1,w,1,colour);rect(s,x,y,1,h,colour);rect(s,x+w-1,y,1,h,colour);
}
static void tile_rect(const PlanView *v,const struct surf *s,int x,int y,int w,int h,int colour,int outline){
 int cell=v->cell,sx=v->x-(x+w)*cell,sy=v->y+y*cell;
 if(outline)frame(s,sx,sy,w*cell,h*cell,colour);else rect(s,sx,sy,w*cell,h*cell,colour);
}
static void icon(const struct surf *s,int x,int y,int type,int size){
 int row,b;
 for(row=0;row<8;row++)for(b=0;b<8;){
  if(icons[type][row]&(128>>b)){int start=b;do{b++;}while(b<8&&(icons[type][row]&(128>>b)));
   rect(s,x+start*size,y+row*size,(b-start)*size,size,4);
  }else b++;
 }
}
static struct {
 uint8_t *pixels;
 uint32_t capacity;
 PlanCopy copy;
 int valid,w,h,bpr,psize,scenario;
 PlanView view;
 SceneCounts counts;
 uint8_t paths[MAP][MAP],reachable[MAP][MAP],trees[MAP][MAP];
 int models,still;                      /* the rides are in it; frames since it changed */
 uint8_t rides[MAX_ITEMS][8];
} background;
static void ride_keys(const Park *p,uint8_t keys[MAX_ITEMS][8]){
 for(int i=0;i<MAX_ITEMS;i++){const Attraction *a=&p->items[i];
  const uint8_t k[8]={a->used,a->type,a->x,a->y,a->rotation,a->colour,a->complete,0};memcpy(keys[i],k,8);}
}
void topdown_cache_bind(void *memory,uint32_t bytes,PlanCopy copy){
 background.pixels=memory;background.capacity=bytes;background.copy=copy;background.valid=background.models=background.still=0;
}
static int path_colour(const Park *p,int x,int y){
 return !p->reachable[y][x]?22:p->paths[y][x]==2?18:24;
}
static void terrain(const Park *p,const struct surf *s,const PlanView *v,const MapWindow *b,SceneCounts *counts){
 int x,y,sx,sy;
 r_clear(0);
 if(p->scenario==TOWN_SQUARE){
  tile_rect(v,s,0,0,MAP,MAP,22,0);
  tile_rect(v,s,GATE_X-8,GATE_Y-17,17,18,11,0);
  tile_rect(v,s,GATE_X-8,GATE_Y-17,17,18,9,1);
 }else{
  tile_rect(v,s,0,0,MAP,MAP,11,0);
  for(y=0;y<MAP;y+=8)tile_rect(v,s,0,y,p->scenario==SEASIDE?GATE_X+14:MAP,4,R_DITHER(11,12),0);
  tile_rect(v,s,0,0,MAP,MAP,9,1);
  if(p->scenario==SEASIDE){
   tile_rect(v,s,GATE_X+14,0,MAP-GATE_X-14,MAP,17,0);
   tile_rect(v,s,GATE_X+14,0,1,MAP,24,0);
   tile_rect(v,s,GATE_X+15,0,1,MAP,18,0);
   /* Boardwalk and pier sit outside the playable shore tiles. */
   tile_rect(v,s,GATE_X+14,GATE_Y-7,9,2,7,0);
   tile_rect(v,s,GATE_X+21,GATE_Y-8,3,4,7,0);
   tile_rect(v,s,GATE_X+21,GATE_Y-8,3,4,6,1);
   for(int x=GATE_X+14;x<GATE_X+21;x++){
    int px=v->x-(x+1)*v->cell,py=v->y+(GATE_Y-7)*v->cell;
    rect(s,px,py,1,2*v->cell,8);
    rect(s,px,py,2,2,5);rect(s,px,py+2*v->cell-2,2,2,5);
   }
  }
 }
 for(y=b->y0;y<b->y1;y++)for(x=b->x0;x<b->x1;){
  counts->cells++;
  if(p->paths[y][x]){int start=x,col=path_colour(p,x,y);
   do{x++;}while(x<b->x1&&p->paths[y][x]&&path_colour(p,x,y)==col);
   tile_rect(v,s,start,y,x-start,1,col,0);
  }else x++;
 }
 for(y=b->y0;y<b->y1;y++)for(x=b->x0;x<b->x1;x++)if(p->trees[y][x]){
  project(v,x*64+32,y*64+32,&sx,&sy);
  if(visible(sx-2,sy-2,5,5)){
   int r=imax(2,v->cell/3);              /* a round crown, lit from the top left, and its shadow */
   rect(s,sx-r+2,sy-r+2,2*r,2*r,9);
   rect(s,sx-r+1,sy-r,2*r-1,2*r+1,9);rect(s,sx-r,sy-r+1,2*r+1,2*r-1,9);
   rect(s,sx-r+1,sy-r+1,2*r-2,2*r-2,10);if(r>2)rect(s,sx-r+2,sy-r+2,r-1,r-1,12);
   counts->trees++;}
 }
}
/* Returns whether the rides are in it already. */
static int draw_terrain(Park *p,const struct surf *s,const PlanView *v){
 enum { STILL=8 };
 static uint8_t keys[MAX_ITEMS][8];int models=0;
 uint32_t bytes=(uint32_t)s->psize*5;
 MapWindow b;
 int can_cache=s->planes&&background.copy&&bytes<=background.capacity;
 if(can_cache&&background.valid&&s->w==background.w&&s->h==background.h&&
    s->bpr==background.bpr&&s->psize==background.psize&&p->scenario==background.scenario&&
    v->cell==background.view.cell&&v->x==background.view.x&&v->y==background.view.y&&
    !memcmp(p->paths,background.paths,sizeof(p->paths))&&
    !memcmp(p->reachable,background.reachable,sizeof(p->reachable))&&
    !memcmp(p->trees,background.trees,sizeof(p->trees))){
  if(!topdown_live){
   ride_keys(p,keys);
   if(memcmp(keys,background.rides,sizeof(keys))){memcpy(background.rides,keys,sizeof(keys));background.still=0;}
   else if(background.still<=STILL)background.still++;
  }
  /* Changed under the rides, or still for long enough to draw them. */
  if(topdown_live?!background.models:background.models?background.still>0:background.still!=STILL){
   background.copy(s->planes,background.pixels,bytes,s->bpr);
   scene_counts=background.counts;
   return background.models;
  }
  models=!topdown_live&&background.still>=STILL;
 }else background.still=0;
 visible_window(v,&b);
 terrain(p,s,v,&b,&scene_counts);
 if(models)scene_above(p,s,v->cell,v->x,v->y);
 if(can_cache){
  background.copy(background.pixels,s->planes,bytes,s->bpr);
  memcpy(background.paths,p->paths,sizeof(p->paths));
  memcpy(background.reachable,p->reachable,sizeof(p->reachable));
  memcpy(background.trees,p->trees,sizeof(p->trees));
  background.models=models;ride_keys(p,background.rides);background.view=*v;background.counts=scene_counts;background.scenario=p->scenario;
  background.w=s->w;background.h=s->h;background.bpr=s->bpr;background.psize=s->psize;
  background.valid=1;
 }
 return models;
}
void topdown_draw(Park *p,const struct surf *s){
 PlanView v=plan_view(p);int i,cell=v.cell,sx,sy;uint8_t queued[MAX_ITEMS]={0};
 static const int ride_colours[6]={13,16,7,19,28,22};
 int models;SceneCounts counts;
 r_window_off();models=draw_terrain(p,s,&v);
 if(topdown_live){counts=scene_counts;scene_above(p,s,cell,v.x,v.y);scene_counts=counts;models=1;}
 else if(models)scene_counts.items=0;
 for(i=0;i<MAX_ITEMS;i++)if(p->items[i].used){
  Attraction *a=&p->items[i];int w,h,iw,ih,size;
  park_dimensions(a->type,a->rotation,&w,&h);project(&v,(a->x+w)*64,a->y*64,&sx,&sy);iw=w*cell;ih=h*cell;
  if(visible(sx,sy,iw,ih)){
   int edge=i==p->selected?5:a->connected?18:14;
   if(models){if(edge!=18)frame(s,sx,sy,iw,ih,edge);}
   else{rect(s,sx,sy,iw,ih,ride_colours[a->colour]);frame(s,sx,sy,iw,ih,edge);}
   if(!models&&iw>=16&&ih>=12){
    rect(s,sx+2,sy+2,iw-4,1,4);
    rect(s,sx+2,sy+ih-3,iw-4,2,9);
    if(catalogue[a->type].group==STANDS)for(int k=3;k<iw-3;k+=3)
     rect(s,sx+k,sy+2,1,3,5);
   }
   size=iclamp((imin(iw,ih)-4)/8,1,3);
   if(models);else if(imin(iw,ih)>=10)icon(s,sx+(iw-8*size)/2,sy+(ih-8*size)/2,a->type,size);else rect(s,sx+iw/2-1,sy+ih/2-1,2,2,4);
   if(!models&&a->open&&a->connected&&a->condition>10&&catalogue[a->type].group==RIDES){
    static const int dx[8]={-1,0,1,1,1,0,-1,-1},dy[8]={-1,-1,-1,0,1,1,1,0};
    int phase=(int)(p->ticks*a->speed/4)&7;
    rect(s,sx+iw/2+dx[phase]*(iw/2-2)-1,sy+ih/2+dy[phase]*(ih/2-2)-1,2,2,5);
   }
   {
    int status=park_status(p,a);
    if(status!=STATUS_OK){
     int bx=iclamp(sx+2,0,SCREEN_W-7),by=iclamp(sy+2,VIEW_TOP,VIEW_BOTTOM-7);
     int colour=status==STATUS_BROKEN||status==STATUS_SOLD_OUT?14:5;
     rect(s,bx,by,7,7,1);
     if(status==STATUS_QUEUE_FULL){
      rect(s,bx+2,by+2,3,1,colour);rect(s,bx+2,by+4,3,1,colour);
     }else if(status==STATUS_SOLD_OUT){
      frame(s,bx+1,by+2,5,4,colour);
     }else{
      rect(s,bx+3,by+1,1,3,colour);rect(s,bx+3,by+5,1,1,colour);
     }
    }
   }
   scene_counts.items++;
  }
  if(a->ex>=0)tile_rect(&v,s,a->ex,a->ey,1,1,18,1);
  if(a->xx>=0)tile_rect(&v,s,a->xx,a->xy,1,1,14,1);
 }
 if(p->hover_x>=0&&p->hover_y>=0&&p->tool!=SELECT){
  int w=1,h=1,col=18;
  if(p->tool==BUILD){park_dimensions(p->buy_type,p->rotation,&w,&h);col=park_can_place(p,p->buy_type,p->hover_x,p->hover_y,p->rotation)?18:14;}
  if(p->tool==ENTRANCE||p->tool==EXIT)col=park_gate_valid(p,p->pending,p->hover_x,p->hover_y)?18:14;
  tile_rect(&v,s,p->hover_x,p->hover_y,w,h,col,1);
 }
 for(i=0;i<MAX_GUESTS;i++)if(p->guests[i].used&&!p->guests[i].riding){
  Guest *g=&p->guests[i];int t=imin(g->progress,8);
  int wx=(g->x*t+g->nx*(8-t))*8+32,wy=(g->y*t+g->ny*(8-t))*8+32;
  if(g->wait&&g->target>=0){
   const Attraction *a=&p->items[g->target];
   if(a->used&&a->ex>=0)park_queue_position(p,a,queued[g->target]++,&wx,&wy);
  }
  project(&v,wx,wy,&sx,&sy);
  if(visible(sx-1,sy-2,4,5)){static const uint8_t shirts[6]={14,17,5,20,29,4};
   if(cell>=7){rect(s,sx,sy-1,2,3,shirts[g->colour]);rect(s,sx,sy-2,2,1,25);rect(s,sx,sy+2,2,1,1);}   /* head, shirt, feet */
   else rect(s,sx,sy,1,2,shirts[g->colour]);
   if(g->wait)rect(s,sx-1,sy-1,3,1,18);
   if(i==p->guest_selected||(g->thought!=HAPPY&&((p->ticks+i*7)&63)<8))
    rect(s,sx-1,sy-5,3,2,i==p->guest_selected?5:14);
   scene_counts.guests++;}
 }
 project(&v,GATE_X*64+32,GATE_Y*64+32,&sx,&sy);
 rect(s,sx-cell,sy-cell/2,cell*2,cell,13);frame(s,sx-cell,sy-cell/2,cell*2,cell,5);
 if(sx>=25&&sx<SCREEN_W-25&&sy>=VIEW_TOP+12&&sy<VIEW_BOTTOM)ui_text(s,sx-24,sy-11,"ENTRANCE",5);
}
