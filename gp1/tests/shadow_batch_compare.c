/* Stage 3 shadow batching comparison fixture.
 *
 * Renders vehicle shadow scenes through the public vehicle-shadow and renderer
 * interfaces only, so the same file builds against stage 2 and stage 3. For
 * each scene it writes, under OUTPUT:
 *   NAME.rgb    final RGB frame after post-shadow world and UI probe draws;
 *   NAME.ds     the scene depth/stencil buffer (GL_UNSIGNED_INT_24_8) read
 *               immediately after the shadow submission;
 *   NAME.state  OpenGL state left by the shadow submission.
 * Compare two OUTPUT directories byte for byte (scripts/compare_shadow_batches.py).
 *
 * usage: shadow-batch-compare OUTPUT SAMPLES RADIUS [gl31]
 *   SAMPLES 0, 2 or 4; RADIUS 0 (hard edge) to 512; gl31 requests an OpenGL
 *   3.1 context, where the game uses the CPU shadow projector. */
#include "native_render.h"
#include "shadows/vehicle_shadows.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum {W=400,H=300};
static gp_native_shadow_camera camera;
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};
static const uint32_t quad[6]={0,1,2,0,2,3};
static unsigned char image[W*H*3];
static uint32_t depth_stencil[W*H];
static const char *output;
static int gpu;
/* Sources. Each has distinct vertex storage, so the stencil mesh cache keeps
 * one buffer per shape as it does for game models. */
static const double box_v[4][3]={{-150,0,-120},{150,0,-120},{150,0,120},{-150,0,120}};
static const uint16_t box_t[2][3]={{0,1,2},{0,2,3}};
static const gp_vehicle_source box={.name="box",.vertices=box_v,.triangles=box_t,.nv=4,.nt=2};
static const double tri_v[3][3]={{-160,0,-140},{160,0,-140},{0,0,170}};
static const uint16_t tri_t[1][3]={{0,1,2}};
static const gp_vehicle_source triangle={.name="triangle",.vertices=tri_v,.triangles=tri_t,.nv=3,.nt=1};
/* A closed hull with a lower belly: lowest vertex below the origin. */
static const double hull_v[8][3]={{-120,0,-90},{120,0,-90},{120,0,90},{-120,0,90},
    {-90,-60,-60},{90,-60,-60},{90,-60,60},{-90,-60,60}};
static const uint16_t hull_t[12][3]={{0,1,2},{0,2,3},{4,6,5},{4,7,6},{0,4,5},{0,5,1},
    {1,5,6},{1,6,2},{2,6,7},{2,7,3},{3,7,4},{3,4,0}};
static const gp_vehicle_source hull={.name="hull",.vertices=hull_v,.triangles=hull_t,.nv=8,.nt=12};
/* Concave L silhouette: three quads. */
static const double ell_v[8][3]={{-150,0,-150},{0,0,-150},{0,0,0},{150,0,0},{150,0,150},{0,0,150},{-150,0,150},{-150,0,0}};
static const uint16_t ell_t[6][3]={{0,1,2},{0,2,7},{7,2,5},{7,5,6},{2,3,4},{2,4,5}};
static const gp_vehicle_source ell={.name="ell",.vertices=ell_v,.triangles=ell_t,.nv=8,.nt=6};
static const gp_vehicle_source *const shapes[]={&box,&triangle,&hull,&ell};

