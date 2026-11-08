#include "native_render.h"
#include "shadows/vehicle_shadows.h"
#include "engine_live_material.h"
#include "native_polygon_fixture.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum {W=320,H=240};
static gp_native_shadow_camera camera={.position={0,1000,0},
    .matrix={16384,0,0,0,0,-16384,0,16384,0},.focal_x=400,.focal_y=300,
    .view={.width=W,.height=H,.origin_x=W/2,.origin_y=H/2,.near_depth=1,.far_depth=32767}};
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};
static const double vertices[3][3]={{-300,0,-250},{300,0,-250},{0,0,300}};
static const uint16_t tri[1][3]={{0,1,2}};
static const gp_vehicle_source source={.name="test",.vertices=vertices,.triangles=tri,.nv=3,.nt=1};
static const uint32_t quad[6]={0,1,2,0,2,3};
static unsigned char image[W*H*3];
static gp_render_vertex project(double x,double y,double z){
    double q[3]={0},world[3]={x,y,z};
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)q[i]+=(world[j]-camera.position[j])*camera.matrix[j*3+i]/16384.;
    double depth=32767./32766.*(1.-16./q[2]);
    return (gp_render_vertex){(float)(W/2+camera.focal_x*q[0]/q[2]/2),
        (float)(H/2-camera.focal_y*q[1]/q[2]/2),(float)depth,(float)(16/q[2]),0,0,{120,120,120,255}};
}
static void plane(gp_vehicle_shadows *s,double x0,double x1,double z0,double z1,
    double y0,double y1,uint32_t owner,int draw){
    gp_render_vertex v[4]={project(x0,y0,z0),project(x1,y1,z0),project(x1,y1,z1),project(x0,y0,z1)};
    gp_vehicle_shadows_receiver_owner(s,owner);gp_vehicle_shadows_surface(s,v,4,quad,6);
    if(draw){const gp_render_material m={.blend=GP_BLEND_OFF,.depth_test=1,.depth_write=1};
        const uint8_t fog[3]={0};assert(gp_render_draw_material(&m,0,v,4,quad,6,1,fog));}
}
static gp_vehicle_shadows *begin(void){
    const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    gp_vehicle_shadows *s=gp_vehicle_shadows_create();assert(s);
    assert(gp_vehicle_shadows_stencil(s,gp_render_shadow_stencil));
    gp_vehicle_shadows_begin(s);gp_vehicle_shadows_camera(s,&camera);return s;
}
static void finish(gp_vehicle_shadows *s,const gp_vehicle_source *src,unsigned opacity){
    int32_t origin[3]={0,400,0};
    assert(gp_vehicle_shadows_add(s,1,src,origin,identity,256));
    gp_vehicle_shadows_owner(s,1,42);gp_vehicle_shadows_player(s,1);
    assert(gp_vehicle_shadows_submit(s,opacity,1));gp_vehicle_shadows_destroy(s);
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
}
static unsigned pixel(int x,int y){return image[((H-1-y)*W+x)*3];}
static int polygon_write(void *context,uint32_t address,const void *data,size_t size){
    (void)context;if(address>0x640000||size>0x640000-address)return 0;
    memcpy(memory+address,data,size);return 1;
}
static void untextured_facade(void){
    fixture();active=1;view.width=W;view.height=H;view.far_depth=32767;view.depth_scale=1.f/16.f;
    word(0x588afc,W);word(0x588b00,H);word(0x579604,0);
    point(0,80,-40,100);point(1,240,-40,100);point(2,160,-200,100);
    const gp_oem_memory io={.read=read_memory,.write=polygon_write};
    static const uint32_t entries[]={0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4};
    for(unsigned i=0;i<6;i++){
        gp_vehicle_shadows *s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
        gp_engine_material_owner owner={.initialized=1};
        owner.state=(gp_engine_material_state){.known=(1u<<20)-1u,.shade_mode=1,
            .alpha_state_id=27,.src_blend=5,.dst_blend=6,.z_test=0,.z_write=1};
        gp_native_material_bind(&owner,&io);gp_native_material_depth_layer(1);
        assert(gp_native_polygon_variant_entry(entries[i],0x600500));
        gp_native_material_bind(NULL,NULL);gp_native_material_depth_layer(0);
        finish(s,&source,250);
        /* The foreground face has red=252 from the RGB6 palette. A stencil
         * shadow on the road behind must not darken it through a depth hole. */
        assert(pixel(160,120)==252);
    }
    active=0;free(memory);memory=NULL;
    puts("All six real untextured polygon adapters occlude stencil shadows behind the facade");
}
static void effect_packets(uint32_t texture){
    gp_render_vertex v[4]={{0,0,.5,1,0,0,{160,40,10,128}},{W,0,.5,1,1,0,{160,40,10,128}},
        {W,H,.5,1,1,1,{160,40,10,128}},{0,H,.5,1,0,1,{160,40,10,128}}};
    const uint8_t fog[3]={0};
    gp_render_material m={.blend=GP_BLEND_ALPHA,.depth_test=1};
    assert(gp_render_draw_material(&m,texture,v,4,quad,6,1,fog));
    /* The second effect must remain after the first, even across stream
     * capacity flushes. Submitted stack data must not be retained by pointer. */
    m.blend=GP_BLEND_ALPHA_ONE;
    for(unsigned i=0;i<4;i++){v[i].rgba[0]=10;v[i].rgba[1]=60;v[i].rgba[2]=90;v[i].rgba[3]=128;}
    assert(gp_render_draw_material(&m,texture,v,4,quad,6,1,fog));
    memset(v,0,sizeof v);
}
static void effect_scene(unsigned order,uint32_t texture){
    gp_vehicle_shadows *s=begin();
    if(order==1)assert(gp_render_world_effects_begin());
    plane(s,-2000,2000,-2000,2000,0,0,0,1);
    if(order!=2)effect_packets(texture);
    if(order==1){
        const uint8_t white[4]={255,255,255,255};
        assert(!gp_render_texture_update_rgba(texture,1,1,white,sizeof white));
        assert(!gp_render_texture_release(texture));
        /* Exercise arena growth and replay across the 2048-command stream
         * limit without changing pixels. Each original array is transient. */
        gp_render_vertex transparent[3]={{0,0,.5,1,0,0,{0,0,0,0}},
            {10,0,.5,1,0,0,{0,0,0,0}},{0,10,.5,1,0,0,{0,0,0,0}}};
        const uint32_t indices[3]={0,1,2};const uint8_t fog[3]={0};
        const gp_render_material blend={.blend=GP_BLEND_ALPHA,.depth_test=1};
        for(unsigned i=0;i<2100;i++)assert(gp_render_draw_material(&blend,texture,transparent,3,indices,3,1,fog));
    }
    /* A late opaque packet remains in front of a behind-surface effect. */
    gp_render_vertex block[4]={{0,0,.2,1,0,0,{25,35,45,255}},{80,0,.2,1,0,0,{25,35,45,255}},
        {80,H,.2,1,0,0,{25,35,45,255}},{0,H,.2,1,0,0,{25,35,45,255}}};
    gp_render_material opaque={.blend=GP_BLEND_OFF,.depth_test=1,.depth_write=1};const uint8_t fog[3]={0};
    assert(gp_render_draw_material(&opaque,0,block,4,quad,6,1,fog));
    const int32_t caster[3]={0,400,0};assert(gp_vehicle_shadows_add(s,1,&source,caster,identity,256));
    assert(gp_vehicle_shadows_submit(s,179,0));gp_vehicle_shadows_destroy(s);
    if(order==2)effect_packets(texture);
    assert(gp_render_world_effects_end());assert(gp_render_world_effects_end());
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
    assert(pixel(40,120)==25);
}
static void effect_order(void){
    const uint8_t white[4]={255,255,255,255};
    uint32_t texture=gp_render_texture_rgba(1,1,white,sizeof white,1);assert(texture);
    effect_scene(2,texture);unsigned char expected[sizeof image];memcpy(expected,image,sizeof image);
    effect_scene(0,texture);assert(memcmp(expected,image,sizeof image));
    effect_scene(1,texture);assert(!memcmp(expected,image,sizeof image));
    assert(gp_render_texture_release(texture));
    puts("World effects match explicit post-shadow order; legacy order differs; opaque occlusion preserved");
}
/* An independent discrete Gaussian oracle on an integer-aligned rectangle.
 * This checks every pixel for arbitrary radii, including widths larger than
 * the drawable, instead of assuming a dark interior exists for wide filters. */
