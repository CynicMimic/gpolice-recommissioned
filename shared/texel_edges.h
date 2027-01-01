/* Smooth texel borders and cutout outlines with MSAA, the same in both games
 * (gp1/docs/NATIVE-MSAA.md, 1 January 2027).
 *
 * Both games draw their magnified art with nearest sampling, so texels stay
 * flat and sharp. MSAA only smooths the edges of polygons: the border between
 * two texels, and the outline of a cutout, kept the full stair-steps. Here a
 * pixel that a texel border crosses mixes the texels on both sides by how much
 * of the pixel each one covers. The border is then as smooth as a polygon
 * edge, never wider than one pixel, and every other pixel keeps its bytes.
 *
 * - The distance to the border, in pixels, gives the share. The texel at the
 *   centre is already read, so one border costs one more read and a corner
 *   three.
 * - In a partly covered pixel the share is the part of its covered samples
 *   that lies beyond the border (gl_SampleMaskIn), so the art beside the
 *   polygon's own part of a texture page stays out of its edge, and the two
 *   triangles of a wall meet without a seam. A driver without
 *   GL_ARB_gpu_shader5 reads one texel at the centroid. A pixel that is covered
 *   whole but touches the edge takes at most 22 % of that art with four samples
 *   and half with two, where it could be all of it.
 * - A cutout's samples keep or drop themselves (gl_SampleMask), each by the
 *   texel at its own position. A driver without GL_ARB_sample_shading keeps
 *   the hard outline.
 * - Minified textures belong to the texture filter. The driver magnifies while
 *   the pixel's longest side in texels is at most the number of anisotropic
 *   probes it takes, so the mixing applies exactly up to there. A pixel with
 *   more than one texel a side reads one at each sample position instead.
 *
 * Loops and branches cost more here than reads, so the samples are worked out
 * together, one in each component of a vector, and the filter is known when the
 * shader is built.
 *
 * The positions are the standard ones of Direct3D 10.1, which NVIDIA, AMD,
 * Intel and Mesa use in OpenGL too. The caller puts
 * SHARED_TEXEL_EDGES_EXTENSION directly after #version, then defines
 * TEXEL_SAMPLES (2 or 4), TEXEL_FILTER (below) and TEXEL_PROBES (the
 * anisotropy, 1 to 16), and writes TEXEL_KEEP_ALL first in main(). GLSL 1.30. */
#ifndef SHARED_TEXEL_EDGES_H
#define SHARED_TEXEL_EDGES_H
#define SHARED_TEXEL_EDGES_EXTENSION \
    "#ifdef GL_ARB_sample_shading\n" \
    "#extension GL_ARB_sample_shading : enable\n" \
    "#define TEXEL_KEEP_ALL gl_SampleMask[0]=-1\n" \
    "#define TEXEL_KEEP(bits) gl_SampleMask[0]=(bits)\n" \
    "#else\n" \
    "#define TEXEL_KEEP_ALL\n" \
    "#define TEXEL_KEEP(bits)\n" \
    "#endif\n" \
    "#ifdef GL_ARB_gpu_shader5\n" \
    "#extension GL_ARB_gpu_shader5 : enable\n" \
    "#define TEXEL_COVERED gl_SampleMaskIn[0]\n" \
    "#endif\n"
/* A draw's state is a vec3: how its texels count, 0 for none of this, then the
 * size of its texture (asking the texture for it costs as much as reading it). */
