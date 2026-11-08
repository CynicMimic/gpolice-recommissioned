#version 330 core
in vec2 coord;
out vec4 colour;
uniform sampler2D source_image;
uniform vec4 source_rect;
uniform vec2 direction;
uniform int extract;
vec3 sample_light(vec2 uv){
    vec2 half_texel=.5/vec2(textureSize(source_image,0));
    vec2 p=clamp(source_rect.xy+uv*source_rect.zw,
        source_rect.xy+half_texel,source_rect.xy+source_rect.zw-half_texel);
    vec3 c=texture(source_image,p).rgb;
    return extract!=0?pow(max(c,vec3(0)),vec3(2.2)):c;
}
void main(){
    vec3 c=sample_light(coord)*.227027;
    c+=(sample_light(coord+direction*1.384615)+sample_light(coord-direction*1.384615))*.316216;
    c+=(sample_light(coord+direction*3.230769)+sample_light(coord-direction*3.230769))*.070270;
    colour=vec4(c,1);
}
