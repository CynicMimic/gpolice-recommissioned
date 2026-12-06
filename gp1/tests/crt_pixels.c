#include "native_render.h"
#include "frontend_art.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const float black[3]={0};
static void quad(int x,int y,int w,int h,int red,int green,int blue){
    gp_render_vertex v[]={{x,y,0,1,0,0,{red,green,blue,255}},
        {x+w,y,0,1,1,0,{red,green,blue,255}},{x+w,y+h,0,1,1,1,{red,green,blue,255}},
        {x,y+h,0,1,0,1,{red,green,blue,255}}};
    const uint32_t ix[]={0,1,2,0,2,3};assert(gp_render_draw(GP_RENDER_UI,0,v,4,ix,6));
}
static uint8_t *read_pixels(int w,int h){uint8_t *p=malloc((size_t)w*h*3);assert(p&&gp_render_read_rgb(p,(size_t)w*h*3));return p;}
static void save(const char *dir,const char *name,int w,int h){
    char path[4096];snprintf(path,sizeof path,"%s/%s-%dx%d.ppm",dir,name,w,h);
    uint8_t *p=read_pixels(w,h);FILE *f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n%d %d\n255\n",w,h);assert(fwrite(p,3,(size_t)w*h,f)==(size_t)w*h);assert(!fclose(f));free(p);
}
int main(int argc,char **argv){
    assert(argc==5);int w=atoi(argv[3]),h=atoi(argv[4]);
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_crt_configure(1,argv[1])&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Private CRT verification",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    // Neutral glass and lamp reflection: no residual blue/green screen tint.
    gp_render_crt_content(GP_CRT_MENU);assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
    assert(gp_render_end());save(argv[2],"black-glass",w,h);
    gp_crt_view view=gp_crt_geometry(w,h,0);uint8_t *pixels=read_pixels(w,h);
    size_t at=((size_t)(view.y+view.height*.55)*w+(int)(view.x+view.width*.5))*3;
    assert(pixels[at]==0&&pixels[at+1]==0&&pixels[at+2]==0);
    at=((size_t)(view.y+view.height*.166)*w+(int)(view.x+view.width*.165))*3;
    assert(pixels[at]>15&&abs(pixels[at]-pixels[at+1])<=1&&abs(pixels[at]-pixels[at+2])<=1);
    int a=(int)(view.x-5*view.scale),b=(int)(view.x+view.width+5*view.scale),y=(int)(view.y+view.height*.5);
    uint8_t base_left[3]={0},base_right[3]={0};
    if(a>=0&&b<w){memcpy(base_left,pixels+((size_t)y*w+a)*3,3);memcpy(base_right,pixels+((size_t)y*w+b)*3,3);}
    free(pixels);
    // A black menu isolates the two neutral reflections from menu animation.
    // Sample after the first presentation, without submitting any more draws.
    uint8_t lo[2]={255,255},hi[2]={0,0};
    gp_render_present();
    for(int tick=0;tick<10;tick++){
        SDL_Delay(160);gp_render_present();pixels=read_pixels(w,h);
        for(int side=0;side<2;side++){
            int xx=(int)(view.x+view.width*(side?.835:.165));
            int yy=(int)(view.y+view.height*.166);
            uint8_t *rgb=pixels+((size_t)yy*w+xx)*3;
            assert(abs(rgb[0]-rgb[1])<=1&&abs(rgb[1]-rgb[2])<=1);
            if(rgb[0]<lo[side])lo[side]=rgb[0];
            if(rgb[0]>hi[side])hi[side]=rgb[0];
        }
        free(pixels);
    }
    assert(hi[0]>lo[0]&&hi[1]>lo[1]);
    printf("HQ_GLASS_LEVELS left=%u..%u right=%u..%u\n",lo[0],hi[0],lo[1],hi[1]);
    // Content-dependent edge light; screen overlay stays outside the glass.
    assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
    quad(0,0,640,480,18,18,18);quad(0,120,100,240,255,30,10);quad(540,120,100,240,10,70,255);
    for(int y=20;y<460;y+=20)quad(150,y,340,1,210,210,210);
    gp_render_screen_label("FPS 120.0");assert(gp_render_end());save(argv[2],"pattern",w,h);
    pixels=read_pixels(w,h);
    unsigned label_pixels=0;
    for(int yy=0;yy<(int)view.y;yy++)for(int xx=w*2/3;xx<w;xx++){
        const uint8_t *p=pixels+((size_t)yy*w+xx)*3;
        if(p[0]==255&&p[1]==255&&p[2]==255)label_pixels++;
    }
    assert(label_pixels>10); /* Physical top-right, above the glass. */
    if(a>=0&&b<w){
        const uint8_t *left=pixels+((size_t)y*w+a)*3,*right=pixels+((size_t)y*w+b)*3;
        assert(left[0]-base_left[0]>left[2]-base_left[2]+8&&right[2]-base_right[2]>right[0]-base_right[0]+8);
    }
    free(pixels);gp_render_present();
    int gx,gy;assert(gp_render_crt_map_pointer((int)(view.x+view.width*.5),(int)(view.y+view.height*.5),&gx,&gy));
    assert(abs(gx-320)<=1+(int)ceilf(640/view.width)&&abs(gy-240)<=1+(int)ceilf(480/view.height));
    assert(gp_render_crt_map_pointer(0,0,&gx,&gy)&&gx==-1&&gy==-1);
    // First movie is immediately full-height, with black sides and no lamps.
    gp_render_crt_content(GP_CRT_MOVIE);assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
    quad(0,0,640,480,90,90,90);assert(gp_render_end());save(argv[2],"movie",w,h);
    pixels=read_pixels(w,h);if((int64_t)w*3>(int64_t)h*4)assert(!pixels[(size_t)(h/2)*w*3]);free(pixels);
    // GPU benchmark measures completion, with readback outside the interval.
    void (*finish)(void)=(void (*)(void))SDL_GL_GetProcAddress("glFinish");assert(finish);
    finish();uint64_t start=SDL_GetPerformanceCounter();const int frames=40;
    for(int i=0;i<frames;i++){
        assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
        quad(0,0,640,480,50+i%16,110,180);assert(gp_render_end());finish();
    }
    double ms=(double)(SDL_GetPerformanceCounter()-start)*1000/SDL_GetPerformanceFrequency()/frames;
    printf("CRT_COMPLETE_FRAME %dx%d %.3f ms\n",w,h,ms);
    gp_render_crt_content(GP_CRT_LOADING);
    assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
    quad(0,0,640,480,90,90,90);assert(gp_render_end());gp_render_present();
    assert(gp_render_crt_map_pointer(w/2,h/20,&gx,&gy)&&gy>=0&&gy<40);
    // Complete the zoom to the wide menu before testing idle room motion.
    gp_render_info before,after;assert(gp_render_get_info(&before));
    gp_render_crt_content(GP_CRT_MENU);
    uint64_t until=SDL_GetTicks64()+1100;
    do {
        assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
        quad(0,0,640,480,90,90,90);assert(gp_render_end());gp_render_present();SDL_Delay(8);
    }while(SDL_GetTicks64()<until);
    assert(gp_render_get_info(&after)&&after.presented_frames-before.presented_frames>20);
    assert(gp_render_crt_map_pointer(w/2,h/20,&gx,&gy)&&gy==-1);
    // No new menu draw commands: crossing two artwork ticks must still swap
    // the updated room while reusing the already resolved menu and glow.
    before=after;
    for(int i=0;i<2;i++){
        SDL_Delay(60);gp_render_present();
    }
    assert(gp_render_get_info(&after)&&after.presented_frames==before.presented_frames+2);
    // Submenus enlarge the whole monitor without fading the room/reflections.
    gp_render_crt_content(GP_CRT_DETAIL);
    until=SDL_GetTicks64()+1100;
    do {
        assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));
        assert(gp_render_end());gp_render_present();SDL_Delay(5);
    } while(SDL_GetTicks64()<until);
    assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));assert(gp_render_end());
    save(argv[2],"submenu-glass",w,h);
    view=gp_crt_geometry(w,h,GP_CRT_DETAIL_ZOOM);pixels=read_pixels(w,h);
    at=((size_t)(view.y+view.height*.166)*w+(int)(view.x+view.width*.165))*3;
    assert(pixels[at]>15&&abs(pixels[at]-pixels[at+1])<=1&&abs(pixels[at]-pixels[at+2])<=1);
    free(pixels);
    assert(gp_render_crt_map_pointer(w/2,(int)(view.y+view.height*.5),&gx,&gy)&&abs(gy-240)<=2);
    assert(gp_render_crt_map_pointer(w/2,(int)(view.y-1),&gx,&gy)&&gy==-1);
    // Every gameplay pixel bypasses all CRT/room effects, and input reverts.
    assert(gp_render_begin(GP_RENDER_GAME,640,480,black));quad(0,0,640,480,17,93,141);assert(gp_render_end());
    pixels=read_pixels(w,h);for(size_t i=0;i<(size_t)w*h;i++)assert(pixels[i*3]==17&&pixels[i*3+1]==93&&pixels[i*3+2]==141);free(pixels);
    assert(!gp_render_crt_map_pointer(w/2,h/2,&gx,&gy));
    gp_render_close();SDL_DestroyWindow(window);
    // OFF does not read an asset and exactly retains unprocessed pixels.
    assert(gp_render_crt_configure(0,"/does/not/exist")&&gp_render_configure(&options)&&gp_render_prepare_window());
    window=SDL_CreateWindow("Private CRT off",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window&&gp_render_open(window));
    assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));quad(0,0,640,480,17,93,141);assert(gp_render_end());
    gp_render_info info;assert(gp_render_get_info(&info));pixels=read_pixels(w,h);
    for(int yy=info.y;yy<info.y+info.height;yy++)for(int xx=info.x;xx<info.x+info.width;xx++){
        const uint8_t *p=pixels+((size_t)yy*w+xx)*3;assert(p[0]==17&&p[1]==93&&p[2]==141);
    }
    free(pixels);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
    puts("PASS CRT GPU: neutral reflections, coloured spill, movies, pointer, gameplay bypass and OFF pixels");
}
