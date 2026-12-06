#pragma once
namespace woj::mission::shutter_shader {
// Carry the fastest motion and a materially different moving direction
// through both 4x4 reductions and the neighbouring 16-pixel tiles.
inline constexpr const char* maximum=R"GLSL(
uniform sampler2D vectors;
uniform vec2 viewportPixels;
uniform int stage;
out vec4 result;
float length2(vec2 v){return dot(v,v);}
float distinctness(vec2 candidate,vec2 primary){
    return min(length2(candidate),length2(candidate-primary));
}
void consider(vec2 v,inout vec2 primary,inout vec2 secondary){
    if(length2(v)>length2(primary)){
        vec2 old=primary;primary=v;v=old;
    }
    if(distinctness(v,primary)>distinctness(secondary,primary))secondary=v;
}
void main(){
    ivec2 size=textureSize(vectors,0);
    ivec2 anchor=ivec2(gl_FragCoord.xy);
    ivec2 base=stage==2?anchor-ivec2(1):anchor*4;
    int count=stage==2?3:4;
    vec2 primary=vec2(0),secondary=vec2(0);
    for(int y=0;y<count;++y)for(int x=0;x<count;++x){
        vec4 v=texelFetch(vectors,clamp(base+ivec2(x,y),ivec2(0),size-1),0);
        if(stage==0){if(v.w>0.99)consider(v.xy*viewportPixels,primary,secondary);}
        else {consider(v.xy,primary,secondary);consider(v.zw,primary,secondary);}
    }
    result=vec4(primary,secondary);
}
)GLSL";
// When real pre-HUD scene images bracket every shutter time, reconstruct
// in time. Historical silhouettes include disoccluded colour and moving lights.
inline constexpr const char* history=R"GLSL(
uniform sampler2D leading, nearA,nearB,middleA,middleB,earlyA,earlyB,coverage;
uniform vec4 fraction;
#ifdef DIRECT_HISTORY
layout(rgba8) uniform writeonly image2D saveSharp;
uniform vec4 leadingTap;
#endif
#ifdef SMAA_GLSL_3
uniform sampler2D blendWeights;
#else
in vec2 texcoord;
#endif
out vec4 colour;
void main(){
    ivec2 pixel=ivec2(gl_FragCoord.xy);
#ifdef SMAA_GLSL_3
    vec4 offset;SMAANeighborhoodBlendingVS(texcoord,offset);
    vec3 current=SMAANeighborhoodBlendingPS(texcoord,offset,leading,blendWeights).rgb;
#else
    vec3 current=texelFetch(leading,pixel,0).rgb;
#endif
#ifdef DIRECT_HISTORY
    if(leadingTap.w>0.5)imageStore(saveSharp,pixel,vec4(current,1));
#endif
    if(texelFetch(coverage,pixel,0).w<0.99){colour=vec4(current,1);return;}
#ifdef DIRECT_HISTORY
    vec3 nearHi=leadingTap.x>0.5?current:texelFetch(nearB,pixel,0).rgb;
    vec3 midHi=leadingTap.y>0.5?current:texelFetch(middleB,pixel,0).rgb;
    vec3 earlyHi=leadingTap.z>0.5?current:texelFetch(earlyB,pixel,0).rgb;
#else
    vec3 nearHi=texelFetch(nearB,pixel,0).rgb,midHi=texelFetch(middleB,pixel,0).rgb,earlyHi=texelFetch(earlyB,pixel,0).rgb;
#endif

    vec3 nearColour=mix(texelFetch(nearA,pixel,0).rgb,nearHi,fraction.x);
    vec3 middle=mix(texelFetch(middleA,pixel,0).rgb,midHi,fraction.y);
    vec3 early=mix(texelFetch(earlyA,pixel,0).rgb,earlyHi,fraction.z);
    colour=vec4(mix(current,mix(mix(middle,early,early),nearColour,0.65),0.35),1);
}
)GLSL";
// Each historical tap uses the current surface motion. At an occlusion
// edge also look along the neighbourhood's dominant motion, and admit a
// nearer surface only where its own trajectory reaches the destination.
inline constexpr const char* gather=R"GLSL(
uniform sampler2D sceneImage, motionImage, tileImage;
uniform vec4 sceneRect;
uniform vec2 viewportScale;
uniform float middleTime;
#ifdef SMAA_GLSL_3
uniform sampler2D blendWeights;
vec3 sceneColour(vec2 uv) {
    vec4 offset;
    SMAANeighborhoodBlendingVS(uv,offset);
    return SMAANeighborhoodBlendingPS(uv,offset,sceneImage,blendWeights).rgb;
}
#else
in vec2 texcoord;
vec3 sceneColour(vec2 uv){return texture(sceneImage,uv).rgb;}
#endif
out vec4 colour;
vec4 surface(vec2 uv) {
    vec4 s=texture(motionImage,uv);s.xy*=viewportScale;
    if(s.z<=0.0)s.z=32.0;
    return s;
}
struct Trail {vec3 rgb;float alpha;float depth;};
// Reproject four texel centres separately. Bilinear colour alone mixes the
// cockpit or background into a thin foreground edge before its depth test.
Trail foreground(vec2 uv,vec4 local,vec2 direction,float time,vec2 pixels) {
    vec2 reach=clamp(uv+direction*time,sceneRect.xy,sceneRect.zw);
    vec2 grid=reach*pixels-0.5;
    ivec2 anchor=ivec2(floor(grid)),lo=ivec2(sceneRect.xy*pixels),hi=ivec2(sceneRect.zw*pixels);
    vec2 f=fract(grid);
    float weights[4];
    Trail hit=Trail(vec3(0),0.0,0.0);
    for(int i=0;i<4;++i){
        ivec2 offset=ivec2(i%2,i/2);
        vec2 b=mix(vec2(1)-f,f,vec2(offset));
        vec4 source=texelFetch(motionImage,clamp(anchor+offset,lo,hi),0);
        float depth=source.z>0.0?source.z:32.0;
        float error=length((source.xy*viewportScale-direction)*pixels*time);
        float admission=(1.0-smoothstep(1.0,3.0,error))*smoothstep(0.015,0.12,local.z-depth);
        weights[i]=source.w>0.99?b.x*b.y*admission:0.0;
        hit.alpha+=weights[i];hit.depth+=weights[i]*depth;
    }
    if(hit.alpha<=0.0)return hit;
    hit.depth/=hit.alpha;
    if(hit.alpha>0.999){
        hit.rgb=sceneColour(reach);hit.alpha=1.0;
    } else {
        for(int i=0;i<4;++i)if(weights[i]>0.0){
            ivec2 texel=clamp(anchor+ivec2(i%2,i/2),lo,hi);
            hit.rgb+=weights[i]*sceneColour((vec2(texel)+0.5)/pixels);
        }
        hit.rgb/=hit.alpha;
    }
    return hit;
}
vec3 samplePose(vec2 uv,vec4 local,vec4 directions,float time,vec3 current,vec2 pixels,bvec2 edge) {
    vec2 at=clamp(uv+local.xy*time,sceneRect.xy,sceneRect.zw);
    vec4 source=surface(at);
    // The velocity belongs to the current source texel. Under a bank or
    // perspective expansion it varies across a surface. Solve
    // source = destination + time * velocity(source) once more where the
    // first lookup is on that same surface.
    vec2 correction=(source.xy-local.xy)*time;
    float error=length(correction*pixels);
    if(source.w>0.99 && abs(source.z-local.z)<0.30 && error>0.12 &&
       error<0.35+0.20*length(local.xy*pixels*time)){
        vec2 refined=clamp(at+correction,sceneRect.xy,sceneRect.zw);
        vec4 other=surface(refined);
        if(other.w>0.99 && abs(other.z-source.z)<0.15){
            at=refined;source=other;
        }
    }
    vec3 base=sceneColour(at);
    if(source.w<0.99 || (source.z+0.08<local.z && error>2.0))base=current;
    Trail first=Trail(vec3(0),0.0,32.0),second=first;
    if(edge.x)first=foreground(uv,local,directions.xy,time,pixels);
    if(edge.y)second=foreground(uv,local,directions.zw,time,pixels);
    // Parallel candidates that hit the same surface must not count its
    // partial coverage twice. At an actual crossing compose front-to-back.
    if(abs(first.depth-second.depth)<0.08 && first.alpha>0.0 && second.alpha>0.0){
        if(second.alpha>first.alpha)first=second;
        second.alpha=0.0;
    }
    if(second.depth>first.depth){Trail swap=first;first=second;second=swap;}
    return mix(mix(base,first.rgb,first.alpha),second.rgb,second.alpha);
}
void main() {
    vec3 current=sceneColour(texcoord);
    vec4 local=surface(texcoord);
    if(local.w<0.99 || any(lessThan(texcoord,sceneRect.xy)) || any(greaterThan(texcoord,sceneRect.zw))) {
        colour=vec4(current,1);return;
    }
    vec2 pixels=vec2(textureSize(sceneImage,0));
    vec4 vectors=texelFetch(tileImage,ivec2(gl_FragCoord.xy)/16,0);
    vec2 localPixels=local.xy*pixels;
    bvec2 edge=bvec2(length(vectors.xy-localPixels)>1.0 && dot(vectors.xy,vectors.xy)>0.25,
                     length(vectors.zw-localPixels)>1.0 && length(vectors.zw-vectors.xy)>1.0 &&
                     dot(vectors.zw,vectors.zw)>0.25);
    if(!any(edge) && length(localPixels)<0.01){colour=vec4(current,1);return;}
    vec4 directions=vectors/vec4(pixels,pixels);
    vec3 nearColour=samplePose(texcoord,local,directions,middleTime*0.4,current,pixels,edge);
    vec3 middle=samplePose(texcoord,local,directions,middleTime,current,pixels,edge);
    vec3 early=samplePose(texcoord,local,directions,1.0,current,pixels,edge);
    colour=vec4(mix(current,mix(mix(middle,early,early),nearColour,0.65),0.35),1);
}
)GLSL";
}
