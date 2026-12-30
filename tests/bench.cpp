#include "play.hpp"
extern "C" {unsigned _newlib_heap_size_user=134*1024*1024;unsigned sceUserMainThreadStackSize=2*1024*1024;}
int main(int argc,char**argv){
 sceIoMkdir("ux0:data/streamflix",0777);
 verify=true;
#ifdef TRY_HEVC
 experimentalHEVC = true;
#endif
 if(auto f=fopen((save+"vita.log").c_str(),"w"))fclose(f);
 scePowerSetArmClockFrequency(444);
 curl_global_init(CURL_GLOBAL_DEFAULT);
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER);
 auto window=SDL_CreateWindow("VitaFlix",0,0,960,544,SDL_WINDOW_SHOWN);
 SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"1");
 renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
 SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);fonts[0].init("Regular");fonts[1].init("Bold");
 player.quality=720;bufferGoal=14000;
 player.start(0,0,"av-test");player.stats=false;
 unsigned start=SDL_GetTicks(),begin=0;int seen=0;
 while(SDL_GetTicks()-start<55000){
   SDL_PumpEvents();
   bool painted=player.draw();player.pace(painted);
   if(painted&&seen!=player.presented){
     seen=player.presented;
     if(!begin)begin=SDL_GetTicks();
     if(seen%100==0)logmsg("displayed="+to_string(seen)+" wall_ms="+to_string(SDL_GetTicks()-begin)+" picture_ms="+to_string(player.frameTime)+" audio_ms="+to_string(player.sound.clock.load()));
   }
   if(player.finished()) break;
 }
 logmsg("total_ms="+to_string(SDL_GetTicks()-start)+" playback_ms="+to_string(begin ? SDL_GetTicks()-begin:0)+" media_ms="+to_string(player.clock)+" EOF="+to_string(int(player.finished())));
 player.end();SDL_Quit();return 0;
}
