/* Native presentation of the original decoded movie queue. */
#include "movie_frame.h"
#include "native_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct {
    gp_oem_memory memory;
    int attached,active,prepared,scale;
    unsigned width,height;
    uint32_t texture;
    uint64_t frames;
    uint8_t *planes,*rgba;
} movie;
static int tables_ready;
static uint8_t red_offset[256],blue_offset[256],green_offset[65536];
static int floor16(int value){return value>=0?value/65536:-(int)((-(int64_t)value+65535)/65536);}
static int signed_clip(int value){return value<-128?-128:value>127?127:value;}
static uint8_t byte_clip(int value){return (uint8_t)(value<0?0:value>255?255:value);}
static void tables(void){
    if(tables_ready)return;
    for(int c=0;c<256;c++){
        red_offset[c]=(uint8_t)(signed_clip(floor16((c-128)*0x166e9))+128);
        blue_offset[c]=(uint8_t)(signed_clip(floor16((c-128)*0x1c5a1))+128);
        for(int u=0;u<256;u++){
            /* Preserve the original byte subtraction, including its wrap
             * when the clipped negative green contribution equals-128. */
            green_offset[c*256+u]=(uint8_t)(128-signed_clip(floor16((c-128)*0xb6d2+(u-128)*0x5817)));
        }
    }tables_ready=1;
}
int gp_movie_frame_rgba(const uint8_t *y,size_t yn,const uint8_t *cb,size_t cbn,
                       const uint8_t *cr,size_t crn,unsigned w,unsigned h,uint8_t *out,size_t n){
    if(!y||!cb||!cr||!out||!w||!h||(w&1)||(h&1)||w>4096||h>4096)return 0;
    size_t pixels=(size_t)w*h;
    if(yn!=pixels||cbn!=pixels/4||crn!=pixels/4||n!=pixels*4)return 0;
    tables();
    for(unsigned row=0;row<h;row++)for(unsigned col=0;col<w;col++){
        size_t p=(size_t)row*w+col,c=(size_t)(row/2)*(w/2)+col/2;unsigned u=cb[c],v=cr[c];
        out[p*4]=byte_clip(y[p]+red_offset[v]-128);
        out[p*4+1]=byte_clip(y[p]+green_offset[v*256+u]-128);
        out[p*4+2]=byte_clip(y[p]+blue_offset[u]-128);out[p*4+3]=255;
    }return 1;
}
static void reject(uint32_t entry,const char *message){fprintf(stderr,"[native-movie] engine 0x%08x: %s\n",entry,message);abort();}
static uint32_t word(uint32_t a){uint8_t b[4];if(a>UINT32_MAX-4||!movie.memory.read(movie.memory.context,a,b,4))reject(a,"unmapped decoder state");return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static void close_video(void){
    if(movie.texture&&!gp_render_texture_release(movie.texture))reject(0x4ac528,gp_render_error());
    movie.texture=0;free(movie.planes);free(movie.rgba);movie.planes=movie.rgba=NULL;
    if(movie.active)fprintf(stderr,"[native-movie] completed %llu native frame presentations\n",(unsigned long long)movie.frames);
    movie.active=movie.prepared=0;movie.width=movie.height=0;
    gp_render_startup_movie(0);
}
int gp_native_movie_attach(const gp_oem_memory *memory,int scale){
    if(movie.attached||!memory||!memory->read||!memory->write)return 0;
    movie.memory=*memory;movie.scale=!!scale;movie.attached=1;return 1;
}
void gp_native_movie_detach(void){if(movie.attached)close_video();memset(&movie,0,sizeof movie);}
int gp_native_movie_active(void){return movie.attached&&movie.active&&gp_native_session_enabled();}
static void begin_video(void){
    if(movie.active||gp_native_engine_active())reject(0x4abe5c,"movie start during an active scene");
    movie.active=1;movie.frames=0;const float black[3]={0};
    gp_render_startup_movie(1);
    gp_render_crt_content(GP_CRT_MOVIE);
    if(!gp_render_begin(GP_RENDER_FRONTEND,640,480,black)||!gp_render_end())reject(0x4abe5c,gp_render_error());
    gp_render_present();
}
static void prepare_video(void){
    if(!movie.active||movie.prepared)reject(0x4d8920,"invalid movie colour-output initialization");
    uint32_t context=word(0x52a65c);
    if(!context||context>UINT32_MAX-0x256c)reject(0x4d8920,"invalid decoder context");
    unsigned w=word(context+0x2566)>>16,h=word(context+0x2568)>>16;
    if(!w||!h||w>256||h>256)reject(0x4d8920,"invalid decoded macroblock dimensions");
    w*=16;h*=16;size_t pixels=(size_t)w*h;
    movie.planes=malloc(pixels+pixels/2);movie.rgba=malloc(pixels*4);
    if(!movie.planes||!movie.rgba)reject(0x4d8920,"cannot allocate native decoded frame storage");
    movie.width=w;movie.height=h;movie.prepared=1;tables();
    fprintf(stderr,"[native-movie] original decoded Y/Cb/Cr %ux%u; native RGB8 presentation\n",w,h);
}
static void present_video(uint32_t frame,uint32_t number){
    if(!movie.active||!movie.prepared||gp_native_engine_active())reject(0x4d8b28,"decoded frame outside movie ownership");
    if(!frame||frame>UINT32_MAX-26)reject(0x4d8b28,"invalid original frame record");
    size_t pixels=(size_t)movie.width*movie.height;
    uint8_t *y=movie.planes,*cb=y+pixels,*cr=cb+pixels/4;
    uint32_t ya=word(frame+14),cba=word(frame+18),cra=word(frame+22);
    if(!movie.memory.read(movie.memory.context,ya,y,pixels)||
       !movie.memory.read(movie.memory.context,cba,cb,pixels/4)||
       !movie.memory.read(movie.memory.context,cra,cr,pixels/4))reject(0x4d8b28,"unmapped decoded movie plane");
    if(!gp_movie_frame_rgba(y,pixels,cb,pixels/4,cr,pixels/4,movie.width,movie.height,movie.rgba,pixels*4))reject(0x4d8b28,"invalid native decoded frame");
    if(!movie.texture)movie.texture=gp_render_texture_rgba((int)movie.width,(int)movie.height,movie.rgba,pixels*4,0);
    else if(!gp_render_texture_update_rgba(movie.texture,(int)movie.width,(int)movie.height,movie.rgba,pixels*4))reject(0x4d8b28,gp_render_error());
    if(!movie.texture)reject(0x4d8b28,gp_render_error());
    int w=640,h=480;float x=0,ypos=0,dw=640,dh=480;
    if(!movie.scale&&!gp_render_crt_enabled()){
        gp_render_info info;if(!gp_render_get_info(&info))reject(0x4d8b28,"missing native drawable");
        int vx,vy;gp_render_fit_view(info.drawable_width,info.drawable_height,GP_RENDER_FRONTEND,&vx,&vy,&w,&h);
        dw=(float)movie.width*2;dh=(float)movie.height*2;
        float fit=(float)w/dw;if((float)h/dh<fit)fit=(float)h/dh;if(fit>1)fit=1;
        dw*=fit;dh*=fit;x=((float)w-dw)/2;ypos=((float)h-dh)/2;
    }
    const float black[3]={0};if(!gp_render_begin(GP_RENDER_FRONTEND,w,h,black))reject(0x4d8b28,gp_render_error());
    gp_render_vertex v[4]={{x,ypos,0,1,0,0,{255,255,255,255}},{x+dw,ypos,0,1,1,0,{255,255,255,255}},
                         {x+dw,ypos+dh,0,1,1,1,{255,255,255,255}},{x,ypos+dh,0,1,0,1,{255,255,255,255}}};
    const uint32_t ix[]={0,1,2,0,2,3};
    if(!gp_render_draw(GP_RENDER_UI,movie.texture,v,4,ix,6)||!gp_render_end())reject(0x4d8b28,gp_render_error());
    gp_render_present();uint8_t flags;
    if(!movie.memory.read(movie.memory.context,frame,&flags,1))reject(frame,"missing movie frame flags");
    flags&=(uint8_t)~1u;if(!movie.memory.write(movie.memory.context,frame,&flags,1))reject(frame,"cannot release decoded frame");
    movie.frames++;if(movie.frames<=3)fprintf(stderr,"[native-movie] presented queued original frame %u\n",number);
}
int gp_native_movie_entry(uint32_t entry,uint32_t eax,uint32_t edx,uint32_t *result){
    if(!gp_native_session_enabled())return 0;
    if(!movie.attached||!result)reject(entry,"native movie owner is not attached");
    *result=eax;
    switch(entry){
    case 0x4abe5c:begin_video();*result=0;break;
    case 0x4d8920:prepare_video();break;
    case 0x4d8b28:present_video(eax,edx);break;
    case 0x4ac528:close_video();break;
    default:reject(entry,"unknown native movie video boundary");
    }return 1;
}