typedef void (APIENTRY *get_integer_fn)(GLenum,GLint *);
typedef void (APIENTRY *get_boolean_fn)(GLenum,GLboolean *);
typedef void (APIENTRY *get_float_fn)(GLenum,GLfloat *);
typedef GLboolean (APIENTRY *is_enabled_fn)(GLenum);
typedef void (APIENTRY *names_fn)(GLsizei,GLuint *);
typedef void (APIENTRY *bind_fn)(GLenum,GLuint);
typedef void (APIENTRY *storage_fn)(GLenum,GLenum,GLsizei,GLsizei);
typedef void (APIENTRY *attach_fn)(GLenum,GLenum,GLenum,GLuint);
typedef void (APIENTRY *blit_fn)(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum);
typedef void (APIENTRY *read_fn)(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void *);
typedef void (APIENTRY *pixel_store_fn)(GLenum,GLint);
typedef void (APIENTRY *enable_fn)(GLenum);
typedef void (APIENTRY *mask_fn)(GLuint);
typedef void (APIENTRY *depth_mask_fn)(GLboolean);
typedef void (APIENTRY *attrib_fn)(GLuint,GLenum,GLint *);
typedef void (APIENTRY *active_fn)(GLenum);
typedef GLenum (APIENTRY *error_fn)(void);
typedef GLenum (APIENTRY *status_fn)(GLenum);
static struct {
    get_integer_fn GetIntegerv;get_boolean_fn GetBooleanv;get_float_fn GetFloatv;is_enabled_fn IsEnabled;
    names_fn GenFramebuffers,GenRenderbuffers,DeleteFramebuffers,DeleteRenderbuffers;
    bind_fn BindFramebuffer,BindRenderbuffer;storage_fn RenderbufferStorage;attach_fn FramebufferRenderbuffer;
    blit_fn BlitFramebuffer;read_fn ReadPixels;pixel_store_fn PixelStorei;enable_fn Enable,Disable;
    mask_fn StencilMask;depth_mask_fn DepthMask;attrib_fn GetVertexAttribiv;active_fn ActiveTexture;
    error_fn GetError;status_fn CheckFramebufferStatus;
} gl;
static void *load(const char *name){void *p=SDL_GL_GetProcAddress(name);assert(p);return p;}
static void gl_load(void){
#define L(f) *(void **)&gl.f=load("gl" #f)
    L(GetIntegerv);L(GetBooleanv);L(GetFloatv);L(IsEnabled);L(GenFramebuffers);L(GenRenderbuffers);
    L(DeleteFramebuffers);L(DeleteRenderbuffers);L(BindFramebuffer);L(BindRenderbuffer);L(RenderbufferStorage);
    L(FramebufferRenderbuffer);L(BlitFramebuffer);L(ReadPixels);L(PixelStorei);L(Enable);L(Disable);
    L(StencilMask);L(DepthMask);L(GetVertexAttribiv);L(ActiveTexture);L(GetError);L(CheckFramebufferStatus);
#undef L
}
static FILE *open_output(const char *name,const char *suffix){
    char path[4096];snprintf(path,sizeof path,"%s/%s.%s",output,name,suffix);
    FILE *f=fopen(path,"wb");assert(f);return f;
}
/* Everything the shadow pass could leave for the cockpit, HUD and later world
 * draws. Object names match between builds that create the same objects. */
