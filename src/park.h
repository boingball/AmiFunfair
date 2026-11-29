#ifndef PARK_H
#define PARK_H
#include <stdint.h>
#include <stddef.h>
#define MAP 64
#define MAX_ITEMS 96
#define MAX_GUESTS 120
#define ITEM_COUNT 21
#define GATE_X (MAP/2)
#define GATE_Y (MAP-2)
#define CAMERA_STRAIGHT 2048
enum { RIDES, STANDS, STAFF, LANDSCAPE, PARK_MENU };
enum { ROUTE_GOAL = 16 }; /* Bits 0–3 are shortest-path directions. */
enum { SELECT, BUILD, ENTRANCE, EXIT, PATH, ERASE, TREE, QUEUE };
enum { BOUNCY, GHOST, WOODEN, CORKSCREW, MOUSE, ICECREAM, CANDY, TOILETS,
       COFFEE, CHIPS, TEACUPS, PIRATE, JETS, DODGEMS, CAROUSEL, HELTER,
       RAILWAY, SKI, TWISTER, WALTZER, ARCADE };
enum { HAPPY, HUNGRY, THIRSTY, NEED_TOILET, LONG_QUEUE, TOO_EXPENSIVE, BROKEN_RIDE, SOLD_OUT, THOUGHT_COUNT };
enum { FREE_PLAY, SEASIDE, TOWN_SQUARE };
enum { REPORT_CLOSED, REPORT_PARK, REPORT_RESULTS };
enum { STATUS_OK, STATUS_WORN, STATUS_BROKEN, STATUS_QUEUE_FULL, STATUS_SOLD_OUT };
#define DAY_TICKS 1200
typedef struct {
    const char *name;
    uint8_t group,w,h,appeal,capacity;
    int32_t cost;
    uint16_t upkeep;
    uint8_t price;
} ItemDef;
typedef struct {
    uint8_t used,type,x,y,rotation,colour,speed,open,complete;
    int8_t ex,ey,xx,xy;
    uint8_t condition,connected;
    uint16_t visitors;
    int32_t income;
    uint8_t price,stock,stock_order,repair,queue_length;
    uint16_t daily_sales,last_sales;
    int32_t daily_net,last_net;
} Attraction;
typedef struct {
    uint8_t used,x,y,nx,ny,progress,colour,leaving;
    uint16_t age;
    int8_t target;
    uint8_t complaint_item; /* One-based attraction ID, or zero for a guest need. */
    uint16_t riding,wait;
    uint8_t wallet,hunger,thirst,toilet,mood,thought;
} Guest;
typedef struct {
    int32_t cash,earned,spent;
    uint32_t ticks,rng;
    uint16_t day,arrivals;
    int32_t daily_net,last_net,weekend_net;
    uint8_t scenario,result,research,research_days,rating;
    int guest_selected,report,minimap,save_action;
    uint8_t difficulty,ticket,security,mechanics,paused,park_open;
    uint8_t paths[MAP][MAP],trees[MAP][MAP],reachable[MAP][MAP];
    /* Cached shortest routes, rebuilt only when the layout changes. */
    uint8_t routes[MAX_ITEMS+1][MAP][MAP];
    Attraction items[MAX_ITEMS];
    Guest guests[MAX_GUESTS];
    int selected,pending,tool,buy_type,rotation,colour,speed;
    int hover_x,hover_y,category,page,started,show_help;
    int camera_x,camera_y,camera_yaw,camera_distance;
    int view_2d;
    char message[100];
} Park;
extern const ItemDef catalogue[ITEM_COUNT];
void park_init(Park *p,int difficulty);
int park_choose(Park *p,int type);
int park_place(Park *p,int x,int y);
void park_cancel(Park *p);
void park_dimensions(int type,int rot,int *w,int *h);
int park_can_place(const Park *p,int type,int x,int y,int rot);
int park_at(const Park *p,int x,int y);
int park_gate_valid(const Park *p,int id,int x,int y);
int park_path(Park *p,int x,int y);
int park_tree(Park *p,int x,int y);
int park_remove(Park *p,int x,int y);
int park_hire(Park *p,int mechanic);
void park_connect(Park *p);
void park_tick(Park *p);
int park_active(const Park *p);
void park_message(Park *p,const char *s);
void park_demo(Park *p);
void park_scenario(Park *p,int scenario);
int park_unlocked(const Park *p,int type);
int park_research(Park *p);
int park_queue(Park *p,int x,int y);
void park_path_stroke(Park *p,int x,int y,int end_x,int end_y,int queue);
int park_status(const Park *p,const Attraction *a);
int park_land(const Park *p,int x,int y);
void park_queue_position(const Park *p,const Attraction *a,int index,int *wx,int *wy);
#define PARK_SAVE_BYTES (16+offsetof(Park,reachable)+sizeof(Park)-offsetof(Park,items))
void park_save_encode(const Park *p,uint8_t *data);
int park_save_decode(Park *p,const uint8_t *data);
extern const char *const guest_thoughts[THOUGHT_COUNT];
#endif
