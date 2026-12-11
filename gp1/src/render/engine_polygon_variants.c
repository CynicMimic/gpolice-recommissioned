#include "engine_polygon_variants.h"
#include "engine_live_material.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(char *error,size_t size,const char *message) {
    if(error && size)snprintf(error,size,"%s",message);
    return 0;
}
static int bytes(const gp_engine_view *view,uint32_t base,size_t offset,void *out,size_t size) {
    if(offset>UINT32_MAX-base || size>UINT32_MAX-(base+(uint32_t)offset))return 0;
    return view->read(view->context,base+(uint32_t)offset,out,size);
}
static int word(const gp_engine_view *view,uint32_t base,size_t offset,uint32_t *out) {
    uint8_t b[4];if(!bytes(view,base,offset,b,sizeof b))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;
}
static int half(const gp_engine_view *view,uint32_t base,size_t offset,uint32_t *out) {
    uint8_t b[2];if(!bytes(view,base,offset,b,sizeof b))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8;return 1;
}
static int edge(const gp_engine_view *view,uint32_t at,uint32_t *next,uint32_t *a,uint32_t *b) {
    return at && word(view,at,0,next) && word(view,at,4,a) && word(view,at,8,b) && *a && *b && *a!=*b;
}
static int vertex(const gp_engine_view *view,uint32_t at,const uint8_t rgba[4],int preserve_projected_xy,gp_render_vertex *out) {
    uint32_t xy,qz;if(!at || !word(view,at,0,&xy) || !word(view,at,0x1a,&qz))return 0;
    int64_t x=(int64_t)(int16_t)xy+view->origin_x,y=(int64_t)view->origin_y-(int16_t)(xy>>16);
    double z=(double)((int64_t)(int16_t)(qz>>16)+view->depth_bias);
    if(x<INT_MIN || x>INT_MAX || y<INT_MIN || y>INT_MAX || z<=0 || z<view->near_depth || z>view->far_depth)return 0;
    if(preserve_projected_xy&&view->depth_scale>0)z*=view->depth_scale;
    *out=(gp_render_vertex){.x=(float)(preserve_projected_xy?x:x<0?0:x>=view->width?view->width-1:x),
        .y=(float)(preserve_projected_xy?y:y<0?0:y>=view->height?view->height-1:y),.reciprocal_w=1.0f/(float)z};
    out->depth=(float)((double)view->far_depth/(view->far_depth-view->near_depth)*(1.0-view->near_depth/(double)z));
    if(out->depth<0)out->depth=0;
    if(out->depth>1)out->depth=1;
    memcpy(out->rgba,rgba,4);return 1;
}
static int colour(const uint8_t palette[3],uint32_t intensity,unsigned shift,uint8_t alpha,uint8_t rgba[4]) {
    for(unsigned c=0;c<3;c++) {
        /* Original floating constants are powers of two, and4A9F00 truncates
         * toward zero. Nonnegative source intensities permit this exact ratio.
         * Reject overflow rather than silently clamping or mixing channels. */
        uint64_t value=(uint64_t)palette[c]*intensity>>shift;
        if(value>255)return 0;
        rgba[c]=(uint8_t)value;
    }
    rgba[3]=alpha;return 1;
}
static int decode(const gp_engine_view *view,uint32_t entry,uint32_t face_address,int preserve_projected_xy,
                    gp_engine_polygon_variant *out,char *error,size_t error_size) {
    if(!view || !view->read || !out || view->width<1 || view->height<1 || view->width>16384 || view->height>16384 ||
       !isfinite(view->near_depth) || !isfinite(view->far_depth) || view->near_depth<=0 || view->far_depth<=view->near_depth)
        return fail(error,error_size,"Invalid original polygon view");
    unsigned family;int alpha;
    switch(entry) {
        case 0x496530:family=0;alpha=0;break;case 0x4968ac:family=0;alpha=1;break;
        case 0x497368:family=1;alpha=0;break;case 0x49777c:family=1;alpha=1;break;
        case 0x497bac:family=2;alpha=0;break;case 0x497fd4:family=2;alpha=1;break;
        default:return fail(error,error_size,"Unknown original polygon variant");
    }
    gp_engine_polygon_variant result={.gouraud=family!=0};
    uint32_t polygon=face_address,count=0,index=0,vertices=0,indices=0;
    if(family<2) {
        if(!word(view,0x53e000,0,&polygon) || !polygon || !half(view,polygon,0,&count))
            return fail(error,error_size,"Missing original indexed polygon");
        if(count<3){*out=result;if(error && error_size)error[0]=0;return 1;}
        if(!half(view,polygon,2+(size_t)count*4,&index) || !word(view,0x53e020,0,&vertices) || !vertices ||
           polygon>UINT32_MAX-2-count*2)return fail(error,error_size,"Missing original indexed polygon records");
        indices=polygon+2+count*2;
        if(family==1 && count>32)count=32; /* Original Gouraud scratch capacity. */
        if(count>GP_ENGINE_FACE_VERTICES)return fail(error,error_size,"Indexed polygon exceeds native bounded capacity");
    } else {
        uint8_t value;if(!polygon || !bytes(view,polygon,4,&value,1))return fail(error,error_size,"Missing clipped polygon colour");
        index=value;
    }
    uint8_t palette[3];if(!bytes(view,view->palette,(size_t)index*3,palette,sizeof palette) ||
       palette[0]>63 || palette[1]>63 || palette[2]>63)return fail(error,error_size,"Invalid original polygon RGB6 palette");
    result.palette_index=index;
    uint32_t opacity=0,enabled=0;
    if(alpha && (!word(view,0x579608,0,&opacity) || opacity>255 || !word(view,0x579604,0,&enabled)))
        return fail(error,error_size,"Invalid original polygon opacity");
    result.alpha_blend=alpha && enabled;
    if(family<2) {
        uint32_t light=0;
        if(!family && (!word(view,0x53e008,0,&light) || light>INT_MAX))return fail(error,error_size,"Invalid original uniform polygon lighting");
        for(uint32_t i=0;i<count;i++) {
            uint32_t vi;if(!half(view,indices,i*2,&vi) || vi>(UINT32_MAX-vertices)/32 ||
               (family && !half(view,0x53dd30,i*2,&light)))return fail(error,error_size,"Missing indexed polygon vertex or intensity");
            uint8_t rgba[4];if(!colour(palette,light,family?2:6,(uint8_t)opacity,rgba))return fail(error,error_size,"Original polygon lighting exceeds RGB8");
            if(!vertex(view,vertices+vi*32,rgba,preserve_projected_xy,&result.face.vertices[i]))return fail(error,error_size,"Invalid projected indexed polygon vertex/depth");
        }
    } else {
        uint32_t first,next,a,b,nn,na,nb;
        if(!word(view,polygon,0,&first) || !edge(view,first,&next,&a,&b) || !next || !edge(view,next,&nn,&na,&nb))
            return fail(error,error_size,"Missing clipped polygon edges");
        uint32_t current,end;
        if(a==na || a==nb){current=b;end=a;}else if(b==na || b==nb){current=a;end=b;}
        else return fail(error,error_size,"Disconnected clipped polygon");
        uint32_t attribute,attribute_end;
        if(!word(view,first,current==a?12:16,&attribute) || !attribute ||
           !word(view,first,end==a?12:16,&attribute_end) || !attribute_end)return fail(error,error_size,"Missing clipped polygon attributes");
        uint32_t start=current,at=first,seen[GP_ENGINE_FACE_VERTICES];
        for(;;) {
            if(count==GP_ENGINE_FACE_VERTICES)return fail(error,error_size,"Clipped polygon exceeds native bounded capacity");
            for(uint32_t i=0;i<count;i++)if(seen[i]==at)return fail(error,error_size,"Cyclic clipped polygon edges");
            seen[count]=at;uint32_t light;uint8_t rgba[4];
            if(!word(view,attribute,8,&light) || !colour(palette,light,18,(uint8_t)opacity,rgba))
                return fail(error,error_size,"Invalid clipped polygon vertex lighting");
            if(!vertex(view,current,rgba,preserve_projected_xy,&result.face.vertices[count]))return fail(error,error_size,"Invalid clipped polygon vertex/depth");
            ++count;
            if(!next){if(end!=start)return fail(error,error_size,"Clipped polygon does not close");break;}
            at=next;current=end;attribute=attribute_end;
            if(!edge(view,at,&next,&a,&b))return fail(error,error_size,"Missing clipped continuation edge");
            if(a==current)end=b;else if(b==current)end=a;else return fail(error,error_size,"Disconnected clipped continuation edge");
            if(!word(view,at,end==a?12:16,&attribute_end) || !attribute_end)return fail(error,error_size,"Missing clipped continuation intensity");
        }
        if(count<3){*out=(gp_engine_polygon_variant){.gouraud=1};if(error && error_size)error[0]=0;return 1;}
    }
    result.face.vertex_count=count;result.face.index_count=(count-2)*3;
    for(uint32_t i=0;i<count-2;i++){result.face.indices[3*i]=0;result.face.indices[3*i+1]=i+1;result.face.indices[3*i+2]=i+2;}
    *out=result;if(error && error_size)error[0]=0;return 1;
}
int gp_engine_decode_polygon_variant(const gp_engine_view *view,uint32_t entry,uint32_t face_address,
                    gp_engine_polygon_variant *out,char *error,size_t error_size) {
    return decode(view,entry,face_address,0,out,error,error_size);
}
int gp_engine_decode_polygon_variant_for_gpu(const gp_engine_view *view,uint32_t entry,uint32_t face_address,
                    gp_engine_polygon_variant *out,char *error,size_t error_size) {
    return decode(view,entry,face_address,1,out,error,error_size);
}
static void reject(uint32_t entry,const char *message) {
    fprintf(stderr,"[native-polygon] OEM %08x: %s; refusing legacy graphics fallback\n",entry,message);abort();
}
/* Rewrite 3 survey and draw oracle (resident_world.c) see every polygon-variant
 * face. Off unless one of them is enabled. */