static double rectangle_axis(int p,int lo,int hi,unsigned radius){
    if(!radius)return p>=lo&&p<hi;
    double sum=0,covered=0,sigma=radius/3.;
    for(int i=-(int)radius;i<=(int)radius;i++){
        double w=exp(-.5*i*i/(sigma*sigma));sum+=w;
        if(p+i>=lo&&p+i<hi)covered+=w;
    }
    return covered/sum;
}
static void adjustable_width(unsigned radius){
    static const double box_vertices[4][3]={{-400,0,-400},{400,0,-400},{400,0,400},{-400,0,400}};
    static const uint16_t box_triangles[2][3]={{0,1,2},{0,2,3}};
    gp_vehicle_source box=source;box.vertices=box_vertices;box.triangles=box_triangles;box.nv=4;box.nt=2;
    gp_vehicle_shadows *s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);finish(s,&box,179);
    double xs[W],ys[H];for(int x=0;x<W;x++)xs[x]=rectangle_axis(x,80,240,radius);
    for(int y=0;y<H;y++)ys[y]=rectangle_axis(y,60,180,radius);
    unsigned max_error=0;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        double coverage=x>=80&&x<240&&y>=60&&y<180?xs[x]*ys[y]:0;
        unsigned expected=(unsigned)lround(120*(1-179/255.*coverage));
        unsigned actual=pixel(x,y),error=(unsigned)abs((int)actual-(int)expected);
        if(error>max_error)max_error=error;
        if(!coverage)assert(actual==120);else assert(error<=1);
    }
    printf("radius=%u gaussian oracle max error=%u/255 centre=%u\n",radius,max_error,pixel(160,120));fflush(stdout);
    const char *output=getenv("GP_SHADOW_FIXTURE_IMAGE");if(output){
        FILE *f=fopen(output,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",W,H);
        for(int y=H-1;y>=0;y--)assert(fwrite(image+y*W*3,1,W*3,f)==W*3);fclose(f);
    }
    unsigned char reference[sizeof image];memcpy(reference,image,sizeof image);
    /* Overlapping source faces form one mask; they cannot increase opacity. */
    static const uint16_t repeated[4][3]={{0,1,2},{0,2,3},{2,1,0},{3,2,0}};
    box.triangles=repeated;box.nt=4;
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);finish(s,&box,179);
    assert(!memcmp(reference,image,sizeof image));box.triangles=box_triangles;box.nt=2;
    /* A nearer surface owned by the caster cannot receive leaked soft pixels. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-1000,0,-1000,1000,200,200,42,1);finish(s,&box,179);
    for(int y=0;y<H;y++)for(int x=0;x<160;x++)assert(pixel(x,y)==120);
    /* Force the volume/mask-copy path using a lower unpainted receiver. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-2000,2000,-2000,2000,-100,-100,99,0);finish(s,&box,179);
    assert(!memcmp(reference,image,sizeof image));
    /* Overwrite storage with a different small scissor, then reproduce the
     * rectangle. No previous caster's mask or intermediate may enter it. */
    s=begin();plane(s,-900,-700,-100,100,0,0,0,1);
    const int32_t moved[3]={-800,400,0};assert(gp_vehicle_shadows_add(s,1,&box,moved,identity,256));
    assert(gp_vehicle_shadows_submit(s,179,0));gp_vehicle_shadows_destroy(s);
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);finish(s,&box,179);
    assert(!memcmp(reference,image,sizeof image));
    /* The extra horizontal pass must not leak state into the cockpit/HUD. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    const int32_t origin[3]={0,400,0};assert(gp_vehicle_shadows_add(s,1,&box,origin,identity,256));
    assert(gp_vehicle_shadows_submit(s,179,0));gp_vehicle_shadows_destroy(s);
    gp_render_vertex cover[4]={{0,0,.5,1,0,0,{70,80,90,255}},{W,0,.5,1,0,0,{70,80,90,255}},
        {W,H,.5,1,0,0,{70,80,90,255}},{0,H,.5,1,0,0,{70,80,90,255}}};
    const gp_render_material ui={.blend=GP_BLEND_OFF};const uint8_t fog[3]={0};
    assert(gp_render_draw_material(&ui,0,cover,4,quad,6,1,fog));
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
    for(size_t i=0;i<sizeof image;i+=3)assert(image[i]==70&&image[i+1]==80&&image[i+2]==90);
}
static void fragment_selection(void){
    static const double v[8][3]={{-300,0,-250},{-100,0,-250},{-100,0,250},{-300,0,250},
        {100,0,-250},{300,0,-250},{300,0,250},{100,0,250}};
    static const uint16_t full_tri[4][3]={{0,1,2},{0,2,3},{4,5,6},{4,6,7}};
    static const uint16_t face_tri[2][3]={{0,1,2},{0,2,3}};
    static const gp_vehicle_source faces[2]={
        {.vertices=v,.triangles=face_tri,.nv=4,.nt=2,.shape_scale=256},
        {.vertices=v+4,.triangles=face_tri,.nv=4,.nt=2,.shape_scale=256}};
    static const gp_vehicle_source hull={.vertices=v,.triangles=full_tri,.nv=8,.nt=4,
        .faces=faces,.nf=2,.shape_scale=256};
    const uint32_t selections[]={UINT32_MAX,0,1,0,UINT32_MAX};
    for(unsigned i=0;i<sizeof selections/sizeof *selections;i++){
        gp_vehicle_shadows *s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
        finish(s,gp_vehicle_source_select(&hull,selections[i]),179);
        unsigned left=pixel(120,120),right=pixel(200,120);
        assert(selections[i]==1?left==120:(left>=35&&left<=37));
        assert(selections[i]==0?right==120:(right>=35&&right<=37));
        assert(pixel(160,120)==120);
    }
    static const double low[4][3]={{-300,-300,-250},{300,-300,-250},
        {300,-300,250},{-300,-300,250}};
    gp_vehicle_source below_roof=faces[0];below_roof.vertices=low;
    gp_vehicle_shadows *s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-2000,2000,-2000,2000,200,200,99,1);
    finish(s,&below_roof,179); /* Fragment is at y=100, adjusted origin at 400. */
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)assert(pixel(x,y)==120);
    puts("Debris full/left/right/left/full GPU coverage and buffer reuse passed");
}
int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)atoi(argv[1]):0;
    unsigned radius=argc>2?(unsigned)atoi(argv[2]):6;
    const char *setting=getenv("GP_SHADOW_FEATHER");int feather=!setting||strcmp(setting,"0");
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    const gp_render_options options={.msaa=samples,.filter=GP_RENDER_NEAREST,.anisotropy=1,.shadow_softness=radius};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("GPU stencil fixture",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window)&&gp_render_shadow_stencil_available());
    gp_render_info info;gp_render_get_info(&info);printf("GPU: %s, samples=%u\n",info.renderer,samples);
    if(argc>2){
        adjustable_width(feather?radius:0);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();puts("GPU adjustable width regressions passed");return 0;
    }
    fragment_selection();
    gp_vehicle_shadows *s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);finish(s,&source,250);
    printf("basic center=%u outside=%u\n",pixel(160,120),pixel(30,120));fflush(stdout);
    assert(pixel(160,120)<=4&&pixel(30,120)==120);
    unsigned dark=0;for(size_t i=0;i<sizeof image;i+=3)if(image[i]<=4)dark++;
    assert(dark>3500&&dark<6000);
    /* Mixed source winding and more than two complete stencil-counter cycles. */
    static uint16_t repeated[600][3];for(unsigned i=0;i<600;i++){
        repeated[i][0]=0;repeated[i][1]=(i&1)?2:1;repeated[i][2]=(i&1)?1:2;
    }
    gp_vehicle_source many=source;many.triangles=(const uint16_t (*)[3])repeated;many.nt=600;
    unsigned char reference[sizeof image];memcpy(reference,image,sizeof image);
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-2000,2000,-2000,2000,-100,-100,99,0);finish(s,&many,250);
    assert(!memcmp(reference,image,sizeof image));
    /* A higher collected receiver blocks a lower visible floor even when
     * its own colour is not in the camera depth buffer (overhang underside). */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-1000,0,-1000,1000,200,200,99,0);finish(s,&source,250);
    assert(pixel(145,120)==120&&pixel(175,120)<=4);
    /* The caster's body/parts cannot receive or block its own shadow. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-1000,0,-1000,1000,200,200,42,1);finish(s,&source,250);
    assert(pixel(145,120)==120&&pixel(175,120)<=4);
    /* Small other vehicle receives; duplicate faces do not multiply opacity. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-50,50,-50,50,200,200,99,1);plane(s,-50,50,-50,50,200,200,99,0);
    finish(s,&source,128);assert(pixel(160,120)>=58&&pixel(160,120)<=61);
    /* Eye inside the downward volume: depth-fail counting and clamped caps. */
    camera.position[1]=200;s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-2000,2000,-2000,2000,-100,-100,99,0);finish(s,&source,250);
    assert(pixel(160,120)<=4);
    camera.position[1]=1000;
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-100,100,-100,100,100,300,99,1);finish(s,&source,250);assert(pixel(160,120)<=4);
    /* Viewing the receiver from below must not put its own cap inside the
     * blocker. A lower, unpainted plane forces the volume path. */
    camera.position[1]=-1000;
    const int16_t up[9]={16384,0,0,0,0,16384,0,-16384,0};memcpy(camera.matrix,up,sizeof up);
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-2000,2000,-2000,2000,-200,-200,99,0);finish(s,&source,250);
    assert(pixel(160,120)<=4);
    const int16_t downward[9]={16384,0,0,0,0,-16384,0,16384,0};memcpy(camera.matrix,downward,sizeof downward);
    /* Far depth quantization and large world coordinates must not make a
     * receiver's own blocker erase its shadow. */
    for(unsigned d=2000;d<=32000;d*=2){
        camera.position[1]=d;
        s=begin();plane(s,-20000,20000,-20000,20000,0,0,0,1);finish(s,&source,250);
        printf("far distance=%u center=%u\n",d,pixel(160,120));fflush(stdout);
        assert(pixel(160,120)<120);
    }
    camera.position[1]=1000;
    /* A large projected receiver on an oblique camera is sensitive to depth
     * precision. Check its interior rather than just the centre sample. */
    camera.position[1]=8000;camera.position[2]=-8000;
    const int16_t oblique[9]={16384,0,0,0,11585,-11585,0,11585,11585};
    memcpy(camera.matrix,oblique,sizeof oblique);
    gp_vehicle_source wide=source;static const double wide_vertices[3][3]={{-3000,0,-2500},{3000,0,-2500},{0,0,3000}};
    wide.vertices=wide_vertices;
    s=begin();plane(s,-5000,5000,-5000,5000,-100,100,99,1);finish(s,&wide,250);
    unsigned holes=0,checked=0;
    for(int y=115;y<125;y++)for(int x=150;x<170;x++){
        /* All these rays fall well inside both the caster and sloped plane. */
        checked++;if(pixel(x,y)>4)holes++;
    }
    printf("oblique interior holes=%u/%u\n",holes,checked);fflush(stdout);assert(!holes);
    camera.position[1]=1000;camera.position[2]=0;
    const int16_t down[9]={16384,0,0,0,0,-16384,0,16384,0};memcpy(camera.matrix,down,sizeof down);
    /* Distant tiled slopes previously lost coverage when blocker caps were
     * reconstructed instead of replaying exact original receiver depth. */
    camera.position[1]=100000;
    static const double huge_vertices[3][3]={{-30000,0,-25000},{30000,0,-25000},{0,0,30000}};
    gp_vehicle_source huge=source;huge.vertices=huge_vertices;
    s=begin();
    for(int z=-40000;z<40000;z+=8000)for(int x=-40000;x<40000;x+=8000)
        plane(s,x,x+8000,z,z+8000,x*.002,(x+8000)*.002,0,1);
    finish(s,&huge,250);holes=0;
    for(int y=115;y<125;y++)for(int x=150;x<170;x++)if(pixel(x,y)>4)holes++;
    printf("distant tiled slope interior holes=%u/200\n",holes);fflush(stdout);assert(!holes);
    camera.position[1]=1000;
    /* The feather is confined to six physical pixels at the union boundary.
     * Triangulation seams stay as dark as the rest of the interior. */
    static const double box_vertices[4][3]={{-300,0,-250},{300,0,-250},{300,0,250},{-300,0,250}};
    static const uint16_t box_triangles[2][3]={{0,1,2},{0,2,3}};
    gp_vehicle_source box=source;box.vertices=box_vertices;box.triangles=box_triangles;box.nv=4;box.nt=2;
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);finish(s,&box,179);
    printf("feather=%d opacity=179 center=%u edge rows 154..160:",feather,pixel(160,120));
    for(int y=154;y<=160;y++)printf(" %u",pixel(160,y));puts("");fflush(stdout);
    assert(pixel(160,120)>=35&&pixel(160,120)<=37&&pixel(160,160)==120);
    assert(pixel(160,150)>=35&&pixel(160,150)<=37);
    if(feather)assert(pixel(160,156)>37&&pixel(160,156)<100);
    else assert(pixel(160,156)>=35&&pixel(160,156)<=37);
    for(int y=90;y<=150;y++)for(int x=107;x<=212;x++)assert(pixel(x,y)>=35&&pixel(x,y)<=37);
    const char *output=getenv("GP_SHADOW_FIXTURE_IMAGE");if(output){
        FILE *f=fopen(output,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",W,H);
        for(int y=H-1;y>=0;y--)assert(fwrite(image+y*W*3,1,W*3,f)==W*3);fclose(f);
    }
    /* Feathering must not spill across the caster body, a nearer uncollected
     * object or a neighbouring surface outside the source footprint. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    plane(s,-1000,0,-1000,1000,200,200,42,1);finish(s,&box,179);
    assert(pixel(159,120)==120&&pixel(164,120)>=35&&pixel(164,120)<=37);
    assert(pixel(222,120)==120);
    /* Reused storage and per-caster scissors must not import another caster's
     * mask. The receiver sets are disjoint but both shadows share one frame. */
    s=begin();plane(s,-1000,-50,-1000,1000,0,0,0,1);plane(s,50,1000,-1000,1000,0,0,0,1);
    const int32_t left[3]={-450,400,0},right[3]={450,400,0};
    assert(gp_vehicle_shadows_add(s,1,&box,left,identity,256));
    assert(gp_vehicle_shadows_add(s,2,&box,right,identity,256));
    assert(gp_vehicle_shadows_submit(s,179,0));gp_vehicle_shadows_destroy(s);
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
    assert(pixel(70,120)>=35&&pixel(70,120)<=37&&pixel(250,120)>=35&&pixel(250,120)<=37);
    assert(pixel(140,120)==120&&pixel(180,120)==120);
    /* Post-shadow UI must not inherit stencil, scissor or depth restrictions. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
    const int32_t caster[3]={0,400,0};assert(gp_vehicle_shadows_add(s,1,&source,caster,identity,256));
    assert(gp_vehicle_shadows_submit(s,250,0));gp_vehicle_shadows_destroy(s);
    gp_render_vertex cover[4]={{0,0,.5,1,0,0,{70,80,90,255}},{W,0,.5,1,0,0,{70,80,90,255}},
        {W,H,.5,1,0,0,{70,80,90,255}},{0,H,.5,1,0,0,{70,80,90,255}}};
    const gp_render_material ui={.blend=GP_BLEND_OFF};const uint8_t fog[3]={0};
    assert(gp_render_draw_material(&ui,0,cover,4,quad,6,1,fog));
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
    for(size_t i=0;i<sizeof image;i+=3)assert(image[i]==70&&image[i+1]==80&&image[i+2]==90);
    /* Distance fading reaches the actual GPU composite in hard and soft
     * modes, without changing silhouette coverage or receiver geometry. */
    const int heights[]={320,260,200,190};
    const unsigned expected[]={36,78,120,120};
    for(unsigned i=0;i<4;i++){
        s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);
        gp_vehicle_shadows_distance(s,1600,50);
        int32_t moving[3]={0,heights[i],0};
        assert(gp_vehicle_shadows_add(s,1,&source,moving,identity,256)==(i<2));
        assert(gp_vehicle_shadows_submit(s,179,0));gp_vehicle_shadows_destroy(s);
        assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
        assert(abs((int)pixel(160,120)-(int)expected[i])<=1);
    }
    /* The vanilla projection fade converts its scoped opaque black packet
     * into alpha coverage, and the following packet regains its own state. */
    s=begin();plane(s,-2000,2000,-2000,2000,0,0,0,1);gp_vehicle_shadows_destroy(s);
    for(unsigned i=0;i<4;i++)memset(cover[i].rgba,0,3);
    gp_render_draw_opacity(.5f);assert(gp_render_draw_material(&ui,0,cover,4,quad,6,1,fog));
    gp_render_draw_opacity(1);
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));assert(abs((int)pixel(160,120)-60)<=1);
    s=begin();gp_vehicle_shadows_destroy(s);
    for(unsigned i=0;i<4;i++)memset(cover[i].rgba,90,3);
    assert(gp_render_draw_material(&ui,0,cover,4,quad,6,1,fog));
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));assert(pixel(160,120)==90);
    puts("GPU shadow distance fade and scoped vanilla opacity passed");
    effect_order();
    untextured_facade();
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();puts("GPU stencil regressions passed");return 0;
}
