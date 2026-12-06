#include "hud_emblems.hpp"
#include "hud_police_mark.hpp"
#include "graphics.hpp"
#include "palette_gamma.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <type_traits>
#include <vector>

namespace woj::mission {
namespace {
struct Point {float x,y;};
using Loop=std::vector<Point>;
using Contours=std::vector<Loop>;
float distance(Point a,Point b) {return std::hypot(a.x-b.x,a.y-b.y);}
Point along(Point a,Point b,float t) {return {a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};}

// Reduce sampling noise before fitting curves. Split a closed ring into two
// open arcs so that the seam is treated like every other part of the boundary.
void simplify(const Loop& ring,int first,int last,Loop& result,float tolerance=.34f) {
    const Point a=ring[first],b=ring[last];
    const float dx=b.x-a.x,dy=b.y-a.y,length2=dx*dx+dy*dy;
    float worst=tolerance;
    int split=first;
    for(int i=first+1;i<last;++i) {
        const auto p=ring[i];
        const float t=length2?std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/length2,0.f,1.f):0;
        const float error=distance(p,along(a,b,t));
        if(error>worst) {worst=error;split=i;}
    }
    if(split==first) {result.push_back(a);return;}
    simplify(ring,first,split,result,tolerance);
    simplify(ring,split,last,result,tolerance);
}

// Marching squares bevels a corner even when the two strokes leading into
// it are straight. Extend well-supported edges across a short bevel, within
// the uncertainty of the source sample. Never extend a shallow, curved join.
void sharpen_joins(Loop& loop) {
    for(size_t i=0;loop.size()>=4 && i<loop.size();) {
        const auto n=loop.size();
        const Point a=loop[(i+n-1)%n],b=loop[i],c=loop[(i+1)%n],d=loop[(i+2)%n];
        const Point u{b.x-a.x,b.y-a.y},v{d.x-c.x,d.y-c.y};
        const auto cross=[](Point p,Point q){return p.x*q.y-p.y*q.x;};
        const float bevel=distance(b,c),la=distance(a,b),lb=distance(c,d),det=cross(u,v);
        if(bevel>1.65f || std::min(la,lb)<std::max(1.25f,bevel*1.35f) ||
           std::abs(det)<.32f*la*lb) {++i;continue;}
        const Point gap{c.x-b.x,c.y-b.y};
        const float t=cross(gap,v)/det,s=cross(u,gap)/det;
        if(t<0 || s<0 || std::max(t*la,s*lb)>1.45f) {++i;continue;}
        loop[i]={b.x+t*u.x,b.y+t*u.y};
        loop.erase(loop.begin()+(i+1)%n);
        if(i+1==n)i=0;
    }
}

// Adjacent half-tone samples may put the ends of a long ruled stroke on
// opposite sides of the same grid line. Estimate its level from crossings
// along the middle of the run, away from the bevel at either end.
void straighten_runs(Loop& polygon,const Loop& samples) {
    Loop fitted=polygon;
    for(size_t i=0;i<polygon.size();++i) {
        const size_t j=(i+1)%polygon.size();
        const Point a=polygon[i],b=polygon[j];
        const bool horizontal=std::abs(b.x-a.x)>=std::abs(b.y-a.y);
        auto across=[&](Point p){return horizontal?p.x:p.y;};
        auto normal=[&](Point p){return horizontal?p.y:p.x;};
        const float span=across(b)-across(a),drift=normal(b)-normal(a);
        if(std::abs(span)<1.85f || std::abs(drift)>std::min(.86f,.23f*std::abs(span)))continue;
        std::vector<float> levels;
        for(Point p:samples) {
            const float t=(across(p)-across(a))/span;
            if(t>.12f && t<.88f && std::abs(normal(p)-(normal(a)+t*drift))<.43f)
                levels.push_back(normal(p));
        }
        if(levels.empty())continue;
        auto middle=levels.begin()+levels.size()/2;
        std::nth_element(levels.begin(),middle,levels.end());
        if(horizontal)fitted[i].y=fitted[j].y=*middle;
        else fitted[i].x=fitted[j].x=*middle;
    }
    polygon=std::move(fitted);
}

void fit_ring(Loop ring,Contours& out,bool fine=false) {
    int far=0;
    for(int i=1;i<int(ring.size());++i)
        if(distance(ring[i],ring.front())>distance(ring[far],ring.front()))far=i;
    ring.push_back(ring.front());
    Loop fit;
    simplify(ring,0,far,fit,fine?.12f:.34f);
    simplify(ring,far,int(ring.size())-1,fit,fine?.12f:.34f);
    if(fit.size()<3) {ring.pop_back();fit=ring;}
    if(!fine){sharpen_joins(fit);straighten_runs(fit,ring);}
    out.push_back(std::move(fit));
}

Point mirror(Point p,float axis){return {2*axis-p.x,p.y};}

// Fit reflected strokes from one half of a bilaterally symmetric material.
// Centre crossings become exact endpoints so the two halves meet seamlessly.
void fit_symmetric(const Loop& ring,float axis,Contours& out) {
    const auto right=std::max_element(ring.begin(),ring.end(),[](Point a,Point b){return a.x<b.x;});
    if(right->x<=axis) {
        fit_ring(ring,out);
        Loop twin=out.back();
        for(auto& p:twin)p=mirror(p,axis);
        out.push_back(std::move(twin));
        return;
    }
    Loop half;
    size_t j=right-ring.begin();
    for(size_t k=0;k<ring.size();++k) {
        const Point a=ring[j];j=(j+1)%ring.size();const Point b=ring[j];
        if((a.x<axis)!=(b.x<axis)) {
            const Point mid{axis,a.y+(b.y-a.y)*(axis-a.x)/(b.x-a.x)};
            half.push_back(mid);
            if(b.x>=axis) {
                Loop fit;
                simplify(half,0,int(half.size())-1,fit);
                fit.push_back(mid);
                if(fit.size()==2 && half.size()>2)fit=half;
                for(int i=int(fit.size())-2;i>0;--i)fit.push_back(mirror(fit[i],axis));
                if(fit.size()>=3) {
                    sharpen_joins(fit);
                    straighten_runs(fit,ring);
                    out.push_back(std::move(fit));
                }
                half.clear();
            }
        }
        if(b.x<axis)half.push_back(b);
    }
}

// March the level set between sample centres. Shared grid-edge indices join
// the segments exactly. A ring of transparent samples closes boundary strokes.
Contours trace(const std::vector<float>& field,int stride,float level,float axis,bool fine=false) {
    struct Node {Point pos{};std::array<int,2> links{};int count=0;bool seen=false;};
    std::vector<Node> nodes(2*field.size());
    const int rows=int(field.size())/stride;
    for(int y=0;y<rows-1;++y)for(int x=0;x<stride-1;++x) {
        const int p=y*stride+x;
        const int corners[]={p,p+1,p+stride+1,p+stride};
        const int edges[]={2*p,2*(p+1)+1,2*(p+stride),2*p+1};
        int crossings[4],count=0;
        for(int k=0;k<4;++k) {
            const int a=corners[k],b=corners[(k+1)%4];
            if((field[a]>level)==(field[b]>level))continue;
            const float t=(level-field[a])/(field[b]-field[a]);
            auto point=[&](int index){return Point{index%stride-.5f,index/stride-.5f};};
            nodes[edges[k]].pos=along(point(a),point(b),t);
            crossings[count++]=edges[k];
        }
        auto join=[&](int a,int b) {
            nodes[a].links[nodes[a].count++]=b;
            nodes[b].links[nodes[b].count++]=a;
        };
        if(count==2)join(crossings[0],crossings[1]);
        if(count==4) {
            // Bilinear saddle: connect regions on the stronger diagonal.
            const float diagonal=(field[corners[0]]-level)*(field[corners[2]]-level)
                                -(field[corners[1]]-level)*(field[corners[3]]-level);
            if(diagonal<0)std::rotate(crossings,crossings+1,crossings+4);
            join(crossings[0],crossings[1]);join(crossings[2],crossings[3]);
        }
    }
    Contours contours;
    for(int start=0;start<int(nodes.size());++start) {
        if(nodes[start].seen || nodes[start].count!=2)continue;
        Loop ring;
        int prev=-1,current=start;
        do {
            auto& node=nodes[current];node.seen=true;ring.push_back(node.pos);
            const int next=node.links[node.links[0]==prev?1:0];
            prev=current;current=next;
        } while(current!=start);
        if(axis<0)fit_ring(std::move(ring),contours,fine);
        else fit_symmetric(ring,axis,contours);
    }
    return contours;
}

// Infer a reflection axis from the bright footprint and check it against the
// entire material. Asymmetric lettering keeps both of its original sides.
float reflection_axis(std::vector<float>& light,std::vector<float>& alpha,int stride,float peak) {
    int left=stride,right=0;
    for(size_t i=0;i<light.size();++i)if(light[i]>peak*.5f) {
        const int x=int(i%stride);
        left=std::min(left,x);right=std::max(right,x);
    }
    const int centre=left+right;
    float mass=0,error=0;
    for(size_t i=0;i<light.size();++i) {
        const int x=int(i%stride),other=centre-x;
        const float peer=other>=0 && other<stride?light[i-x+other]:0.f;
        mass+=light[i]+peer;error+=std::abs(light[i]-peer);
    }
    if(mass==0 || error>.03f*mass)return -1;
    for(size_t i=0;i<light.size();++i) {
        const int x=int(i%stride),other=centre-x;
        if(x>=other || other>=stride)continue;
        const size_t j=i-x+other;
        light[i]=light[j]=(light[i]+light[j])*.5f;
        alpha[i]=alpha[j]=(alpha[i]+alpha[j])*.5f;
    }
    return (centre-1)*.5f;
}

bool coverage(FT_Library library,const Contours& loops,int w,int h,Point scale,Point offset,
              std::vector<unsigned char>& out,bool quadratic_controls=false) {
    out.assign(w*h,0);
    if(loops.empty())return true;
    std::vector<FT_Vector> points;
    if(loops.size()>FT_OUTLINE_CONTOURS_MAX)return false;
    // FreeType 2.14 made the outline counts, tags and contour indices unsigned.
    using Tag=std::remove_pointer_t<decltype(FT_Outline::tags)>;
    using End=std::remove_pointer_t<decltype(FT_Outline::contours)>;
    std::vector<Tag> tags;
    std::vector<End> ends;
    auto add=[&](Point p,Tag kind) {
        points.push_back({std::lround(64*(offset.x+p.x*scale.x)),
                          std::lround(64*(h-offset.y-p.y*scale.y))});
        tags.push_back(kind);
    };
    for(const auto& ring:loops) {
        for(size_t i=0;i<ring.size();++i) {
            if(quadratic_controls) {
                add(ring[i],i%2==0?FT_CURVE_TAG_ON:FT_CURVE_TAG_CONIC);
                continue;
            }
            const Point p=ring[i],a=ring[(i+ring.size()-1)%ring.size()],b=ring[(i+1)%ring.size()];
            const float da=distance(p,a),db=distance(p,b);
            const float dot=(p.x-a.x)*(b.x-p.x)+(p.y-a.y)*(b.y-p.y);
            // Preserve acute corners; join shallower bends with tangent
            // quadratics. The adjacent straight pieces stay exactly straight.
            if(dot<.52f*da*db || da==0 || db==0) {add(p,FT_CURVE_TAG_ON);continue;}
            const float arm=std::min(1.8f,.46f*std::min(da,db));
            add(along(p,a,arm/da),FT_CURVE_TAG_ON);
            add(p,FT_CURVE_TAG_CONIC);
            add(along(p,b,arm/db),FT_CURVE_TAG_ON);
        }
        if(ring.empty() || points.size()>FT_OUTLINE_POINTS_MAX)return false;
        ends.push_back(static_cast<End>(points.size()-1));
    }
    FT_Outline outline{static_cast<decltype(FT_Outline::n_contours)>(ends.size()),
                       static_cast<decltype(FT_Outline::n_points)>(points.size()),
                       points.data(),tags.data(),ends.data(),FT_OUTLINE_EVEN_ODD_FILL};
    FT_Bitmap bitmap{};
    bitmap.width=w;bitmap.rows=h;bitmap.pitch=w;bitmap.buffer=out.data();
    bitmap.pixel_mode=FT_PIXEL_MODE_GRAY;bitmap.num_grays=256;
    return FT_Outline_Get_Bitmap(library,&outline,&bitmap)==0;
}

struct Ink {Contours contours;int green=0;};
struct Tile {
    GLuint texture=0,phosphor_ink=0;
    float u=0,v=0;
};
struct Material {
    int width=0,height=0;
    bool ruled=false;
    Ink backing,core;
    std::map<int,Contours> plateaus;
    std::vector<Ink> shadows;
    float mirror_axis=-1;
    int frame_w=0,frame_h=0;
    // Target and waypoint may land at different fractions of a display pixel.
    std::map<std::array<int,4>,Tile> tiles;
    void clear_tiles() {
        for(const auto& item:tiles) {
            const GLuint textures[]={item.second.texture,item.second.phosphor_ink};
            glDeleteTextures(2,textures);
        }
        tiles.clear();
    }
};

// The left-hand curves follow the PAL lower lids, cheek-to-jaw turn and
// mouth corners. Endpoints alternate with quadratic controls; the last
// control returns to the first endpoint. The face is centred at source x=10.
std::vector<Ink> civilian_shadows(const unsigned char* corrected,int peak_green) {
    std::vector<Ink> shadows;
    auto pair=[&](Loop left,int sample_x,int sample_y,float strength) {
        const int sample=corrected[4*(32*sample_y+sample_x)+1];
        Loop right=left;
        for(auto& point:right)point=mirror(point,10.f);
        const int green=std::lround(peak_green+strength*(sample-peak_green));
        shadows.push_back({{std::move(left),std::move(right)},green});
    };
    pair({{3.1f,10.35f},{5.25f,10.50f},{8.30f,10.39f},{9.08f,10.55f},
          {8.80f,11.80f},{8.74f,12.09f},{8.55f,12.02f},{7.95f,11.49f},
          {7.12f,11.49f},{3.94f,11.64f}}, 6,11,.82f);
    pair({{1.05f,12.96f},{1.46f,13.87f},{2.98f,14.34f},{4.35f,14.94f},
          {4.93f,16.39f},{4.55f,16.06f},{4.03f,16.29f},{3.30f,16.70f},
          {2.65f,16.01f},{.76f,14.91f}}, 2,14,.56f);
    pair({{7.75f,18.12f},{7.57f,18.66f},{7.25f,18.91f},{6.74f,19.15f},
          {6.26f,19.66f},{6.29f,19.02f},{6.73f,18.56f},{7.20f,18.15f}},
          6,19,.68f);
    return shadows;
}
// PAL pages use a keyed, opaque palette. If a replacement material supplies
// partial alpha, resolve its premultiplied brightness to the nearest stored ink.
int ink_colour(const std::map<int,int>& palette,int shade) {
    auto hi=palette.lower_bound(shade);
    if(hi==palette.begin())return hi->second;
    const auto lo=std::prev(hi);
    if(hi==palette.end() || shade-lo->first<=hi->first-shade)return lo->second;
    return hi->second;
}

std::vector<float> fit_printed_strokes(Material& m,const std::vector<float>& original,
        const std::vector<float>& alpha,const std::map<int,int>& palette,int peak,int low) {
    const int w=m.width,h=m.height,stride=w+2;
    // Repeated equal-length dark runs have ruled edges. Keep the slots straight
    // and read the two neighbouring relief colours independently.
    std::map<std::pair<int,int>,std::vector<int>> horizontal;
    for(int row=1;row<=h;++row)for(int start=1;start<=w;){
        int end=start+1;int j=row*stride+start;
        while(end<=w && original[row*stride+end]==original[j])++end;
        if(end-start>=5 && original[j]>0 && original[j]<peak*.20f &&
           original[j-stride]>peak*.50f && original[j+stride]>peak*.50f)
            horizontal[{start,end}].push_back(row);
        start=end;
    }
    for(const auto& entry:horizontal) {
        const auto& rows=entry.second;
        if(std::adjacent_find(rows.begin(),rows.end(),[](int a,int b){return b-a<=4;})!=rows.end())
            m.ruled=true;
    }
    auto paint=[&](float x0,float x1,float y0,float y1,int val){
        float cap=std::min(.30f,(x1-x0)*.21f);
        Loop poly{{x0+cap,y0},{x1-cap,y0},{x1,y0+.19f},{x1,y1-.19f},
                  {x1-cap,y1},{x0+cap,y1},{x0,y1-.19f},{x0,y0+.19f}};
        m.plateaus[ink_colour(palette,val)].push_back(std::move(poly));
    };
    if(m.ruled)for(auto& [span,rows]:horizontal){
        if(rows.size()<2)continue;
        const int start=span.first,end=span.second;
        for(int row:rows){
            paint(start-1.20f,end-.80f,row-1.f,row,int(original[row*stride+start]));
            for(int off:{-1,1}){
                int yy=row+off;
                for(int xx=start;xx<end;){
                    int stop=xx+1;
                    int g=int(original[yy*stride+xx]);
                    while(stop<end && original[yy*stride+stop]==g)++stop;
                    if(stop-xx>=3 && g>peak*.35f && g<peak*.9f){
                        int left=xx,right=stop;
                        while(left>1 && alpha[yy*stride+left-1] && original[yy*stride+left-1]<peak*.90f)--left;
                        while(right<=w && alpha[yy*stride+right] && original[yy*stride+right]<peak*.90f)++right;
                        float top=off<0?yy-.98f:row-.52f;
                        float bottom=off<0?row-.42f:yy-.02f;
                        paint(left-1.15f,right-.85f,top,bottom,g);
                    }
                    xx=stop;
                }
            }
        }
    }
    // On the faces, print each enclosed run once in the colour from the
    // material. Remove its contribution from the base before fitting the
    // outline. Taper the cap only within the neighbouring samples' coverage.
    std::vector<float> healed=original;

    for(int row=1;row<=h;++row)for(int start=1;start<=w;) {
        const int at=row*stride+start;
        const float g=original[at];
        int end=start+1;
        while(end<=w && original[row*stride+end]==g && alpha[row*stride+end]==alpha[at])++end;
        const int count=end-start;
        int higher=0,lower=0,buried=0;
        for(int xx=start;xx<end;++xx) {
            const int j=row*stride+xx;
            const float before=original[j-stride],after=original[j+stride];
            if(std::min(before,after)>g+peak*.10f && std::max(before,after)>peak*.71f)++higher;
            if(std::max(before,after)<g-peak*.10f && std::min(before,after)<peak*.42f)++lower;
            bool inside=true;
            for(int yy=std::max(1,row-1);yy<=std::min(h,row+1);++yy)
                for(int nx=std::max(1,xx-1);nx<=std::min(w,xx+1);++nx)
                    if(alpha[yy*stride+nx]<127)inside=false;
            if(inside && xx>1 && xx<w && row>1 && row<h)++buried;
        }
        const bool groove=g<peak*.78f && higher*3>=count*2;
        const bool raised=g>peak*.80f && lower*3>=count*2 && count<=4;
        if(!m.ruled && count>=2 && (groove||raised) && buried==count) {
            const bool long_band=count>=w*.38f;
            if(long_band){
                paint(start-.5f,end-1.5f,row-.97f,row-.03f,int(g));
                start=end;
                continue;
            }
            std::vector<float> occupancy(original.size());
            const float bank=raised?float(low):float(peak);
            if(bank==g) {start=end;continue;}
            for(int yy=std::max(1,row-1);yy<=std::min(h,row+1);++yy)
                for(int nx=std::max(1,start-1);nx<=std::min(w,end);++nx){
                    const int index=yy*stride+nx;
                    if(!alpha[index])continue;
                    const bool central=nx>=start && nx<end;
                    const float val=original[index];
                    float portion=std::clamp((val-bank)/(g-bank),0.f,1.f);
                    if(raised && (yy!=row || !central))portion=std::min(portion,.54f);
                    if(!central && yy!=row)portion=std::min(portion,.28f);
                    if(!central && yy==row)portion=std::min(portion,.62f);
                    if(yy!=row){
                        // Only capture the near shoulder. A different well-defined print
                        // on the next source row has its own tone and support.
                        if(std::abs(val-g)<peak*.14f)portion=0;
                        else portion=std::min(portion,.45f);
                    }
                    if(portion<.05f)continue;
                    occupancy[index]=portion;
                    if(raised){
                        healed[index]=std::min(healed[index],std::max(bank,val-portion*(g-bank)));
                    }
                    if(groove){
                        bool banks=original[row*stride+nx-stride]>g+peak*.12f &&
                                   original[row*stride+nx+stride]>g+peak*.12f;
                        if(banks)healed[index]=std::max(healed[index],std::min(bank,val+portion*(bank-g)));
                    }
                }
            auto paths=trace(occupancy,stride,.5f,-1,true);
            for(auto& path:paths)m.plateaus[ink_colour(palette,int(g))].push_back(std::move(path));
        }
        start=end;
    }

    return healed;
}

int power_of_two(int n) {int p=1;while(p<n)p*=2;return p;}

GLuint upload_tile(int w,int h,const std::vector<unsigned char>& rgba) {
    GLuint texture=0;
    glGenTextures(1,&texture);
    if(!texture)return 0;
    scene_gl::bind_texture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    GLint allocated=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocated);
    if(allocated==w)return texture;
    glDeleteTextures(1,&texture);
    return 0;
}

