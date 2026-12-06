#ifndef GP_HUD_GEOMETRY_H
#define GP_HUD_GEOMETRY_H
#include "native_render.h"
#include <math.h>
#include <string.h>
/* The original thick-line decoder offsets endpoints toward the viewport
 * centre. Its quads need not be rectangles (or run left to right). Keep such
 * polygons on the original path instead of dropping or reshaping them. */
static int gp_hud_rectangle(const gp_render_vertex v[4]){
    return v[1].x>v[0].x && v[3].y>v[0].y &&
        v[0].y==v[1].y && v[1].x==v[2].x &&
        v[2].y==v[3].y && v[3].x==v[0].x;
}
/* Preserve the game's additive overlay equation. ONE/ONE originally used a
 * binary key; coverage alpha is needed for the reconstructed edge and halo. */
static gp_render_blend_mode gp_hud_blend(gp_render_blend_mode original){
    return original==GP_BLEND_ONE_ONE?GP_BLEND_ALPHA_ONE:
           original==GP_BLEND_OFF?GP_BLEND_ALPHA:original;
}
/* Recover the affine screen mapping from three UV corners. This handles
 * original quarter turns, flips and transposed altitude storage unchanged.
 * Only outer texture edges grow; internal crop/glyph boundaries stay fixed. */
static int gp_hud_texture_quad(gp_render_vertex out[4],const gp_render_vertex in[4],
                              unsigned w,unsigned h,unsigned pad,int atlas){
    float du1=in[1].u-in[0].u,dv1=in[1].v-in[0].v;
    float du2=in[2].u-in[0].u,dv2=in[2].v-in[0].v;
    float det=du1*dv2-du2*dv1;if(fabsf(det)<1e-9f)return 0;
    float dx1=in[1].x-in[0].x,dy1=in[1].y-in[0].y;
    float dx2=in[2].x-in[0].x,dy2=in[2].y-in[0].y;
    float xu=(dx1*dv2-dx2*dv1)/det,xv=(du1*dx2-du2*dx1)/det;
    float yu=(dy1*dv2-dy2*dv1)/det,yv=(du1*dy2-du2*dy1)/det;
    memcpy(out,in,4*sizeof *out);
    for(unsigned i=0;i<4;i++){
        float u=in[i].u,v=in[i].v,ou=u,ov=v;
        if(!atlas){
            if(fabsf(u)<1e-6f)u=-(float)pad/w;
            else if(fabsf(u-1)<1e-6f)u=1+(float)pad/w;
            if(fabsf(v)<1e-6f)v=-(float)pad/h;
            else if(fabsf(v-1)<1e-6f)v=1+(float)pad/h;
        }
        out[i].x+=(u-ou)*xu+(v-ov)*xv;
        out[i].y+=(u-ou)*yu+(v-ov)*yv;
        out[i].u=(u*w+pad)/(w+2*pad);
        out[i].v=(v*h+pad)/(h+2*pad);
    }
    return 1;
}
/* Validate all arithmetic before UV remapping or CPU ink-bound projection. */
static int gp_hud_glyph_valid(const gp_hud_glyph *g,unsigned sw,unsigned sh,unsigned w,unsigned h){
    if(!g->sw||!g->sh||g->sw>sw||g->sh>sh||g->sx>sw-g->sw||g->sy>sh-g->sh||
       g->w!=(g->sw+8)*8||g->h!=(g->sh+8)*8||g->w>w||g->h>h||g->x>w-g->w||g->y>h-g->h)return 0;
    for(unsigned k=0;k<4;k++)if(!isfinite(g->ink[k])||g->ink[k]<0||g->ink[k]>(k&1?g->sh:g->sw))return 0;
    return g->ink[0]<=g->ink[2]&&g->ink[1]<=g->ink[3];
}
/* Match in source texels, with the same rounding allowance as a full cell. */
#define GP_HUD_TEXEL_EPSILON .01f
static const gp_hud_glyph *gp_hud_find_glyph(const gp_render_vertex v[4],unsigned w,unsigned h,const gp_hud_glyph *g,unsigned n){
    float x0=v[0].u*w,x1=x0,y0=v[0].v*h,y1=y0;
    for(unsigned i=1;i<4;i++){x0=fminf(x0,v[i].u*w);x1=fmaxf(x1,v[i].u*w);y0=fminf(y0,v[i].v*h);y1=fmaxf(y1,v[i].v*h);}
    if(x0>=x1 || y0>=y1)return NULL;
    for(unsigned i=0;i<n;i++){
        if(x0>g[i].sx-GP_HUD_TEXEL_EPSILON && y0>g[i].sy-GP_HUD_TEXEL_EPSILON &&
           x1<g[i].sx+g[i].sw+GP_HUD_TEXEL_EPSILON && y1<g[i].sy+g[i].sh+GP_HUD_TEXEL_EPSILON)
            return &g[i];
    }
    return NULL;
}
/* Positions are source texels within one isolated tile. Keep internal crop
 * edges fixed. Only an actual cell boundary can acquire the authored halo. */
static float gp_hud_glyph_edge(float position,unsigned extent,float ink_min,float ink_max,int ink){
    if(ink)return fminf(ink_max,fmaxf(ink_min,position));
    if(position<GP_HUD_TEXEL_EPSILON)return -4.f;
    if(position>extent-GP_HUD_TEXEL_EPSILON)return extent+4.f;
    return position;
}
/* Use the source affine transform for both padded glyph drawing and core ink
 * measurement, including reflected/transposed quads. Original advances stay put. */
static int gp_hud_glyph_quad(gp_render_vertex out[4],const gp_render_vertex in[4],unsigned sw,unsigned sh,
                             unsigned tw,unsigned th,const gp_hud_glyph *g,int ink){
    gp_render_vertex local[4];memcpy(local,in,sizeof local);
    for(unsigned i=0;i<4;i++){
        local[i].u=in[i].u*sw-g->sx;local[i].v=in[i].v*sh-g->sy;
    }
    float du1=local[1].u-local[0].u,dv1=local[1].v-local[0].v;
    float du2=local[2].u-local[0].u,dv2=local[2].v-local[0].v,det=du1*dv2-du2*dv1;
    if(fabsf(det)<1e-9f)return 0;
    float dx1=in[1].x-in[0].x,dy1=in[1].y-in[0].y,dx2=in[2].x-in[0].x,dy2=in[2].y-in[0].y;
    float xu=(dx1*dv2-dx2*dv1)/det,xv=(du1*dx2-du2*dx1)/det;
    float yu=(dy1*dv2-dy2*dv1)/det,yv=(du1*dy2-du2*dy1)/det;
    memcpy(out,in,4*sizeof *out);
    for(unsigned i=0;i<4;i++){
        float u=local[i].u,v=local[i].v;
        float x=gp_hud_glyph_edge(u,g->sw,g->ink[0],g->ink[2],ink);
        float y=gp_hud_glyph_edge(v,g->sh,g->ink[1],g->ink[3],ink);
        out[i].x+=(x-u)*xu+(y-v)*xv;
        out[i].y+=(x-u)*yu+(y-v)*yv;
        out[i].u=(g->x+(x+4)*8)/tw;out[i].v=(g->y+(y+4)*8)/th;
    }
    /* Opposite corners coincide on an axis if the crop misses the ink. */
    return !ink || (out[0].u!=out[2].u && out[0].v!=out[2].v);
}
#endif
