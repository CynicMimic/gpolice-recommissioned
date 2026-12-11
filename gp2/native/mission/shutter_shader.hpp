#pragma once
// Remastered flight blur (docs/FRONTEND-BLUR.md). The scene shader writes each
// pixel's screen displacement across the whole exposure. These programs reduce
// that field to tiles and gather a fading trail behind moving surfaces.
namespace woj::mission::shutter_shader {
// The longest trail at Blur Intensity 100 %, as a share of the drawable
// height (1080p: 65 pixels). The intensity shortens it in proportion.
inline constexpr float longest_trail=0.06f;
// Blur Intensity 100 % doubles every displacement the exposure records, so the
// strongest setting has twice the 10 December 2026 trails and 50 % has them.
inline constexpr float full_intensity_gain=2.f;
// Stage 0 reduces block x block full-resolution vectors, stage 1 reduces those
// blocks into tiles and stage 2 takes each tile's 3 x 3 neighbourhood. Every
// stage keeps the fastest motion and a second motion that differs from it.
// viewportPixels turns a recorded displacement into pixels and carries the
// intensity gain; maximumLength is the longest trail at this intensity.
inline constexpr const char* maximum=R"GLSL(
uniform sampler2D vectors;
uniform vec2 viewportPixels;
uniform float maximumLength;
uniform int stage, block;
out vec4 result;
float length2(vec2 v){return dot(v,v);}
vec2 limited(vec2 v){float l=length(v);return l>maximumLength?v*(maximumLength/l):v;}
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
    int count=stage==2?3:block;
    ivec2 base=stage==2?anchor-ivec2(1):anchor*block;
    vec2 primary=vec2(0),secondary=vec2(0);
    for(int y=0;y<count;++y)for(int x=0;x<count;++x){
        ivec2 at=base+ivec2(x,y);
        if(stage!=2 && (at.x>=size.x || at.y>=size.y))continue;
        vec4 v=texelFetch(vectors,clamp(at,ivec2(0),size-1),0);
        if(stage==0){if(v.w>0.99)consider(limited(v.xy*viewportPixels),primary,secondary);}
        else {consider(v.xy,primary,secondary);consider(v.zw,primary,secondary);}
    }
    result=vec4(primary,secondary);
}
)GLSL";
// A trailing exposure: time t runs from 0 (the presented pose) to 1 (the
// shutter opening) and weighs 1 - t, so trails fade out behind moving surfaces.
// At time t a pixel shows the surface that is now at pixel + velocity * t:
// its own surface, or a nearer one arriving along a neighbourhood motion.
inline constexpr const char* gather=R"GLSL(
uniform sampler2D sceneImage, motionImage, tileImage;
uniform vec4 sceneRect;
uniform vec2 viewportPixels;
uniform float maximumLength;
uniform int tileSize;
#ifdef SMAA_GLSL_3
uniform sampler2D blendWeights;
vec3 sharpColour(vec2 uv) {
    vec4 offset;
    SMAANeighborhoodBlendingVS(uv,offset);
    return SMAANeighborhoodBlendingPS(uv,offset,sceneImage,blendWeights).rgb;
}
#else
in vec2 texcoord;
vec3 sharpColour(vec2 uv){return texture(sceneImage,uv).rgb;}
#endif
out vec4 colour;
vec2 drawable,low,high;
float depth;
vec2 own;
float sameMotion;
vec3 current;
vec2 limited(vec2 v){float l=length(v);return l>maximumLength?v*(maximumLength/l):v;}
vec4 surface(vec2 p){
    vec4 s=texelFetch(motionImage,ivec2(p),0);
    s.xy=limited(s.xy*viewportPixels);
    if(s.z<=0.0)s.z=32.0;
    return s;
}
// This pixel's own surface, which was at pixel + offset when it showed here.
// A nearer surface moving differently now hides that point: keep the
// presented colour rather than borrow the occluder's. The cockpit and the
// player's craft (coverage 0) are not part of the world: a sample that lands
// on them is dropped (alpha 0), so the world blurs evenly up to their edges.
vec4 ownColour(vec2 offset){
    if(dot(offset,offset)<0.25)return vec4(current,1);
    vec2 p=clamp(gl_FragCoord.xy+offset,low,high);
    vec4 s=surface(p);
    if(s.w<0.99)return vec4(0);
    if(s.z+0.08<depth && length(s.xy-own)>sameMotion)return vec4(current,1);
    // The texel itself: filtering would mix in a cockpit neighbour.
    return vec4(texelFetch(sceneImage,ivec2(p),0).rgb,1);
}
struct Hit {vec3 rgb;float alpha;float depth;};
// A nearer surface found along a neighbourhood motion covers this pixel at
// time t when its own trajectory passes here.
// Measured from the centre of the texel read, so no surface is credited with
// a pixel it did not reach.
Hit arriving(vec2 direction,float t){
    vec2 p=floor(clamp(gl_FragCoord.xy+direction*t,low,high))+0.5;
    vec4 s=surface(p);
    float miss=length(p-gl_FragCoord.xy-s.xy*t);
    float alpha=s.w>0.99?(1.0-smoothstep(0.6,1.5,miss))*smoothstep(0.015,0.12,depth-s.z):0.0;
    return Hit(alpha>0.0?texelFetch(sceneImage,ivec2(p),0).rgb:vec3(0),alpha,s.z);
}
float noise(vec2 p){return fract(52.9829189*fract(dot(p,vec2(0.06711056,0.00583715))));}
void main() {
    current=sharpColour(texcoord);
    if(any(lessThan(texcoord,sceneRect.xy)) || any(greaterThan(texcoord,sceneRect.zw))){colour=vec4(current,1);return;}
    vec4 tile=texelFetch(tileImage,ivec2(gl_FragCoord.xy)/tileSize,0);
    if(dot(tile.xy,tile.xy)<0.25){colour=vec4(current,1);return;}
    drawable=vec2(textureSize(sceneImage,0));
    low=sceneRect.xy*drawable;high=sceneRect.zw*drawable;
    vec4 here=surface(gl_FragCoord.xy);
    if(here.w<0.99){colour=vec4(current,1);return;}
    depth=here.z;own=here.xy;
    // Motions this close to the pixel's own are followed by its own samples.
    sameMotion=max(2.0,0.25*length(own));
    bool first=length(tile.xy-own)>sameMotion;
    bool second=dot(tile.zw,tile.zw)>0.25 && length(tile.zw-own)>sameMotion && length(tile.zw-tile.xy)>1.0;
    // About one sample per 2.5 pixels of the longest nearby trail, 3 to 24.
    int count=int(clamp(ceil(length(tile.xy)/2.5),3.0,24.0));
    float jitter=noise(gl_FragCoord.xy);
    vec3 sum=vec3(0);float total=0.0;
    for(int i=0;i<count;++i){
        float t=(float(i)+jitter)/float(count);
        vec4 base=ownColour(own*t);
        if(base.a==0.0)continue;
        vec3 c=base.rgb;
        Hit near=Hit(vec3(0),0.0,32.0),far=near;
        if(first)near=arriving(tile.xy,t);
        if(second)far=arriving(tile.zw,t);
        // Both motions can reach the same surface: count its coverage once.
        // Otherwise the nearer surface covers the farther one.
        if(near.alpha>0.0 && far.alpha>0.0 && abs(near.depth-far.depth)<0.08){
            if(far.alpha>near.alpha)near=far;
            far.alpha=0.0;
        }
        if(far.depth<near.depth){Hit swap=near;near=far;far=swap;}
        c=mix(mix(c,far.rgb,far.alpha),near.rgb,near.alpha);
        float weight=1.0-t;
        sum+=weight*c;total+=weight;
    }
    colour=vec4(total>0.0?sum/total:current,1);
}
)GLSL";
}