static void (*face_observer)(uint32_t entry,uint32_t address);
void gp_native_polygon_face_observer(void (*observer)(uint32_t,uint32_t)){face_observer=observer;}
int gp_native_polygon_variant_entry(uint32_t entry,uint32_t face_address) {
    gp_engine_view view;if(!gp_native_engine_view(&view))return 0;
    if(face_observer)face_observer(entry,face_address);
    view.palette=0x5419cc;
    /*48DFA9 restores depth bias for each queued object. The frame-begin view
     * owns the projection domain, not a frozen copy of mutable draw state. */
    uint32_t width,height,x,y,bias;
    if(!word(&view,0x588afc,0,&width) || !word(&view,0x588b00,0,&height) ||
       !word(&view,0x5429d0,0,&x) || !word(&view,0x5429d4,0,&y) || !word(&view,0x53e010,0,&bias))
        reject(entry,"Unmapped current polygon coordinates/depth bias");
    view.width=(int32_t)width;view.height=(int32_t)height;
    view.origin_x=(int32_t)x;view.origin_y=(int32_t)y;view.depth_bias=(int32_t)bias;
    view.depth_scale=gp_native_engine_depth_scale();
    gp_engine_polygon_variant polygon;char error[256];
    if(!gp_engine_decode_polygon_variant_for_gpu(&view,entry,face_address,&polygon,error,sizeof error))reject(entry,error);
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner && polygon.face.index_count){
        gp_engine_polygon_events events;
        uint32_t opacity_switch;
        if(!word(&view,0x579604,0,&opacity_switch))reject(entry,"Unmapped polygon opacity switch");
        if(!gp_engine_material_polygon_variant(&owner->state,&owner->current,entry,
                                               opacity_switch,&events))
            reject(entry,"Unresolved polygon material transition");
        gp_native_material_commit();
        /* All six families carry projected model coordinates and reciprocal
         * depth. Apply the same world/cockpit policy as textured geometry so
         * opaque untextured faces occlude and participate in shadow receiving. */
        if(!gp_native_material_draw_plain(polygon.palette_index,polygon.face.vertices,polygon.face.vertex_count,
                                   polygon.face.indices,polygon.face.index_count))
            reject(entry,gp_render_error());
        return 1;
    }
    if(!polygon.alpha_blend)for(size_t i=0;i<polygon.face.vertex_count;i++)polygon.face.vertices[i].rgba[3]=255;
    if(polygon.face.index_count && !gp_render_draw(polygon.alpha_blend?GP_RENDER_BLEND:GP_RENDER_OPAQUE,0,
       polygon.face.vertices,polygon.face.vertex_count,polygon.face.indices,polygon.face.index_count))reject(entry,gp_render_error());
    return 1;
}
