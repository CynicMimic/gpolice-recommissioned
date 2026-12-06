/* World-only film exposure. Two sharp colour surfaces ping-pong so that the
 * current framebuffer is never sampled while attached for drawing. */
#include "flight_shutter_glsl.h"
enum { SHARP_A, SHARP_B, MOTION, QUARTER_MAX, TILE_MAX, NEIGHBOUR_MAX, SHUTTER_TARGETS };
enum { VELOCITY_PASS, REDUCE_PASS, GATHER_PASS, SHUTTER_PROGRAMS };
static struct {
    GLuint texture[SHUTTER_TARGETS], fbo[SHUTTER_TARGETS], depth, program[SHUTTER_PROGRAMS];
    GLint projection, planes, rotation, translation, bounds, reduce_stage, pixels, scene_rect, interval, middle_time;
    int width,height,view[4],logical_w,logical_h,samples,write,valid,pending,failed;
    Uint32 last_world_ms;
    float impact;
    gp_shutter_pose current,previous;
} shutter;
static int shutter_enabled;
static void shutter_reset(void){shutter.valid=shutter.pending=0;}
void gp_render_shutter_enable(int enabled){
    if(shutter_enabled!=!!enabled){shutter_reset();shutter.failed=0;}
    shutter_enabled=!!enabled;
}
int gp_render_shutter_enabled(void){return shutter_enabled&&!legacy_mode&&!shutter.failed;}
void gp_render_shutter_pose(const gp_shutter_pose *pose){
    if(!pose){shutter_reset();return;}
    shutter.current=*pose;shutter.pending=1;
}
static void shutter_begin(void){
    /* GP1 opens auxiliary render frames between successive flight worlds. Only
     * a complete world owns a history sample or can invalidate its pose. */
    shutter.pending=0;
    if(!shutter_enabled && shutter.width)shutter_close();
}
static void shutter_close(void){
    if(gl_DeleteTextures){gl_DeleteTextures(SHUTTER_TARGETS,shutter.texture);gl_DeleteTextures(1,&shutter.depth);}
    if(gl_DeleteFramebuffers)gl_DeleteFramebuffers(SHUTTER_TARGETS,shutter.fbo);
    for(int i=0;i<SHUTTER_PROGRAMS;i++)if(shutter.program[i])gl_DeleteProgram(shutter.program[i]);
    memset(&shutter,0,sizeof shutter);
}
static void shutter_texture(GLuint name,GLint format,int w,int h){
    int depth=format==GL_DEPTH24_STENCIL8;
    gl_BindTexture(GL_TEXTURE_2D,name);
    gl_TexImage2D(GL_TEXTURE_2D,0,format,w,h,0,depth?GL_DEPTH_STENCIL:GL_RGBA,
                  depth?GL_UNSIGNED_INT_24_8:GL_UNSIGNED_BYTE,NULL);
    GLint filter=format==GL_RGB8?GL_LINEAR:GL_NEAREST;
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
static void shutter_sampler(GLuint program,const char *name,int unit){
    gl_Uniform1i(gl_GetUniformLocation(program,name),unit);
}
static int shutter_allocate(int w,int h){
    static const char vs[]="#version 130\nout vec2 texcoord;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);texcoord=p;gl_Position=vec4(p*2.-1.,0,1);}";
    const char *fs[]={shutter_motion_glsl,shutter_max_glsl,shutter_gather_glsl};
    for(int i=0;i<SHUTTER_PROGRAMS;i++){
        GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs[i]);
        if(!v||!f){if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return 0;}
        GLuint p=shutter.program[i]=gl_CreateProgram();
        gl_AttachShader(p,v);gl_AttachShader(p,f);gl_LinkProgram(p);gl_DeleteShader(v);gl_DeleteShader(f);
        GLint linked;gl_GetProgramiv(p,GL_LINK_STATUS,&linked);
        if(!linked){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);return fail("Flight shutter link: %s",log);}
        gl_UseProgram(p);
        if(i==VELOCITY_PASS){
            shutter_sampler(p,"depthImage",0);
            shutter.projection=gl_GetUniformLocation(p,"projection");
            shutter.planes=gl_GetUniformLocation(p,"planes");
            shutter.rotation=gl_GetUniformLocation(p,"eyeToPrevious");
            shutter.translation=gl_GetUniformLocation(p,"eyeOffset");
            shutter.bounds=gl_GetUniformLocation(p,"sceneRect");
        }else if(i==REDUCE_PASS){
            shutter_sampler(p,"vectors",0);shutter.pixels=gl_GetUniformLocation(p,"viewportPixels");
            shutter.reduce_stage=gl_GetUniformLocation(p,"stage");
        }else{
            shutter_sampler(p,"sceneImage",0);shutter_sampler(p,"motionImage",1);
            shutter_sampler(p,"tileImage",2);shutter_sampler(p,"previousScene",3);
            shutter.scene_rect=gl_GetUniformLocation(p,"sceneRect");shutter.interval=gl_GetUniformLocation(p,"frameToShutter");
            gl_Uniform2f(gl_GetUniformLocation(p,"viewportScale"),1,1);
            shutter.middle_time=gl_GetUniformLocation(p,"middleTime");
        }
    }
    gl_ActiveTexture(GL_TEXTURE0);
    if(r.info.samples){gl_GenTextures(1,&shutter.depth);shutter_texture(shutter.depth,GL_DEPTH24_STENCIL8,w,h);}
    gl_GenTextures(SHUTTER_TARGETS,shutter.texture);gl_GenFramebuffers(SHUTTER_TARGETS,shutter.fbo);
    for(int i=0;i<SHUTTER_TARGETS;i++){
        int div=i>=TILE_MAX?16:i==QUARTER_MAX?4:1;
        shutter_texture(shutter.texture[i],i<MOTION?GL_RGB8:GL_RGBA16F,(w+div-1)/div,(h+div-1)/div);
        gl_BindFramebuffer(GL_FRAMEBUFFER,shutter.fbo[i]);
        gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,shutter.texture[i],0);
        if(i<MOTION && shutter.depth)gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,shutter.depth,0);
        if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Flight shutter framebuffer incomplete");
    }
    shutter.width=w;shutter.height=h;
    fprintf(stderr,"[shutter] Remastered flight blur %dx%d, 4/10/14 ms world exposure\n",w,h);
    return check_gl("flight shutter allocation");
}
/* Invert the actual projection basis. It can contain scale as well as rotation. */
static int shutter_transform(const gp_shutter_pose *a,const gp_shutter_pose *b,float rot[9],float offset[3]){
    double m[3][3],co[3][3],prior[3][3];
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){m[i][j]=a->basis[3*j+i]/16384.;prior[i][j]=b->basis[3*j+i]/16384.;}
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)
        co[i][j]=m[(i+1)%3][(j+1)%3]*m[(i+2)%3][(j+2)%3]-m[(i+1)%3][(j+2)%3]*m[(i+2)%3][(j+1)%3];
    double det=m[0][0]*co[0][0]+m[0][1]*co[0][1]+m[0][2]*co[0][2];
    if(fabs(det)<1e-8)return 0;
    for(int i=0;i<3;i++){
        double t=0;
        for(int k=0;k<3;k++)t+=prior[i][k]*((double)a->position[k]-b->position[k]);
        offset[i]=(float)t;
        if(fabs(t)>131072)return 0;
        for(int j=0;j<3;j++){
            double value=0;for(int k=0;k<3;k++)value+=prior[i][k]*co[j][k]/det;
            rot[j*3+i]=(float)value;
        }
    }
    return rot[0]+rot[4]+rot[8]>2.5f;
}
static void shutter_bind(int unit,GLuint texture){
    gl_ActiveTexture(GL_TEXTURE0+unit);gl_BindTexture(GL_TEXTURE_2D,texture);
}
static int shutter_composite(void){
    if(!gp_render_shutter_enabled()||!shutter.pending||r.frame_phase!=GP_RENDER_GAME)return 1;
    if(!flush_draws())return 0;
    int w=r.info.drawable_width,h=r.info.drawable_height;
    gp_shutter_pose a=shutter.current,b=shutter.previous;
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    if(w!=shutter.width||h!=shutter.height||!!shutter.depth!=!!r.info.samples){
        shutter_close();
        if(!shutter_allocate(w,h)){
            fprintf(stderr,"[shutter] Keeping sharp world: %s\n",r.error);
            shutter_close();shutter.failed=1;r.error[0]=0;
            while(gl_GetError()!=GL_NO_ERROR){}
            goto restore;
        }
    }
    int view[]={r.info.x,h-r.info.y-r.info.height,r.info.width,r.info.height};
    unsigned dt=a.time_ms-b.time_ms;
    float rot[9],offset[3];
    Uint32 host_ms=SDL_GetTicks();
    int usable=shutter.valid&&host_ms-shutter.last_world_ms<=250&&dt>0&&dt<=150&&a.mission==b.mission&&a.player==b.player&&
        a.focal_x==b.focal_x&&a.focal_y==b.focal_y&&a.origin_x==b.origin_x&&a.origin_y==b.origin_y&&
        a.near_z==b.near_z&&a.far_z==b.far_z&&r.info.samples==shutter.samples&&
        r.info.logical_width==shutter.logical_w&&r.info.logical_height==shutter.logical_h&&
        !memcmp(view,shutter.view,sizeof view)&&shutter_transform(&a,&b,rot,offset);
    int valid=a.focal_x>0&&a.focal_y>0&&a.near_z>0&&a.far_z>a.near_z;
    if(!valid){shutter_reset();goto restore;}
    const GLenum colour=GL_COLOR_ATTACHMENT0;
    gl_Disable(GL_SCISSOR_TEST);gl_BindFramebuffer(GL_READ_FRAMEBUFFER,scene->framebuffer);
    gl_ReadBuffer(colour);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,shutter.fbo[shutter.write]);
    gl_BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT|(usable && r.info.samples?GL_DEPTH_BUFFER_BIT:0),GL_NEAREST);
    if(usable){
        /* The OEM health counter has 5001 units at full health. A 10% hit
         * reaches the sequel's longest shutter. Decay in simulation time. */
        float hit=fminf(1.f,fmaxf(0.f,((float)b.health-(float)a.health)/500.f));
        shutter.impact=fmaxf(hit,fmaxf(0.f,shutter.impact-dt/100.f));
        float middle=10.f+9.f*shutter.impact,earliest=fminf(20.f,middle*1.4f);
        float sx=(float)view[2]/(w*(float)r.info.logical_width),sy=(float)view[3]/(h*(float)r.info.logical_height);
        float x0=(view[0]+.5f)/w,y0=(view[1]+.5f)/h,x1=(view[0]+view[2]-.5f)/w,y1=(view[1]+view[3]-.5f)/h;
        gl_Viewport(0,0,w,h);gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);
        gl_Disable(GL_BLEND);gl_Disable(GL_STENCIL_TEST);gl_Disable(GL_CULL_FACE);gl_Disable(GL_POLYGON_OFFSET_FILL);
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_BindVertexArray(r.vao);
        gl_BindFramebuffer(GL_FRAMEBUFFER,shutter.fbo[MOTION]);gl_UseProgram(shutter.program[VELOCITY_PASS]);
        shutter_bind(0,r.info.samples?shutter.depth:scene->depth);
        gl_Uniform4f(shutter.projection,(float)view[0]/w+a.origin_x*sx,(float)(view[1]+view[3])/h-a.origin_y*sy,a.focal_x*.5f*sx,a.focal_y*.5f*sy);
        gl_Uniform4f(shutter.planes,a.near_z*16.f,a.far_z*16.f,earliest/dt,0);
        gl_UniformMatrix3fv(shutter.rotation,1,GL_FALSE,rot);gl_Uniform3f(shutter.translation,offset[0],offset[1],offset[2]);
        gl_Uniform4f(shutter.bounds,x0,y0,x1,y1);gl_DrawArrays(GL_TRIANGLES,0,3);
        gl_UseProgram(shutter.program[REDUCE_PASS]);gl_Uniform2f(shutter.pixels,w,h);
        for(int i=0;i<3;i++){
            int div=i?16:4;gl_Viewport(0,0,(w+div-1)/div,(h+div-1)/div);
            gl_BindFramebuffer(GL_FRAMEBUFFER,shutter.fbo[QUARTER_MAX+i]);shutter_bind(0,shutter.texture[MOTION+i]);
            gl_Uniform1i(shutter.reduce_stage,i);gl_DrawArrays(GL_TRIANGLES,0,3);
        }
        gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);gl_DrawBuffers(1,&colour);
        gl_Viewport(0,0,w,h);gl_UseProgram(shutter.program[GATHER_PASS]);
        gl_Uniform4f(shutter.scene_rect,x0,y0,x1,y1);gl_Uniform1f(shutter.interval,dt/earliest);
        gl_Uniform1f(shutter.middle_time,middle/earliest);
        shutter_bind(0,shutter.texture[shutter.write]);shutter_bind(1,shutter.texture[MOTION]);
        shutter_bind(2,shutter.texture[NEIGHBOUR_MAX]);shutter_bind(3,shutter.texture[1-shutter.write]);
        gl_DrawArrays(GL_TRIANGLES,0,3);
    }else shutter.impact=0;
    shutter.previous=a;shutter.last_world_ms=host_ms;shutter.valid=1;shutter.pending=0;shutter.write=1-shutter.write;
    memcpy(shutter.view,view,sizeof view);shutter.samples=r.info.samples;
    shutter.logical_w=r.info.logical_width;shutter.logical_h=r.info.logical_height;
restore:
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);gl_ActiveTexture(GL_TEXTURE0);
    gl_Viewport(r.info.x,h-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);
    gl_DepthMask(GL_TRUE);return check_gl("flight shutter");
}