static void write_state(const char *name){
    FILE *f=open_output(name,"state");
    static const struct {GLenum e;const char *n;unsigned count;} ints[]={
        {GL_DRAW_FRAMEBUFFER_BINDING,"draw_framebuffer",1},{GL_READ_FRAMEBUFFER_BINDING,"read_framebuffer",1},
        {GL_RENDERBUFFER_BINDING,"renderbuffer",1},{GL_CURRENT_PROGRAM,"program",1},
        {GL_VERTEX_ARRAY_BINDING,"vertex_array",1},{GL_ARRAY_BUFFER_BINDING,"array_buffer",1},
        {GL_ELEMENT_ARRAY_BUFFER_BINDING,"element_buffer",1},{GL_ACTIVE_TEXTURE,"active_texture",1},
        {GL_DEPTH_FUNC,"depth_func",1},{GL_STENCIL_FUNC,"stencil_func",1},{GL_STENCIL_REF,"stencil_ref",1},
        {GL_STENCIL_VALUE_MASK,"stencil_value_mask",1},{GL_STENCIL_WRITEMASK,"stencil_writemask",1},
        {GL_STENCIL_FAIL,"stencil_fail",1},{GL_STENCIL_PASS_DEPTH_FAIL,"stencil_zfail",1},
        {GL_STENCIL_PASS_DEPTH_PASS,"stencil_zpass",1},{GL_STENCIL_BACK_FUNC,"stencil_back_func",1},
        {GL_STENCIL_BACK_WRITEMASK,"stencil_back_writemask",1},{GL_STENCIL_BACK_FAIL,"stencil_back_fail",1},
        {GL_STENCIL_BACK_PASS_DEPTH_FAIL,"stencil_back_zfail",1},{GL_STENCIL_BACK_PASS_DEPTH_PASS,"stencil_back_zpass",1},
        {GL_STENCIL_CLEAR_VALUE,"stencil_clear",1},{GL_BLEND_SRC_RGB,"blend_src_rgb",1},{GL_BLEND_DST_RGB,"blend_dst_rgb",1},
        {GL_BLEND_SRC_ALPHA,"blend_src_alpha",1},{GL_BLEND_DST_ALPHA,"blend_dst_alpha",1},
        {GL_BLEND_EQUATION_RGB,"blend_equation",1},{GL_CULL_FACE_MODE,"cull_face",1},{GL_FRONT_FACE,"front_face",1},
        {GL_SCISSOR_BOX,"scissor_box",4},{GL_VIEWPORT,"viewport",4},{GL_DRAW_BUFFER0,"draw_buffer0",1},
        {GL_PACK_ALIGNMENT,"pack_alignment",1},{GL_UNPACK_ALIGNMENT,"unpack_alignment",1}};
    for(size_t i=0;i<sizeof ints/sizeof *ints;i++){
        GLint v[4]={0};gl.GetIntegerv(ints[i].e,v);fprintf(f,"%s",ints[i].n);
        for(unsigned j=0;j<ints[i].count;j++)fprintf(f," %d",v[j]);fputc('\n',f);
    }
    static const struct {GLenum e;const char *n;} enables[]={{GL_DEPTH_TEST,"depth_test"},{GL_STENCIL_TEST,"stencil_test"},
        {GL_SCISSOR_TEST,"scissor_test"},{GL_BLEND,"blend"},{GL_CULL_FACE,"cull"},
        {GL_POLYGON_OFFSET_FILL,"polygon_offset"},{GL_DEPTH_CLAMP,"depth_clamp"},{GL_MULTISAMPLE,"multisample"},
        {GL_SAMPLE_ALPHA_TO_COVERAGE,"alpha_to_coverage"}};
    for(size_t i=0;i<sizeof enables/sizeof *enables;i++)fprintf(f,"%s %d\n",enables[i].n,gl.IsEnabled(enables[i].e));
    GLboolean b[4]={0};gl.GetBooleanv(GL_DEPTH_WRITEMASK,b);fprintf(f,"depth_writemask %d\n",b[0]);
    gl.GetBooleanv(GL_COLOR_WRITEMASK,b);fprintf(f,"color_writemask %d %d %d %d\n",b[0],b[1],b[2],b[3]);
    GLfloat c[4]={0};gl.GetFloatv(GL_COLOR_CLEAR_VALUE,c);fprintf(f,"color_clear %g %g %g %g\n",c[0],c[1],c[2],c[3]);
    gl.GetFloatv(GL_DEPTH_CLEAR_VALUE,c);fprintf(f,"depth_clear %g\n",c[0]);
    gl.GetFloatv(GL_POLYGON_OFFSET_FACTOR,c);fprintf(f,"polygon_offset_factor %g\n",c[0]);
    gl.GetFloatv(GL_POLYGON_OFFSET_UNITS,c);fprintf(f,"polygon_offset_units %g\n",c[0]);
    for(GLuint a=0;a<4;a++){GLint e=0;gl.GetVertexAttribiv(a,GL_VERTEX_ATTRIB_ARRAY_ENABLED,&e);fprintf(f,"attrib%u_enabled %d\n",a,e);}
    GLint active=0;gl.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
    for(GLenum u=0;u<4;u++){GLint t=0;gl.ActiveTexture(GL_TEXTURE0+u);gl.GetIntegerv(GL_TEXTURE_BINDING_2D,&t);fprintf(f,"texture2d_unit%u %d\n",u,t);}
    gl.ActiveTexture((GLenum)active);
    assert(gl.GetError()==GL_NO_ERROR);fclose(f);
}
/* Copy the scene's depth and stencil into a single-sample target and read it.
 * Restores every binding and mask it touches. */
