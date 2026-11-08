/* Native optional keyboard override, applied at the original CFG-load seam.
 * Original read/save/menu behavior remains in charge when ApplyKeyboard=false. */
#include "win32hle.h"
#include "keyboard_config.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

struct keyboard_options {
    int enabled,strafe;
    char keys[14][48],left[48],right[48];
};
static struct keyboard_options options;
static const char *actions[]={"Pitch_Down","Pitch_Up","Left","Right","Fire",
    "Increase_Thrust","Decrease_Thrust","Airbrake","Scan","Hover_Up",
    "Hover_Down","Change_View","Weapon_Select_Up","Weapon_Select_Down"};

static struct keyboard_options read_options(const GPConfig *config) {
    struct keyboard_options options;
    memset(&options,0,sizeof options);if(!config)return options;
    options.enabled=gp_config_int(config,"Controls","ApplyKeyboard");
    if(!options.enabled)return options;
    for(unsigned i=0;i<14;++i)snprintf(options.keys[i],48,"%s",gp_config_string(config,"Keyboard",actions[i]));
    options.strafe=gp_config_int(config,"Strafe","Enabled");
    snprintf(options.left,48,"%s",gp_config_string(config,"Strafe","Left"));
    snprintf(options.right,48,"%s",gp_config_string(config,"Strafe","Right"));
    return options;
}
void gp_keyboard_configure(const GPConfig *config){options=read_options(config);}
static int fail(char *error,size_t size,const char *format,...) {
    va_list args;va_start(args,format);if(size)vsnprintf(error,size,format,args);va_end(args);return -1;
}
/* Token spelling and physical scan values come from the loaded OEM table,
 * including its two names for Num Lock. No host keyboard-layout conversion. */
static int scan(uint32_t table,const char *token) {
    if(!strcmp(token,"KEY_NONE"))return 255;
    size_t length=strlen(token);
    for(unsigned i=0;i<119;++i) {
        uint32_t name;memcpy(&name,hle_ptr(table+i*5),4);if(!name)continue;
        const char *p=hle_ptr(name);unsigned lead=0;
        while(lead<80&&(*p==' '||*p=='\t')){++p;++lead;}
        size_t token_length=0;
        while(lead+token_length<80&&p[token_length]&&!strchr(" \t\r\n",p[token_length]))++token_length;
        if(lead+token_length==80)return -1;
        if(token_length==length&&!memcmp(p,token,length)) {
            unsigned code=MEM8(table+i*5+4);
            return !strncmp(token,"KEY_",4)&&code>0&&code<224?(int)code:-1;
        }
    }
    return -1;
}
static int reserved(unsigned code) {
    return code==1 || code==0x1c || code==0x9c;
}
static int prepare(struct keyboard_options options,uint32_t candidate[14],char *error,size_t size) {
    if(size)*error=0;
    if(!options.enabled)return 0;
    uint32_t table=MEM32(0x504d40),active=MEM32(0x5009b4);
    /* These pointers are fixed OEM globals, checked at a single load boundary.
     * A partial/changed lift must not turn them into arbitrary destinations. */
    if(table!=0x504aea||active!=0x50097c)return fail(error,size,"original keyboard tables are not ready");
    int left=255,right=255;
    if(options.strafe) {
        left=scan(table,options.left);right=scan(table,options.right);
        if(left<0||right<0||reserved((unsigned)left)||reserved((unsigned)right)||(left!=255&&left==right))
            return fail(error,size,"invalid, reserved or duplicate enabled strafe keys");
    }
    for(unsigned i=0;i<14;++i) {
        int code=scan(table,options.keys[i]);
        if(code<0||reserved((unsigned)code))return fail(error,size,"[Keyboard] %s has invalid or reserved key %s",actions[i],options.keys[i]);
        if(code!=255&&(code==left||code==right))return fail(error,size,"[Keyboard] %s conflicts with an enabled strafe key",actions[i]);
        for(unsigned j=0;j<i;++j)if(code!=255&&candidate[j]==(unsigned)code)
            return fail(error,size,"[Keyboard] %s and %s use the same physical key",actions[j],actions[i]);
        candidate[i]=(unsigned)code;
    }
    return 1;
}
int gp_keyboard_config_check(const GPConfig *config,char *error,size_t size) {
    uint32_t candidate[14];return prepare(read_options(config),candidate,error,size)>=0;
}
int gp_keyboard_config_apply(char *error,size_t size) {
    uint32_t candidate[14];int result=prepare(options,candidate,error,size);
    if(result<=0)return result;
    memcpy(hle_ptr(0x50097c),candidate,sizeof candidate);
    memcpy(hle_ptr(0x52cd80),candidate,sizeof candidate);
    MEM32(0x506d48)=0xe0; /* The original startup copies this into5324B8. */
    return 1;
}
void gp_keyboard_config_loaded(void) {
    char error[256];int result=gp_keyboard_config_apply(error,sizeof error);
    if(result<0)hle_fatal("Native INI keyboard override: %s",error);
    if(result>0)fprintf(stderr,"[controls] Native INI keyboard override applied after original CFG load\n");
}
