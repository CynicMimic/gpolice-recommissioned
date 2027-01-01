/* Smooth texel borders and cutout outlines with MSAA (shared/texel_edges.h,
 * docs/NATIVE-MSAA.md#texel-edges). The scene programs hold the extra code only
 * while MSAA is selected: with SMAA or no anti-aliasing they are the same
 * programs, letter for letter, as before the code existed. */
#include "../../../shared/texel_edges.h"
static char *texel_copy(const char *text){
    char *s=malloc(strlen(text)+1);
    if(s)strcpy(s,text);
    return s;
}
/* A scene program's source with the texel code, or NULL when it no longer has
 * the insertion points. Takes `source`. */
static char *texel_fragment(char *source){
    char head[128];
    snprintf(head,sizeof head,"#define TEXEL_SAMPLES %d\n#define TEXEL_FILTER %d\n#define TEXEL_PROBES %d\n",texels.samples,texels.filter,texels.probes);
    source=surface_replace(source,"in vec2 texcoord;noperspective in vec2 affinecoord;",
        "in vec2 texcoord;noperspective in vec2 affinecoord;"
        "centroid in vec2 texinside;noperspective centroid in vec2 affineinside;uniform vec3 texel_state;\n"
        SHARED_TEXEL_EDGES_GLSL);
    source=surface_replace(source," output_emission=vec4(0); if(hud_extent.x>0.0){"," TEXEL_KEEP_ALL;output_emission=vec4(0); if(hud_extent.x>0.0){");
    source=surface_replace(source," if(cutout!=0&&texel.a<0.5)discard;",
        " if(texel_state.x!=0.0)texel=affine_texture!=0?texel_edges(image,texel,affinecoord,affineinside,texel_state):\n"
        "  texel_edges(image,texel,texcoord,texinside,texel_state);\n"
        " if(cutout!=0&&texel.a<0.5)discard;");
    source=surface_replace(source,"#version 130\n","#version 130\n" SHARED_TEXEL_EDGES_EXTENSION "@");
    return surface_replace(source,"@",head);
}
static char *texel_vertex(char *source){
    source=surface_replace(source,"noperspective out vec2 affinecoord;",
        "noperspective out vec2 affinecoord;centroid out vec2 texinside;noperspective centroid out vec2 affineinside;");
    return surface_replace(source,"texcoord=uv;affinecoord=uv;","texcoord=uv;affinecoord=uv;texinside=uv;affineinside=uv;");
}
/* Both shaders of a scene program for the selected sample count. */
static GLuint scene_program(const char *vertex,const char *fragment){
    char *v=NULL,*f=NULL;
    if(texels.samples){
        v=texel_vertex(texel_copy(vertex));f=texel_fragment(texel_copy(fragment));
        if(!v||!f){free(v);free(f);fail("the scene program's source no longer has the texel insertion points");return 0;}
    }
    GLuint vs=shader(GL_VERTEX_SHADER,v?v:vertex),fs=vs?shader(GL_FRAGMENT_SHADER,f?f:fragment):0,program=0;
    free(v);free(f);
    if(vs&&fs){
        program=gl_CreateProgram();gl_AttachShader(program,vs);gl_AttachShader(program,fs);link_program(program);
        GLint ok=0;gl_GetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok){char log[1024];gl_GetProgramInfoLog(program,sizeof log,NULL,log);gl_DeleteProgram(program);program=0;fail("Shader link: %s",log);}
    }
    if(vs)gl_DeleteShader(vs);
    if(fs)gl_DeleteShader(fs);
    return program;
}
static int texel_filter(gp_render_filter filter){
    return filter==GP_RENDER_BILINEAR?TEXEL_LINEAR:filter==GP_RENDER_NEAREST?TEXEL_NEAREST:TEXEL_MAGNIFIED;
}
/* GP_MSAA_TEXELS=0 leaves the code out, as a driver that refused it does. */
static int texels_wanted(int samples){
    const char *option=getenv("GP_MSAA_TEXELS");
    return texels.refused||(option&&!strcmp(option,"0"))?0:samples;
}
/* The world's program for this sample count and filter, and the surface programs with it.
 * A driver that refuses the texel code keeps today's programs, and says so. */
static int texels_open(const char *vertex,const char *fragment,const gp_render_options *o){
    const int samples=(int)o->msaa;
    char saved[sizeof r.error];memcpy(saved,r.error,sizeof saved);
    texels.vertex=vertex;texels.fragment=fragment;texels.samples=texels_wanted(samples);
    texels.filter=texel_filter(o->filter);texels.probes=o->anisotropy>1?(int)o->anisotropy:1;
    if(texels.samples!=samples&&!texels.refused)fprintf(stderr,"[native-render] GP_MSAA_TEXELS=0: MSAA smooths polygon edges only\n");
    GLuint program=scene_program(vertex,fragment);
    if(!program&&texels.samples){
        fprintf(stderr,"[native-render] MSAA smooths polygon edges only: %s\n",r.error);
        memcpy(r.error,saved,sizeof saved);while(gl_GetError()!=GL_NO_ERROR){}
        texels.samples=0;texels.refused=1;program=scene_program(vertex,fragment);
    }
    if(!program)return 0;
    r.program=program;scene_uniforms();
    gl_UseProgram(program);gl_Uniform1i(gl_GetUniformLocation(program,"image"),0);
    surface_open(vertex,fragment);
    return 1;
}
/* Between frames, on the game thread: another sample count or filter was chosen. */
static int texels_update(const gp_render_options *o){
    const int samples=texels_wanted((int)o->msaa);
    if(samples==texels.samples&&(!samples||(texel_filter(o->filter)==texels.filter&&(o->anisotropy>1?(int)o->anisotropy:1)==texels.probes)))return 1;
    surface_forget();gl_UseProgram(0);gl_DeleteProgram(r.program);r.program=0;
    haze.soft_program=0;haze.soft_set=0;memset(haze.uniforms,0,sizeof haze.uniforms);
    haze.last_mode=-1;haze.reveal_set=-1;
    return texels_open(texels.vertex,texels.fragment,o);
}
/* What one draw asks of the code. Letters, HUD art and other textures with
 * sampling of their own are left alone. */
static void texel_draw_state(const gp_render_material *m,uint32_t texture,int first){
    float state[3]={0,0,0};
    const image *t=r.textures+(texture&65535);
    if(r.info.samples&&texture&&m->hud_width<=0&&!t->fixed_sampling&&(texels.filter!=TEXEL_LINEAR||m->cutout)){
        state[0]=(float)(m->cutout?TEXEL_CUTOUT:m->blend==GP_BLEND_ALPHA||m->blend==GP_BLEND_ALPHA_ONE?TEXEL_WEIGHTED:TEXEL_PLAIN);
        state[1]=(float)t->width;state[2]=(float)t->height;
    }
    if(first||memcmp(state,texels.sent,sizeof state)){
        gl_Uniform3f(r.texel_uniform,state[0],state[1],state[2]);memcpy(texels.sent,state,sizeof state);
    }
}
