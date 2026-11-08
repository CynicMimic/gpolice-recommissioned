#define _POSIX_C_SOURCE 200809L
#include "graphics_settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void set(GPConfig *c,const char *s,const char *k,const char *v){char e[256];assert(!gp_config_set(c,s,k,v,e,sizeof e));}
int main(void){
 GPConfig c;gp_config_defaults(&c);assert(gp_config_int(&c,"Camera","FOVDegrees")==80);set(&c,"Native","ConfigVersion","2");gp_config_resolve(&c);
 const char *sections[]={"Display","Camera","Graphics","Graphics","Bloom","Shadows"};
 const char *keys[]={"Width","FOVDegrees","VSyncMode","GammaCorrection","Strength","OpacityPercent"};
 const char *values[]={"1920","83","on","+6","41","37"};
 for(int i=0;i<6;i++)set(&c,sections[i],keys[i],values[i]);
 for(int from=0;from<5;from++)for(int to=0;to<5;to++){
  assert(gp_graphics_preset(&c,from));assert(gp_graphics_preset(&c,to));assert(gp_graphics_identify(&c)==to);
  for(int i=0;i<6;i++)assert(!strcmp(gp_config_string(&c,sections[i],keys[i]),values[i]));
  assert(gp_config_int(&c,"HUD","Remastered")==!!to);assert(gp_config_int(&c,"CRT","Enabled")==!!to);
  assert(!strcmp(gp_config_string(&c,"Graphics","AnimatedTextures"),"extreme"));
  assert(!strcmp(gp_config_string(&c,"Graphics","TrafficDensity"),"high"));
  assert(gp_config_int(&c,"Overlay","ShowFPS"));
 }
 for(int p=0;p<5;p++)for(int row=2;row<GP_GRAPHICS_COUNT;row++){
  gp_graphics_preset(&c,p);GPConfig old=c;
  if(gp_graphics_disabled(&c,row)){assert(!gp_graphics_step(&c,row,1));assert(!memcmp(&c,&old,sizeof c));continue;}
  int direction=gp_graphics_can_step(&c,row,1)?1:-1;
  assert(gp_graphics_step(&c,row,direction));
  if(row==2||row==3||row==6||row==9||row==11||row==GP_GRAPHICS_FPS)assert(gp_graphics_identify(&c)==p);else assert(gp_graphics_identify(&c)==-1);
 }
 /* Every finite control stops at both ends without wrapping or changing bytes. */
 for(int row=0;row<GP_GRAPHICS_COUNT;row++){
  if(row==GP_GRAPHICS_RESOLUTION)continue;
  gp_graphics_preset(&c,2);
  for(int direction=-1;direction<=1;direction+=2){
   int steps=0;while(gp_graphics_can_step(&c,row,direction)){assert(gp_graphics_step(&c,row,direction));assert(++steps<150);}
   GPConfig before=c;assert(!gp_graphics_step(&c,row,direction));assert(!memcmp(&before,&c,sizeof c));
  }
 }
 gp_graphics_preset(&c,2);set(&c,"Camera","UnlockedDrawDistance","true");assert(gp_graphics_disabled(&c,7));
 assert(!gp_graphics_step(&c,7,-1));assert(!strcmp(gp_config_string(&c,"Camera","ViewDepth"),"further"));
 set(&c,"Camera","UnlockedDrawDistance","false");assert(!gp_graphics_disabled(&c,7));
 const char *filters[]={"nearest","bilinear-original","bilinear-sharp","trilinear","anisotropic2","anisotropic4"};
 for(int i=0;i<6;i++){set(&c,"Graphics","TextureFilteringMode",filters[i]);gp_config_resolve(&c);assert(gp_config_int(&c,"Graphics","MipmappedFiltering")== (i>=3));assert(gp_config_int(&c,"Graphics","Anisotropy")== (i==5?4:i==4?2:1));char e[256];assert(!gp_config_validate_opengl(&c,e,sizeof e));}
 set(&c,"Camera","FOVDegrees","70");gp_graphics_step(&c,2,-1);assert(gp_config_int(&c,"Camera","FOVDegrees")==70);
 set(&c,"Camera","FOVDegrees","90");gp_graphics_step(&c,2,1);assert(gp_config_int(&c,"Camera","FOVDegrees")==90);
 char name[]="/tmp/gp-graphics-settings-XXXXXX",error[512];int fd=mkstemp(name);assert(fd>=0);
 FILE *file=fdopen(fd,"w");fputs("; preserve this comment\n[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=123\n",file);fclose(file);
 GPConfig old;assert(!gp_config_read(&old,name,error,sizeof error));c=old;gp_graphics_upgrade(&c);gp_graphics_preset(&c,2);
 GPConfigChange changes[32];size_t count=gp_graphics_changes(&c,changes,32);assert(count<32);GPConfig out;
 assert(!gp_config_store(name,&old,changes,count,&out,error,sizeof error));assert(gp_graphics_identify(&out)==2);assert(gp_config_int(&out,"Mouse","SensitivityX")==123);
 GPConfig reread;assert(!gp_config_read(&reread,name,error,sizeof error));assert(!memcmp(out.values,reread.values,sizeof out.values));
 for(int from=0;from<5;from++)for(int to=0;to<5;to++){
  c=out;gp_graphics_preset(&c,from);count=gp_graphics_changes(&c,changes,32);
  assert(!gp_config_store(name,&out,changes,count,&reread,error,sizeof error));out=reread;
  c=out;gp_graphics_preset(&c,to);count=gp_graphics_changes(&c,changes,32);
  assert(!gp_config_store(name,&out,changes,count,&reread,error,sizeof error));out=reread;
  assert(gp_graphics_identify(&out)==to);
 }
 set(&reread,"Bloom","Strength","12");GPConfigChange external={"Bloom","Strength","12"};assert(!gp_config_store(name,&out,&external,1,&reread,error,sizeof error));
 GPConfig before=out;assert(gp_config_store(name,&out,changes,count,&out,error,sizeof error));assert(!memcmp(&out,&before,sizeof out));
 unlink(name);
 assert(gp_graphics_first_run(name,&c,error,sizeof error));assert(gp_graphics_identify(&c)==2);assert(gp_config_int(&c,"Bloom","Strength")==70);
 assert(!gp_config_read(&reread,name,error,sizeof error));assert(gp_graphics_identify(&reread)==2);
 assert(gp_config_int(&c,"Controller","Enabled") && gp_config_int(&reread,"Controller","Enabled"));
 assert(!strcmp(gp_config_string(&reread,"Controller","Profile"),"modern"));
 assert(gp_config_int(&reread,"Controller","StickDeadzone")==5120);
 assert(!gp_graphics_first_run(name,&c,error,sizeof error));unlink(name);
 for(int degrees=91;degrees<=100;degrees++){
  file=fopen(name,"w");assert(file);fprintf(file,"[Native]\nConfigVersion=2\n[Camera]\nFOVDegrees=%d\n",degrees);fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));assert(gp_config_int(&reread,"Camera","FOVDegrees")==90);
 }
 assert(gp_config_set(&c,"Camera","FOVDegrees","91",error,sizeof error));unlink(name);puts("graphics settings: 25 preset transitions, all controls, filtering, bounds, migration and conflict rollback passed");return 0;
}
