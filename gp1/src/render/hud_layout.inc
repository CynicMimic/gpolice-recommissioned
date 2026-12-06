/* Capture only audited original HUD owners, then place each complete group.
 * Storage is reused, bounded, and contains copies rather than game pointers. */
typedef struct {
    GLenum primitive;gp_render_material material;uint32_t texture;
    size_t vertex,index,vertices,indices;float visibility;uint8_t fog[3];int phosphor,number;
} hud_layout_packet;
static struct {
    gp_hud_layout_group group;int replaying,number;
    size_t packets,vertices,indices;
    hud_layout_packet packet[4096];
    gp_render_vertex vertex[65536];uint32_t index[131072];
    float radar_x,radar_y;int radar_valid;
} hud_layout;
static int draw_packet(GLenum,const gp_render_material *,uint32_t,const gp_render_vertex *,size_t,const uint32_t *,size_t,float,const uint8_t[3]);
static void hud_layout_finish(int apply);
void gp_render_hud_layout_begin(gp_hud_layout_group group){
    if(!hud_enabled||r.frame_phase!=GP_RENDER_GAME)return;
    if(hud_layout.group)hud_layout_finish(0);
    if(group==GP_HUD_RADAR)hud_layout.radar_valid=0;
    hud_layout.group=group;hud_layout.packets=hud_layout.vertices=hud_layout.indices=0;
    hud_layout.number=0;
}
void gp_render_hud_number_scope(int enabled){hud_layout.number=enabled&&hud_layout.group==GP_HUD_SHIELD;}
static int hud_layout_capture(GLenum primitive,const gp_render_material *material,uint32_t texture,
        const gp_render_vertex *v,size_t nv,const uint32_t *ix,size_t ni,float visibility,const uint8_t fog[3]){
    if(hud_layout.packets==4096 || nv>65536-hud_layout.vertices || ni>131072-hud_layout.indices){
        /* An unusually large owner keeps every original draw, in order. */
        hud_layout_finish(0);
        return draw_packet(primitive,material,texture,v,nv,ix,ni,visibility,fog);
    }
    hud_layout_packet *p=&hud_layout.packet[hud_layout.packets++];
    *p=(hud_layout_packet){.primitive=primitive,.material=*material,.texture=texture,
        .vertex=hud_layout.vertices,.index=hud_layout.indices,.vertices=nv,.indices=ni,
        .visibility=visibility,.phosphor=hud_scope,.number=hud_layout.number};memcpy(p->fog,fog,3);
    memcpy(hud_layout.vertex+hud_layout.vertices,v,nv*sizeof *v);
    memcpy(hud_layout.index+hud_layout.indices,ix,ni*sizeof *ix);
    hud_layout.vertices+=nv;hud_layout.indices+=ni;return 1;
}
typedef struct {float x0,y0,x1,y1;int valid;} hud_bounds;
static void hud_bounds_add(hud_bounds *b,const gp_render_vertex *v,size_t n){
    for(size_t i=0;i<n;i++){
        if(!b->valid){*b=(hud_bounds){v[i].x,v[i].y,v[i].x,v[i].y,1};continue;}
        b->x0=fminf(b->x0,v[i].x);b->x1=fmaxf(b->x1,v[i].x);
        b->y0=fminf(b->y0,v[i].y);b->y1=fmaxf(b->y1,v[i].y);
    }
}
static int hud_layout_atlas(const hud_layout_packet *p){return p->texture&&r.textures[p->texture&65535].hud_atlas;}
static void hud_layout_finish(int apply){
    if(!hud_layout.group)return;
    hud_bounds all={0},ring={0},digits={0},warning={0};
    for(size_t i=0;i<hud_layout.packets;i++){
        hud_layout_packet *p=&hud_layout.packet[i];
        hud_bounds_add(&all,hud_layout.vertex+p->vertex,p->vertices);
        if(p->number){
            const gp_render_vertex *v=hud_layout.vertex+p->vertex;gp_render_vertex core[4];
            image *im=p->texture?&r.textures[p->texture&65535]:NULL;
            const gp_hud_glyph *g=im&&p->vertices==4?gp_hud_find_glyph(v,im->hud_w,im->hud_h,im->hud_glyphs,im->hud_glyph_count):NULL;
            if(g){
                if(gp_hud_glyph_quad(core,v,im->hud_w,im->hud_h,im->width,im->height,g,1))
                    hud_bounds_add(&digits,core,4);
            }else hud_bounds_add(&digits,v,p->vertices);
        }
        else if(!hud_layout_atlas(p))hud_bounds_add(&ring,hud_layout.vertex+p->vertex,p->vertices);
        else hud_bounds_add(&warning,hud_layout.vertex+p->vertex,p->vertices);
    }
    float scale=1,dx=0,dy=0,ds=1,ddx=0,ddy=0;
    float margin=r.info.logical_height*.04f;
    if(apply&&all.valid){
        float cx=(all.x0+all.x1)*.5f,cy=(all.y0+all.y1)*.5f;
        switch(hud_layout.group){
        case GP_HUD_RADAR:
            hud_layout.radar_x=cx;hud_layout.radar_y=cy;hud_layout.radar_valid=1;
            scale=.8f;dx=cx*(1-scale);dy=cy*(1-scale);break;
        case GP_HUD_HEADING:
            if(hud_layout.radar_valid){dx=(hud_layout.radar_x-cx)*.2f;dy=(hud_layout.radar_y-cy)*.2f;}break;
        case GP_HUD_SHIELD:
            if(ring.valid){
                dx=r.info.logical_width-margin-ring.x1;dy=margin-ring.y0;
                if(digits.valid){
                    ds=.85f;ddx=(ring.x0+ring.x1)*.5f-ds*(digits.x0+digits.x1)*.5f;
                    ddy=(ring.y0+ring.y1)*.5f-ds*(digits.y0+digits.y1)*.5f;
                }
            }break;
        case GP_HUD_ALTITUDE:dx=margin-all.x0;dy=r.info.logical_height-margin-all.y1;break;
        case GP_HUD_WEAPONS:dx=r.info.logical_width-margin-all.x1;dy=r.info.logical_height-margin-all.y1;break;
        }
    }
    if(getenv("GP_HUD_LAYOUT_TRACE")&&all.valid)
        fprintf(stderr,"[hud-layout] group=%d bounds=%.1f,%.1f,%.1f,%.1f scale=%.2f shift=%.1f,%.1f digits=%.2f,%.1f,%.1f packets=%zu\n",hud_layout.group,all.x0,all.y0,all.x1,all.y1,scale,dx,dy,ds,ddx,ddy,hud_layout.packets);
    float pair_dx=0,pair_dy=0;
    int saved_scope=hud_scope;hud_layout.replaying=1;
    for(size_t i=0;i<hud_layout.packets;i++){
        hud_layout_packet *p=&hud_layout.packet[i];gp_render_vertex *v=hud_layout.vertex+p->vertex;
        int digit=apply&&hud_layout.group==GP_HUD_SHIELD&&p->number;
        float tx=dx,ty=dy;
        if(apply&&hud_layout.group==GP_HUD_SHIELD&&!p->number&&hud_layout_atlas(p)&&warning.valid){
            /* CRITICAL is wider than the ring. Keep its original size below
             * the ring, but prevent the corner placement clipping the text. */
            tx=fmaxf(margin-warning.x0,fminf(dx,r.info.logical_width-margin-warning.x1));
        }
        if(apply&&hud_layout.group==GP_HUD_HEADING&&hud_layout.radar_valid&&hud_layout.packets==4){
            /* OEM 45321C emits two line pairs: red and green markers on
             * opposite sides. Move each intact pair, not their shared centre.
             * Read unmodified positions before either member is rewritten. */
            if(!(i&1)){
                hud_bounds pair={0};
                for(size_t k=i;k<i+2;k++){hud_layout_packet *m=&hud_layout.packet[k];hud_bounds_add(&pair,hud_layout.vertex+m->vertex,m->vertices);}
                pair_dx=(hud_layout.radar_x-(pair.x0+pair.x1)*.5f)*.2f;
                pair_dy=(hud_layout.radar_y-(pair.y0+pair.y1)*.5f)*.2f;
            }
            tx=pair_dx;ty=pair_dy;
        }
        for(size_t j=0;j<p->vertices;j++){
            v[j].x=digit?v[j].x*ds+ddx+tx:v[j].x*scale+tx;
            v[j].y=digit?v[j].y*ds+ddy+ty:v[j].y*scale+ty;
        }
        hud_scope=p->phosphor;
        if(!draw_packet(p->primitive,&p->material,p->texture,v,p->vertices,hud_layout.index+p->index,p->indices,p->visibility,p->fog)){
            fprintf(stderr,"[hud-layout] %s\n",gp_render_error());abort();
        }
    }
    hud_scope=saved_scope;hud_layout.replaying=0;hud_layout.group=0;hud_layout.number=0;
    hud_layout.packets=hud_layout.vertices=hud_layout.indices=0;
}
void gp_render_hud_layout_end(void){hud_layout_finish(1);}