static void write_depth_stencil(const char *name){
    float probe;assert(gp_render_debug_depth_at(W/2,H/2,&probe)); /* flushes queued draws */
    GLint draw=0,read=0,renderbuffer=0,pack=0,stencil_mask=0;GLboolean depth_mask=0;
    gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);gl.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    gl.GetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);gl.GetIntegerv(GL_PACK_ALIGNMENT,&pack);
    gl.GetIntegerv(GL_STENCIL_WRITEMASK,&stencil_mask);gl.GetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);
    GLboolean scissor=gl.IsEnabled(GL_SCISSOR_TEST);
    GLuint fbo=0,rb=0;gl.GenFramebuffers(1,&fbo);gl.GenRenderbuffers(1,&rb);
    gl.BindRenderbuffer(GL_RENDERBUFFER,rb);gl.RenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,W,H);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
    gl.FramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,rb);
    assert(gl.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)draw);
    gl.Disable(GL_SCISSOR_TEST);gl.StencilMask(0xff);gl.DepthMask(GL_TRUE);
    gl.BlitFramebuffer(0,0,W,H,0,0,W,H,GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT,GL_NEAREST);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER,fbo);gl.PixelStorei(GL_PACK_ALIGNMENT,4);
    gl.ReadPixels(0,0,W,H,GL_DEPTH_STENCIL,GL_UNSIGNED_INT_24_8,depth_stencil);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read);gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)draw);
    gl.BindRenderbuffer(GL_RENDERBUFFER,(GLuint)renderbuffer);gl.PixelStorei(GL_PACK_ALIGNMENT,pack);
    gl.StencilMask((GLuint)stencil_mask);gl.DepthMask(depth_mask);if(scissor)gl.Enable(GL_SCISSOR_TEST);
    gl.DeleteFramebuffers(1,&fbo);gl.DeleteRenderbuffers(1,&rb);
    assert(gl.GetError()==GL_NO_ERROR);
    FILE *f=open_output(name,"ds");assert(fwrite(depth_stencil,sizeof depth_stencil,1,f)==1);fclose(f);
}
static gp_render_vertex project(double x,double y,double z){
    double q[3]={0},world[3]={x,y,z};
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)q[i]+=(world[j]-camera.position[j])*camera.matrix[j*3+i]/16384.;
    double depth=32767./32766.*(1.-16./q[2]);
    return (gp_render_vertex){(float)(W/2+camera.focal_x*q[0]/q[2]/2),
        (float)(H/2-camera.focal_y*q[1]/q[2]/2),(float)depth,(float)(16/q[2]),0,0,{120,120,120,255}};
}
/* A receiving quad from x0..x1, z0..z1; height runs y0 at x0 to y1 at x1. */
static void plane(gp_vehicle_shadows *s,double x0,double x1,double z0,double z1,
    double y0,double y1,uint32_t owner,int draw,uint8_t shade){
    gp_render_vertex v[4]={project(x0,y0,z0),project(x1,y1,z0),project(x1,y1,z1),project(x0,y0,z1)};
    for(unsigned i=0;i<4;i++)v[i].rgba[0]=v[i].rgba[1]=v[i].rgba[2]=shade;
    gp_vehicle_shadows_receiver_owner(s,owner);gp_vehicle_shadows_surface(s,v,4,quad,6);
    if(draw){const gp_render_material m={.blend=GP_BLEND_OFF,.depth_test=1,.depth_write=1};
        const uint8_t fog[3]={0};assert(gp_render_draw_material(&m,0,v,4,quad,6,1,fog));}
}
static void look_down(double height){
    camera=(gp_native_shadow_camera){.position={0,height,0},.matrix={16384,0,0,0,0,-16384,0,16384,0},
        .focal_x=400,.focal_y=300,.view={.width=W,.height=H,.origin_x=W/2,.origin_y=H/2,.near_depth=1,.far_depth=32767}};
}
static gp_vehicle_shadows *begin(void){
    const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    gp_vehicle_shadows *s=gp_vehicle_shadows_create();assert(s);
    if(gpu)assert(gp_vehicle_shadows_stencil(s,gp_render_shadow_stencil));
    gp_vehicle_shadows_begin(s);gp_vehicle_shadows_camera(s,&camera);return s;
}
static void yaw(int16_t basis[9],double angle){
    double c=cos(angle),s=sin(angle);
    int16_t r[9]={(int16_t)lround(c*16384),0,(int16_t)lround(-s*16384),0,16384,0,
        (int16_t)lround(s*16384),0,(int16_t)lround(c*16384)};memcpy(basis,r,sizeof r);
}
static void add(gp_vehicle_shadows *s,uint32_t id,const gp_vehicle_source *src,double x,double y,double z,
    const int16_t basis[9],uint16_t scale,int expected){
    const int32_t origin[3]={(int32_t)x,(int32_t)y,(int32_t)z};
    assert(gp_vehicle_shadows_add(s,id,src,origin,basis?basis:identity,scale)==expected);
}
static unsigned scenes;
/* Submit, capture state and depth/stencil, then draw what follows shadows in
 * the game: a later depth-tested world packet and an untested UI packet. */
