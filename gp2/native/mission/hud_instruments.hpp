#pragma once

#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>

// Native flight-display primitives. Positions are in the projection selected by
// the caller: 320-wide in the city, 512-wide inside the Corsair HUD transform.
// Curves and clipped gauges end in vertices on the current drawable, with no
// intermediate image or dependency on texture filtering.
namespace woj::mission::hud_instruments {

// Full-range 8-bit Cr = 128 + (R - G)/2 when G == B. Leave room for
// chroma resampling even when phosphor clips R to 255 (docs/HUD.md).
// Fade in above the dim rows so the pulsing readout has no colour jump.
inline void ink(GLubyte red,GLubyte green=0,GLubyte blue=0,float alpha=1.f) {
    if(!green && !blue)green=blue=std::clamp(red-128,0,10);
    if(alpha==1.f)glColor3ub(red,green,blue);
    else glColor4f(red/255.f,green/255.f,blue/255.f,alpha);
}

struct Point {float x,y;};
inline void vertex(Point p) {glVertex2f(p.x,p.y);}
inline void line(float x0,float y0,float x1,float y1) {
    glBegin(GL_LINES);glVertex2f(x0,y0);glVertex2f(x1,y1);glEnd();
}
inline void rect(float x,float y,float w,float h) {
    glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}

// Weighted elliptical arc with round geometry at both inner and outer edges.
// Width is measured radially in HUD coordinates. The caller supplies colour.
constexpr float radians=3.14159265358979323846f/180.f;
inline void arc(float x,float y,float rx,float ry,float width,float start,float end) {
    const int steps=std::max(2,int(std::ceil(std::abs(end-start)/4)));
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=0;i<=steps;++i) {
        const float a=(start+(end-start)*i/steps)*radians,c=std::cos(a),s=std::sin(a);
        glVertex2f(x+(rx-width)*c,y+(ry-width)*s);
        glVertex2f(x+rx*c,y+ry*s);
    }
    glEnd();
}

inline void sight(float x,float y,float rx,float ry,bool space) {
    if(space)glColor4ub(24,61,247,186);else glColor4ub(232,48,18,174);
    for(int quadrant=0;quadrant<4;++quadrant) {
        const float base=quadrant*90.f;
        arc(x,y,rx,ry,.78f,base+8,base+82);
        const float a=(base+45)*radians,c=std::cos(a),s=std::sin(a);
        line(x+(rx-1.4f)*c,y+(ry-1.4f)*s,x+(rx+1.5f)*c,y+(ry+1.5f)*s);
    }
}

// A bowed scale with a clear window for the digital readout. Mirroring affects
// only X. Each illuminated cell is intersected with the actual filled range,
// so partial throttle or damage reveals a fractional cell at either end.
struct SideScale {
    float axis,top,upper_end,lower_start,bottom,bow,width;
    bool right;
    float x(float y,float inset) const {
        const float t=(2*y-top-bottom)/(bottom-top);
        return axis+(right?-1:1)*(bow*t*t+inset);
    }
};
inline void scale_frame(const SideScale& g,bool space) {
    if(space)glColor4ub(45,79,236,146);else glColor4ub(52,178,59,145);
    for(int rail=0;rail<2;++rail) {
        const float inset=rail*g.width;
        for(bool lower:{false,true}) {
            const float first=lower?g.lower_start:g.top;
            const float last=lower?g.bottom:g.upper_end;
            glBegin(GL_LINE_STRIP);
            for(int i=0;i<=18;++i) {
                const float y=first+(last-first)*i/18;
                glVertex2f(g.x(y,inset),y);
            }
            glEnd();
        }
    }
    glBegin(GL_LINES);
    for(float y:{g.top,g.upper_end,g.lower_start,g.bottom}) {
        glVertex2f(g.x(y,0),y);glVertex2f(g.x(y,g.width),y);
    }
    glEnd();
}
inline void scale_cells(const SideScale& g,float top,float bottom,float from,float to,bool amber) {
    if(to<=from)return;
    constexpr int cells=7;
    glBegin(GL_QUADS);
    const float pitch=(bottom-top)/cells;
    for(int i=0;i<cells;++i) {
        const float y0=std::max(from,top+i*pitch+.45f);
        const float y1=std::min(to,top+(i+1)*pitch-.45f);
        if(y0>=y1)continue;
        const float t=(y0-g.top)/(g.bottom-g.top);
        if(amber)glColor4ub(int(207-45*t),int(124-114*t),int(5+9*t),128);
        else glColor4ub(int(15+111*t),int(138-128*t),int(205-28*t),128);
        glVertex2f(g.x(y0,1.3f),y0);glVertex2f(g.x(y0,g.width-1.1f),y0);
        glVertex2f(g.x(y1,g.width-1.1f),y1);glVertex2f(g.x(y1,1.3f),y1);
    }
    glEnd();
}
inline void hull(const SideScale& g,int percentage) {
    const float amount=std::clamp(percentage,0,100)*.02f;
    const float low=std::min(amount,1.f),high=std::max(0.f,amount-1.f);
    scale_cells(g,g.lower_start,g.bottom,g.bottom-(g.bottom-g.lower_start)*low,g.bottom,true);
    scale_cells(g,g.top,g.upper_end,g.upper_end-(g.upper_end-g.top)*high,g.upper_end,true);
}
inline SideScale urban_scale(bool raptor,bool right) {
    if(raptor)return {right?307.f:13.f,92,129,149,184,40,14,right};
    return {right?310.f:10.f,86,121,137,170,12,7,right};
}
inline SideScale space_scale(bool right) {
    return {right?496.f:18.f,94,125,127,166,11,17,right};
}
inline void drive(const SideScale& g,int percentage,bool reverse) {
    const float amount=std::clamp(percentage,0,100)*.01f;
    if(reverse)scale_cells(g,g.lower_start,g.bottom,g.lower_start,g.lower_start+(g.bottom-g.lower_start)*amount,false);
    else scale_cells(g,g.top,g.upper_end,g.upper_end-(g.upper_end-g.top)*amount,g.upper_end,false);
}

