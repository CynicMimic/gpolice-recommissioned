/* Cockpit shadows (docs/SHADOWS.md#cockpit-shadows): geometry, painter order,
 * lit screens, world blockers, state hygiene, and the legacy stencil rule.
 * The camera looks straight ahead (+z) from 1000 units up; the cockpit is a
 * dashboard 20 units below the eye and a nearer panel drawn after it.
 * GP_TEST_LEGACY=1 runs the legacy renderer with a requested stencil buffer;
 * GP_TEST_LEGACY=nostencil runs it without one. Argument: MSAA samples. */
#include "native_render.h"
#include "shadows/cockpit_shadows.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum {W=320,H=240};
static gp_native_shadow_camera camera={.position={0,1000,0},
    .matrix={16384,0,0,0,16384,0,0,0,16384},.focal_x=400,.focal_y=300,
    .view={.width=W,.height=H,.origin_x=W/2,.origin_y=H/2,.near_depth=1,.far_depth=32767}};
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};
/* A flat caster 400 units above the eye over world z 50..300. */
static const double box_vertices[4][3]={{-300,0,-125},{300,0,-125},{300,0,125},{-300,0,125}};
static const uint16_t box_triangles[2][3]={{0,1,2},{0,2,3}};
static const uint32_t quad[6]={0,1,2,0,2,3};
static unsigned char image[W*H*3],reference[W*H*3];
static gp_cockpit_shadows *shadows;
static uint32_t lit_texture;
static int legacy,expect_shadow;
static double world_scale=1; /* drawn cockpit units per world unit */
/* A point relative to the eye, as the cockpit draw projects it. */
static gp_render_vertex at(double x,double y,double z,float u,float v,uint8_t grey){
    return (gp_render_vertex){(float)(W/2+camera.focal_x*x/z/2),(float)(H/2-camera.focal_y*y/z/2),
        .5f,(float)(16/z),u,v,{grey,grey,grey,255}};
}
static void face(gp_render_vertex v[4],uint32_t texture,int lit){
    const gp_render_material m={.blend=GP_BLEND_OFF};const uint8_t fog[3]={0};
    assert(gp_render_draw_material(&m,texture,v,4,quad,6,1,fog));
    assert(gp_cockpit_shadows_capture(shadows,texture,0,lit,v,4,quad,6));
}
static double (*blocker_triangles)[3][3];static size_t blocker_count;
static int blockers(void *context,double minx,double maxx,double minz,double maxz,
    double floor,double ceiling,uint32_t owner,double (**out)[3][3],size_t *count){
    (void)context;(void)minx;(void)maxx;(void)minz;(void)maxz;(void)owner;
    assert(floor<ceiling&&fabs(floor-(1000-20/world_scale))<1e-3);
    *out=blocker_triangles;*count=blocker_count;return 1;
}
/* Draw the cockpit; shade it under the caster unless opacity is 0. */
static gp_cockpit_shadow_stats scene(unsigned opacity,int textured,int panel){
    const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    gp_cockpit_shadows_begin(shadows);
    gp_render_vertex dash[4]={at(-40,-20,30,0,1,120),at(40,-20,30,1,1,120),at(40,-20,80,1,0,120),at(-40,-20,80,0,0,120)};
    face(dash,textured?lit_texture:0,textured);
    if(panel){
        gp_render_vertex p[4]={at(-10,-5,20,0,0,200),at(10,-5,20,0,0,200),at(10,-20,20,0,0,200),at(-10,-20,20,0,0,200)};
        face(p,0,0);
    }
    const gp_cockpit_caster caster={.vertices=box_vertices,.triangles=box_triangles,.nv=4,.nt=2,
        .origin={0,1400,175},.basis={16384,0,0,0,16384,0,0,0,16384},.scale=256,.ceiling=1390,.opacity=opacity,.owner=7};
    gp_render_info info;assert(gp_render_get_info(&info));
    gp_cockpit_shadow_stats stats;const char *error=NULL;
    assert(gp_cockpit_shadows_finish(shadows,&camera,(double)info.width/info.logical_width,(double)info.height/info.logical_height,
        world_scale,&caster,opacity?1:0,blockers,NULL,gp_render_cockpit_shadows,&stats,&error));
    assert(!error);
    return stats;
}
static void end(unsigned char *out){assert(gp_render_end()&&gp_render_read_rgb(out,W*H*3));}
/* gp_render_read_rgb returns rows top-down, as logical y runs. */
static unsigned pixel(const unsigned char *p,int x,int y){return p[(y*W+x)*3];}
static int shaded(unsigned v){return v>=35&&v<=37;} /* 120 at opacity 179 */
/* Every changed pixel is a cockpit pixel that only darkened. A fully covered
 * dashboard pixel (120) darkens by at most the shade's opacity (179) and the
 * modern renderer's linear resolve keeps every edge pixel to that ratio too.
 * NVIDIA resolves the legacy window's samples with gamma correction, so there
 * a multisampled edge pixel need only darken. */