enum { TEXEL_PLAIN=1, TEXEL_WEIGHTED=2, TEXEL_CUTOUT=3 };   /* opaque: a mean; blended: weighted by alpha */
/* TEXEL_FILTER: nearest when magnified; always; never (outlines only). */
enum { TEXEL_MAGNIFIED=0, TEXEL_NEAREST=1, TEXEL_LINEAR=2 };
#define SHARED_TEXEL_EDGES_GLSL \
    "#if TEXEL_SAMPLES==2\n" \
    "#define TEXEL_X vec4(.25,-.25,0.,0.)\n" \
    "#define TEXEL_Y vec4(.25,-.25,0.,0.)\n" \
    "#define TEXEL_ALL 3\n" \
    "#else\n" \
    "#define TEXEL_X vec4(-.125,.375,-.375,.125)\n" \
    "#define TEXEL_Y vec4(-.375,-.125,.125,.375)\n" \
    "#define TEXEL_ALL 15\n" \
    "#endif\n" \
    "int texel_bits(vec4 kept){ivec4 k=ivec4(kept)*ivec4(1,2,4,8);return k.x|k.y|k.z|k.w;}\n" \
    /* t: the texel at the pixel's centre. inside: uv at the centroid. */ \
    "vec4 texel_edges(sampler2D art,vec4 t,vec2 uv,vec2 inside,vec3 state){\n" \
    " int mode=int(state.x);\n" \
    " vec2 size=state.yz,p=uv*size,x=dFdx(p),y=dFdy(p),slope=vec2(dFdx(t.a),dFdy(t.a));\n" \
    " bool filtered=true;\n" \
    "#if TEXEL_FILTER!=2\n" \
    /* edge: the nearest border on each axis. share: how much of the pixel \
     * lies beyond it. Most pixels have none and end here. */ \
    " vec2 edge=floor(p+.5),share=max(.5-abs(p-edge)*inversesqrt(x*x+y*y+1e-12),0.);\n" \
    " if(share==vec2(0.))return t;\n" \
    " float a=dot(x,x),b=dot(y,y),longest=max(a,b);\n" \
    "#if TEXEL_FILTER==1\n" \
    " filtered=false;\n" \
    "#elif TEXEL_PROBES>1\n" \
    " float k=dot(x,y),major=.5*(a+b+sqrt((a-b)*(a-b)+4.*k*k)),\n" \
    "  probes=clamp(ceil(major/max(abs(x.x*y.y-x.y*y.x),1e-6)),1.,float(TEXEL_PROBES));\n" \
    " filtered=major>1.06*probes*probes;\n" \
    "#else\n" \
    " filtered=longest>1.06;\n" \
    "#endif\n" \
    "#endif\n" \
    /* The filter's own: only a cutout's outline, where its alpha passes a half. */ \
    " if(filtered){\n" \
    "  if(mode!=3||(t.a==1.&&slope==vec2(0.)))return t;\n" \
    "  int bits=texel_bits(vec4(greaterThanEqual(t.a+slope.x*TEXEL_X+slope.y*TEXEL_Y,vec4(.5))))&TEXEL_ALL;\n" \
    "  TEXEL_KEEP(bits);if(bits!=0)t.a=max(t.a,.6);return t;}\n" \
    "#if TEXEL_FILTER!=2\n" \
    " int covered=TEXEL_ALL;\n" \
    "#ifdef TEXEL_COVERED\n" \
    " covered&=TEXEL_COVERED;\n" \
    "#else\n" \
    " vec2 q=inside*size;\n" \
    " if(any(greaterThan(abs(q-p),.075*(abs(x)+abs(y))+1e-4)))return textureLod(art,(floor(q)+.5)/size,0.);\n" \
    "#endif\n" \
    " vec4 held=vec4(notEqual(covered&ivec4(1,2,4,8),ivec4(0)));\n" \
    "#if TEXEL_FILTER==1||TEXEL_PROBES>1\n" \
    /* More than one texel a side: one read for each sample. */ \
    " if(longest>1.06){\n" \
    "  vec4 sum=vec4(0.),px=p.x+x.x*TEXEL_X+y.x*TEXEL_Y,py=p.y+x.y*TEXEL_X+y.y*TEXEL_Y;\n" \
    "  for(int i=0;i<TEXEL_SAMPLES;i++){\n" \
    "   if(held[i]==0.)continue;\n" \
    "   vec4 c=textureLod(art,(floor(vec2(px[i],py[i]))+.5)/size,0.);\n" \
    "   if(mode==3&&c.a<.5){held[i]=0.;continue;}\n" \
    "   if(mode==2)c.rgb*=c.a;\n" \
    "   sum+=c;}\n" \
    "  if(mode==3)TEXEL_KEEP(texel_bits(held));\n" \
    "  float kept=dot(held,vec4(1.));if(kept==0.)return vec4(t.rgb,0.);\n" \
    "  return vec4(sum.rgb/(mode==2?max(sum.a,1e-6):kept),sum.a/kept);}\n" \
    "#endif\n" \
    " vec2 own=floor(p),other=2.*edge-1.-own;\n" \
    /* Which samples lie beyond each border. */ \
    " vec4 bx=vec4(notEqual(floor(p.x+x.x*TEXEL_X+y.x*TEXEL_Y),vec4(own.x))),\n" \
    "  by=vec4(notEqual(floor(p.y+x.y*TEXEL_X+y.y*TEXEL_Y),vec4(own.y)));\n" \
    " if(covered!=TEXEL_ALL)share=vec2(dot(held,bx),dot(held,by))/max(dot(held,vec4(1.)),1.);\n" \
    /* The driver may have rounded a centre on the border the other way, and \
     * anisotropic probes may have mixed texels. */ \
    " if(TEXEL_PROBES>1||any(lessThan(abs(p-edge),vec2(.004))))t=textureLod(art,(own+.5)/size,0.);\n" \
    /* h, v, d: the texels across, up or down, and at the corner. */ \
    " bool wide=share.x>0.;vec4 h=t,v=t,d=t;\n" \
    " if(wide||share.y>0.){\n" \
    "  d=textureLod(art,((wide?vec2(other.x,own.y):vec2(own.x,other.y))+.5)/size,0.);\n" \
    "  if(wide)h=d;else v=d;\n" \
    "  if(wide&&share.y>0.){v=textureLod(art,(vec2(own.x,other.y)+.5)/size,0.);d=textureLod(art,(other+.5)/size,0.);}}\n" \
    /* The outline of a cutout: each sample keeps or drops itself. */ \
    " if(mode==3&&(h.a!=t.a||v.a!=t.a||d.a!=t.a)){\n" \
    "  held*=vec4(greaterThanEqual(mix(mix(vec4(t.a),vec4(h.a),bx),mix(vec4(v.a),vec4(d.a),bx),by),vec4(.5)));\n" \
    "  TEXEL_KEEP(texel_bits(held));\n" \
    "  float kept=dot(held,vec4(1.));if(kept==0.)return vec4(t.rgb,0.);\n" \
    "  bx*=held;held-=bx;\n" \
    "  return (t*dot(held,1.-by)+h*dot(bx,1.-by)+v*dot(held,by)+d*dot(bx,by))/kept;}\n" \
    " if(mode==2){t.rgb*=t.a;h.rgb*=h.a;v.rgb*=v.a;d.rgb*=d.a;}\n" \
    " t=mix(mix(t,h,share.x),mix(v,d,share.x),share.y);\n" \
    " if(mode==2&&t.a>0.)t.rgb/=t.a;\n" \
    " return t;\n" \
    "#endif\n" \
    "}\n"
#endif