bool raster(FT_Library library,const Material& m,Tile& tile,int w,int h,Point scale,Point offset) {
    const int tw=power_of_two(w),th=power_of_two(h);
    GLint limit=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(tw>limit || th>limit)return false;
    std::vector<unsigned char> rgba(size_t(tw)*th*4);
    std::vector<unsigned char> mask;
    if(!coverage(library,m.backing.contours,w,h,scale,offset,mask))return false;
    for(int j=0;j<h;++j)for(int i=0;i<w;++i) {
        auto* px=&rgba[4*(j*tw+i)];
        px[1]=m.backing.green;px[3]=mask[j*w+i];
    }
    if(!coverage(library,m.core.contours,w,h,scale,offset,mask))return false;
    for(int j=0;j<h;++j)for(int i=0;i<w;++i) {
        const int cover=mask[j*w+i];if(!cover)continue;
        auto* px=&rgba[4*(j*tw+i)];const int under=px[3]*(255-cover)/255;
        px[1]=(m.core.green*cover+px[1]*under)/(cover+under);px[3]=cover+under;
    }
    for(const auto& shadow:m.shadows) {
        if(!coverage(library,shadow.contours,w,h,scale,offset,mask,true))return false;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            auto& green=rgba[4*(y*tw+x)+1];
            green-=std::max(0,int(green)-shadow.green)*mask[y*w+x]/255;
        }
    }
    // Source-supported constant-tone, one-cell-thick strokes. Resolve at the
    // real output density, including the finite cap of each groove and pupil.
    for(const auto& [green,loops]:m.plateaus) {
        if(!coverage(library,loops,w,h,scale,offset,mask))return false;
        for(int j=0;j<h;++j)for(int i=0;i<w;++i) {
            auto* px=&rgba[4*(j*tw+i)];
            int c=mask[j*w+i];if(!c || !px[3])continue;
            if(m.ruled) {
                const int ink=std::min(255,255*px[1]/std::max(1,m.core.green));
                c=c*(green<m.core.green*.20f?255-ink:ink)/255;
                if(!c)continue;
            }
            const int u=px[3]*(255-c)/255;
            px[1]=(green*c+px[1]*u)/(c+u);px[3]=c+u;
        }
    }
    if(m.mirror_axis>=0) {
        // Reflect final native pixels, including their antialias coverage.
        // Snap the seam to the nearest pixel centre or boundary at this anchor.
        const int last=std::lround(2*(offset.x+m.mirror_axis*scale.x))-1;
        for(int y=0;y<h;++y)for(int x=0;x<last-x && x<w;++x) {
            auto* left=&rgba[4*(y*tw+x)];
            if(last-x<w)std::copy_n(&rgba[4*(y*tw+last-x)],4,left);
            else std::fill_n(left,4,0);
        }
    }
    tile.texture=upload_tile(tw,th,rgba);
    if(!tile.texture)return false;
    const int range=m.core.green-m.backing.green;
    if(!m.backing.contours.empty() && range>0) {
        // Only the ink above the dark backing emits or masks local light.
        for(size_t i=0;i<rgba.size();i+=4) {
            const int ink=std::clamp(int(rgba[i+1])-m.backing.green,0,range);
            rgba[i+3]=(rgba[i+3]*ink+range/2)/range;
            rgba[i+1]=m.core.green;
        }
        tile.phosphor_ink=upload_tile(tw,th,rgba);
        if(!tile.phosphor_ink)std::cerr<<"[hud] Using emblem colour tile for phosphor\n";
    }
    tile.u=float(w)/tw;tile.v=float(h)/th;
    return true;
}
}