static void finish(gp_vehicle_shadows *s,const char *name,unsigned opacity){
    assert(gp_vehicle_shadows_submit(s,opacity,0));gp_vehicle_shadows_destroy(s);
    write_state(name);write_depth_stencil(name);
    const uint8_t fog[3]={0};
    gp_render_vertex world[4]={{20,40,.9985f,1,0,0,{200,60,30,255}},{W-20,40,.9985f,1,0,0,{200,60,30,255}},
        {W-20,90,.9985f,1,0,0,{200,60,30,255}},{20,90,.9985f,1,0,0,{200,60,30,255}}};
    const gp_render_material opaque={.blend=GP_BLEND_OFF,.depth_test=1,.depth_write=1};
    assert(gp_render_draw_material(&opaque,0,world,4,quad,6,1,fog));
    gp_render_vertex hud[4]={{30,H-60,.1f,1,0,0,{40,200,90,128}},{W-30,H-60,.1f,1,0,0,{40,200,90,128}},
        {W-30,H-30,.1f,1,0,0,{40,200,90,128}},{30,H-30,.1f,1,0,0,{40,200,90,128}}};
    const gp_render_material ui={.blend=GP_BLEND_ALPHA};
    assert(gp_render_draw_material(&ui,0,hud,4,quad,6,1,fog));
    assert(gp_render_end()&&gp_render_read_rgb(image,sizeof image));
    FILE *f=open_output(name,"rgb");assert(fwrite(image,sizeof image,1,f)==1);fclose(f);
    gp_render_info info;gp_render_get_info(&info);
    uint64_t hash=1469598103934665603ull;for(size_t i=0;i<sizeof image;i++)hash=(hash^image[i])*1099511628211ull;
    unsigned dark=0;for(size_t i=0;i<sizeof image;i+=3)if(image[i]<100)dark++;
    printf("%-22s rgb=%016llx dark=%u",name,(unsigned long long)hash,dark);
#ifdef GP_SHADOW_BATCH_INFO
    /* Stage 3 counters: how the candidate grouped this scene's casters. */
    static uint64_t casters,groups;
    printf(" casters=%llu groups=%llu",(unsigned long long)(info.shadow_casters-casters),
        (unsigned long long)(info.shadow_groups-groups));casters=info.shadow_casters;groups=info.shadow_groups;
#endif
    putchar('\n');fflush(stdout);scenes++;
}
static void ground(gp_vehicle_shadows *s){plane(s,-4000,4000,-4000,4000,0,0,0,1,120);}

/* Far-apart casters: one screen-disjoint group in stage 3. */
static void distant(void){
    look_down(1000);gp_vehicle_shadows *s=begin();ground(s);
    for(int i=0;i<6;i++)add(s,10+i,shapes[i%4],-650+650*(i%3),400,i<3?-420:420,NULL,256,1);
    finish(s,"distant",179);
}
/* Touching and nearly touching footprints. Gaps of 0, 2, 6, 12 and 20
 * physical pixels fall either side of the feather margin for each radius. */
