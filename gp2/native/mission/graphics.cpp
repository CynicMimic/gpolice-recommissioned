#include "shutter_shader.hpp"
#define GL_GLEXT_PROTOTYPES
#include "graphics.hpp"
#include "crash_log.hpp"
#include "../common/opengl_version.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>

// Official SMAA 1x (iryoku/smaa 71c806a, MIT; third_party/smaa), as in the
// first game's native_smaa.c: colour edge detection, blending weights and
// neighbourhood blending with the High preset.
#include "../../third_party/smaa/AreaTex.h"
#include "../../third_party/smaa/SearchTex.h"
#include "smaa_shader.inc"

#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace woj::mission {
using display::AntiAliasing;
using display::TextureFiltering;

Sampling sampling_for(TextureFiltering f) {
    switch(f) {
    case TextureFiltering::nearest: return {GL_NEAREST,GL_NEAREST,false,1};
    case TextureFiltering::bilinear_original: return {GL_LINEAR,GL_LINEAR,false,1};
    case TextureFiltering::bilinear_sharp: return {GL_LINEAR,GL_NEAREST,false,1};
    case TextureFiltering::trilinear: return {GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,1};
    case TextureFiltering::anisotropic2: return {GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,2};
    case TextureFiltering::anisotropic4: return {GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,4};
    }
    return {};
}

int set_vsync(bool on) {
    const int failed=SDL_GL_SetSwapInterval(on?1:0);
    const int interval=SDL_GL_GetSwapInterval();
    if(failed && on)
        std::fprintf(stderr,"[graphics] V-Sync: on was requested but is unavailable (%s); running with V-Sync off\n",SDL_GetError());
    else std::fprintf(stderr,"[graphics] V-Sync: %s (swap interval %d)\n",on?"on":"off",interval);
    return failed?0:interval;
}

void request_colour_depth() {
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE,8);SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,8);SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,8);
}

ColourDepth prepare_colour_output() {
    glDisable(GL_DITHER);
    ColourDepth c;
    SDL_GL_GetAttribute(SDL_GL_RED_SIZE,&c.red);SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE,&c.green);
    SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE,&c.blue);SDL_GL_GetAttribute(SDL_GL_ALPHA_SIZE,&c.alpha);
    std::fprintf(stderr,"[graphics] Colour: %d/%d/%d bits per channel%s, alpha %d; textures 8 bits per channel; dithering off\n",
                 c.red,c.green,c.blue,c.full()?" (32-bit)":" (below the 8 bits requested)",c.alpha);
    return c;
}

namespace {
bool has_extension(const char* name) {
    GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);
    auto get_stringi=reinterpret_cast<PFNGLGETSTRINGIPROC>(SDL_GL_GetProcAddress("glGetStringi"));
    if(get_stringi && count>0) {
        for(GLint i=0;i<count;++i)
            if(const auto* e=reinterpret_cast<const char*>(get_stringi(GL_EXTENSIONS,GLuint(i))); e && !std::strcmp(e,name))return true;
        return false;
    }
    while(glGetError()!=GL_NO_ERROR) {}
    return SDL_GL_ExtensionSupported(name);
}
}

namespace { int requested_gl_version=0; }
void select_opengl_version(int version) {
    requested_gl_version=version;
    graphics_diagnostic("renderer=opengl OpenGLVersion="+(version?std::to_string(version/10)+"."+std::to_string(version%10):"auto")+" actual=not-created feature_level=not-created");
}
void request_opengl_context() {
    const int v=requested_gl_version?requested_gl_version:14;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,v/10);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,v%10);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,v>=32?SDL_GL_CONTEXT_PROFILE_COMPATIBILITY:0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,0);
}
SDL_GLContext create_opengl_context(SDL_Window* window) {
    int w=0,h=0;SDL_GetWindowSize(window,&w,&h);
    const char* driver=SDL_GetCurrentVideoDriver();
    crash_window(std::to_string(w)+"x"+std::to_string(h)+" video="+(driver?driver:"uninitialized"));
    auto create=[&]() {
        auto context=SDL_GL_CreateContext(window);
        if(!context)throw std::runtime_error(std::string("Requested OpenGL context unavailable: ")+SDL_GetError()+"; choose OpenGLVersion=auto or a supported version");
        return context;
    };
    auto context=create();
    // A legacy (pre-profile) request can return a modern core-only context.
    // Ask that same driver version explicitly for compatibility before any
    // renderer resources exist. Keep the selected feature ceiling unchanged.
    const auto* text=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major=0,minor=0;if(text)std::sscanf(text,"%d.%d",&major,&minor);
    if(requested_gl_version<32 && major*10+minor>=32) {
        GLint profile=0,flags=0;
        glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);glGetIntegerv(GL_CONTEXT_FLAGS,&flags);
        if(!(profile&GL_CONTEXT_COMPATIBILITY_PROFILE_BIT) || (flags&GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT)) {
            std::fprintf(stderr,"[graphics-context] Legacy request returned OpenGL %d.%d profile mask 0x%x flags 0x%x; retrying explicit compatibility\n",major,minor,unsigned(profile),unsigned(flags));
            SDL_GL_DeleteContext(context);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,major);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,minor);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,0);
            context=create();
        }
    }
    try {validate_opengl_context();}
    catch(...) {SDL_GL_DeleteContext(context);throw;}
    return context;
}
void validate_opengl_context() {
    const auto* v=reinterpret_cast<const char*>(glGetString(GL_VERSION));int major=0,minor=0;
    if(v)std::sscanf(v,"%d.%d",&major,&minor);
    const int actual=major*10+minor,effective=requested_gl_version?std::min(actual,requested_gl_version):actual;
    const auto* vendor=reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const auto* gpu=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const auto* video=SDL_GetCurrentVideoDriver();
    const auto* audio=SDL_GetCurrentAudioDriver();
    SDL_version sdl;SDL_GetVersion(&sdl);
    graphics_diagnostic("renderer=opengl OpenGLVersion="+(requested_gl_version?std::to_string(requested_gl_version/10)+"."+std::to_string(requested_gl_version%10):"auto")+" actual="+(v?v:"unknown")+" feature_level="+std::to_string(effective/10)+"."+std::to_string(effective%10)+" support_tier="+gp_gl_tier_name(effective)
        +" gpu_vendor="+(vendor?vendor:"unknown")+" gpu_renderer="+(gpu?gpu:"unknown")+" SDL="+std::to_string(sdl.major)+"."+std::to_string(sdl.minor)+"."+std::to_string(sdl.patch)
        +" video="+(video?video:"uninitialized")+" audio="+(audio?audio:"uninitialized"));
    if(actual<(requested_gl_version?requested_gl_version:14))throw std::runtime_error("Driver did not supply the requested OpenGL version; choose OpenGLVersion=auto or a supported version");
    if(actual>=30) {
        GLint flags=0;glGetIntegerv(GL_CONTEXT_FLAGS,&flags);
        if(flags&GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT)throw std::runtime_error("This renderer requires deprecated compatibility functions; received a forward-compatible context");
        if(actual>=32) {
            GLint profile=0;glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);
            if(!(profile&GL_CONTEXT_COMPATIBILITY_PROFILE_BIT))throw std::runtime_error("A compatibility context is required; select OpenGLVersion=auto, 3.0 or 3.2+ on this driver");
        } else if(actual==31 && !SDL_GL_ExtensionSupported("GL_ARB_compatibility"))throw std::runtime_error("OpenGL 3.1 requires GL_ARB_compatibility; select auto, 3.0 or 3.2+");
    }
}
GraphicsCaps query_caps() {
    GraphicsCaps c;
    while(glGetError()!=GL_NO_ERROR) {}
    if(const auto* v=reinterpret_cast<const char*>(glGetString(GL_VERSION))) {
        c.version=v;std::sscanf(v,"%d.%d",&c.major,&c.minor);
    }
    if(const auto* r=reinterpret_cast<const char*>(glGetString(GL_RENDERER)))c.renderer=r;
    int effective=c.major*10+c.minor;
    if(requested_gl_version)effective=std::min(effective,requested_gl_version);
    c.major=effective/10;c.minor=effective%10;
    if(effective==20) {
        // GLSL 1.10 is core in GL 2.0. Some drivers compile it correctly but
        // cannot report a language string at precisely this feature level.
        c.glsl_major=1;c.glsl_minor=10;
    } else if(effective>20) {
        if(const auto* s=reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)))
            std::sscanf(s,"%d.%d",&c.glsl_major,&c.glsl_minor);
    }
    if(requested_gl_version) {
        const int glsl=std::min(c.glsl_major*100+c.glsl_minor,gp_gl_version_glsl(effective));
        c.glsl_major=glsl/100;c.glsl_minor=glsl%100;
    }
    glGetIntegerv(GL_STENCIL_BITS,&c.stencil_bits);
    c.scene_shaders=c.major>=2 && c.glsl_major*100+c.glsl_minor>=110;
    c.crisp_sampling=c.scene_shaders && c.glsl_major*100+c.glsl_minor>=130;
    // Atmospheric haze needs about 170 native fragment instructions (R500,
    // Mesa 22.3). Drivers link longer programs and substitute a dummy shader
    // without reporting it (R300/R400 allow 64), so the native limit decides
    // (docs/GRAPHICS-SETUP.md#shader-limits).
    if(c.scene_shaders && has_extension("GL_ARB_fragment_program")) {
        using ProgramIv=void (APIENTRY*)(GLenum,GLenum,GLint*);
        if(const auto program_iv=reinterpret_cast<ProgramIv>(SDL_GL_GetProcAddress("glGetProgramivARB")))
            program_iv(0x8804 /* GL_FRAGMENT_PROGRAM_ARB */,0x880E /* native ALU instructions */,&c.fragment_alu);
        while(glGetError()!=GL_NO_ERROR) {}
    }
    c.atmosphere_shaders=c.scene_shaders && (c.fragment_alu<=0 || c.fragment_alu>=512);
    const bool gl30=c.major>=3;
    c.framebuffers=gl30 || (!requested_gl_version && has_extension("GL_ARB_framebuffer_object"));
    c.post_processing=gl30 && c.crisp_sampling;
    c.geometry_shaders=(c.major>3 || (c.major==3 && c.minor>=2)) && (c.glsl_major>1 || (c.glsl_major==1 && c.glsl_minor>=50));
    if(c.framebuffers) {glGetIntegerv(GL_MAX_SAMPLES,&c.max_samples);}
    if(has_extension("GL_EXT_texture_filter_anisotropic") || has_extension("GL_ARB_texture_filter_anisotropic"))
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&c.max_anisotropy);
    while(glGetError()!=GL_NO_ERROR) {}
    return c;
}