struct HudEmblems::Impl {
    std::map<int,Material> materials;
    std::filesystem::path mission_dir;
    FT_Library library=nullptr;
    explicit Impl(const std::filesystem::path& dir):mission_dir(dir){
        if(FT_Init_FreeType(&library))std::cerr<<"[hud] Could not initialise the faction outline renderer\n";
    }
    ~Impl() {
        for(auto& item:materials)item.second.clear_tiles();
        if(library)FT_Done_FreeType(library);
    }
};
HudEmblems::HudEmblems(const std::filesystem::path& dir):impl_(std::make_unique<Impl>(dir)) {}
HudEmblems::~HudEmblems()=default;

void HudEmblems::load(int id,int w,int h,const unsigned char* rgba,const unsigned char* corrected) {
    if(id<3063 || id>3066 || w<=0 || h<=0 || w>64 || h>32)return;
    // Four small source pages bound outline complexity and FreeType point counts.
    auto [it,inserted]=impl_->materials.try_emplace(id);
    if(!inserted)return;
    Material& m=it->second;
    m.width=w;m.height=h;
    int peak=0,low=255;
    std::map<int,int> palette;
    const int stride=w+2;
    std::vector<float> light((h+2)*stride),alpha(light.size());
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        const int i=4*(y*w+x),j=(y+1)*stride+x+1;
        const int green=rgba[i+1],opacity=rgba[i+3];
        if(!opacity)continue;
        alpha[j]=opacity;light[j]=green*opacity/255.f;
        peak=std::max(peak,green);low=std::min(low,green);
        palette[green]=corrected[i+1];
    }
    if(!peak || !impl_->library)return;
    // These adjustments use landmarks specific to the two retail pictures.
    // A replacement page in the same material slot retains its own artwork.
    if((id==3063 || id==3066) && w==32 && h==32) {
        const auto hash=gamma_fingerprint(rgba,4*w*h);
        if(id==3063 && hash==0x01f46b4219a8c4edULL)
            m.shadows=civilian_shadows(corrected,palette.at(peak));
        if(id==3066 && hash==0x7b949860ed4a36e8ULL)
            m.mirror_axis=15.5f;
    }
    if(id==3065) {
        const auto mark=load_police_mark(impl_->mission_dir);
        const auto fit=fit_police_mark(mark,w,h,rgba);
        if(!fit.field.empty()) {
            auto outline=trace(fit.field,mark.width+2,.5f,-1);
            for(auto& loop:outline)for(auto& point:loop) {
                point={fit.map_x(point.x),fit.map_y(point.x,point.y)};
            }
            m.backing={std::move(outline),palette.at(peak)};
            return;
        }
    }
    light=fit_printed_strokes(m,light,alpha,palette,peak,low);
    // Locate the half-ink crossing of steep PAL antialias transitions before
    // tracing. The antialias samples determine an edge position, not a bevel.
    const float axis=reflection_axis(light,alpha,stride,peak);
    const auto samples=light;
    for(int y=1;y<=h;++y)for(int x=1;x<=w;++x) {
        const int j=y*stride+x;
        const float mean=(samples[j-stride]+samples[j+stride]+samples[j-1]+samples[j+1])*.25f;
        light[j]=std::clamp(samples[j]+1.25f*(samples[j]-mean),0.f,float(peak));
    }
    if(low<peak*.25f)m.backing={trace(alpha,stride,127.5f,axis),palette.at(low)};
    m.core={trace(light,stride,peak*.50f+.01f,axis),palette.at(peak)};
    // Discard sub-cell islands made by the join fit if the original cell
    // records only intermediate edge coverage. Explicit print dots survive.
    m.core.contours.erase(std::remove_if(m.core.contours.begin(),m.core.contours.end(),
        [&](const Loop& ring){
            float twice_area=0.f;
            Point centre{};
            for(size_t i=0;i<ring.size();++i){
                const auto a=ring[i],b=ring[(i+1)%ring.size()];
                twice_area+=a.x*b.y-a.y*b.x;
                centre.x+=a.x;centre.y+=a.y;
            }
            if(std::abs(twice_area)>.24f)return false;
            const int xx=std::clamp(int(centre.x/ring.size())+1,1,w);
            const int yy=std::clamp(int(centre.y/ring.size())+1,1,h);
            const auto* source=rgba+4*((yy-1)*w+(xx-1));
            const float recorded=source[1]*source[3]/255.f;
            return recorded>peak*.22f && recorded<peak*.80f;
        }),m.core.contours.end());

}

