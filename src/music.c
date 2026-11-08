/* Native local CD-audio adapter. Original track aliases are WAV PCM extracted
 * from the user's mixed-mode disc. No system mixer or optical device access. */
#include "win32hle.h"
#include "music.h"
#include <SDL2/SDL.h>
#include <strings.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define CDID 0x4750u
static const char *names[]={"MENU.DA","NUMISUC.DA","NUFAIL.DA","SPACE.DA","M1PAT.DA","FIGHT.DA","M1COM.DA","WARPAT.DA","STEALTH.DA","STELTH2.DA"};
/* Observed PCM lengths from the preserved OEM WAV extraction. */
static const uint32_t audio_frames[]={4497,2101,2892,9750,9750,9750,9751,9750,9750,10501};
static struct {uint8_t *pcm;uint32_t bytes;} track[12];
static SDL_AudioDeviceID dev;
static int opened,paused,current=2,last=2,time_format=2;
static uint32_t initial,endpoint,total,notify,volume=0xffffffffu;
/* Protected by the guest-machine lock, including across blocking MCI calls.
 * A stopped/replaced play must not wait on a newly opened SDL device/queue. */
static uint64_t play_generation;
/* A failed TOC query may close the device. Never restore a saved format onto
 * a later opening, even though the original adapter reuses the same CDID. */
static uint64_t device_generation;
gp_music_toc_scope gp_music_toc_begin(void){
 gp_music_toc_scope scope={device_generation,opened?(uint32_t)time_format:0};
 return scope;
}
void gp_music_toc_end(gp_music_toc_scope scope){
 if(opened && scope.device_generation==device_generation &&
    (scope.time_format==2 || scope.time_format==10))time_format=(int)scope.time_format;
}
/* Source CUE Index01 positions, not invented lengths: evidence/disc-toc.json.
 * Add lead-in and the inserted track2 pregap when reporting absolute MSF. */
