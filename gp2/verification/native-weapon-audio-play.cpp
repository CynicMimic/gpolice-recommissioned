#include "audio.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;SDL_Init(SDL_INIT_AUDIO);MissionAudio audio(argv[1]);
 for(int id:{1212,1213,1221,1224,1225,1226,1231,1233,1234,1236,1245,1248,1249,1252,1254,1256,1261,1263,1264,1268}){
  if(audio.play("weapon-"+std::to_string(id),.5,false,1)<=0)throw std::runtime_error("Missing original weapon clip");
  auto before=audio.audible_frames;audio.field(-1);if(audio.audible_frames==before)throw std::runtime_error("Silent original weapon clip");audio.silence();
 }
 for(int id:{1261,1249,1268}){auto before=audio.audible_frames;audio.cannon_loop(id,.5,.5,1.4);audio.field(-1);if(audio.audible_frames==before)throw std::runtime_error("Missing craft cannon loop");audio.silence();}
 std::cout<<"20 original weapon clips decoded/queued;3 cannon loops mixed;SDL dummy device only\n";
}