static unsigned changed(void){
    unsigned n=0;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        const unsigned before=pixel(reference,x,y),after=pixel(image,x,y);
        if(after==before)continue;
        const int ok=before>0&&after<before&&(before!=120?legacy||after+1>=before*76/255:after>=35);
        if(!ok)printf("unexpected change at %d,%d: %u -> %u\n",x,y,before,after);
        assert(ok);n++;
    }
    return n;
}
int main(int argc,char **argv){
    setvbuf(stdout,NULL,_IONBF,0);
    unsigned samples=argc>1?(unsigned)atoi(argv[1]):0;
    const char *mode=getenv("GP_TEST_LEGACY");legacy=mode&&*mode;
    expect_shadow=!legacy||strcmp(mode,"nostencil");
    if(legacy){gp_render_legacy_configure(1);gp_render_legacy_stencil_configure(expect_shadow);}
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    const gp_render_options options={.msaa=samples,.filter=GP_RENDER_NEAREST,.anisotropy=1};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("cockpit shadow fixture",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    gp_render_info info;gp_render_get_info(&info);
    printf("GPU: %s, %s, samples=%u\n",info.renderer,legacy?"legacy":"modern",samples);
    assert(gp_render_cockpit_shadows_available()==expect_shadow);
    shadows=gp_cockpit_shadows_create();assert(shadows);
    /* A white image whose left half (u < .5) is a lit screen. */
    uint8_t white[8*8*4],mask[8*8];memset(white,255,sizeof white);
    for(unsigned i=0;i<64;i++)mask[i]=i%8<4?255:0;
    lit_texture=gp_render_texture_rgba(8,8,white,sizeof white,GP_SAMPLE_NEAREST);assert(lit_texture);
    assert(gp_render_texture_cockpit_lit(lit_texture,mask,sizeof mask,.35f)&&gp_render_texture_has_cockpit_lit(lit_texture));

    /* 1. Geometry: the part of the dashboard under the caster's column
     * (world z 50..300, screen rows above 180) darkens; the rest is unchanged. */
    scene(0,0,0);end(reference);
    gp_cockpit_shadow_stats stats=scene(179,0,0);end(image);
    unsigned n=changed();
    printf("geometry: faces=%u casters=%u pieces=%u runs=%u draws=%u changed=%u row170=%u row200=%u\n",
        stats.faces,stats.casters,stats.pieces,stats.runs,stats.draws,n,pixel(image,160,170),pixel(image,160,200));
    if(expect_shadow){
        assert(stats.casters==1&&stats.pieces>=1&&shaded(pixel(image,160,170))&&pixel(image,160,200)==120);
        for(int y=158;y<=179;y++)assert(shaded(pixel(image,160,y)));
        for(int y=181;y<=219;y++)assert(pixel(image,160,y)==120);
        assert(n>4000);
    }else assert(n==0);

    /* 1b. World scale: drawn 1.25 times larger than the world, the dashboard
     * meets the column's edge (world z 50) where it is drawn at z 62.5, row 168. */
    world_scale=1.25;scene(0,0,0);end(reference);scene(179,0,0);end(image);n=changed();world_scale=1;
    printf("scale 1.25: changed=%u row166=%u row170=%u\n",n,pixel(image,160,166),pixel(image,160,170));
    if(expect_shadow){
        for(int y=158;y<=166;y++)assert(shaded(pixel(image,160,y)));
        for(int y=169;y<=219;y++)assert(pixel(image,160,y)==120);
    }else assert(n==0);

    /* 2. Painter order: the panel drawn after the dashboard covers part of the
     * shaded area. It is outside the column and must keep its own colour. */
    scene(0,0,1);end(reference);
    stats=scene(179,0,1);end(image);n=changed();
    printf("order: runs=%u changed=%u panel=%u dash-left=%u\n",stats.runs,n,pixel(image,160,170),pixel(image,40,170));
    assert(pixel(image,160,170)==200&&pixel(image,160,200)==200);
    if(expect_shadow)assert(stats.runs>=2&&shaded(pixel(image,40,170))&&shaded(pixel(image,280,170)));

    /* 3. Lit screens: the textured dashboard's lit half keeps its colour. */
    scene(0,1,0);end(reference);
    scene(179,1,0);end(image);n=changed();
    printf("lit: changed=%u lit=%u unlit=%u\n",n,pixel(image,40,170),pixel(image,280,170));
    assert(pixel(image,40,170)==120);
    if(expect_shadow){
        assert(shaded(pixel(image,280,170)));
        for(int x=4;x<156;x++)assert(pixel(image,x,170)==pixel(reference,x,170));
    }

    /* 4. World blockers: a roof over x < 0 between the caster and the cockpit
     * catches the shadow, so only the right half darkens. */
    static double roof[2][3][3]={{{-300,1100,0},{0,1100,0},{0,1100,300}},{{-300,1100,0},{0,1100,300},{-300,1100,300}}};
    blocker_triangles=roof;blocker_count=2;
    scene(0,0,0);end(reference);
    scene(179,0,0);end(image);n=changed();
    printf("blocker: changed=%u left=%u right=%u\n",n,pixel(image,40,170),pixel(image,280,170));
    assert(pixel(image,40,170)==120);
    if(expect_shadow)assert(shaded(pixel(image,280,170)));
    for(int x=0;x<158;x++)assert(pixel(image,x,170)==pixel(reference,x,170));
    blocker_count=0;

    /* 5. A later interface draw inherits no stencil, mask or blend state. */
    scene(179,1,1);
    gp_render_vertex cover[4]={{0,0,.5,1,0,0,{70,80,90,255}},{W,0,.5,1,0,0,{70,80,90,255}},
        {W,H,.5,1,0,0,{70,80,90,255}},{0,H,.5,1,0,0,{70,80,90,255}}};
    const gp_render_material ui={.blend=GP_BLEND_OFF};const uint8_t fog[3]={0};
    assert(gp_render_draw_material(&ui,0,cover,4,quad,6,1,fog));end(image);
    for(size_t i=0;i<sizeof image;i+=3)assert(image[i]==70&&image[i+1]==80&&image[i+2]==90);

    gp_cockpit_shadows_destroy(shadows);
    assert(gp_render_texture_release(lit_texture));
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
    puts(expect_shadow?"Cockpit shadow regressions passed":"Cockpit shadows correctly absent without a legacy stencil buffer");
    return 0;
}
