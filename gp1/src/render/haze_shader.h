#ifndef GP_HAZE_SHADER_H
#define GP_HAZE_SHADER_H
/* Surface distance comes from clip W, before depth-buffer quantization.
 * A zero reciprocal W denotes the empty background, at the finite horizon.
 * Return (surface transmission, added dome-colour fraction). The finite
 * horizon and geometry agree before OEM culling; no infinite-colour backdrop.
 * haze_added uses static interleaved spatial noise, at most +/- half an RGB8
 * code value. Scaling by the added term preserves zero channels/clear air. */
#define GP_HAZE_GLSL \
"uniform vec4 haze_projection; uniform vec4 haze_viewport; uniform vec4 haze_model;\n" \
"uniform vec4 haze_anchor;\n" \
"uniform vec2 haze_depth; uniform vec2 haze_range; uniform mat3 haze_inverse; uniform vec3 haze_colour;\n" \
"vec3 haze_added(vec2 pixel,float fraction){vec3 c=haze_colour*fraction;\n" \
" float noise=fract(52.9829189*fract(dot(floor(pixel),vec2(.06711056,.00583715))))-.5;\n" \
" return c+noise*min(vec3(1.0/255.0),2.0*c); }\n" \
"float haze_integral(float y){float h=haze_model.y;return y<=0.0?0.0:y>=h?y-h*.5:y*y/(2.0*h); }\n" \
"float haze_transmit(vec3 delta){float dy=delta.y,y=haze_model.x-haze_model.w;\n" \
" if(max(y,y+dy)<=0.0)return 1.0;\n" \
" float mean=abs(dy)<.01?clamp(y/haze_model.y,0.0,1.0):(haze_integral(y+dy)-haze_integral(y))/dy;\n" \
" return exp(-clamp(mean,0.0,1.0)*length(delta)*haze_model.z); }\n" \
"vec2 haze_factors(vec2 pixel,float reciprocal_w){\n" \
" vec2 xy=(pixel-haze_viewport.xy)*haze_viewport.zw;\n" \
" float z=reciprocal_w>0.0?16.0/reciprocal_w:16.0*haze_depth.y;\n" \
" vec3 ray=haze_inverse*vec3((xy.x-haze_projection.x)*2.0/haze_projection.z,(haze_projection.y-xy.y)*2.0/haze_projection.w,1.0);\n" \
" if(haze_anchor.w>0.0){\n" \
"  float rayLength=length(ray);vec3 direction=ray/rayLength;vec3 origin=haze_anchor.xyz;\n" \
"  float along=dot(origin,direction);float radius=haze_range.y;\n" \
"  float discriminant=along*along+radius*radius-dot(origin,origin);\n" \
"  float horizon=max(0.0,-along+sqrt(max(0.0,discriminant)));\n" \
"  if(discriminant<0.0)horizon=0.0;\n" \
"  float distance=z*rayLength;float radialDistance=length(origin+ray*z);\n" \
"  float t=haze_transmit(direction*min(distance,horizon));\n" \
"  float fade=smoothstep(haze_range.x,radius,radialDistance);\n" \
"  float back=haze_transmit(direction*horizon);\n" \
"  return vec2(t*(1.0-fade),mix(1.0-t,1.0-back,fade)); }\n" \
" float end=haze_range.y;if(end>0.0&&max(haze_model.x,haze_model.x+ray.y*end)<=haze_model.w)return vec2(1,0);float t=haze_transmit(ray*(end>0.0?min(z,end):z));\n" \
" if(end<=0.0||z<=haze_range.x)return vec2(t,1.0-t);\n" \
" float fade=smoothstep(haze_range.x,end,z);float back=haze_transmit(ray*end);\n" \
" return vec2(t*(1.0-fade),mix(1.0-t,1.0-back,fade)); }\n"
#endif
