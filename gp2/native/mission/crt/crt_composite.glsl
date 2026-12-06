#version 130
// Original compact VGA presentation. No upstream shader code is copied.
in vec2 coord;
out vec4 colour;
uniform sampler2D source_image, room_image, glow_image, room_motion;
uniform bool has_motion;
uniform vec4 source_rect, screen_rect, scene_rect;
uniform vec2 output_size;
uniform float environment;
const float PI=3.14159265359;
vec3 linearize(vec3 c){return pow(max(c,vec3(0)),vec3(2.2));}
vec3 signal_at(vec2 uv){
    vec2 half_texel=.5/vec2(textureSize(source_image,0));
    vec2 p=source_rect.xy+vec2(uv.x,1-uv.y)*source_rect.zw;
    p=clamp(p,source_rect.xy+half_texel,source_rect.xy+source_rect.zw-half_texel);
    return linearize(texture(source_image,p).rgb);
}
float sinc(float x){return abs(x)<.0001?1:sin(x)/x;}
float rounded_box(vec2 p,vec2 half_size,float radius){
    vec2 q=abs(p)-half_size+radius;
    return length(max(q,0))+min(max(q.x,q.y),0)-radius;
}
float lamp(vec2 p,vec2 centre){
    // Soft elongated lamp cores and restrained glass diffusion.
    vec2 d=abs(p-centre);
    float core=exp(-pow(d.x/.073,6)-pow(d.y/.012,2));
    float halo=exp(-pow(d.x/.092,4)-pow(d.y/.027,2));
    return .075*core+.018*halo;
}
void main(){
    vec2 pixel=vec2(coord.x,1-coord.y)*output_size;
    vec2 scene=(pixel-scene_rect.xy)/scene_rect.zw;
    vec2 scene_dx=dFdx(scene),scene_dy=dFdy(scene);
    vec2 face=(pixel-screen_rect.xy)/screen_rect.zw;
    // Use physical isotropic units for glass corners and local bezel lighting.
    vec2 p=(pixel-screen_rect.xy-screen_rect.zw*.5)/screen_rect.w;
    float sd=rounded_box(p,vec2(2.0/3.0,.5),.009);
    float aa=max(fwidth(sd),.00001);
    float glass=1-smoothstep(-aa,aa,sd);
    vec3 room=vec3(0);
    if(glass<1.0 && all(greaterThanEqual(scene,vec2(0)))&&all(lessThanEqual(scene,vec2(1)))){
        vec3 art=textureGrad(room_image,scene,scene_dx,scene_dy).rgb;
        if(has_motion) {
            vec3 change=textureGrad(room_motion,scene,scene_dx,scene_dy).rgb;
            art=clamp(art+2.0*(change-vec3(128.0/255.0)),0.0,1.0);
        }
        room=linearize(art);
        float outer=min(scene.x,1-scene.x);
        room*=smoothstep(0,.035,outer)*environment;
    }
    if(glass<1.0 && sd<.16){
        vec3 light=texture(glow_image,vec2(clamp(face.x,0,1),1-clamp(face.y,0,1))).rgb;
        float spill=exp(-max(sd,0)*48)*.20+exp(-max(sd,0)*18)*.018;
        // Confine spill to the near bezel. The far room remains the supplied image.
        room+=light*spill*environment*(1-glass)*
            (1-smoothstep(.09,.16,max(sd,0)));
    }
    vec3 emitted=vec3(0);
    if(glass>0){
        vec2 q=face*2-1;
        vec2 uv=(q*(1+.018*q.yx*q.yx)*1.018+1)*.5;
        if(all(greaterThanEqual(uv,vec2(0)))&&all(lessThanEqual(uv,vec2(1)))){
            // Keep the high-resolution master; a very small horizontal spot
            // reconstruction softens RGB/VGA edges without a 640px downsample.
            vec2 dx=vec2(.24/640,0);
            vec3 c=signal_at(uv)*.70+(signal_at(uv-dx)+signal_at(uv+dx))*.15;
            float luma=dot(c,vec3(.2126,.7152,.0722));
            float sigma=.29+.17*sqrt(clamp(luma,0,1));
            float footprint=fwidth(uv.y)*480;
            float beam_visibility=(1-smoothstep(.60,1.05,footprint))*sinc(PI*footprint);
            // First harmonic of an energy-normalized Gaussian beam comb.
            // Brighter current widens the beam; unresolved structure integrates
            // to its mean instead of aliasing into moving dark bands.
            float beam=1+2*exp(-2*PI*PI*sigma*sigma)*
                cos(2*PI*(uv.y*480-.5))*beam_visibility;
            float triads=550;
            float mx=fwidth(uv.x)*triads,my=fwidth(uv.y)*412.5;
            float mask_visibility=(1-smoothstep(.24,.43,mx))*
                (1-smoothstep(.5,.9,my));
            float phase=uv.x*triads;
            vec3 stripes=cos(2*PI*(vec3(phase)-vec3(0,1.0/3.0,2.0/3.0)));
            float dots=.75+.25*cos(2*PI*uv.y*412.5);
            vec3 mask=vec3(1)+.19*mask_visibility*(1-.25*luma)*stripes*dots;
            emitted=c*beam*mask;
            vec3 bloom=texture(glow_image,vec2(uv.x,1-uv.y)).rgb;
            // Preserve black and white levels: localized optical spread with
            // an energy-conserving core, rather than a grey fog over the image.
            emitted=emitted*.965+bloom*.035;
        }
        float reflection=lamp(face,vec2(.165,.166))+lamp(face,vec2(.835,.166));
        // Linear-light chromaticity of the far-left fixture, normalized to
        // unit luminance so the two glass reflections keep their exposure.
        const vec3 lamp_tint=vec3(1.579992,0.896334,0.319049);
        emitted+=lamp_tint*(reflection*environment);
    }
    vec3 result=mix(room,emitted,glass);
    colour=vec4(pow(clamp(result,0,1),vec3(1.0/2.2)),1);
}