#define WOJ_GL_FUNCTIONS(X) \
    X(PFNGLGENFRAMEBUFFERSPROC,GenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC,BindFramebuffer) \
    X(PFNGLDELETEFRAMEBUFFERSPROC,DeleteFramebuffers) X(PFNGLFRAMEBUFFERTEXTURE2DPROC,FramebufferTexture2D) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC,FramebufferRenderbuffer) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC,CheckFramebufferStatus) \
    X(PFNGLGENRENDERBUFFERSPROC,GenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC,BindRenderbuffer) \
    X(PFNGLDELETERENDERBUFFERSPROC,DeleteRenderbuffers) X(PFNGLRENDERBUFFERSTORAGEPROC,RenderbufferStorage) \
    X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC,RenderbufferStorageMultisample) \
    X(PFNGLGETRENDERBUFFERPARAMETERIVPROC,GetRenderbufferParameteriv) X(PFNGLBLITFRAMEBUFFERPROC,BlitFramebuffer) \
    X(PFNGLACTIVETEXTUREPROC,ActiveTexture)
#define WOJ_SHADER_FUNCTIONS(X) \
    X(PFNGLCREATESHADERPROC,CreateShader) X(PFNGLSHADERSOURCEPROC,ShaderSource) X(PFNGLCOMPILESHADERPROC,CompileShader) \
    X(PFNGLGETSHADERIVPROC,GetShaderiv) X(PFNGLGETSHADERINFOLOGPROC,GetShaderInfoLog) X(PFNGLDELETESHADERPROC,DeleteShader) \
    X(PFNGLCREATEPROGRAMPROC,CreateProgram) X(PFNGLATTACHSHADERPROC,AttachShader) X(PFNGLLINKPROGRAMPROC,LinkProgram) \
    X(PFNGLGETPROGRAMIVPROC,GetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC,GetProgramInfoLog) X(PFNGLUSEPROGRAMPROC,UseProgram) \
    X(PFNGLDELETEPROGRAMPROC,DeleteProgram) X(PFNGLGETUNIFORMLOCATIONPROC,GetUniformLocation) \
    X(PFNGLUNIFORM1IPROC,Uniform1i) X(PFNGLUNIFORM4FPROC,Uniform4f)
#define WOJ_SMAA_FUNCTIONS(X) WOJ_SHADER_FUNCTIONS(X) \
    X(PFNGLGENVERTEXARRAYSPROC,GenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC,BindVertexArray) \
    X(PFNGLDELETEVERTEXARRAYSPROC,DeleteVertexArrays)
#define WOJ_BLOOM_FUNCTIONS(X) \
    X(PFNGLDRAWBUFFERSPROC,DrawBuffers) X(PFNGLUNIFORM1FPROC,Uniform1f) X(PFNGLUNIFORM2FPROC,Uniform2f)

struct SceneTarget::Impl {
#define DECLARE(type,name) type name=nullptr;
    WOJ_GL_FUNCTIONS(DECLARE)
    WOJ_SMAA_FUNCTIONS(DECLARE)
    WOJ_BLOOM_FUNCTIONS(DECLARE)
#undef DECLARE
    // A framebuffer with a colour texture (single-sample) or renderbuffer
    // (multisample) and, when the scene is drawn into it, a depth renderbuffer.
    struct Target {
        GLuint framebuffer=0, colour_texture=0, colour_buffer=0, depth=0, motion_attachment=0;
        int w=0, h=0, samples=0;
    };
    Target scene, resolved, edges, weights, velocity, quarter_max, tile_max, neighbour_max;
    struct HistoryFrame {Target image; double time=-1;};
    static constexpr int history_count=12;
    std::array<HistoryFrame,history_count> history{};
    Target history_scratch;
    std::array<int,12> history_view{};
    std::array<GLuint,6> history_taps{};
    std::array<float,3> history_fraction{};
    PFNGLBINDIMAGETEXTUREPROC BindImageTexture=nullptr;
    PFNGLMEMORYBARRIERPROC MemoryBarrier=nullptr;
    bool direct_history=false;
    GLint leading_tap=-1,history_metrics=-1;
    GLuint history_program=0;
    GLint fraction_location=-1;
    int newest=-1,write_slot=-1,dense_frames=0;
    bool history_ready=false,history_failed=false;
    double last_present=-1;
    Target& sharp_target(){return write_slot==history_count?history_scratch:history[write_slot].image;}
    GLuint shutter=0,maximum=0,velocity_ms=0;
    bool recording_motion=false;
    int motion_w=0,motion_h=0;
    GLint shutter_metrics=-1,scene_rect=-1,middle_time=-1,viewport_scale=-1,reduction_stage=-1,viewport_pixels=-1;
    GLuint program[3]{}, vao=0, area=0, search=0;
    GLint metrics[3]{};
    int width=0, height=0;
    bool smaa=false;

    // Bloom (docs/BLOOM.md): the emission attachment (a multisample
    // renderbuffer with MSAA, else a texture on the resolved target), its
    // single-sample copy, two half-resolution work textures and the program.
    GLuint emission_ms=0, emission=0, emission_fbo=0, work[2]{}, work_fbo[2]{}, blur=0;
    GLint blur_step=-1, blur_mode=-1, blur_gain=-1;
    int bloom_w=0, bloom_h=0, bloom_samples=-1;
    bool bloom_on=false;   // the emission attachment is in use this frame
    int interface_region[4]{};   // the interface pass's region, x0 y0 x1 y1