static void adjacent(void){
    look_down(1000);gp_vehicle_shadows *s=begin();ground(s);
    const double x[]={-750,-450,-140,190,550};
    for(int i=0;i<5;i++)add(s,20+i,&box,x[i],400,-300,NULL,256,1);
    /* Rows touching along z, then a rotated pair whose bounds meet diagonally. */
    add(s,30,&box,-600,400,-60,NULL,256,1);add(s,31,&box,-600,400,180,NULL,256,1);
    int16_t r[9];yaw(r,.6);add(s,32,&box,200,400,200,r,256,1);add(s,33,&box,520,400,420,r,256,1);
    finish(s,"adjacent",179);
}
/* Overlaps must still darken twice, including identical footprints and a
 * chain in which the third caster overlaps only the second. */
static void overlap(void){
    look_down(1000);gp_vehicle_shadows *s=begin();ground(s);
    add(s,40,&box,-500,400,-350,NULL,256,1);add(s,41,&box,-350,420,-300,NULL,256,1);
    add(s,42,&box,-200,440,-250,NULL,256,1);add(s,43,&triangle,450,400,-300,NULL,256,1);
    add(s,44,&box,300,400,300,NULL,256,1);add(s,45,&box,300,400,300,NULL,256,1);
    add(s,46,&ell,-400,400,350,NULL,256,1);add(s,47,&hull,-300,500,380,NULL,300,1);
    finish(s,"overlap",160);
}
/* Receivers at several heights: flat ground, a raised painted deck, a lowered
 * floor, a ramp, an unpainted overhang over the lower floor, and casters that
 * straddle the deck edge. Mixes the flat and volume/blocker paths in one frame. */
static void heights(void){
    look_down(1600);gp_vehicle_shadows *s=begin();
    plane(s,-4000,-400,-4000,4000,0,0,0,1,120);
    plane(s,-400,400,-4000,0,150,150,0,1,140);
    plane(s,-400,400,0,4000,0,240,0,1,110);
    plane(s,400,4000,-4000,4000,-150,-150,0,1,100);
    plane(s,700,1100,-200,200,300,300,0,0,0);
    add(s,50,&box,-900,500,-500,NULL,256,1);
    add(s,51,&box,0,600,-500,NULL,256,1);
    add(s,52,&box,-400,550,-150,NULL,256,1);
    add(s,53,&hull,0,700,450,NULL,256,1);
    add(s,54,&box,900,600,0,NULL,256,1);
    add(s,55,&triangle,1200,450,-550,NULL,256,1);
    add(s,56,&ell,400,700,600,NULL,256,1);
    add(s,57,&box,-1100,350,550,NULL,256,1);
    finish(s,"heights",179);
}
/* Owner exclusion and a small receiving vehicle between neighbours. */
static void owners(void){
    look_down(1000);gp_vehicle_shadows *s=begin();ground(s);
    plane(s,-800,-350,-200,200,200,200,42,1,90);
    plane(s,-50,50,-50,50,200,200,99,1,150);
    add(s,60,&box,-500,400,0,NULL,256,1);gp_vehicle_shadows_owner(s,60,42);gp_vehicle_shadows_player(s,60);
    add(s,61,&triangle,0,400,0,NULL,256,1);add(s,62,&box,500,400,0,NULL,256,1);
    finish(s,"owners",210);
}
/* Distance fade gives each caster its own opacity; one faded pair overlaps. */
static void fade(void){
    look_down(1000);gp_vehicle_shadows *s=begin();ground(s);
    gp_vehicle_shadows_distance(s,1600,50);
    /* Camera distances 632 to 763 against the 800 limit: full to faded. */
    const double p[6][3]={{200,400,0},{-350,400,100},{100,400,-400},{-200,420,-380},{380,400,250},{-400,400,250}};
    for(int i=0;i<6;i++)add(s,70+i,shapes[i%4],p[i][0],p[i][1],p[i][2],NULL,256,1);
    finish(s,"fade",179);
}
/* Many rotated and scaled casters over tiled slopes, some overlapping. */
static void many(void){
    look_down(2400);gp_vehicle_shadows *s=begin();
    for(int z=-2000;z<2000;z+=500)for(int x=-2500;x<2500;x+=500)
        plane(s,x,x+500,z,z+500,(x+2500)*.02,(x+3000)*.02,0,1,(uint8_t)(100+((x+z)/500&3)*10));
    uint32_t seed=12345;
    for(int i=0;i<40;i++){
        seed=seed*1103515245u+12345u;double ax=((seed>>8)%4400)-2200.;
        seed=seed*1103515245u+12345u;double az=((seed>>8)%3200)-1600.;
        seed=seed*1103515245u+12345u;int16_t r[9];yaw(r,(seed>>8)%628/100.);
        seed=seed*1103515245u+12345u;uint16_t scale=(uint16_t)(180+(seed>>8)%160);
        seed=seed*1103515245u+12345u;double y=250+(seed>>8)%500;
        add(s,100+i,shapes[i%4],ax,y,az,r,scale,1);
    }
    finish(s,"many",179);
}
/* Eye inside one caster's downward volume (depth-fail counting) beside
 * casters outside it, over a lower unpainted plane that forces volumes. */
