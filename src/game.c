#include "game.h"
#include <string.h>
Park fair_park;
static uint8_t save_data[PARK_SAVE_BYTES];
int fair_speed=1;
int game_run(int view_2d){struct surf s;Input in;uint32_t last,now,acc=0;
 fair_park.view_2d=view_2d;ui_title(&fair_park);if(!platform_init())return 20;last=platform_ms();
 while(platform_begin(&s)){
  memset(&in,0,sizeof(in));platform_input(&in);if(in.quit)break;
  game_input(&fair_park,&in);
  if(fair_park.save_action==DO_QUIT)break;
  if(fair_park.save_action){
   int action=fair_park.save_action,ok;
   fair_park.save_action=0;
   if(action!=DO_LOAD)park_save_encode(&fair_park,save_data);
   platform_shutdown();
   ok=platform_file(save_data,sizeof(save_data),action==DO_LOAD?2:1);
   if(ok&&action==DO_SAVE_QUIT)return 0;
   if(ok&&action==DO_SAVE_NEW)ui_title(&fair_park);
   if(action==DO_LOAD&&ok)ok=park_save_decode(&fair_park,save_data);
   park_message(&fair_park,ok?(action!=DO_LOAD?"Park saved.":"Park loaded."):"Save file unavailable or invalid.");
   if(!platform_init())return 20;
   last=platform_ms();acc=0;
   continue;
  }
  now=platform_ms();acc+=now-last;last=now;
  /* Limit catch-up after a slow frame; simulation never depends on draw rate. */
  if(acc>500)acc=500;while(acc>=50){
   if(!(fair_park.scenario&&fair_park.report&&!fair_park.ticks))for(int i=0;i<fair_speed;i++)park_tick(&fair_park);
   if(!fair_park.started){fair_park.ticks++;if(topdown_live&&!fair_park.view_2d)fair_park.camera_yaw=(fair_park.camera_yaw+5)&4095;}   /* the fair turns behind the title */
   acc-=50;
  }
  scene_draw(&fair_park,&s);ui_draw(&fair_park,&s,&in);platform_end();
 }
 platform_shutdown();return 0;
}