    bool load(bool with_shaders) {
        bool ok=true;
#define LOAD(type,name) name=reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));ok=ok && name;
        WOJ_GL_FUNCTIONS(LOAD)
        if(with_shaders) {WOJ_SMAA_FUNCTIONS(LOAD) WOJ_BLOOM_FUNCTIONS(LOAD)}
#undef LOAD
        return ok;
    }
    void drop(Target& t) {
        if(t.framebuffer)DeleteFramebuffers(1,&t.framebuffer);
        if(t.colour_texture)glDeleteTextures(1,&t.colour_texture);
        if(t.colour_buffer)DeleteRenderbuffers(1,&t.colour_buffer);
        if(t.depth)DeleteRenderbuffers(1,&t.depth);
        t=Target{};
    }
    // Allocates exactly `samples` samples or reports what the driver gave instead.
    std::string make(Target& t,int w,int h,int samples,bool depth,GLenum format=GL_RGBA8) {
        if(t.framebuffer && t.w==w && t.h==h && t.samples==samples)return {};
        drop(t);
        GenFramebuffers(1,&t.framebuffer);BindFramebuffer(GL_FRAMEBUFFER,t.framebuffer);
        auto storage=[&](GLuint& buffer,GLenum format) {
            GenRenderbuffers(1,&buffer);BindRenderbuffer(GL_RENDERBUFFER,buffer);
            if(samples)RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,format,w,h);
            else RenderbufferStorage(GL_RENDERBUFFER,format,w,h);
            GLint actual=0;GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
            return int(actual);
        };
        int got=samples;
        if(samples) {
            got=storage(t.colour_buffer,GL_RGBA8);
            FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,t.colour_buffer);
        } else {
            glGenTextures(1,&t.colour_texture);glBindTexture(GL_TEXTURE_2D,t.colour_texture);
            const bool normalized=format==GL_RGBA8 || format==GL_RG8;
            const GLint filter=normalized?GL_LINEAR:GL_NEAREST;
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format==GL_RG8?GL_RG:GL_RGBA,normalized?GL_UNSIGNED_BYTE:GL_FLOAT,nullptr);
            glBindTexture(GL_TEXTURE_2D,0);
            FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t.colour_texture,0);
        }
        if(depth) {
            const int d=storage(t.depth,GL_DEPTH24_STENCIL8);
            if(samples && d!=got)got=-1;
            FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,t.depth);
        }
        BindRenderbuffer(GL_RENDERBUFFER,0);
        const GLenum status=CheckFramebufferStatus(GL_FRAMEBUFFER);
        BindFramebuffer(GL_FRAMEBUFFER,0);
        if(got!=samples) {
            drop(t);
            return got<0 ? "the driver gave the colour and depth buffers different sample counts"
                         : "the driver allocated "+std::to_string(got)+" samples when "+std::to_string(samples)+" were requested";
        }
        if(status!=GL_FRAMEBUFFER_COMPLETE) {
            drop(t);
            char text[32];std::snprintf(text,sizeof text,"0x%04x",status);
            return std::string("the offscreen framebuffer is incomplete (status ")+text+")";
        }
        t.w=w;t.h=h;t.samples=samples;
        return {};
    }
    GLuint compile(GLenum type,const std::vector<const char*>& parts,std::string& error) {
        const GLuint shader=CreateShader(type);
        ShaderSource(shader,GLsizei(parts.size()),parts.data(),nullptr);CompileShader(shader);
        GLint ok=0;GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok) {
            char log[1024]={};GetShaderInfoLog(shader,sizeof log,nullptr,log);
            error=std::string("SMAA shader: ")+log;DeleteShader(shader);return 0;
        }
        return shader;
    }
    GLuint link(const char* fragment,std::string& error,bool include_smaa=true,bool direct=false) {
        // A full-drawable triangle from gl_VertexID; no vertex arrays are read.
        static const char* vertex="#version 130\nout vec2 texcoord;\n"
            "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);texcoord=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";
        static const char* prefix="#define SMAA_GLSL_3 1\n#define SMAA_PRESET_HIGH 1\n"
            "#define SMAA_RT_METRICS metrics\nuniform vec4 metrics;\nin vec2 texcoord;\n";
        const GLuint vs=compile(GL_VERTEX_SHADER,{vertex},error);
        const char* version=direct?"#version 420 core\n#define DIRECT_HISTORY 1\n":"#version 130\n";
        const GLuint fs=!vs?0:include_smaa?compile(GL_FRAGMENT_SHADER,{version,prefix,smaa_shader_source,fragment},error):
            compile(GL_FRAGMENT_SHADER,{version,fragment},error);
        if(!vs || !fs) {if(vs)DeleteShader(vs);if(fs)DeleteShader(fs);return 0;}
        const GLuint p=CreateProgram();AttachShader(p,vs);AttachShader(p,fs);LinkProgram(p);
        DeleteShader(vs);DeleteShader(fs);
        GLint ok=0;GetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok) {
            char log[1024]={};GetProgramInfoLog(p,sizeof log,nullptr,log);
            error=std::string("SMAA program: ")+log;DeleteProgram(p);return 0;
        }
        return p;
    }
    static void lookup(GLuint& id,GLenum internal,int w,int h,GLenum format,const void* data,bool linear) {
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,internal,w,h,0,format,GL_UNSIGNED_BYTE,data);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        glBindTexture(GL_TEXTURE_2D,0);
    }
    std::string open_smaa() {
        static const char* fragment[]={
            "uniform sampler2D colorTex;out vec4 outColor;void main(){vec4 o[3];SMAAEdgeDetectionVS(texcoord,o);"
            "outColor=vec4(SMAAColorEdgeDetectionPS(texcoord,o,colorTex),0.0,0.0);}\n",
            "uniform sampler2D edgesTex;uniform sampler2D areaTex;uniform sampler2D searchTex;out vec4 outColor;"
            "void main(){vec2 p;vec4 o[3];SMAABlendingWeightCalculationVS(texcoord,p,o);"
            "outColor=SMAABlendingWeightCalculationPS(texcoord,p,o,edgesTex,areaTex,searchTex,vec4(0.0));}\n",
            "uniform sampler2D colorTex;uniform sampler2D blendTex;out vec4 outColor;void main(){vec4 o;"
            "SMAANeighborhoodBlendingVS(texcoord,o);outColor=SMAANeighborhoodBlendingPS(texcoord,o,colorTex,blendTex);}\n"};
        static const char* samplers[3][3]={{"colorTex",nullptr,nullptr},{"edgesTex","areaTex","searchTex"},{"colorTex","blendTex",nullptr}};
        std::string error;
        for(int i=0;i<3;++i) {
            if(!(program[i]=link(fragment[i],error)))return error;
            UseProgram(program[i]);
            for(int s=0;s<3;++s)if(samplers[i][s])Uniform1i(GetUniformLocation(program[i],samplers[i][s]),s);
            metrics[i]=GetUniformLocation(program[i],"metrics");
        }
        UseProgram(0);
        GenVertexArrays(1,&vao);
        lookup(area,GL_RG8,AREATEX_WIDTH,AREATEX_HEIGHT,GL_RG,areaTexBytes,true);
        lookup(search,GL_R8,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,GL_RED,searchTexBytes,false);
        if(const GLenum e=glGetError();e!=GL_NO_ERROR) {
            char text[48];std::snprintf(text,sizeof text,"SMAA lookup textures failed (0x%04x)",e);return text;
        }
        smaa=true;
        return {};
    }
    static void float_texture(GLuint& id,int w,int h) {
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        // RGB floating storage, as the first game: source alpha still supplies blend factors.
        glTexImage2D(GL_TEXTURE_2D,0,GL_R11F_G11F_B10F,w,h,0,GL_RGB,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,0);
    }
    void drop_bloom_targets() {
        if(emission_ms)DeleteRenderbuffers(1,&emission_ms);
        if(emission)glDeleteTextures(1,&emission);
        if(emission_fbo)DeleteFramebuffers(1,&emission_fbo);
        for(int i=0;i<2;++i) {if(work[i])glDeleteTextures(1,&work[i]);if(work_fbo[i])DeleteFramebuffers(1,&work_fbo[i]);work[i]=work_fbo[i]=0;}
        emission_ms=emission=emission_fbo=0;bloom_w=bloom_h=0;bloom_samples=-1;
    }
    // The first game's blur program (bloom_pass.inc): mode 1 is one axis of a
    // 5-tap linear-sampled Gaussian, mode 2 the capped composite.
    std::string open_bloom() {
        static const char* vertex="#version 130\nout vec2 uv;\n"
            "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";
        static const char* fragment="#version 130\nin vec2 uv;out vec4 colour;uniform sampler2D source;"
            "uniform vec2 step_size;uniform int mode;uniform float gain;\n"
            "vec3 tap(vec2 p){return texture(source,clamp(p,vec2(0.0),vec2(1.0))).rgb;}\n"
            "void main(){vec3 c;\n"
            " if(mode==1){c=tap(uv)*0.227027;c+=(tap(uv+step_size*1.384615)+tap(uv-step_size*1.384615))*0.316216;"
            "c+=(tap(uv+step_size*3.230769)+tap(uv-step_size*3.230769))*0.070270;}\n"
            " else c=min(tap(uv)*gain,vec3(0.20));\n"
            " colour=vec4(c,1.0);}\n";
        auto compile=[&](GLenum type,const char* source,std::string& error)->GLuint {
            const GLuint shader=CreateShader(type);ShaderSource(shader,1,&source,nullptr);CompileShader(shader);
            GLint ok=0;GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok) {char log[1024]={};GetShaderInfoLog(shader,sizeof log,nullptr,log);error=std::string("bloom shader: ")+log;DeleteShader(shader);return 0;}
            return shader;
        };
        std::string error;
        const GLuint vs=compile(GL_VERTEX_SHADER,vertex,error);
        const GLuint fs=vs?compile(GL_FRAGMENT_SHADER,fragment,error):0;
        if(!vs || !fs) {if(vs)DeleteShader(vs);return error;}
        blur=CreateProgram();AttachShader(blur,vs);AttachShader(blur,fs);LinkProgram(blur);
        DeleteShader(vs);DeleteShader(fs);
        GLint ok=0;GetProgramiv(blur,GL_LINK_STATUS,&ok);
        if(!ok) {char log[1024]={};GetProgramInfoLog(blur,sizeof log,nullptr,log);return std::string("bloom program: ")+log;}
        UseProgram(blur);Uniform1i(GetUniformLocation(blur,"source"),0);
        blur_step=GetUniformLocation(blur,"step_size");blur_mode=GetUniformLocation(blur,"mode");blur_gain=GetUniformLocation(blur,"gain");
        UseProgram(0);
        if(!vao)GenVertexArrays(1,&vao);
        return {};
    }
    // Allocates the emission storage for a w x h scene with `samples` and
    // attaches it to the framebuffer the scene is drawn into.
    std::string bloom_targets(int w,int h,int samples,GLuint scene_framebuffer) {
        if(bloom_w!=w || bloom_h!=h || bloom_samples!=samples) {
            drop_bloom_targets();
            float_texture(emission,w,h);
            GenFramebuffers(1,&emission_fbo);BindFramebuffer(GL_FRAMEBUFFER,emission_fbo);
            FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,emission,0);
            if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return "the emission target is incomplete";
            for(int i=0;i<2;++i) {
                float_texture(work[i],(w+1)/2,(h+1)/2);
                GenFramebuffers(1,&work_fbo[i]);BindFramebuffer(GL_FRAMEBUFFER,work_fbo[i]);
                FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,work[i],0);
                if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return "the blur target is incomplete";
            }
            if(samples) {
                GenRenderbuffers(1,&emission_ms);BindRenderbuffer(GL_RENDERBUFFER,emission_ms);
                RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_R11F_G11F_B10F,w,h);
                GLint actual=0;GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
                BindRenderbuffer(GL_RENDERBUFFER,0);
                if(actual!=samples)return "the emission target cannot have the scene's "+std::to_string(samples)+" samples";
            }
            bloom_w=w;bloom_h=h;bloom_samples=samples;
        }
        BindFramebuffer(GL_FRAMEBUFFER,scene_framebuffer);
        if(samples)FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_RENDERBUFFER,emission_ms);
        else FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,emission,0);
        if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return "the scene target with emission is incomplete";
        return {};
    }
    void blur_pass(GLuint target,GLuint source,int mode,float dx,float dy,int w,int h) {
        BindFramebuffer(GL_FRAMEBUFFER,target);
        glViewport(0,0,w,h);
        ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,source);
        Uniform1i(blur_mode,mode);Uniform2f(blur_step,dx,dy);
        glDrawArrays(GL_TRIANGLES,0,3);
    }
    // Resolves the emission, blurs it at half resolution and adds the capped
    // halo to the resolved scene colour (the first game's bloom_composite).
    void bloom_composite(int strength) {
        const int w=width,h=height;
        if(samples_of_scene()) {
            BindFramebuffer(GL_READ_FRAMEBUFFER,scene.framebuffer);glReadBuffer(GL_COLOR_ATTACHMENT1);
            BindFramebuffer(GL_DRAW_FRAMEBUFFER,emission_fbo);
            BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
            BindFramebuffer(GL_READ_FRAMEBUFFER,scene.framebuffer);glReadBuffer(GL_COLOR_ATTACHMENT0);
        }
        blur_and_add(resolved.framebuffer,strength);
        glDisable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    // Blurs the single-sample emission texture at half resolution and adds
    // min(blur x strength / 100, 0.20) to `destination` (0: the window).
    // region (interface pass): x0, y0, x1, y1 in full-resolution pixels; each
    // pass is scissored to what the next one reads, so the result inside it
    // is the unbounded result and nothing outside it is touched.
    void blur_and_add(GLuint destination,int strength,const int* region=nullptr) {
        const int w=width,h=height;
        const float radius=1.4f*std::max(.5f,h/1080.f);
        // Farthest a tap reaches, in full-resolution pixels, with the
        // bilinear footprint of the half-resolution texels.
        const int reach=int(std::ceil(3.231f*radius))+4;
        const int hw=(w+1)/2,hh=(h+1)/2;
        auto scissor=[&](int x0,int y0,int x1,int y1,int sw,int sh) {
            x0=std::clamp(x0,0,sw);y0=std::clamp(y0,0,sh);x1=std::clamp(x1,0,sw);y1=std::clamp(y1,0,sh);
            glEnable(GL_SCISSOR_TEST);glScissor(x0,y0,std::max(0,x1-x0),std::max(0,y1-y0));
        };
        UseProgram(blur);BindVertexArray(vao);
        // Radius in drawable pixels: 1.4 times the height over 1080, at least 0.7.
        if(region)scissor((region[0])/2-2,(region[1]-reach)/2-2,(region[2]+1)/2+2,(region[3]+reach+1)/2+2,hw,hh);
        blur_pass(work_fbo[0],emission,1,radius/w,0,hw,hh);
        if(region)scissor(region[0]/2-2,region[1]/2-2,(region[2]+1)/2+2,(region[3]+1)/2+2,hw,hh);
        blur_pass(work_fbo[1],work[0],1,0,radius/h,hw,hh);
        BindFramebuffer(GL_FRAMEBUFFER,destination);
        if(destination) {const GLenum colour=GL_COLOR_ATTACHMENT0;DrawBuffers(1,&colour);}
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
        Uniform1f(blur_gain,strength/100.f);
        if(region)scissor(region[0],region[1],region[2],region[3],w,h);
        blur_pass(destination,work[1],2,0,0,w,h);
        if(region)glDisable(GL_SCISSOR_TEST);
        ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,0);
        UseProgram(0);BindVertexArray(0);
    }
    int samples_of_scene() const {return scene.framebuffer?scene.samples:0;}
    void close() {
        if(BindFramebuffer)BindFramebuffer(GL_FRAMEBUFFER,0);
        if(DeleteFramebuffers) {drop_bloom_targets();if(blur && DeleteProgram)DeleteProgram(blur);blur=0;}
        if(DeleteFramebuffers) {
            for(auto& frame:history)drop(frame.image);
            drop(history_scratch);
            if(history_program)DeleteProgram(history_program);
            history_program=0;
            drop(velocity);drop(quarter_max);drop(tile_max);drop(neighbour_max);
            if(maximum)DeleteProgram(maximum);
            maximum=0;
            if(velocity_ms)DeleteRenderbuffers(1,&velocity_ms);
            if(shutter)DeleteProgram(shutter);
            velocity_ms=shutter=0;motion_w=motion_h=0;recording_motion=false;
            drop(scene);drop(resolved);drop(edges);drop(weights);}
        for(auto& p:program)if(p && DeleteProgram)DeleteProgram(p),p=0;
        if(vao && DeleteVertexArrays)DeleteVertexArrays(1,&vao);
        if(area)glDeleteTextures(1,&area);
        if(search)glDeleteTextures(1,&search);
        vao=area=search=0;
    }
    void smaa_pass(int i,GLuint target,std::initializer_list<GLuint> inputs) {
        BindFramebuffer(GL_FRAMEBUFFER,target);
        if(target && i==0) {glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);}
        UseProgram(program[i]);
        Uniform4f(metrics[i],1.f/width,1.f/height,float(width),float(height));
        // Bind only this pass's inputs; never the texture attached to the target.
        GLenum unit=GL_TEXTURE0;
        for(const GLuint texture:inputs) {ActiveTexture(unit++);glBindTexture(GL_TEXTURE_2D,texture);}
        glDrawArrays(GL_TRIANGLES,0,3);
    }
};

