#ifndef GP_HUD_SHADER_H
#define GP_HUD_SHADER_H
#include <math.h>
/* Analytic HD HUD primitive (docs/LEGACY-HARDWARE.md#hud-shader), shared by
 * the OpenGL 3.2 program and the OpenGL 2.x HUD program. p is the position in
 * the primitive's own axes, in logical pixels.
 *
 * hud_aa is half the logical size of one screen pixel along each axis. The
 * mapping from logical to window pixels is affine, so this equals the former
 * fwidth(p)*0.5 exactly; supplying it removes the derivative instructions.
 * hud_erf is a clamped odd polynomial within 0.0011 of erf (the halo moves by
 * under 0.0004 of full scale), evaluated four lanes at a time without exp or
 * division. hud_gain holds the per-frame intensity factors (gp_hud_gain).
 * Together these keep the program inside 64 native fragment instructions. */
#define GP_HUD_GLSL \
"uniform vec2 hud_extent;uniform vec2 hud_aa;uniform vec4 hud_gain;\n" \
"vec4 hud_erf(vec4 x){vec4 s=x*x;return clamp(x*(1.1228559+s*(-.35285057+s*(.084370340+s*(-.011304276+s*.00062591546)))),-1.0,1.0);}\n" \
"float hud_coverage(vec2 p,float k){vec4 e=hud_erf(vec4(p,p-hud_extent)*k);vec2 b=e.xy-e.zw;return b.x*b.y;}\n" \
"vec2 hud_edge(vec2 p){vec4 t=clamp(vec4(p,p-hud_extent)/hud_aa.xyxy*.5+.5,0.0,1.0);t=t*t*(3.0-2.0*t);return t.xy*(1.0-t.zw);}\n" \
"vec4 hud_colour(vec2 p,vec4 tint,vec2 edge){\n" \
" float core=edge.x*edge.y*tint.a,near=hud_coverage(p,4.2089689)*hud_gain.y*tint.a,broad=hud_coverage(p,1.1785113)*hud_gain.z*tint.a;\n" \
" float halo=near+broad*(1.0-near),alpha=core+halo*(1.0-core);\n" \
" vec3 rgb=(min(tint.rgb*hud_gain.x,vec3(1))*core+tint.rgb*halo*(1.0-core))/max(alpha,.000001);\n" \
" return vec4(min(rgb*hud_gain.w,vec3(1)),alpha);}\n"

/* Intensity factors: core brightening, near and broad halo weights (with the
 * two 0.5 factors of each Gaussian-blurred box folded in) and over-unity gain. */
static inline void gp_hud_gain(float intensity,float gain[4]){
    gain[0]=1.f+.10f*intensity;gain[1]=.25f*.36f*intensity;gain[2]=.25f*.30f*intensity;
    gain[3]=1.f+.5f*fmaxf(intensity-1.f,0.f);
}
/* Half a screen pixel in the primitive's axes u and v (unit vectors in
 * logical coordinates), for a viewport of width x height window pixels. */
static inline void gp_hud_antialias(float ux,float uy,float vx,float vy,float logical_width,float logical_height,
                                    float width,float height,float aa[2]){
    const float sx=logical_width/width,sy=logical_height/height;
    aa[0]=fmaxf(.5f*(fabsf(ux)*sx+fabsf(uy)*sy),.0001f);
    aa[1]=fmaxf(.5f*(fabsf(vx)*sx+fabsf(vy)*sy),.0001f);
}
#endif
