#include "engine_textured_variants.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int fail(char *error,size_t size,const char *message){
    if(error&&size)snprintf(error,size,"%s",message);
    return 0;
}
static int bytes(const gp_engine_view *view,uint32_t base,size_t offset,void *out,size_t size){
    if(offset>UINT32_MAX-base||size>UINT32_MAX-(base+(uint32_t)offset))return 0;
    return view->read(view->context,base+(uint32_t)offset,out,size);
}
static int word(const gp_engine_view *view,uint32_t base,size_t offset,uint32_t *out){
    uint8_t b[4];if(!bytes(view,base,offset,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;
}
static int half(const gp_engine_view *view,uint32_t base,size_t offset,uint32_t *out){
    uint8_t b[2];if(!bytes(view,base,offset,b,2))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8;return 1;
}
static uint32_t little_word(const uint8_t *b){return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static uint16_t little_half(const uint8_t *b){return (uint16_t)((unsigned)b[0]|(unsigned)b[1]<<8);}
static void commit_result(gp_engine_textured_variant *out,const gp_engine_textured_variant *result,int compact){
    if(!compact){*out=*result;return;}
    /* The capacity is 256 vertices, but most city faces use only three or
     * four. Copy only the validated span; unused capacity is not geometry. */
    out->resource_handle=result->resource_handle;
    out->legacy_texture_binding=result->legacy_texture_binding;
    out->texture_record_address=result->texture_record_address;
    out->texture_state_address=result->texture_state_address;
    out->opacity=result->opacity;out->fullbright=result->fullbright;
    out->face.vertex_count=result->face.vertex_count;
    out->face.index_count=result->face.index_count;
    memcpy(out->face.vertices,result->face.vertices,result->face.vertex_count*sizeof result->face.vertices[0]);
    memcpy(out->face.indices,result->face.indices,result->face.index_count*sizeof result->face.indices[0]);
}
static int checked_vertex(const gp_engine_view *view,uint32_t address,int clamp,int grouped_read,const uint8_t *packed,
                          uint16_t u,uint16_t v,const uint8_t colour[4],gp_render_vertex *out){
    uint32_t xy,raw_depth;
    if(packed){xy=little_word(packed);raw_depth=little_word(packed+0x1a);}
    else if(grouped_read){
        /* Projected vertices are 32-byte records. Keep the same checked
         * lifetime/bounds reader, but copy XY through depth under one lock. */
        uint8_t record[30];if(!bytes(view,address,0,record,sizeof record))return 0;
        xy=little_word(record);raw_depth=little_word(record+0x1a);
    }else if(!word(view,address,0,&xy)||!word(view,address,0x1a,&raw_depth))return 0;
    int64_t x=(int64_t)(int16_t)xy+view->origin_x;
    int64_t y=(int64_t)view->origin_y-(int16_t)(xy>>16);
    double depth=(double)((int64_t)(int16_t)(raw_depth>>16)+view->depth_bias);
    if(x<INT_MIN||x>INT_MAX||y<INT_MIN||y>INT_MAX||depth<=0||
       (double)depth<view->near_depth||(double)depth>view->far_depth)return 0;
    if(grouped_read&&view->depth_scale>0)depth*=view->depth_scale;
    if(clamp){if(x<0)x=0;else if(x>=view->width)x=view->width-1;
              if(y<0)y=0;else if(y>=view->height)y=view->height-1;}
    *out=(gp_render_vertex){.x=(float)x,.y=(float)y,.reciprocal_w=1.f/(float)depth,
                            .u=u*(1.f/255.f),.v=v*(1.f/255.f)};
    out->depth=(float)((double)view->far_depth/(view->far_depth-view->near_depth)*
                       (1.0-view->near_depth/(double)depth));
    if(out->depth<0)out->depth=0;else if(out->depth>1)out->depth=1;
    memcpy(out->rgba,colour,4);return 1;
}
/* One corner from a 32-byte projected vertex record, exactly as the GPU
 * decode converts it (grouped read: no clamp, depth scaled). Rewrite 3's
 * resident path and its oracle use it so positions come from the same code. */
int gp_engine_textured_corner(const gp_engine_view *view,const uint8_t record[32],uint16_t u,uint16_t v,
                              const uint8_t colour[4],gp_render_vertex *out){
    return checked_vertex(view,0,0,1,record,u,v,colour,out);
}
static int decode(const gp_engine_view *view,uint32_t entry,uint32_t face_address,
        int preserve_projected_xy,gp_engine_textured_variant *out,char *error,size_t error_size){
    if(!view||!view->read||!out||view->width<1||view->height<1||view->width>16384||
       view->height>16384||!isfinite(view->near_depth)||!isfinite(view->far_depth)||
       view->near_depth<=0||view->far_depth<=view->near_depth)
        return fail(error,error_size,"Invalid original textured polygon view");
    int indexed,fullbright;uint32_t opacity=255;
    switch(entry){
        case 0x499138:indexed=1;fullbright=0;break;
        case 0x499608:indexed=1;fullbright=0;
            if(!word(view,0x579608,0,&opacity)||opacity>255)return fail(error,error_size,"Invalid original opacity");
            break;
        case 0x49b5e4:indexed=0;fullbright=1;break;
        case 0x49b5f4:indexed=0;fullbright=1;
            if(!word(view,0x579608,0,&opacity)||opacity>255)return fail(error,error_size,"Invalid original opacity");
            break;
        default:return fail(error,error_size,"Unknown original textured polygon variant");
    }
    gp_engine_textured_variant result;
    if(!preserve_projected_xy)memset(&result,0,sizeof result);
    result.face.vertex_count=result.face.index_count=0;
    result.resource_handle=result.legacy_texture_binding=0;
    result.texture_record_address=result.texture_state_address=0;
    result.opacity=(uint8_t)opacity;result.fullbright=fullbright;
    /* The GPU path consumes these globals from the same native draw call.
     * Read the contiguous scene block once, while retaining scalar reads
     * when a partial mapping makes the combined span unavailable. */
    uint8_t scene[0x24];
    int scene_grouped=preserve_projected_xy&&bytes(view,0x53e000,0,scene,sizeof scene);
    uint32_t polygon,count;
    if(scene_grouped)polygon=little_word(scene);
    else if(!word(view,0x53e000,0,&polygon))return fail(error,error_size,"Missing original textured polygon");
    if(!polygon||!half(view,polygon,0,&count))
        return fail(error,error_size,"Missing original textured polygon");
    if(count<3){commit_result(out,&result,preserve_projected_xy);if(error&&error_size)error[0]=0;return 1;}
    if(count>GP_ENGINE_FACE_VERTICES)return fail(error,error_size,"Textured polygon exceeds native bounded capacity");
    uint32_t texture_index,texture_record,slot,texture_state,binding,handle;
    if(!face_address||!half(view,face_address,4,&texture_index)||
       texture_index>(UINT32_MAX-0x5429e0u-0x44u)/72u)
        return fail(error,error_size,"Invalid original textured face reference");
    texture_record=0x5429e0u+texture_index*72u;
    if(!word(view,texture_record,0x44,&slot)||slot>(UINT32_MAX-0x5694d0u-8u)/24u)
        return fail(error,error_size,"Invalid original texture slot");
    texture_state=0x5694d0u+slot*24u;
    if(!word(view,texture_state,8,&binding)||!word(view,texture_record,0,&handle))
        return fail(error,error_size,"Missing original texture binding/owner");
    result.texture_state_address=texture_state;
    result.texture_record_address=texture_record;
    result.legacy_texture_binding=binding;
    result.resource_handle=handle;
    uint8_t colour[4]={255,255,255,(uint8_t)opacity};
    if(!fullbright){
        const uint32_t globals[]={0x53e01c,0x53e00c,0x53e004};
        const unsigned offsets[]={0x1c,0x0c,0x04};
        for(unsigned c=0;c<3;c++){uint32_t value;
            if(scene_grouped)value=little_word(scene+offsets[c]);
            else if(!word(view,globals[c],0,&value))return fail(error,error_size,"Missing original RGB tint");
            colour[c]=(uint8_t)value; /* Original shifts/or retain low bytes only. */
        }
    }
    uint32_t vertex_base;
    if(scene_grouped)vertex_base=little_word(scene+0x20);
    else if(!word(view,0x53e020,0,&vertex_base))return fail(error,error_size,"Missing original projected vertex list");
    if(!vertex_base||vertex_base>UINT32_MAX-0x1du)
        return fail(error,error_size,"Missing original projected vertex list");
    uint8_t corner_indices[GP_ENGINE_FACE_VERTICES*2],corner_uv[GP_ENGINE_FACE_VERTICES*4];
    if(preserve_projected_xy&&
       (!bytes(view,polygon,2u+count*2u,corner_indices,count*2u)||
        !bytes(view,polygon,8u+count*4u,corner_uv,count*4u)))
        return fail(error,error_size,"Missing original textured corner arrays");
    // Most city primitives have three or four corners. Check a single
    // bounded span of nearby projected records; retry per corner if sparse.
    uint8_t vertex_block[8*32];
    uint32_t first_index=0;int packed=0;
    if(preserve_projected_xy && count<=8){
        uint32_t low=little_half(corner_indices),high=low;
        for(uint32_t i=1;i<count;++i){
            uint32_t ix=little_half(corner_indices+i*2);
            if(ix<low)low=ix;
            if(ix>high)high=ix;
        }
        if(high-low<8 && high<=(UINT32_MAX-vertex_base-0x1du)/32u){
            first_index=low;
            packed=bytes(view,vertex_base,low*32u,vertex_block,(high-low)*32u+30u);
        }
    }
    for(uint32_t i=0;i<count;i++){
        uint32_t index,u,v,at;
        if(preserve_projected_xy){
            index=little_half(corner_indices+i*2u);u=little_half(corner_uv+i*4u);v=little_half(corner_uv+i*4u+2u);
        }else if(!half(view,polygon,2u+count*2u+i*2u,&index)||
           !half(view,polygon,8u+count*4u+i*4u,&u)||
           !half(view,polygon,10u+count*4u+i*4u,&v))
            return fail(error,error_size,"Missing original textured corner");
        if(index>(UINT32_MAX-vertex_base-0x1du)/32u)
            return fail(error,error_size,"Projected vertex address exceeds memory");
        at=vertex_base+index*32u;
        if(!checked_vertex(view,at,indexed&&!preserve_projected_xy,preserve_projected_xy,packed?vertex_block+(index-first_index)*32:NULL,(uint16_t)u,(uint16_t)v,colour,
                           &result.face.vertices[i])){
            uint32_t raw=0;word(view,at,0x1a,&raw);
            if(error&&error_size)snprintf(error,error_size,"Invalid textured vertex/depth: entry=%08x vertex=%08x raw=%08x signed=%d bias=%d domain=%g..%g",entry,at,raw,(int)(int16_t)(raw>>16),view->depth_bias,view->near_depth,view->far_depth);
            return 0;
        }
    }
    result.face.vertex_count=count;result.face.index_count=(count-2u)*3u;
    for(uint32_t i=0;i<count-2u;i++){
        result.face.indices[3u*i]=0;result.face.indices[3u*i+1u]=i+1u;
        result.face.indices[3u*i+2u]=i+2u;
    }
    commit_result(out,&result,preserve_projected_xy);if(error&&error_size)error[0]=0;return 1;
}
int gp_engine_decode_textured_variant(const gp_engine_view *view,uint32_t entry,uint32_t face_address,
        gp_engine_textured_variant *out,char *error,size_t error_size){
    return decode(view,entry,face_address,0,out,error,error_size);
}
int gp_engine_decode_textured_variant_for_gpu(const gp_engine_view *view,uint32_t entry,uint32_t face_address,
        gp_engine_textured_variant *out,char *error,size_t error_size){
    /* The OEM indexed packet clamps each projected vertex to the viewport,
     * leaving its UV and reciprocal W at the original, offscreen position.
     * For direct GPU drawing, retain the engine's projected coordinates and
     * let homogeneous clipping interpolate UV/W at the actual screen edge. */
    return decode(view,entry,face_address,1,out,error,error_size);
}
/* The checked decoder's GPU path (decode with preserve_projected_xy) with the
 * words read at guest + VA, in the same order of computation and through the
 * same corner conversion. Each test that makes decode() fail declines here, as
 * does any address so close to the top of the 32-bit space that a read would
 * leave it (decode() would refuse those as well).
 *
 * Which reads are safe without the checked reader: the scene words, the opacity
 * word and the texture records (0x5429E0 + 72 x a 16-bit index) lie in the
 * program image. The polygon's count and corner indices and the vertex records
 * are what the lifted face loop 489158 has just read for this face, and the
 * corner UVs follow the indices in the same face record. The texture object's
 * +4 is beside the reference count at -6 that 489434 has just raised. Only the
 * slot read from a texture record is unbounded, so a state record past
 * 0x800000, outside the image, declines to the checked decoder. */
int gp_engine_decode_textured_variant_direct(const gp_engine_view *view,const uint8_t *guest,uint32_t entry,
        uint32_t face_address,gp_engine_textured_variant *out){
    if(!view||!out||view->width<1||view->height<1||view->width>16384||view->height>16384||
       !isfinite(view->near_depth)||!isfinite(view->far_depth)||view->near_depth<=0||view->far_depth<=view->near_depth)
        return 0;
    int fullbright;uint32_t opacity=255;
    switch(entry){
        case 0x499138:fullbright=0;break;
        case 0x499608:fullbright=0;opacity=little_word(guest+0x579608u);if(opacity>255)return 0;break;
        case 0x49b5e4:fullbright=1;break;
        case 0x49b5f4:fullbright=1;opacity=little_word(guest+0x579608u);if(opacity>255)return 0;break;
        default:return 0;
    }
    const uint8_t *scene=guest+0x53e000u;
    const uint32_t polygon=little_word(scene);
    if(!polygon||polygon>UINT32_MAX-0x1000u)return 0;
    const uint32_t count=little_half(guest+polygon);
    out->resource_handle=out->legacy_texture_binding=0;
    out->texture_record_address=out->texture_state_address=0;
    out->opacity=(uint8_t)opacity;out->fullbright=fullbright;
    out->face.vertex_count=out->face.index_count=0;
    if(count<3)return 1;
    if(count>GP_ENGINE_FACE_VERTICES||!face_address||face_address>UINT32_MAX-8u)return 0;
    const uint32_t texture_index=little_half(guest+face_address+4u);
    const uint32_t texture_record=0x5429e0u+texture_index*72u;
    const uint32_t slot=little_word(guest+texture_record+0x44u);
    if(slot>(UINT32_MAX-0x5694d0u-8u)/24u)return 0;
    const uint32_t texture_state=0x5694d0u+slot*24u;
    if(texture_state>0x800000u-12u)return 0;
    uint8_t colour[4]={255,255,255,(uint8_t)opacity};
    if(!fullbright)colour[0]=scene[0x1c],colour[1]=scene[0x0c],colour[2]=scene[0x04];
    const uint32_t vertex_base=little_word(scene+0x20);
    if(!vertex_base||vertex_base>UINT32_MAX-0x1du)return 0;
    const uint8_t *corner_indices=guest+polygon+2u+count*2u,*corner_uv=guest+polygon+8u+count*4u;
    for(uint32_t i=0;i<count;i++){
        const uint32_t index=little_half(corner_indices+i*2u);
        if(index>(UINT32_MAX-vertex_base-0x1du)/32u)return 0;
        if(!checked_vertex(view,0,0,1,guest+vertex_base+index*32u,little_half(corner_uv+i*4u),
                           little_half(corner_uv+i*4u+2u),colour,&out->face.vertices[i]))return 0;
    }
    out->texture_state_address=texture_state;out->texture_record_address=texture_record;
    out->legacy_texture_binding=little_word(guest+texture_state+8u);out->resource_handle=little_word(guest+texture_record);
    out->face.vertex_count=count;out->face.index_count=(count-2u)*3u;
    for(uint32_t i=0;i<count-2u;i++){
        out->face.indices[3u*i]=0;out->face.indices[3u*i+1u]=i+1u;out->face.indices[3u*i+2u]=i+2u;
    }
    return 1;
}