// --- Scene shader: crisp anisotropic sampling and radial distance ----------
namespace {
SceneShader* active_scene=nullptr;
enum class PhosphorPass { none, mask, legacy };
PhosphorPass phosphor_pass=PhosphorPass::none;
const char* scene_vertex=
    "#version 130\n"
    "out vec3 eye_position;\n"
    "void main(){gl_Position=ftransform();gl_FrontColor=gl_Color;"
    "gl_TexCoord[0]=gl_TextureMatrix[0]*gl_MultiTexCoord0;"
    "vec4 e=gl_ModelViewMatrix*gl_Vertex;eye_position=e.xyz;"
    "gl_FogFragCoord=abs(e.z);}\n";
// The scene program without haze: exactly the source used before haze
// existed, so crisp sampling and the radial view depth draw the same pixels.
const char* scene_fragment=
    "#version 130\n"
    "uniform sampler2D image;uniform int textured;uniform float rgb_scale;uniform int fog;uniform ivec2 clamp_uv;\n"
    "uniform int crisp;uniform int radial;uniform vec3 anchor;\n"
    "in vec3 eye_position;\n"
    "float address(float c,int edge){return edge!=0?clamp(c,0.0,1.0):fract(c);}\n"
    "void main(){\n"
    " vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;\n"
    " vec2 dx=dFdx(uv),dy=dFdy(uv);\n"
    " if(textured!=0){\n"
    "  vec4 t;\n"
    "  if(crisp!=0){\n"
    "   ivec2 size=textureSize(image,0);vec2 sx=dx*vec2(size),sy=dy*vec2(size);\n"
    "   float a=dot(sx,sx),b=dot(sy,sy),k=dot(sx,sy);\n"
    "   float major=0.5*(a+b+sqrt((a-b)*(a-b)+4.0*k*k));\n"
    "   if(major<=1.0){ivec2 p=ivec2(floor(vec2(address(uv.x,clamp_uv.x),address(uv.y,clamp_uv.y))*vec2(size)));\n"
    "    t=texelFetch(image,clamp(p,ivec2(0),size-1),0);}\n"
    "   else t=textureGrad(image,uv,dx,dy);\n"
    "  } else t=texture(image,uv);\n"
    "  c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n"
    " }\n"
    " if(fog!=0){float d=radial!=0?length(eye_position-anchor):gl_FogFragCoord;\n"
    "  float f=clamp((gl_Fog.end-d)*gl_Fog.scale,0.0,1.0);c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);}\n"
    " gl_FragColor=c;\n"
    "}\n";
// [Graphics] Haze = atmospheric: the same program plus the world haze.
const char* scene_fragment_haze=
    "#version 130\n"
    "uniform sampler2D image;uniform int textured;uniform float rgb_scale;uniform int fog;uniform ivec2 clamp_uv;\n"
    "uniform int crisp;uniform int radial;uniform vec3 anchor;\n"
    "uniform int haze;uniform int sky;uniform int additive;uniform vec3 haze_colour;uniform vec3 haze_up;\n"
    "uniform float haze_camera_y;uniform float haze_base;uniform float haze_span;uniform float haze_density;uniform float haze_radius;\n"
    "in vec3 eye_position;\n"
    "float address(float c,int edge){return edge!=0?clamp(c,0.0,1.0):fract(c);}\n"
    // Integral of the height profile clamp((y-base)/span,0,1).
    "float profile(float y){float t=y-haze_base;if(t<=0.0)return 0.0;if(t<haze_span)return t*t/(2.0*haze_span);return 0.5*haze_span+t-haze_span;}\n"
    // Optical depth from the camera along unit direction d for length len.
    "float optical(vec3 d,float len){float y0=haze_camera_y,y1=y0+dot(haze_up,d)*len,dy=y1-y0;\n"
    " float mean=abs(dy)<1.0?clamp((y0-haze_base)/haze_span,0.0,1.0):(profile(y1)-profile(y0))/dy;return haze_density*len*mean;}\n"
    // Where the ray leaves the sphere of the view range around the anchor.
    "float horizon(vec3 d){float b=dot(d,anchor),c=dot(anchor,anchor)-haze_radius*haze_radius,q=b*b-c;return q<0.0?0.0:max(0.0,b+sqrt(q));}\n"
    // Static sub-code-value dither against RGB8 banding (as the first game).
    "float dither(){return (fract(sin(dot(gl_FragCoord.xy,vec2(12.9898,78.233)))*43758.5453)-0.5)/255.0;}\n"
    "void main(){\n"
    " if(sky!=0){vec3 d=normalize(eye_position);\n"
    "  gl_FragColor=vec4(haze_colour*(1.0-exp(-optical(d,horizon(d))))+dither(),1.0);return;}\n"
    " vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;\n"
    // Derivatives first, in uniform control flow (as C046 does).
    " vec2 dx=dFdx(uv),dy=dFdy(uv);\n"
    " if(textured!=0){\n"
    "  vec4 t;\n"
    "  if(crisp!=0){\n"
    "   ivec2 size=textureSize(image,0);vec2 sx=dx*vec2(size),sy=dy*vec2(size);\n"
    "   float a=dot(sx,sx),b=dot(sy,sy),k=dot(sx,sy);\n"
    // Largest singular value squared of the footprint: also catches oblique
    // minification when both screen-axis derivatives are below one texel.
    "   float major=0.5*(a+b+sqrt((a-b)*(a-b)+4.0*k*k));\n"
    "   if(major<=1.0){ivec2 p=ivec2(floor(vec2(address(uv.x,clamp_uv.x),address(uv.y,clamp_uv.y))*vec2(size)));\n"
    "    t=texelFetch(image,clamp(p,ivec2(0),size-1),0);}\n"
    "   else t=textureGrad(image,uv,dx,dy);\n"
    "  } else t=texture(image,uv);\n"
    "  c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n"
    " }\n"
    // Radial: straight-line distance from the anchor (the player's craft).
    " if(fog!=0){float d=radial!=0?length(eye_position-anchor):gl_FogFragCoord;\n"
    "  float f=clamp((gl_Fog.end-d)*gl_Fog.scale,0.0,1.0);\n"
    "  if(haze!=0){float len=length(eye_position);vec3 r=eye_position/max(len,0.001);\n"
    "   float t=exp(-optical(r,len)),back=1.0-exp(-optical(r,max(len,horizon(r))));\n"
    "   vec3 seen=additive!=0?c.rgb*t:c.rgb*t+haze_colour*(1.0-t);\n"
    "   c.rgb=mix(additive!=0?vec3(0.0):haze_colour*back,seen,f)+dither();}\n"
    "  else c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);}\n"
    " gl_FragColor=c;\n"
    "}\n";
}
// [Bloom] Enabled: the haze program with a second output, the emission
// (docs/BLOOM.md). Built from the haze source so both stay in step; with haze
// off its colour output is the haze program's with haze = 0.
static std::string bloom_fragment() {
    std::string text=scene_fragment_haze;
    auto rep=[&](const std::string& a,const std::string& b) {
        const auto at=text.find(a);
        if(at==std::string::npos || text.find(a,at+1)!=std::string::npos)throw std::logic_error("bloom shader source: "+a);
        text.replace(at,a.size(),b);
    };
    rep("uniform float haze_radius;\n",
        "uniform float haze_radius;\nuniform float emission_gain;uniform int emission_masked;uniform sampler2D emission_mask;uniform int ui_emission;\n");
    rep("  gl_FragColor=vec4(haze_colour*(1.0-exp(-optical(d,horizon(d))))+dither(),1.0);return;}\n",
        "  gl_FragData[0]=vec4(haze_colour*(1.0-exp(-optical(d,horizon(d))))+dither(),1.0);gl_FragData[1]=vec4(0.0,0.0,0.0,1.0);return;}\n");
    rep(" vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;\n"," vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;float peak=1.0,texel_alpha=1.0;\n");
    rep("  c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n",
        "  peak=max(t.r,max(t.g,t.b));texel_alpha=t.a;c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n");
    // The lit colour before fog; visibility through the fog and haze.
    rep(" if(fog!=0){float d=radial"," vec3 lit=c.rgb;float visible=1.0;\n if(fog!=0){float d=radial");
    rep("   float t=exp(-optical(r,len)),back=1.0-exp(-optical(r,max(len,horizon(r))));\n",
        "   float t=exp(-optical(r,len)),back=1.0-exp(-optical(r,max(len,horizon(r))));visible=f*t;\n");
    rep("  else c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);}\n","  else {c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);visible=f;}}\n");
    // The first game's emission: gate the texel's black floor (0.016..0.12),
    // then lit colour x gain x mask x visibility; alpha for the blending.
    rep(" gl_FragColor=c;\n}\n"," gl_FragData[0]=c;\n vec3 e=vec3(0.0);\n"
        // Interface pass: the first game's ui_emission gate on the shaded
        // colour's brightness and the texel's coverage.
        " if(emission_gain>0.0 && ui_emission!=0)e=lit*smoothstep(0.25,0.8,max(lit.r,max(lit.g,lit.b)))*smoothstep(0.55,0.95,texel_alpha)*emission_gain;\n"
        " else if(emission_gain>0.0){e=lit*smoothstep(0.016,0.12,peak)*visible*emission_gain;if(emission_masked!=0)e*=texture(emission_mask,uv).r;}\n"
        " gl_FragData[1]=vec4(e,c.a);\n}\n");
    return text;
}
struct SceneShader::Impl {
#define DECLARE(type,name) type name=nullptr;
    WOJ_SMAA_FUNCTIONS(DECLARE)
#undef DECLARE
    PFNGLACTIVETEXTUREPROC ActiveTexture=nullptr;
    PFNGLUNIFORM1FPROC Uniform1f=nullptr;
    PFNGLUNIFORM2IPROC Uniform2i=nullptr;
    PFNGLUNIFORM3FPROC Uniform3f=nullptr;
    PFNGLUNIFORMMATRIX4FVPROC UniformMatrix4fv=nullptr;
    PFNGLDISABLEIPROC Disablei=nullptr;
    GLint motion_matrix=-1,motion_mode=-1,sky_projection=-1;
    int motion=0;
    std::array<float,16> last_motion{};
    GLuint program=0;
    GLint textured=-1, scale=-1, fog=-1, clamp_uv=-1, anchor=-1, additive=-1;
    GLint haze=-1, sky=-1, haze_colour=-1, haze_up=-1, haze_camera_y=-1, haze_base=-1, haze_span=-1, haze_density=-1, haze_radius=-1;
    GLint emission_gain=-1, emission_masked=-1, ui_emission=-1;
    bool ui=false, ui_emitted=false; float ui_gain=0;   // interface bloom pass
    struct Emission { float gain=0; GLuint mask=0; };
    std::map<GLuint,Emission> emission;   // by GL texture name
    float emission_override=-1;
    struct State {int textured=-1, fog=-1, clamp_s=-1, clamp_t=-1, additive=-1; float scale=-1, gain=-1; GLuint mask=0;
        bool operator==(const State& o) const {return textured==o.textured && fog==o.fog && clamp_s==o.clamp_s && clamp_t==o.clamp_t &&
                                                      additive==o.additive && scale==o.scale && gain==o.gain && mask==o.mask;}};
    State state;
};
SceneShader::SceneShader() : impl_(std::make_unique<Impl>()) {}
SceneShader::~SceneShader() {
    if(active_scene==this)end();
    if(impl_->program && impl_->DeleteProgram)impl_->DeleteProgram(impl_->program);
}
// Keep haze/radial equations shared. GLSL 1.10 uses the driver's sampler;
// integer texel fetches for exact crisp magnification need the 1.30 path.
static std::string scene_legacy_glsl(const char* source) {
    std::string s(source);
    auto replace=[&](const std::string& a,const std::string& b){
        for(size_t p=0;(p=s.find(a,p))!=std::string::npos;p+=b.size())s.replace(p,a.size(),b);
    };
    replace("#version 130","#version 110");
    replace("out vec3 eye_position;","varying vec3 eye_position;");
    replace("in vec3 eye_position;","varying vec3 eye_position;");
    const auto start=s.find("  if(crisp!=0){");
    if(start!=std::string::npos){
        const std::string end="  } else t=texture(image,uv);";const auto last=s.find(end,start);
        if(last==std::string::npos)throw std::logic_error("GLSL 1.10 sampling block changed");
        s.replace(start,last+end.size()-start,"  t=texture2D(image,uv);");
    }
    return s;
}
std::unique_ptr<SceneShader> SceneShader::create(const GraphicsCaps& caps,Features features,std::string& why) {
    if(!caps.scene_shaders) {
        why="the scene shader needs GLSL 1.10; this context is "+caps.version;return nullptr;
    }
    std::unique_ptr<SceneShader> s(new SceneShader);
    s->features_=features;
    auto& m=*s->impl_;
    bool ok=true;
#define LOAD(type,name) m.name=reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));ok=ok && m.name;
    WOJ_SHADER_FUNCTIONS(LOAD)
    LOAD(PFNGLUNIFORM1FPROC,Uniform1f)
    LOAD(PFNGLUNIFORM2IPROC,Uniform2i)
    LOAD(PFNGLUNIFORM3FPROC,Uniform3f)
    LOAD(PFNGLACTIVETEXTUREPROC,ActiveTexture)
#undef LOAD
    if(!ok) {why="a required OpenGL shader function is missing";return nullptr;}
    auto compile=[&](GLenum type,const char* source)->GLuint {
        const GLuint shader=m.CreateShader(type);m.ShaderSource(shader,1,&source,nullptr);m.CompileShader(shader);
        GLint good=0;m.GetShaderiv(shader,GL_COMPILE_STATUS,&good);
        if(!good) {char log[1024]={};m.GetShaderInfoLog(shader,sizeof log,nullptr,log);why=std::string("scene shader: ")+log;m.DeleteShader(shader);return 0;}
        return shader;
    };
    const bool gl120=!caps.crisp_sampling;
    std::string vertex_source=gl120?scene_legacy_glsl(scene_vertex):scene_vertex;
    const std::string bloom_source=features.bloom?bloom_fragment():std::string();
    const char* fragment=features.bloom?bloom_source.c_str():features.haze?scene_fragment_haze:scene_fragment;
    std::string fragment_source=gl120?scene_legacy_glsl(fragment):fragment;
    if(features.motion) {
        m.UniformMatrix4fv=reinterpret_cast<PFNGLUNIFORMMATRIX4FVPROC>(SDL_GL_GetProcAddress("glUniformMatrix4fv"));
        m.Disablei=reinterpret_cast<PFNGLDISABLEIPROC>(SDL_GL_GetProcAddress("glDisablei"));
        if(!m.UniformMatrix4fv || !m.Disablei){why="motion vector functions unavailable";return nullptr;}
        vertex_source.insert(vertex_source.find("void main"),"uniform mat4 pastEye;uniform vec4 skyFrustum;uniform int motionMode;out vec3 currentClip,pastClip;\n");
        vertex_source.insert(vertex_source.rfind('}'),R"GLSL(
           currentClip=gl_Position.xyw;pastClip=currentClip;
           if(motionMode==1){pastClip=(gl_ProjectionMatrix*(pastEye*e)).xyw;}
           if(motionMode==3){
               vec3 ray=vec3((currentClip.xy/currentClip.z+skyFrustum.zw)/skyFrustum.xy,-1.0);
               vec3 past=mat3(pastEye)*ray;
               pastClip=vec3(skyFrustum.xy*past.xy+skyFrustum.zw*past.z,-past.z);
           }
        )GLSL");
        fragment_source.insert(fragment_source.find("void main"),"uniform int motionMode;in vec3 currentClip,pastClip;\n");
        if(!features.bloom)for(size_t i=0;(i=fragment_source.find("gl_FragColor",i))!=std::string::npos;)
            fragment_source.replace(i,12,"gl_FragData[0]");
        fragment_source.insert(fragment_source.find('{',fragment_source.find("void main"))+1,R"GLSL(
            vec2 velocity=vec2(0);
            if((motionMode==1 || motionMode==3) && pastClip.z>0.01 && currentClip.z>0.01)
                velocity=clamp(0.5*(currentClip.xy/currentClip.z-pastClip.xy/pastClip.z),vec2(-0.5),vec2(0.5));
            gl_FragData[2]=vec4(velocity,motionMode==1?log2(max(2.0,currentClip.z)):32.0,motionMode==2?0.0:1.0);
        )GLSL");
    }
    const GLuint vs=compile(GL_VERTEX_SHADER,vertex_source.c_str());
    const GLuint fs=vs?compile(GL_FRAGMENT_SHADER,fragment_source.c_str()):0;
    if(!vs || !fs) {if(vs)m.DeleteShader(vs);return nullptr;}
    m.program=m.CreateProgram();m.AttachShader(m.program,vs);m.AttachShader(m.program,fs);m.LinkProgram(m.program);
    m.DeleteShader(vs);m.DeleteShader(fs);
    GLint linked=0;m.GetProgramiv(m.program,GL_LINK_STATUS,&linked);
    if(!linked) {char log[1024]={};m.GetProgramInfoLog(m.program,sizeof log,nullptr,log);why=std::string("scene program: ")+log;return nullptr;}
    m.UseProgram(m.program);
    if(features.motion) {
        m.motion_matrix=m.GetUniformLocation(m.program,"pastEye");
        m.motion_mode=m.GetUniformLocation(m.program,"motionMode");
        m.sky_projection=m.GetUniformLocation(m.program,"skyFrustum");
    }
    m.Uniform1i(m.GetUniformLocation(m.program,"image"),0);
    m.Uniform1i(m.GetUniformLocation(m.program,"crisp"),features.crisp?1:0);
    m.Uniform1i(m.GetUniformLocation(m.program,"radial"),features.radial?1:0);
    m.textured=m.GetUniformLocation(m.program,"textured");m.scale=m.GetUniformLocation(m.program,"rgb_scale");
    m.fog=m.GetUniformLocation(m.program,"fog");m.clamp_uv=m.GetUniformLocation(m.program,"clamp_uv");
    m.anchor=m.GetUniformLocation(m.program,"anchor");
    m.Uniform3f(m.anchor,0,0,0);
    m.additive=m.GetUniformLocation(m.program,"additive");
#define FIND(name) m.name=m.GetUniformLocation(m.program,#name);
    FIND(haze) FIND(sky) FIND(haze_colour) FIND(haze_up) FIND(haze_camera_y) FIND(haze_base) FIND(haze_span) FIND(haze_density) FIND(haze_radius)
#undef FIND
    m.Uniform1i(m.haze,0);m.Uniform1i(m.sky,0);
    m.emission_gain=m.GetUniformLocation(m.program,"emission_gain");m.emission_masked=m.GetUniformLocation(m.program,"emission_masked");
    m.Uniform1i(m.GetUniformLocation(m.program,"emission_mask"),1);
    m.ui_emission=m.GetUniformLocation(m.program,"ui_emission");
    if(features.bloom)m.Uniform1i(m.ui_emission,0);
    m.UseProgram(0);
    if(glGetError()!=GL_NO_ERROR) {why="scene shader setup raised an OpenGL error";return nullptr;}
    return s;
}
void SceneShader::begin(bool interface) {
    impl_->UseProgram(impl_->program);
    impl_->state=Impl::State{};
    active_scene=this;
    if(features_.haze || features_.bloom) {impl_->Uniform1i(impl_->haze,0);impl_->Uniform1i(impl_->sky,0);}
    impl_->emission_override=-1;
    impl_->ui=interface && features_.bloom;impl_->ui_gain=0;impl_->ui_emitted=false;
    if(features_.bloom)impl_->Uniform1i(impl_->ui_emission,impl_->ui?1:0);
    sync();
}
void SceneShader::end() {
    if(active_scene!=this)return;
    if(impl_->motion)motion_view(nullptr,0);
    if(features_.bloom && impl_->state.mask) {
        impl_->ActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,0);impl_->ActiveTexture(GL_TEXTURE0);
    }
    if(features_.bloom && impl_->ui) {impl_->Uniform1i(impl_->ui_emission,0);impl_->ui=false;}
    impl_->UseProgram(0);
    active_scene=nullptr;
}
void SceneShader::motion_view(const float* matrix,int mode) {
    auto& m=*impl_;
    if(!features_.motion || active_scene!=this)return;
    if(matrix && !std::equal(m.last_motion.begin(),m.last_motion.end(),matrix)) {
        std::copy_n(matrix,16,m.last_motion.begin());m.UniformMatrix4fv(m.motion_matrix,1,GL_FALSE,matrix);
    }
    if(m.motion!=mode){
        if(!m.motion && mode)m.Disablei(GL_BLEND,2);
        m.motion=mode;m.Uniform1i(m.motion_mode,mode);
    }
}
void SceneShader::motion_sky(const float* matrix,const float* p) {
    motion_view(matrix,3);
    impl_->Uniform4f(impl_->sky_projection,p[0],p[5],p[8],p[9]);
}
void SceneShader::motion_blending() {
    if(impl_->motion)impl_->Disablei(GL_BLEND,2);
}
void SceneShader::anchor(const double eye[3]) {
    if(active_scene==this && (features_.radial || features_.haze))impl_->Uniform3f(impl_->anchor,float(eye[0]),float(eye[1]),float(eye[2]));
}
void SceneShader::haze(const Haze* h) {
    auto& m=*impl_;
    if(active_scene!=this || !features_.haze)return;
    m.Uniform1i(m.haze,h?1:0);
    if(!h)return;
    m.Uniform3f(m.haze_colour,h->colour[0],h->colour[1],h->colour[2]);
    m.Uniform3f(m.haze_up,h->up[0],h->up[1],h->up[2]);
    m.Uniform1f(m.haze_camera_y,h->camera_y);m.Uniform1f(m.haze_base,h->base);m.Uniform1f(m.haze_span,h->span);
    m.Uniform1f(m.haze_density,h->density);m.Uniform1f(m.haze_radius,h->radius);
}
void SceneShader::sky(bool on) {
    if(active_scene==this && features_.haze)impl_->Uniform1i(impl_->sky,on?1:0);
}
void SceneShader::emission(GLuint texture,float gain,GLuint mask) {impl_->emission[texture]={gain,mask};}
void SceneShader::clear_emission() {impl_->emission.clear();}
void SceneShader::emission_override(float gain) {
    if(impl_->emission_override==gain)return;
    impl_->emission_override=gain;
    if(active_scene==this)sync();
}
void SceneShader::interface_emission(float gain) {
    if(impl_->ui_gain==gain)return;
    impl_->ui_gain=gain;
    if(active_scene==this && impl_->ui)sync();
}
bool SceneShader::interface_emitted() const {return impl_->ui_emitted;}
void SceneShader::sync() {
    auto& m=*impl_;
    Impl::State s;
    s.textured=glIsEnabled(GL_TEXTURE_2D)?1:0;
    s.fog=glIsEnabled(GL_FOG)?1:0;
    GLint mode=GL_MODULATE;glGetTexEnviv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,&mode);
    s.scale=1;
    if(mode==GL_COMBINE)glGetTexEnvfv(GL_TEXTURE_ENV,GL_RGB_SCALE,&s.scale);
    GLint bound=0;
    if(s.textured && (features_.crisp || features_.bloom))glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
    s.clamp_s=s.clamp_t=0;
    if(features_.crisp && bound) {
        GLint wrap=GL_REPEAT;
        glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,&wrap);s.clamp_s=wrap!=GL_REPEAT;
        glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,&wrap);s.clamp_t=wrap!=GL_REPEAT;
    }
    s.additive=0;
    if((features_.haze || features_.bloom) && glIsEnabled(GL_BLEND)) {
        GLint destination=GL_ZERO;glGetIntegerv(GL_BLEND_DST,&destination);
        s.additive=destination==GL_ONE?1:0;
    }
    s.gain=0;s.mask=0;
    if(features_.bloom) {
        // The catalogue's gain for the bound texture; otherwise additive
        // (light-adding) draws glow at the lamp gain, everything else not at all.
        const auto found=s.textured && bound ? m.emission.find(GLuint(bound)) : m.emission.end();
        if(m.ui) {s.gain=m.ui_gain;if(s.gain>0)m.ui_emitted=true;}
        else if(m.emission_override>=0)s.gain=m.emission_override;
        else if(found!=m.emission.end()) {s.gain=found->second.gain;s.mask=found->second.mask;}
        else if(s.additive)s.gain=additive_gain;
    }
    if(s==m.state)return;
    if(features_.bloom && (s.mask!=m.state.mask || m.state.gain<0)) {
        m.ActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,s.mask);m.ActiveTexture(GL_TEXTURE0);
    }
    if(features_.bloom && (s.gain!=m.state.gain || s.mask!=m.state.mask)) {
        m.Uniform1f(m.emission_gain,s.gain);m.Uniform1i(m.emission_masked,s.mask?1:0);
    }
    if(s.additive!=m.state.additive)m.Uniform1i(m.additive,s.additive);
    if(s.textured!=m.state.textured)m.Uniform1i(m.textured,s.textured);
    if(s.fog!=m.state.fog)m.Uniform1i(m.fog,s.fog);
    if(s.scale!=m.state.scale)m.Uniform1f(m.scale,s.scale);
    if(features_.crisp && (s.clamp_s!=m.state.clamp_s || s.clamp_t!=m.state.clamp_t))
        m.Uniform2i(m.clamp_uv,s.clamp_s,s.clamp_t);
    m.state=s;
}
namespace scene_gl {
void enable(GLenum cap) {glEnable(cap);if(active_scene){if(cap==GL_BLEND)active_scene->motion_blending();active_scene->sync();}}
void disable(GLenum cap) {glDisable(cap);if(active_scene)active_scene->sync();}
void tex_env(GLenum target,GLenum name,GLint value) {glTexEnvi(target,name,value);if(active_scene)active_scene->sync();}
void tex_envf(GLenum target,GLenum name,GLfloat value) {glTexEnvf(target,name,value);if(active_scene)active_scene->sync();}
void bind_texture(GLenum target,GLuint texture) {glBindTexture(target,texture);if(active_scene)active_scene->sync();}
void bind_hud_texture(GLuint colour,GLuint phosphor_ink) {
    bind_texture(GL_TEXTURE_2D,phosphor_pass!=PhosphorPass::none && phosphor_ink?phosphor_ink:colour);
}
void fog_anchor(const double eye[3]) {if(active_scene)active_scene->anchor(eye);}
void blend_func(GLenum source,GLenum destination) {
    if(phosphor_pass==PhosphorPass::mask)
        glBlendFuncSeparate(source,destination,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(source,phosphor_pass==PhosphorPass::legacy?GL_ONE:destination);
    if(active_scene)active_scene->sync();
}
void haze(const SceneShader::Haze* h) {if(active_scene)active_scene->haze(h);}
void haze_sky(bool on) {if(active_scene)active_scene->sky(on);}
void emission_override(float gain) {if(active_scene)active_scene->emission_override(gain);}
void interface_emission(float gain) {
    interface_emission(gain,gain==SceneShader::hud_gain);
}
void interface_emission(float bloom_gain,bool phosphor_ink) {
    if(active_scene)active_scene->interface_emission(bloom_gain);
    if(phosphor_pass!=PhosphorPass::none) {
        const GLboolean ink=phosphor_ink;
        glColorMask(ink,ink,ink,phosphor_pass==PhosphorPass::mask && ink);
        if(phosphor_pass==PhosphorPass::legacy)glStencilMask(ink?1:0);
    }
}

void draw_phosphor_mask(const std::function<void()>& ink) {
    struct Reset { ~Reset() {phosphor_pass=PhosphorPass::none;} } reset;
    phosphor_pass=PhosphorPass::mask;
    interface_emission(0);
    blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    ink();
}
void legacy_hud_phosphor(GLuint& list,GLuint white,int intensity,const std::function<void()>& draw) {
    if(!list)list=glGenLists(1);
    if(!list)return; // The clean HUD has already drawn.
    // Capture this layer's material, geometry and colour once. In particular,
    // keep the source alpha of a glyph or a translucent radar contact. Never
    // sample scenery, the cockpit or a lower-resolution picture of the HUD.
    glNewList(list,GL_COMPILE);
    phosphor_pass=PhosphorPass::legacy;
    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    glStencilMask(0);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    glDisable(GL_TEXTURE_2D);
    glColor4f(1,1,1,1);
    try {draw();}
    catch(...) {phosphor_pass=PhosphorPass::none;glEndList();throw;}
    phosphor_pass=PhosphorPass::none;
    glEndList();

    glPushAttrib(GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_LINE_BIT|GL_STENCIL_BUFFER_BIT|GL_SCISSOR_BIT);
    glActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,white);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_RGB,GL_PREVIOUS);
    glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE1_RGB,GL_CONSTANT);
    glTexEnvi(GL_TEXTURE_ENV,GL_OPERAND0_RGB,GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV,GL_OPERAND1_RGB,GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV,GL_RGB_SCALE,1);
    glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_ALPHA,GL_REPLACE);
    glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_ALPHA,GL_PREVIOUS);
    glTexEnvi(GL_TEXTURE_ENV,GL_OPERAND0_ALPHA,GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV,GL_ALPHA_SCALE,1);
    auto weight=[&](float w) {
        glActiveTexture(GL_TEXTURE1);
        const GLfloat rgba[]={w,w,w,1};
        glTexEnvfv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_COLOR,rgba);
        glActiveTexture(GL_TEXTURE0);
    };
    auto tap=[&](float dx,float dy) {
        glPushMatrix();
        glTranslatef(dx,dy,0);
        glCallList(list);
        glPopMatrix();
    };
    // GP1's 1.10 authored core and its extra high-end light. Two symmetric
    // rings approximate its narrow and broad Gaussians. On a ring of radius
    // sqrt(2)*sigma the x and y variances are both sigma squared. Offsets are
    // in the original HUD canvas, before any orbital or glyph transform.
    const float amount=std::clamp(intensity,0,100)/50.f;
    // The scene, including its shadows, has already finished. Mark covered
    // ink in bit zero while adding the core, then keep the halo outside it.
    // This prevents a broad bar or opaque letter from receiving its full glow
    // again at every tap. Colour-key holes remain open to adjacent light.
    GLint stencil=0;
    glGetIntegerv(GL_STENCIL_BITS,&stencil);
    if(stencil>0) {
        GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
        glEnable(GL_SCISSOR_TEST);glScissor(viewport[0],viewport[1],viewport[2],viewport[3]);
        glEnable(GL_STENCIL_TEST);glClearStencil(0);glStencilMask(1);glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_ALWAYS,1,1);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
        glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.05f);
    }
    weight(.10f*amount+std::max(0.f,(amount-1.f)*.5f));
    tap(0,0);
    if(stencil>0) {
        glStencilFunc(GL_EQUAL,0,1);glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
        glDisable(GL_ALPHA_TEST);
    }
    constexpr float diagonal=.70710678f;
    auto ring=[&](float sigma,float opacity,bool diagonals) {
        const float r=1.41421356f*sigma;
        weight(opacity*amount/(diagonals?8.f:4.f));
        tap(-r,0);tap(r,0);tap(0,-r);tap(0,r);
        if(diagonals) {
            const float d=r*diagonal;
            tap(-d,-d);tap(d,-d);tap(-d,d);tap(d,d);
        }
    };
    if(stencil>0) {
        ring(.168f,.36f,false);
        ring(.6f,.30f,true);
    }
    glPopAttrib();
}
}