// Weapon charge is read from the selected inventory slot in the same field
// as the adjacent label. Empty wells remain visible for numeric/command slots.
inline void well(float x,float y,float width,float height) {
    const float c=height*.3f;
    glColor4ub(44,158,54,175);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x+c,y);glVertex2f(x+width-c,y);glVertex2f(x+width,y+c);glVertex2f(x+width,y+height-c);
    glVertex2f(x+width-c,y+height);glVertex2f(x+c,y+height);glVertex2f(x,y+height-c);glVertex2f(x,y+c);
    glEnd();
}
inline void bar(float x,float y,float width,float height,float fraction,bool ramp=false) {
    const float end=x+width*std::clamp(fraction,0.f,1.f), step=width/8;
    for(int i=0;i<8;++i) {
        const float left=x+i*step,right=std::min(end,x+(i+1)*step-.65f);
        if(left>=right)break;
        glColor4ub(254,ramp?154-i*14:45,20,193);
        rect(left,y,right-left,height);
    }
}

inline void rhino_frame() {
    // The speed pointer pivots at (260,186), the hull display fills leftward.
    glColor4ub(52,178,59,150);
    arc(260,186,35,33,.8f,180,336);
    glBegin(GL_LINES);
    for(int i=0;i<=12;++i) {
        const float a=(180+13*i)*radians,cs=std::cos(a),sn=std::sin(a);
        const float len=i%3==0?4.f:1.9f;
        glVertex2f(260+(35-len)*cs,186+(33-len)*sn);
        glVertex2f(260+35*cs,186+33*sn);
    }
    glEnd();
    arc(260,186,3,2.8f,.7f,0,360);
    well(25,146,47,10);
    well(25,161.5f,47,12);
    // Remote health frames bracket the target and waypoint data.
    for(int sign:{1,-1}) {
        const float origin=sign==1?0:320;
        glColor4ub(52,178,59,123);
        glBegin(GL_LINE_STRIP);
        glVertex2f(origin+sign*10,112);glVertex2f(origin+sign*10,91);
        glVertex2f(origin+sign*29,60);glVertex2f(origin+sign*66,36);glVertex2f(origin+sign*90,30);
        glEnd();
    }
}
inline void rhino_status(int value) {
    const float filled=std::clamp(value,0,100)*.01f;
    glPushMatrix();glTranslatef(69,164,0);glScalef(-1,1,1);bar(0,0,40,6.5f,filled,true);glPopMatrix();
    for(int i=0;i<4;++i) {
        glColor4ub(235,146-i*34,22,125);
        arc(260,186,29,27,12,181+39*i,216+39*i);
    }
}
inline void target_meter(float x,float y,int percent,bool epp) {
    for(int i=0;i<8;++i) {
        const float value=std::clamp(percent*.08f-i,0.f,1.f);
        const float start=95+45*i;
        glColor4ub(135,36,33,115);arc(x,y,16,10,.6f,start,start+37);
        if(value<=0)continue;
        if(epp)glColor4ub(100-i*8,36+i*12,197+i*3,157);
        else glColor4ub(223,int(27+i*14),16,157);
        arc(x,y,16,10,1.7f,start,start+37*value);
    }
}
inline void radar_fill(float cy) {
    constexpr int steps=96;
    glBegin(GL_TRIANGLE_FAN);
    glColor4ub(12,94,18,56);glVertex2f(160,cy);
    for(int i=0;i<=steps;++i) {
        const float a=i*(360.f/steps)*radians,cs=std::cos(a),sn=std::sin(a);
        glColor4ub(12,120,28,static_cast<unsigned char>(32+14*sn));
        glVertex2f(160+47.8f*cs,cy+14.7f*sn);
    }
    glEnd();
}
inline void radar_ring(float cy,bool altitude) {
    constexpr int steps=96;
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=0;i<=steps;++i) {
        const float a=i*(360.f/steps)*radians,cs=std::cos(a),sn=std::sin(a);
        const int green=int((altitude?54:128)+(altitude?23:72)*sn);
        glColor4ub(12,green,altitude?58:38,altitude?132:205);
        glVertex2f(160+48*cs,cy+15*sn);glVertex2f(160+47.1f*cs,cy+14.35f*sn);
    }
    glEnd();
}
inline void orbital_frame() {
    for(bool right:{false,true}) {
        scale_frame(space_scale(right),true);
        glColor4ub(43,77,245,168);
        arc(right?450:66,65,27,18,.85f,0,360);
    }
    glColor4ub(43,77,245,160);
    glBegin(GL_LINE_LOOP);
    for(Point p:{Point{135,12},{377,12},{377,34},{369,36},{143,36},{135,34}})vertex(p);
    glEnd();
    for(int x:{170,255,340})line(x,12,x,36);
}
} // namespace woj::mission::hud_instruments
