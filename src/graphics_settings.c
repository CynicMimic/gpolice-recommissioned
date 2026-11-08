#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "graphics_settings.h"
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
const char *const gp_graphics_presets[]={"original","low","medium","high","extreme"};
const GPGraphicsOption gp_graphics_options[GP_GRAPHICS_COUNT]={
 {"Preset","Graphics","Preset","original|low|medium|high|extreme","Original|Low|Medium|High|Extreme","Preserves resolution, FOV, V-Sync, gamma and both intensity sliders.",0,0},
 {"Resolution","Display","ResolutionMode",NULL,NULL,"Desktop or a mode supported by this display. Keep or revert within 15 seconds.",0,0},
 {"Field of View","Camera","FOVDegrees",NULL,NULL,"Horizontal angle at 4:3. Wider screens show more at the sides.",70,90},
 {"V-Sync","Graphics","VSyncMode","off|on","Off|On","Synchronises presentation with display refresh to reduce tearing.",0,0},
 {"Anti-Aliasing","Graphics","AntiAliasing","off|smaa|msaa2|msaa4","Off|SMAA|MSAA 2x|MSAA 4x","Smooths world edges. The menu remains sharp.",0,0},
 {"Texture Filtering","Graphics","TextureFilteringMode","nearest|bilinear-original|bilinear-sharp|trilinear|anisotropic2|anisotropic4","Nearest|Bilinear (Original)|Bilinear (Sharp)|Trilinear|Anisotropic 2x|Anisotropic 4x","Enhanced filters keep sharp magnification; trilinear and anisotropic use mipmaps.",0,0},
 {"Gamma Correction","Graphics","GammaCorrection","-4|-3|-2|-1|normal|+1|+2|+3|+4|+5|+6|+7|+8|+9|+10","-4|-3|-2|-1|Normal|+1|+2|+3|+4|+5|+6|+7|+8|+9|+10","Original texture gamma. Takes effect on the next mission load.",0,0},
 {"View Depth","Camera","ViewDepth","near|mid|far|very-far|further","Near|Mid|Far|V. Far|Further","Further extends the original range. Remembered while draw distance is unlocked.",0,0},
 {"Bloom","Bloom","Enabled","false|true","Off|On","Selective glow on approved world materials and interface elements.",0,0},
 {"Bloom Intensity","Bloom","Strength",NULL,NULL,"Remembered while Bloom is Off.",0,100},
 {"Shadows","Shadows","Setting","0|1|2|3|4|5","Off|Original|Low|Medium|High|Extreme","Original retains authored shadows. Enhanced tiers add progressively more casters.",0,0},
 {"Shadow Opacity","Shadows","OpacityPercent",NULL,NULL,"Remembered while shadows are Off or Original.",0,100},
 {"Haze","Graphics","Haze","off|original|atmospheric","Off|On (Original)|On (Atmospheric)","Original gradient or atmospheric colour. Distance fading remains independent.",0,0},
 {"Traffic Density","Graphics","TrafficDensity","low|medium|high","Low|Medium|High","Original traffic budget. Takes effect on the next mission load.",0,0},
 {"Lensflare","Graphics","Lensflare","false|true","Off|On","Uses the original lens flare effect.",0,0},
 {"Animated Textures","Graphics","AnimatedTextures","low|normal|high|extreme","Low|Normal|High|Extreme","Uses the original animation and advert selection for each tier.",0,0},
 {"HUD","HUD","Style","original|hd","Original|HD","Changes HUD artwork and text when you apply settings.",0,0},
 {"Menus","Frontend","Style","original|hd-4x3|recommissioned","Original|HD 4:3|Recommissioned","Changes artwork, fonts and monitor presentation when you apply settings.",0,0},
 {"Unlocked Draw Distance","Camera","UnlockedDrawDistance","false|true","Off|On","Not recommended. Uses the finite engine limit; does not load new regions.",0,0},
 {"Display FPS","Overlay","ShowFPS","false|true","Off|On","Shows a compact, fixed-size counter during gameplay only.",0,0},
};
static void set(GPConfig *c,const char *s,const char *k,const char *v){gp_config_set(c,s,k,v,NULL,0);}
static int token_index(const char *list,const char *value){int i=0;for(const char *p=list;*p;i++){size_t n=strcspn(p,"|");if(strlen(value)==n&&!strncmp(p,value,n))return i;p+=n;if(*p)p++;}return -1;}
static void token(const char *list,int index,char *out,size_t size){const char *p=list;while(index-->0&&*p){p+=strcspn(p,"|");if(*p)p++;}snprintf(out,size,"%.*s",(int)strcspn(p,"|"),p);}
int gp_graphics_preset(GPConfig *c,int p){
 if(!c||p<0||p>4)return 0;
 set(c,"Graphics","AntiAliasing",p==4?"msaa4":p==3?"msaa2":p?"smaa":"off");
 set(c,"Graphics","TextureFilteringMode",p==4?"anisotropic4":p==3?"anisotropic2":p==2?"trilinear":p==1?"bilinear-sharp":"nearest");
 set(c,"Camera","ViewDepth",p>=2?"further":"very-far");set(c,"Bloom","Enabled",p>=2?"true":"false");
 char value[8];snprintf(value,sizeof value,"%d",p+1);set(c,"Shadows","Setting",value);
 set(c,"Graphics","Haze",p>=3?"atmospheric":"original");set(c,"Graphics","TrafficDensity","high");
 set(c,"Graphics","Lensflare","true");set(c,"Graphics","AnimatedTextures","extreme");
 set(c,"HUD","Style",p?"hd":"original");set(c,"Frontend","Style",p?"recommissioned":"original");
 set(c,"Camera","UnlockedDrawDistance","false");
 set(c,"Graphics","Preset",gp_graphics_presets[p]);gp_config_resolve(c);return 1;
}
static int owned(int i){return i==4||i==5||i==7||i==8||i==10||(i>=12&&i<GP_GRAPHICS_FPS);}
int gp_graphics_identify(const GPConfig *c){
 for(int p=0;p<5;p++){GPConfig ref=*c;gp_graphics_preset(&ref,p);int same=1;
  for(int i=0;i<GP_GRAPHICS_COUNT;i++)if(owned(i)){const GPGraphicsOption *o=&gp_graphics_options[i];
   if(strcmp(gp_config_string(c,o->section,o->key),gp_config_string(&ref,o->section,o->key))){same=0;break;}}
  if(same)return p;
 }return -1;
}
int gp_graphics_disabled(const GPConfig *c,int row){return (row==7&&gp_config_int(c,"Camera","UnlockedDrawDistance"))||(row==9&&!gp_config_int(c,"Bloom","Enabled"))||(row==11&&gp_config_int(c,"Shadows","Setting")<2);}
int gp_graphics_can_step(const GPConfig *c,int row,int direction){
 if(row<0||row>=GP_GRAPHICS_COUNT||!direction||gp_graphics_disabled(c,row))return 0;
 if(row==0){int p=gp_graphics_identify(c);return p<0||(direction>0?p<4:p>0);}
 const GPGraphicsOption *o=&gp_graphics_options[row];
 if(o->values){int count=1;for(const char *p=o->values;*p;p++)count+=*p=='|';
  int index=token_index(o->values,gp_config_string(c,o->section,o->key));
  return index>=0&&(direction>0?index<count-1:index>0);
 }
 if(o->high){int v=gp_config_int(c,o->section,o->key);return direction>0?v<o->high:v>o->low;}
 return 0; /* Display modes are owned by the menu's enumerated mode list. */
}
int gp_graphics_step(GPConfig *c,int row,int direction){
 if(!gp_graphics_can_step(c,row,direction))return 0;
 if(row==0){int p=gp_graphics_identify(c);return gp_graphics_preset(c,p<0?2:p+(direction>0?1:-1));}
 const GPGraphicsOption *o=&gp_graphics_options[row];char value[80];
 if(o->values){int index=token_index(o->values,gp_config_string(c,o->section,o->key));
  token(o->values,index+(direction>0?1:-1),value,sizeof value);
 }else{int v=gp_config_int(c,o->section,o->key)+(direction>0?1:-1);snprintf(value,sizeof value,"%d",v);}
 set(c,o->section,o->key,value);int p=gp_graphics_identify(c);set(c,"Graphics","Preset",p<0?"custom":gp_graphics_presets[p]);gp_config_resolve(c);return 1;
}
void gp_graphics_label(const GPConfig *c,int row,char *out,size_t size){
 if(row<0||row>=GP_GRAPHICS_COUNT){if(size)*out=0;return;}
 const GPGraphicsOption *o=&gp_graphics_options[row];const char *value=gp_config_string(c,o->section,o->key);
 if(row==0){int p=gp_graphics_identify(c);if(p<0)snprintf(out,size,"Custom");else token(o->labels,p,out,size);}
 else if(row==1)snprintf(out,size,!strcmp(value,"desktop")?"Desktop (%d x %d)":"%d x %d",gp_config_int(c,"Display","Width"),gp_config_int(c,"Display","Height"));
 else if(o->labels){int n=token_index(o->values,value);if(n<0)snprintf(out,size,"Custom");else token(o->labels,n,out,size);}
 else snprintf(out,size,row==2?"%s":"%s%%",value);
}
size_t gp_graphics_changes(const GPConfig *c,GPConfigChange *out,size_t capacity){
 size_t n=0;
#define ADD(s,k) do {if(n<capacity)out[n]=(GPConfigChange){s,k,gp_config_string(c,s,k)};n++;}while(0)
 ADD("Native","ConfigVersion");ADD("Display","Width");ADD("Display","Height");
 ADD("Camera","FurtherScalePercent");ADD("Camera","UnlockedDistanceUnits");
 for(int i=0;i<GP_GRAPHICS_COUNT;i++){const GPGraphicsOption *o=&gp_graphics_options[i];ADD(o->section,o->key);}
#undef ADD
 return n;
}
void gp_graphics_upgrade(GPConfig *c){
 if(gp_config_int(c,"Native","ConfigVersion")>=2)return;
 set(c,"Display","ResolutionMode","fixed");set(c,"Display","Width",gp_config_string(c,"Display","GameWidth"));set(c,"Display","Height",gp_config_string(c,"Display","GameHeight"));
 set(c,"Graphics","VSyncMode",gp_config_int(c,"Graphics","VSync")?"on":"off");
 const char *aa=gp_config_string(c,"Graphics","ModernAA");set(c,"Graphics","AntiAliasing",!strcmp(aa,"msaa")?(gp_config_int(c,"Graphics","MSAASamples")==4?"msaa4":"msaa2"):aa);
 const char *f=gp_config_string(c,"Graphics","TextureFilterMode");int af=gp_config_int(c,"Graphics","Anisotropy");
 set(c,"Graphics","TextureFilteringMode",!strcmp(f,"nearest")?"nearest":!strcmp(f,"bilinear")?"bilinear-original":af>=4?"anisotropic4":af>=2?"anisotropic2":"trilinear");
 set(c,"HUD","Style",gp_config_int(c,"HUD","Remastered")?"hd":"original");
 set(c,"Frontend","Style",gp_config_int(c,"CRT","Enabled")?"recommissioned":gp_config_int(c,"Frontend","Enabled")?"hd-4x3":"original");
 set(c,"Camera","FurtherScalePercent",gp_config_string(c,"Camera","DrawDistanceScalePercent"));
 set(c,"Camera","UnlockedDistanceUnits",gp_config_string(c,"Camera","DrawDistanceUnits"));
 set(c,"Camera","ViewDepth",!strcmp(gp_config_string(c,"Camera","DrawDistanceMode"),"original")?"very-far":"further");
 set(c,"Camera","UnlockedDrawDistance",!strcmp(gp_config_string(c,"Camera","DrawDistanceMode"),"unlimited")?"true":"false");
 set(c,"Native","ConfigVersion","2");int p=gp_graphics_identify(c);set(c,"Graphics","Preset",p<0?"custom":gp_graphics_presets[p]);gp_config_resolve(c);
}