SceneTarget::SceneTarget(AntiAliasing requested,const GraphicsCaps& caps,bool bloom) : impl_(std::make_unique<Impl>()) {
    motion_capable_=caps.post_processing && caps.framebuffers && impl_->load(true);
    if(caps.major*10+caps.minor>=42) {
        impl_->BindImageTexture=reinterpret_cast<PFNGLBINDIMAGETEXTUREPROC>(SDL_GL_GetProcAddress("glBindImageTexture"));
        impl_->MemoryBarrier=reinterpret_cast<PFNGLMEMORYBARRIERPROC>(SDL_GL_GetProcAddress("glMemoryBarrier"));
    }
    if(bloom) {
        // Bloom first: it needs the same framebuffers and GLSL 1.30 programs.
        auto no_bloom=[&](const std::string& why) {notes_.push_back("bloom is unavailable: "+why+"; the game runs without it");};
        if(!caps.framebuffers || !caps.post_processing)no_bloom("it needs OpenGL 3.0 and GLSL 1.30; this context is "+caps.version);
        else if(!impl_->load(true))no_bloom("a required OpenGL function is missing");
        else if(const auto why=impl_->open_bloom();!why.empty())no_bloom(why);
        else bloom_=true;
        while(glGetError()!=GL_NO_ERROR) {}
    }
    if(requested==AntiAliasing::off)return;
    const char* name=requested==AntiAliasing::smaa?"SMAA":requested==AntiAliasing::msaa2?"MSAA 2x":"MSAA 4x";
    auto refuse=[&](const std::string& why) {
        notes_.push_back(std::string(name)+" is unavailable: "+why+"; anti-aliasing is off");
        const bool keep=bloom_;
        impl_->close();mode_=AntiAliasing::off;samples_=0;
        // Bloom keeps the plain offscreen target; its program must be rebuilt.
        bloom_=keep && impl_->open_bloom().empty();
    };
    const bool smaa=requested==AntiAliasing::smaa;
    const int samples=requested==AntiAliasing::msaa2?2:requested==AntiAliasing::msaa4?4:0;
    if(!caps.framebuffers) {refuse("OpenGL "+caps.version+" has no framebuffer objects");return;}
    if(smaa && !caps.post_processing) {refuse("SMAA needs OpenGL 3.0 and GLSL 1.30; this context is "+caps.version);return;}
    if(samples>caps.max_samples) {refuse("the driver supports at most "+std::to_string(caps.max_samples)+" samples");return;}
    if(!impl_->load(smaa || bloom_)) {refuse("a required OpenGL function is missing");return;}
    while(glGetError()!=GL_NO_ERROR) {}
    mode_=requested;samples_=samples;
    // The first game first tests an actual allocation and refuses a driver that
    // substitutes another sample count instead of silently changing the mode.
    if(samples) {
        Impl::Target probe;
        const auto why=impl_->make(probe,64,64,samples,true);
        impl_->drop(probe);
        if(!why.empty()) {refuse(why);return;}
    }
    if(smaa)
        if(const auto why=impl_->open_smaa();!why.empty()) {refuse(why);return;}
    if(const GLenum e=glGetError();e!=GL_NO_ERROR) {
        char text[48];std::snprintf(text,sizeof text,"OpenGL error 0x%04x during setup",e);refuse(text);return;
    }
}
SceneTarget::~SceneTarget() {if(impl_)impl_->close();}