void HudEmblems::draw(int id,int frame_w,int frame_h,int x,int y,int width,int height) {
    const auto it=impl_->materials.find(id);
    if(it==impl_->materials.end() || !impl_->library || frame_w<=0 || frame_h<=0)return;
    auto& m=it->second;
    if(m.core.contours.empty() && m.backing.contours.empty())return;
    if(frame_w!=m.frame_w || frame_h!=m.frame_h) {
        m.clear_tiles();m.frame_w=frame_w;m.frame_h=frame_h;
    }
    // Include the entire footprint, even when its first or last pixel is
    // only partially covered. FreeType resolves coverage at that exact phase.
    const int left=x*frame_w/320,top=y*frame_h/252;
    const int phase_x=x*frame_w%320,phase_y=y*frame_h%252;
    const int pw=(phase_x+width*frame_w+319)/320,ph=(phase_y+height*frame_h+251)/252;
    const auto [entry,created]=m.tiles.try_emplace({phase_x,phase_y,width,height});
    auto& tile=entry->second;
    if(created) {
        const Point scale{width*frame_w/(320.f*m.width),height*frame_h/(252.f*m.height)};
        const Point offset{phase_x/320.f,phase_y/252.f};
        if(!raster(impl_->library,m,tile,pw,ph,scale,offset)) {
            std::cerr<<"[hud] Could not render emblem "<<id<<" at "<<pw<<"x"<<ph<<'\n';
        }
    }
    if(!tile.texture)return;
    const float x0=320.f*left/frame_w,x1=320.f*(left+pw)/frame_w;
    const float y0=252.f*top/frame_h,y1=252.f*(top+ph)/frame_h;
    scene_gl::bind_hud_texture(tile.texture,tile.phosphor_ink);scene_gl::enable(GL_TEXTURE_2D);
    glColor4ub(255,255,255,255);
    glBegin(GL_QUADS);
    glTexCoord2f(0,0);glVertex2f(x0,y0);glTexCoord2f(tile.u,0);glVertex2f(x1,y0);
    glTexCoord2f(tile.u,tile.v);glVertex2f(x1,y1);glTexCoord2f(0,tile.v);glVertex2f(x0,y1);
    glEnd();scene_gl::disable(GL_TEXTURE_2D);
}
}
