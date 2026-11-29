#include "game.h"
#include <string.h>
Park fair_park;
static uint8_t save_data[PARK_SAVE_BYTES];
int game_run(int view_2d){struct surf s;Input in;uint32_t last,now,acc=0;
 park_init(&fair_park,0);fair_park.view_2d=view_2d;if(!platform_init())return 20;last=platform_ms();
 while(platform_begin(&s)){
  memset(&in,0,sizeof(in));platform_input(&in);if(in.quit||in.key==KEY_QUIT)break;
  game_input(&fair_park,&in);
  if(fair_park.save_action==3)break;
  if(fair_park.save_action){
   int action=fair_park.save_action,ok;
   fair_park.save_action=0;
   if(action==1)park_save_encode(&fair_park,save_data);
   platform_shutdown();
   ok=platform_file(save_data,sizeof(save_data),action);
   if(action==2&&ok)ok=park_save_decode(&fair_park,save_data);
   park_message(&fair_park,ok?(action==1?"Park saved.":"Park loaded."):"Save file unavailable or invalid.");
   if(!platform_init())return 20;
   last=platform_ms();acc=0;
   continue;
  }
  now=platform_ms();acc+=now-last;last=now;
  /* Limit catch-up after a slow frame; simulation never depends on draw rate. */
  if(acc>500)acc=500;while(acc>=50){
   if(!(fair_park.scenario&&fair_park.report&&!fair_park.ticks))park_tick(&fair_park);
   acc-=50;
  }
  scene_draw(&fair_park,&s);ui_draw(&fair_park,&s,&in);platform_end();
 }
 platform_shutdown();return 0;
}