bool SceneTarget::prepare_motion(int w,int h) {
    if(!motion_capable_ || w<=0 || h<=0)return false;
    auto& m=*impl_;
    if(m.shutter && m.motion_w==w && m.motion_h==h)return true;
    reset_history();
    for(auto& frame:m.history)m.drop(frame.image);
    m.drop(m.history_scratch);m.history_failed=false;
    std::string error;
    if(!m.shutter) {
        m.shutter=m.link(shutter_shader::gather,error,m.smaa);
        if(m.shutter)m.maximum=m.link(shutter_shader::maximum,error,false);
        if(m.maximum) {
            m.UseProgram(m.maximum);m.Uniform1i(m.GetUniformLocation(m.maximum,"vectors"),0);
            m.reduction_stage=m.GetUniformLocation(m.maximum,"stage");
            m.viewport_pixels=m.GetUniformLocation(m.maximum,"viewportPixels");
            m.UseProgram(m.shutter);
            m.Uniform1i(m.GetUniformLocation(m.shutter,"tileImage"),2);
            if(m.smaa){
                m.Uniform1i(m.GetUniformLocation(m.shutter,"blendWeights"),3);
                m.shutter_metrics=m.GetUniformLocation(m.shutter,"metrics");
            }
            m.viewport_scale=m.GetUniformLocation(m.shutter,"viewportScale");
            m.Uniform1i(m.GetUniformLocation(m.shutter,"sceneImage"),0);
            m.Uniform1i(m.GetUniformLocation(m.shutter,"motionImage"),1);
            m.scene_rect=m.GetUniformLocation(m.shutter,"sceneRect");
            m.middle_time=m.GetUniformLocation(m.shutter,"middleTime");
            m.UseProgram(0);
            if(!m.vao)m.GenVertexArrays(1,&m.vao);
        }
    }
    if(error.empty())error=m.make(m.velocity,w,h,0,false,GL_RGBA16F);
    if(error.empty())error=m.make(m.quarter_max,(w+3)/4,(h+3)/4,0,false,GL_RGBA16F);
    if(error.empty())error=m.make(m.tile_max,(w+15)/16,(h+15)/16,0,false,GL_RGBA16F);
    if(error.empty())error=m.make(m.neighbour_max,(w+15)/16,(h+15)/16,0,false,GL_RGBA16F);
    if(error.empty() && samples_) {
        if(!m.velocity_ms)m.GenRenderbuffers(1,&m.velocity_ms);
        m.BindRenderbuffer(GL_RENDERBUFFER,m.velocity_ms);
        m.RenderbufferStorageMultisample(GL_RENDERBUFFER,samples_,GL_RGBA16F,w,h);
        m.BindRenderbuffer(GL_RENDERBUFFER,0);
    }
    if(error.empty() && begin(w,h,true)){
        m.BindFramebuffer(GL_FRAMEBUFFER,0);m.motion_w=w;m.motion_h=h;
        std::fprintf(stderr,"[graphics] Remastered blur: full-resolution motion vectors %dx%d\n",w,h);
        return true;
    }
    motion_capable_=false;
    std::fprintf(stderr,"[graphics] motion target unavailable (%s); using temporal scene samples\n",error.c_str());
    return false;
}

