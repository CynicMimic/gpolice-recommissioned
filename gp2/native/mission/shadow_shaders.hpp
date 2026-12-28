#pragma once
#include "city_depth.hpp"
// Adapted from GP1 src/render/shadows/native_shadow_stencil.inc (8 Nov 2026).
// Preserve its normalized prisms, 7-bit batched union, depth-fail and first-hit
// blocker logic. GP2 supplies original local vertices and modelview matrices:
// Match the scene projection, including the fixed-function fallback.
namespace woj::mission::shadow_shader {
inline constexpr const char* vertex=R"GLSL(#version 150 compatibility
out vec3 world;out vec4 receiverClip;
uniform mat4 model;
)GLSL" WOJ_CITY_CLIP_GLSL R"GLSL(
void main(){world=(model*gl_Vertex).xyz;receiverClip=sceneClip();gl_Position=receiverClip;}
)GLSL";
inline constexpr const char* volume=R"GLSL(#version 150 compatibility
layout(triangles) in;layout(triangle_strip,max_vertices=48) out;
in vec3 world[];in vec4 receiverClip[];invariant gl_Position;
uniform mat4 viewProjection;uniform vec3 eye;uniform float ceiling,bottom;uniform int blocker;
vec4 project(vec3 p){return viewProjection*vec4(p,1);}
void tri(vec4 a,vec4 b,vec4 c){gl_Position=a;EmitVertex();gl_Position=b;EmitVertex();gl_Position=c;EmitVertex();EndPrimitive();}
void prism(vec3 a,vec3 b,vec3 c,vec4 ac,vec4 bc,vec4 cc){
 float area=cross(b-a,c-a).y;if(abs(area)<0.0001)return;
 if(area<0){vec3 t=b;b=c;c=t;vec4 tc=bc;bc=cc;cc=tc;}
 // Separate the blocker cap from its receiver by four 24-bit depth
 // steps. One step can round back onto a shallow moving surface.
 if(blocker!=0){float inset=dot(cross(b-a,c-a),eye-a)>=0?4.0:-4.0;
  ac.z+=inset*ac.w/8388608.0;bc.z+=inset*bc.w/8388608.0;cc.z+=inset*cc.w/8388608.0;}
 vec4 d=project(vec3(a.x,bottom,a.z)),e=project(vec3(b.x,bottom,b.z)),f=project(vec3(c.x,bottom,c.z));
 tri(ac,bc,cc);tri(d,f,e);tri(ac,d,bc);tri(bc,d,e);tri(bc,e,cc);tri(cc,e,f);tri(cc,f,ac);tri(ac,f,d);
}
void main(){vec3 p[4];vec4 clip[4];int n=0;
 if(blocker==0){for(int i=0;i<3;i++){p[i]=world[i];p[i].y=ceiling;}
  prism(p[0],p[1],p[2],project(p[0]),project(p[1]),project(p[2]));return;}
 for(int i=0;i<3;i++){int j=(i+1)%3;vec3 a=world[i],b=world[j];bool ia=a.y<ceiling,ib=b.y<ceiling;
  if(ia){p[n]=a;clip[n++]=receiverClip[i];}
  if(ia!=ib){float t=(ceiling-a.y)/(b.y-a.y);p[n]=mix(a,b,t);clip[n++]=mix(receiverClip[i],receiverClip[j],t);}}
 for(int i=1;i+1<n;i++)prism(p[0],p[i],p[i+1],clip[0],clip[i],clip[i+1]);
}
)GLSL";
inline constexpr const char* solid=R"GLSL(#version 150 compatibility
out vec4 colour;void main(){colour=vec4(1);}
)GLSL";
inline constexpr const char* full=R"GLSL(#version 150 compatibility
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);}
)GLSL";
inline constexpr const char* flat=R"GLSL(#version 150 compatibility
uniform mat4 model,viewProjection;uniform float ceiling;
void main(){vec3 p=(model*gl_Vertex).xyz;p.y=ceiling;gl_Position=viewProjection*vec4(p,1);}
)GLSL";
// Match scene_vertex and the CPU projector below. Qualifying only this
// gl_Position as invariant can round sceneClip's Z differently from the
// opaque draw. GL_EQUAL then rejects bands of the very same triangle.
inline constexpr const char* receiver=R"GLSL(#version 150 compatibility
)GLSL" WOJ_CITY_CLIP_GLSL R"GLSL(
void main(){gl_Position=sceneClip();}
)GLSL";
// The CPU projector can run with a GLSL 1.10 scene and no postprocessing.
inline constexpr const char* projected="#version 110\n" WOJ_CITY_CLIP_GLSL R"GLSL(
void main(){gl_Position=sceneClip();gl_FrontColor=gl_Color;}
)GLSL";
inline constexpr const char* colour=R"GLSL(#version 110
void main(){gl_FragColor=gl_Color;}
)GLSL";
inline constexpr const char* composite=R"GLSL(#version 150 compatibility
uniform sampler2D shadowMask;uniform float opacity;uniform int soft;out vec4 colour;
void main(){float a=soft!=0?texelFetch(shadowMask,ivec2(gl_FragCoord.xy),0).r:1.0;colour=vec4(0,0,0,opacity*a);}
)GLSL";
// GP1's separable Gaussian, inward-only final stencil restriction. Full-radius
// taps are generated once; no reduced resolution or CPU mask readback.
inline constexpr const char* blur=R"GLSL(#version 150 compatibility
uniform sampler2D shadowMask;uniform vec2 axis;uniform int pairs;
uniform float centreWeight;uniform vec2 taps[256];out vec4 colour;
float coverage(vec2 p){vec2 size=vec2(textureSize(shadowMask,0));
 if(any(lessThan(p,vec2(0.5)))||any(greaterThan(p,size-0.5)))return 0.0;
 return texture(shadowMask,p/size).r;}
void main(){float a=centreWeight*coverage(gl_FragCoord.xy);
 for(int i=0;i<pairs;i++){vec2 d=axis*taps[i].x;a+=taps[i].y*(coverage(gl_FragCoord.xy+d)+coverage(gl_FragCoord.xy-d));}
 colour=vec4(a,0,0,1);}
)GLSL";
}