static const uint32_t cue_start[12]={0,0,252464,257111,259362,262403,272303,282203,292103,302004,311904,321804};
static uint32_t disc_start(int n){return cue_start[n]+(n==1?150:300);}
static uint32_t msf(uint32_t frames){return frames/4500 | ((frames/75)%60)<<8 | (frames%75)<<16;}
static uint32_t span(int tr){return tr<11?(disc_start(tr+1)-disc_start(tr))*2352:track[11].bytes;}
static uint32_t disc_end(void){return disc_start(11)+track[11].bytes/2352;}
static int decode_time(uint32_t value,int *tr,uint32_t *pos){
 uint32_t packed=time_format==10?value>>8:value;
 if(((packed>>8)&255)>=60 || (packed>>16)>=75)return 0;
 uint32_t frames=(packed&255)*4500+((packed>>8)&255)*75+(packed>>16);
 if(time_format==10){*tr=value&255;*pos=frames*2352;return *tr>=2 && *tr<=11 && *pos<=span(*tr);}
 if(frames<disc_start(2) || frames>disc_end())return 0;
 *tr=2;while(*tr<11 && frames>=disc_start(*tr+1))++*tr;
 *pos=(frames-disc_start(*tr))*2352;return 1;
}
static uint32_t tmsf(int tr,uint32_t b){return (uint32_t)tr | msf(b/2352)<<8;}
static int inventory(void){
 for(int i=2;i<=11;i++){
  if(track[i].pcm)continue;
  char guest[64],path[4096];SDL_AudioSpec spec;
  snprintf(guest,sizeof guest,"D:\\%s",names[i-2]);
  if(!hle_host_path(guest,path,sizeof path) || !SDL_LoadWAV(path,&spec,&track[i].pcm,&track[i].bytes))return 0;
  if(spec.freq!=44100 || spec.channels!=2 || spec.format!=AUDIO_S16LSB || track[i].bytes!=audio_frames[i-2]*2352){SDL_FreeWAV(track[i].pcm);track[i].pcm=NULL;return 0;}
 }
 return 1;
}
static void send_notification(uint32_t reason){
 if(notify){uint32_t dest=notify;notify=0;hle_post_message(dest,0x3b9,reason,CDID);}
}
static void position(int *tr,uint32_t *pos){
 uint32_t queued=dev?SDL_GetQueuedAudioSize(dev):0;
 *tr=current;*pos=initial+(total>=queued?total-queued:0);
 while(*tr<last && *pos>=span(*tr)){*pos-=span(*tr);(*tr)++;}
 if(*tr==last && *pos>endpoint)*pos=endpoint;
}
static void clear_queue(void){if(dev){SDL_PauseAudioDevice(dev,1);SDL_ClearQueuedAudio(dev);}total=0;paused=0;}
static void stop(void){
 ++play_generation;
 int tr;uint32_t pos;position(&tr,&pos);send_notification(4);clear_queue();
 current=last=tr;initial=endpoint=0;
}
static uint32_t play(int first,uint32_t start,int end,uint32_t finish,uint32_t dest,int remain_paused,int replace_notify){
 if(first<2 || end>11 || first>end || start>span(first) || finish>span(end) || (first==end && start>finish))return 282;
 if(!dev){
  if(SDL_InitSubSystem(SDL_INIT_AUDIO))return 257;
  SDL_AudioSpec want={0},got;want.freq=44100;want.format=AUDIO_S16LSB;want.channels=2;want.samples=1024;
  dev=SDL_OpenAudioDevice(NULL,0,&want,&got,0);if(!dev)return 257;
 }
 if(replace_notify){
  ++play_generation;
  if(notify && (disc_start(last)*2352+endpoint!=disc_start(end)*2352+finish))send_notification(4);
  else if(notify && dest)send_notification(2);
 }
 clear_queue();current=first;last=end;initial=start;endpoint=finish;
 for(int i=first;i<=end;i++){
  uint32_t from=i==first?start:0,to=i==end?finish:span(i),n=to-from;
  if(!n)continue;
  int16_t *copy=calloc(1,n);if(!copy){clear_queue();send_notification(8);return 264;}
  /* WAVs end at INDEX00. Preserve the source-disc gap up to next INDEX01;
   * this includes the observed 149-frame gap before track5. All nine
   * source BIN gaps were verified to contain zero PCM samples. */
  uint32_t audio_to=to<track[i].bytes?to:track[i].bytes;
  if(from<audio_to){
   const int16_t *in=(const int16_t*)(track[i].pcm+from);
   for(uint32_t j=0;j<(audio_to-from)/2;j++)copy[j]=(int16_t)((int64_t)in[j]*((volume>>((j&1)*16))&65535)/65535);
  }
  int rc=SDL_QueueAudio(dev,copy,n);free(copy);if(rc){clear_queue();send_notification(8);return 257;}total+=n;
 }
 if(replace_notify && dest)notify=dest;
 paused=remain_paused;SDL_PauseAudioDevice(dev,paused);
 fprintf(stderr,"[music] queued tracks %d-%d, %u bytes at 44100Hz stereo\n",first,end,total);
 return 0;
}
void gp_music_poll(void){
 if(notify && dev && !paused && SDL_GetQueuedAudioSize(dev)==0){
  send_notification(1);
 }
}
static void music_send(void){
 uint32_t id=A32(0),msg=A32(1),flags=A32(2),p=A32(3),ret=0;
 if(msg!=0x814 || win32hle_trace)fprintf(stderr,"[music] command=%x flags=%x id=%x\n",msg,flags,id);
 if(msg==0x803){
  if(!p)RET(297,4);
  uint32_t type=MEM32(p+8);
  int cd=(flags&0x1000)?type==516:(type && !strcasecmp(hle_ptr(type),"cdaudio"));
  if(!cd) {fprintf(stderr,"[music] non-CD MCI device unsupported\n");RET(274,4);}
  if(opened)RET(265,4);
  if(!inventory())RET(275,4);
  opened=1;++device_generation;current=last=2;initial=endpoint=total=0;time_format=2;paused=0;MEM32(p+4)=CDID;if(flags&1)hle_post_message(MEM32(p),0x3b9,1,CDID);RET(0,4);
 }
 if(id!=CDID || !opened)RET(257,4);
 gp_music_poll(); /* Publish a completed play before a subsequent stop/close. */
 switch(msg){
 case 0x804:stop();if(dev){SDL_CloseAudioDevice(dev);dev=0;}opened=0;break;
 case 0x80d:if(flags&0x400){if(!p || (MEM32(p+4)!=10 && MEM32(p+4)!=2))ret=293;else time_format=MEM32(p+4);}else ret=274;break;
 case 0x806:{
  if(!p){ret=297;break;}
  fprintf(stderr,"[music] play format=%d from=%08x to=%08x\n",time_format,MEM32(p+4),MEM32(p+8));
  int tr;uint32_t start;position(&tr,&start);
  if((flags&4) && !decode_time(MEM32(p+4),&tr,&start)){ret=282;break;}
  if(tr<2 || tr>11){ret=282;break;}
  int end=11;uint32_t finish=span(11);
  if((flags&8) && !decode_time(MEM32(p+8),&end,&finish)){ret=282;break;}
  ret=play(tr,start,end,finish,(flags&1)?MEM32(p):0,0,1);
  if(!ret && (flags&2)){
   uint64_t waiting_for=play_generation;
   while(waiting_for==play_generation && opened && dev && SDL_GetQueuedAudioSize(dev)){
    hle_block_begin();SDL_Delay(5);hle_block_end();
   }
   if(waiting_for==play_generation)gp_music_poll();
  }
  break;
 }
 case 0x808:stop();break;
 case 0x809:if(dev && SDL_GetQueuedAudioSize(dev)){SDL_PauseAudioDevice(dev,1);paused=1;}break;
 case 0x855:if(dev)SDL_PauseAudioDevice(dev,0);paused=0;break;
 case 0x814:{
  if(!p){ret=297;break;}int tr;uint32_t pos,result=0;position(&tr,&pos);
  int query=(flags&0x10)?(int)MEM32(p+12):tr;
  switch(MEM32(p+8)){
  case 1:if(query<1 || query>11){ret=282;break;}result=msf((flags&0x10)?(query==1?disc_start(2)-disc_start(1):span(query)/2352):disc_end()-disc_start(1));break;
  case 2:if(query<1 || query>11){ret=282;break;}
    result=(flags&0x400)?(time_format==10?tmsf(1,0):msf(disc_start(1))):(flags&0x10)?(time_format==10?tmsf(query,0):msf(disc_start(query))):
      (time_format==10?tmsf(tr,pos):msf(disc_start(tr)+pos/2352));break;
  case 3:result=11;break;
  case 4:result=paused?529:(dev&&SDL_GetQueuedAudioSize(dev)?526:525);break;
  case 5:case 7:result=1;break;
  case 6:result=time_format;break;
  case 8:result=tr;break;
  case 0x4001:if(!(flags&0x10) || query<1 || query>11){ret=282;break;}result=query==1?1089:1088;break;
  default:ret=274;
  }MEM32(p+4)=result;break;
 }
 default:ret=274;
 }
 if(ret)fprintf(stderr,"[music] command=%x failed=%u\n",msg,ret);
 if(!ret && msg!=0x806 && (flags&1) && p){send_notification(2);hle_post_message(MEM32(p),0x3b9,1,CDID);}
 RET(ret,4);
}
static void aux_count(void){RET(1,0);}
static void aux_caps(void){uint32_t id=A32(0),p=A32(1),size=A32(2);if(id||!p)RET(2,3);uint8_t caps[48]={0};uint32_t v=0x100;memcpy(caps+4,&v,4);strcpy((char*)caps+8,"G-Police Local Music");caps[40]=1;caps[44]=3;memcpy(hle_ptr(p),caps,size<48?size:48);RET(0,3);}
static void aux_get(void){if(A32(0)||!A32(1))RET(2,2);MEM32(A32(1))=volume;RET(0,2);}
static void aux_set(void){
 if(A32(0))RET(2,2);
 uint32_t v=A32(1);
 if(v!=volume && dev && SDL_GetQueuedAudioSize(dev)){
  int was=paused;SDL_PauseAudioDevice(dev,1);int tr;uint32_t pos;position(&tr,&pos);
  volume=v;uint32_t result=play(tr,pos,last,endpoint,notify,was,0);RET(result?(result==264?7:1):0,2);
 }
 volume=v;RET(0,2);
}
void gp_register_music(void){static const win32hle_shim s[]={
 {"mciSendCommandA",music_send},{"auxGetNumDevs",aux_count},{"auxGetDevCapsA",aux_caps},{"auxGetVolume",aux_get},{"auxSetVolume",aux_set},{NULL,NULL}};win32hle_register(s);}