void SceneTarget::reset_history() {
    auto& m=*impl_;
    m.newest=m.write_slot=-1;m.dense_frames=0;m.last_present=-1;m.history_ready=false;
    for(auto& frame:m.history)frame.time=-1;
}

bool SceneTarget::plan_history(double now,double middle,double early,const std::array<int,12>& view) {
    auto& m=*impl_;
    // At least six samples across ordinary flight's 14 ms shutter is common on
    // fast GPUs. A missing bracket or a long frame immediately selects vectors.
    constexpr double max_gap=5.0,min_capture_gap=2.0;
    if(view!=m.history_view || now<=m.last_present || now-m.last_present>20.){
        reset_history();m.history_view=view;
    }
    const double interval=now-m.last_present;
    m.last_present=now;m.write_slot=-1;m.history_ready=false;
    m.dense_frames=interval<=max_gap?std::min(3,m.dense_frames+1):0;
    if(m.dense_frames<3 || m.history_failed)return false;
    // Budget the optional colour history independently of the full-resolution
    // motion buffers. Individual surfaces are allocated only as needed.
    const auto bytes=4ll*m.width*m.height;
    const int count=int(std::min<long long>(Impl::history_count,128ll*1024*1024/bytes-1));
    if(count<5)return false;
    if(!m.history_program) {
        std::string error;
        if(m.BindImageTexture && m.MemoryBarrier){
            m.history_program=m.link(shutter_shader::history,error,m.smaa,true);
            m.direct_history=m.history_program!=0;
        }
        if(!m.history_program){error.clear();m.history_program=m.link(shutter_shader::history,error,false);}
        if(!m.history_program){
            std::fprintf(stderr,"[graphics] temporal colour history unavailable (%s); using motion vectors\n",error.c_str());
            m.history_failed=true;return false;
        }
        std::fprintf(stderr,"[graphics] dense shutter samples: %s\n",m.direct_history?"combined resolve and history write":"resolved colour history");
        m.UseProgram(m.history_program);
        const char* names[]={"leading","nearA","nearB","middleA","middleB","earlyA","earlyB","coverage"};
        for(int i=0;i<8;++i)m.Uniform1i(m.GetUniformLocation(m.history_program,names[i]),i);
        if(m.direct_history){
            m.Uniform1i(m.GetUniformLocation(m.history_program,"saveSharp"),0);
            m.Uniform1i(m.GetUniformLocation(m.history_program,"blendWeights"),8);
            m.leading_tap=m.GetUniformLocation(m.history_program,"leadingTap");
            m.history_metrics=m.GetUniformLocation(m.history_program,"metrics");
        }
        m.fraction_location=m.GetUniformLocation(m.history_program,"fraction");m.UseProgram(0);
    }
    const bool store=m.newest<0 || now-m.history[m.newest].time>=min_capture_gap;
    m.write_slot=store?(m.newest+1)%count:Impl::history_count;
    auto& sharp=m.sharp_target();
    if(const auto error=m.make(sharp,m.width,m.height,0,false);!error.empty()) {
        std::fprintf(stderr,"[graphics] temporal colour history unavailable (%s); using motion vectors\n",error.c_str());
        reset_history();m.history_failed=true;return false;
    }
    if(store){m.newest=m.write_slot;m.history[m.newest].time=now;}
    const double times[]={now-middle*.4,now-middle,now-early};
    for(int i=0;i<3;++i) {
        double lo=-1,hi=now;
        GLuint low=0,high=sharp.colour_texture;
        for(int j=0;j<count;++j){
            const auto& slot=m.history[j];
            if(slot.time<0)continue;
            if(slot.time<=times[i] && slot.time>lo){lo=slot.time;low=slot.image.colour_texture;}
            if(slot.time>=times[i] && slot.time<hi){hi=slot.time;high=slot.image.colour_texture;}
        }
        if(!low || hi-lo>max_gap)return false;
        m.history_taps[2*i]=low;m.history_taps[2*i+1]=high;
        m.history_fraction[i]=hi>lo?float((times[i]-lo)/(hi-lo)):0.f;
    }
    return m.history_ready=true;
}