int gp_graphics_first_run(const char *path,GPConfig *c,char *error,size_t size){
 GPConfig next;gp_config_defaults(&next);set(&next,"Native","ConfigVersion","2");gp_graphics_preset(&next,2);set(&next,"Bloom","Strength","70");set(&next,"Shadows","DrawDistancePercent","75");
 set(&next,"Controls","ApplyKeyboard","true");
 set(&next,"Controller","Enabled","true");set(&next,"Controller","Profile","modern");set(&next,"Controller","StickDeadzone","5120");
 int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0){if(size)snprintf(error,size,"Cannot create first-run INI: %s",strerror(errno));return 0;}
 FILE *f=fdopen(fd,"w");if(!f){close(fd);unlink(path);return 0;}
 fputs("; G-Police: Recommissioned graphics menu settings. First run: Medium.\n",f);
 GPConfigChange changes[32];size_t n=gp_graphics_changes(&next,changes,32);
 for(size_t i=0;i<n;i++)fprintf(f,"[%s]\n%s = %s\n",changes[i].section,changes[i].key,changes[i].value);
 fputs("[Controls]\nApplyKeyboard = true\n",f);
 fputs("[Controller]\nEnabled = true\nProfile = modern\nInvertPitch = false\nStickDeadzone = 5120\n",f);
 fputs("[Shadows]\nDrawDistancePercent = 75\n",f);
 int bad=fflush(f)||fsync(fileno(f));if(fclose(f))bad=1;
 if(bad){unlink(path);if(size)snprintf(error,size,"Cannot write first-run INI");return 0;}
 next.loaded=1;*c=next;return 1;
}