static void inside(void){
    look_down(200);gp_vehicle_shadows *s=begin();ground(s);
    plane(s,-4000,4000,-4000,4000,-100,-100,99,0,0);
    add(s,80,&box,0,400,0,NULL,256,1);add(s,81,&triangle,-200,380,-120,NULL,200,1);
    add(s,82,&box,220,420,140,NULL,200,1);
    finish(s,"inside",250);
}
/* Oblique camera over a slope: large projected receivers, depth precision. */
static void oblique(void){
    look_down(8000);camera.position[2]=-8000;
    const int16_t m[9]={16384,0,0,0,11585,-11585,0,11585,11585};memcpy(camera.matrix,m,sizeof m);
    gp_vehicle_shadows *s=begin();
    plane(s,-6000,6000,-6000,6000,-100,100,0,1,120);
    plane(s,-1500,-500,1000,2000,300,300,0,1,140);
    for(int i=0;i<9;i++)add(s,90+i,shapes[i%4],-2400+600*i,500+50*(i%3),-1200+400*(i%4),NULL,1024,1);
    finish(s,"oblique",179);
}
/* Underside view: the camera below, receivers seen from beneath. */
static void underside(void){
    look_down(-1000);const int16_t up[9]={16384,0,0,0,0,16384,0,-16384,0};memcpy(camera.matrix,up,sizeof up);
    gp_vehicle_shadows *s=begin();ground(s);
    plane(s,-4000,4000,-4000,4000,-200,-200,99,0,0);
    add(s,110,&box,-300,400,0,NULL,256,1);add(s,111,&box,300,400,0,NULL,256,1);
    finish(s,"underside",250);
}
int main(int argc,char **argv){
    if(argc<4||argc>5){fprintf(stderr,"usage: %s OUTPUT SAMPLES RADIUS [gl31]\n",argv[0]);return 2;}
    output=argv[1];unsigned samples=(unsigned)atoi(argv[2]),radius=(unsigned)atoi(argv[3]);
    int gl31=argc==5&&!strcmp(argv[4],"gl31");assert(argc==4||gl31);
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    if(gl31)gp_render_version_configure(31);
    const gp_render_options options={.msaa=samples,.filter=GP_RENDER_NEAREST,.anisotropy=1,.shadow_softness=radius};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Shadow batch comparison",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));gl_load();
    gpu=gp_render_shadow_stencil_available();assert(gpu==!gl31);
    gp_render_info info;gp_render_get_info(&info);
    printf("GPU: %s samples=%u radius=%u backend=%s\n",info.renderer,samples,radius,gpu?"gpu-stencil":"cpu");
    distant();adjacent();overlap();heights();owners();fade();many();inside();oblique();underside();
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
    printf("%u scenes written to %s\n",scenes,output);return 0;
}
