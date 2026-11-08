#include "../src/render/native_render.h"
#include <assert.h>
#include <stdio.h>

static void fit(gp_render_phase phase,int width,int height,int ex,int ey,int ew,int eh){
    int x,y,w,h;gp_render_fit_view(width,height,phase,&x,&y,&w,&h);
    assert(x==ex&&y==ey&&w==ew&&h==eh);
}
int main(void){
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0,0,GP_RENDER_ASPECT_16_10};
    assert(gp_render_configure(&options));fit(GP_RENDER_GAME,3200,2000,0,0,3200,2000);
    options.aspect=GP_RENDER_ASPECT_16_9;assert(gp_render_configure(&options));
    fit(GP_RENDER_GAME,3200,2000,0,100,3200,1800);
    fit(GP_RENDER_GAME,1280,960,0,120,1280,720);
    options.aspect=GP_RENDER_ASPECT_4_3;assert(gp_render_configure(&options));
    fit(GP_RENDER_GAME,3200,2000,267,0,2666,2000);
    fit(GP_RENDER_FRONTEND,3200,2000,268,1,2664,1998);
    options.aspect=GP_RENDER_ASPECT_AUTO;assert(gp_render_configure(&options));
    fit(GP_RENDER_GAME,3200,2000,0,0,3200,2000);
    options.aspect=(gp_render_aspect)4;assert(!gp_render_configure(&options));
    puts("native aspect viewport: 4:3, 16:10, 16:9, auto and fixed frontend pass");
    return 0;
}