bool SceneTarget::begin(int w,int h,bool motion) {
    if(!active() && !motion && !impl_->history_ready)return false;
    auto& m=*impl_;
    std::string why;
    if(samples_)why=m.make(m.scene,w,h,samples_,true);
    // SMAA reads the scene as a texture: draw straight into it without MSAA.
    if(why.empty())why=m.make(m.resolved,w,h,0,!samples_);
    if(why.empty() && m.smaa) {
        why=m.make(m.edges,w,h,0,false,GL_RG8);
        if(why.empty())why=m.make(m.weights,w,h,0,false);
    }
    if(!why.empty()) {
        // A resize the driver cannot back (for example out of memory) turns
        // anti-aliasing and bloom off for the rest of the session rather than stopping.
        notes_.push_back("anti-aliasing and bloom turned off at "+std::to_string(w)+"x"+std::to_string(h)+": "+why);
        std::fprintf(stderr,"[graphics] %s\n",notes_.back().c_str());
        m.close();mode_=AntiAliasing::off;samples_=0;bloom_=false;
        return false;
    }
    m.width=w;m.height=h;
    const GLuint scene=samples_?m.scene.framebuffer:m.resolved.framebuffer;
    m.bloom_on=false;
    if(bloom_ && bloom_strength_>0) {
        if(const auto failed=m.bloom_targets(w,h,samples_,scene);!failed.empty()) {
            notes_.push_back("bloom turned off at "+std::to_string(w)+"x"+std::to_string(h)+": "+failed);
            std::fprintf(stderr,"[graphics] %s\n",notes_.back().c_str());
            m.BindFramebuffer(GL_FRAMEBUFFER,scene);
            m.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,0,0);
            m.drop_bloom_targets();bloom_=false;
            while(glGetError()!=GL_NO_ERROR) {}
        } else m.bloom_on=true;
    }
    m.BindFramebuffer(GL_FRAMEBUFFER,scene);
    m.recording_motion=motion;
    if(motion) {
        auto& target=samples_?m.scene:m.resolved;
        const auto attachment=samples_?m.velocity_ms:m.velocity.colour_texture;
        if(target.motion_attachment!=attachment) {
            if(samples_)m.FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_RENDERBUFFER,attachment);
            else m.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_TEXTURE_2D,attachment,0);
            if(m.CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
                m.FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_RENDERBUFFER,0);
                m.BindFramebuffer(GL_FRAMEBUFFER,0);m.recording_motion=false;return false;
            }
            target.motion_attachment=attachment;
        }
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,m.bloom_on?GLenum(GL_COLOR_ATTACHMENT1):GLenum(GL_NONE),GL_COLOR_ATTACHMENT2};
        m.DrawBuffers(3,buffers);
    } else if(m.DrawBuffers) {
        // Colour and emission while bloom is on; colour alone otherwise, so
        // the scene clear and draws leave the emission attachment untouched.
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
        m.DrawBuffers(m.bloom_on?2:1,buffers);
    }
    return true;
}

void SceneTarget::finish(float shutter_middle,const int* rect) {
    auto& m=*impl_;
    const int w=m.width, h=m.height;
    if(!m.resolved.framebuffer)return;
    const bool expose=m.recording_motion && rect;
    const bool direct=m.history_ready && m.direct_history;
    if(m.recording_motion) {
        if(samples_) {
            m.BindFramebuffer(GL_READ_FRAMEBUFFER,m.scene.framebuffer);glReadBuffer(GL_COLOR_ATTACHMENT2);
            m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.velocity.framebuffer);
            m.BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        }
        m.BindFramebuffer(GL_FRAMEBUFFER,samples_?m.scene.framebuffer:m.resolved.framebuffer);
        const GLenum colour=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&colour);glReadBuffer(colour);
        m.recording_motion=false;
    }
    glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    if(samples_) {
        m.BindFramebuffer(GL_READ_FRAMEBUFFER,m.scene.framebuffer);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.resolved.framebuffer);
        if(m.DrawBuffers) {const GLenum colour=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&colour);}
        m.BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    // Submit the world while the CPU prepares the postprocess and instruments.
    if(m.history_ready || expose)glFlush();
    if(m.bloom_on) {m.bloom_composite(bloom_strength_);glViewport(0,0,w,h);}
    if(m.smaa) {
        glViewport(0,0,w,h);
        m.BindVertexArray(m.vao);
        m.smaa_pass(0,m.edges.framebuffer,{m.resolved.colour_texture});
        m.smaa_pass(1,m.weights.framebuffer,{m.edges.colour_texture,m.area,m.search});
        if(m.write_slot>=0 && !direct)m.smaa_pass(2,m.sharp_target().framebuffer,{m.resolved.colour_texture,m.weights.colour_texture});
        else if(!expose && !direct)m.smaa_pass(2,0,{m.resolved.colour_texture,m.weights.colour_texture});
        // Clear units 2, 1 and 0 and leave unit 0 active for the fixed-function HUD.
        for(int unit=2;unit>=0;--unit) {m.ActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,0);}
        m.UseProgram(0);m.BindVertexArray(0);
    } else if(!direct && (m.write_slot>=0 || !expose)) {
        m.BindFramebuffer(GL_READ_FRAMEBUFFER,m.resolved.framebuffer);
        m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.write_slot>=0?m.sharp_target().framebuffer:0);
        m.BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    m.BindFramebuffer(GL_FRAMEBUFFER,0);
    if(m.history_ready) {
        glViewport(0,0,w,h);m.BindVertexArray(m.vao);m.UseProgram(m.history_program);
        m.Uniform4f(m.fraction_location,m.history_fraction[0],m.history_fraction[1],m.history_fraction[2],0);
        const GLuint sharp=m.sharp_target().colour_texture;
        GLuint inputs[]={direct?m.resolved.colour_texture:sharp,m.history_taps[0],m.history_taps[1],
            m.history_taps[2],m.history_taps[3],m.history_taps[4],m.history_taps[5],m.velocity.colour_texture,m.weights.colour_texture};
        bool store=direct && m.write_slot!=Impl::history_count;
        if(direct){
            m.Uniform4f(m.leading_tap,inputs[2]==sharp,inputs[4]==sharp,inputs[6]==sharp,store);
            if(m.smaa)m.Uniform4f(m.history_metrics,1.f/w,1.f/h,float(w),float(h));
            // A tap bracketed by this presentation reads the register holding
            // the current colour. Never sample an image bound for writing.
            for(int i:{2,4,6})if(inputs[i]==sharp)inputs[i]=0;
            if(store)m.BindImageTexture(0,sharp,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);
        }
        const int units=direct && m.smaa?9:8;
        for(int i=0;i<units;++i){m.ActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,inputs[i]);}
        glDrawArrays(GL_TRIANGLES,0,3);
        // The HUD can submit while this full-screen pass runs.
        glFlush();
        if(store){
            m.MemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_FRAMEBUFFER_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
            m.BindImageTexture(0,0,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);
        }
        for(int i=units-1;i>=0;--i){m.ActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,0);}
        m.UseProgram(0);m.BindVertexArray(0);
    }
    if(expose) {
        m.BindVertexArray(m.vao);m.UseProgram(m.maximum);
        m.Uniform2f(m.viewport_pixels,float(rect[2]),float(rect[3]));
        m.ActiveTexture(GL_TEXTURE0);
        auto reduce=[&](const Impl::Target& source,const Impl::Target& dest,int stage) {
            m.Uniform1i(m.reduction_stage,stage);
            m.BindFramebuffer(GL_FRAMEBUFFER,dest.framebuffer);
            glViewport(0,0,dest.w,dest.h);glBindTexture(GL_TEXTURE_2D,source.colour_texture);
            glDrawArrays(GL_TRIANGLES,0,3);
        };
        reduce(m.velocity,m.quarter_max,0);reduce(m.quarter_max,m.tile_max,1);
        reduce(m.tile_max,m.neighbour_max,2);
        m.BindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,w,h);m.UseProgram(m.shutter);
        m.Uniform2f(m.viewport_scale,float(rect[2])/w,float(rect[3])/h);
        if(m.smaa) {
            m.Uniform4f(m.shutter_metrics,1.f/w,1.f/h,float(w),float(h));
            m.ActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,m.weights.colour_texture);
        }
        m.ActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,m.neighbour_max.colour_texture);
        // Screen Adjust can shift part of the viewport outside the drawable.
        // Integer silhouette reads must stay inside the allocated colour image.
        m.Uniform4f(m.scene_rect,(std::max(0,rect[0])+.5f)/w,(std::max(0,rect[1])+.5f)/h,
                    (std::min(w,rect[0]+rect[2])-.5f)/w,(std::min(h,rect[1]+rect[3])-.5f)/h);
        m.Uniform1f(m.middle_time,shutter_middle);
        m.ActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,m.velocity.colour_texture);
        m.ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,m.resolved.colour_texture);
        glDrawArrays(GL_TRIANGLES,0,3);
        for(int i=m.smaa?3:2;i>=0;--i){m.ActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,0);}
        m.UseProgram(0);m.BindVertexArray(0);
    }
    m.write_slot=-1;m.history_ready=false;
}

bool SceneTarget::begin_interface(int x,int y,int w,int h) {
    if(!active() || !impl_->bloom_on || bloom_strength_<=0)return false;
    auto& m=*impl_;
    // The HUD frame plus the halo's spread (the blur reach and a few pixels
    // for wide HUD lines at the frame's edge): the composite's region.
    const float radius=1.4f*std::max(.5f,m.height/1080.f);
    const int margin=int(std::ceil(4*radius))+12;
    m.interface_region[0]=std::max(0,x-margin);m.interface_region[1]=std::max(0,y-margin);
    m.interface_region[2]=std::min(m.width,x+w+margin);m.interface_region[3]=std::min(m.height,y+h+margin);
    const int* r=m.interface_region;
    const int reach=2*(int(std::ceil(3.231f*radius))+4)+4;
    // Fragment output 1 (the emission) goes to the emission texture; the
    // colour output is discarded. The texture was consumed by finish().
    m.BindFramebuffer(GL_FRAMEBUFFER,m.emission_fbo);
    const GLenum buffers[]={GL_NONE,GL_COLOR_ATTACHMENT0};
    m.DrawBuffers(2,buffers);
    glViewport(0,0,m.width,m.height);
    // Clear what the blur passes read: the region and twice the tap reach.
    glEnable(GL_SCISSOR_TEST);
    glScissor(std::max(0,r[0]-reach),std::max(0,r[1]-reach),
              std::min(m.width,r[2]+reach)-std::max(0,r[0]-reach),std::min(m.height,r[3]+reach)-std::max(0,r[1]-reach));
    glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    return true;
}

void SceneTarget::finish_interface(bool emitted) {
    auto& m=*impl_;
    const GLenum colour=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&colour);
    if(!emitted) {m.BindFramebuffer(GL_FRAMEBUFFER,0);return;}
    const GLboolean blend=glIsEnabled(GL_BLEND);
    GLint source=GL_SRC_ALPHA,destination=GL_ONE_MINUS_SRC_ALPHA;
    glGetIntegerv(GL_BLEND_SRC,&source);glGetIntegerv(GL_BLEND_DST,&destination);
    m.blur_and_add(0,bloom_strength_,m.interface_region);
    glBlendFunc(GLenum(source),GLenum(destination));
    if(!blend)glDisable(GL_BLEND);
    m.BindFramebuffer(GL_FRAMEBUFFER,0);
}

} // namespace woj::mission
