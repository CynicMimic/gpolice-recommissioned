// Frame pacing and the first game's FPS counter (docs/FRAME-RATE.md). No display needed.
// Build: cmake --build build --target woj-frame-pacing-check
#include "fps_counter.hpp"
#include "frame_pacing.hpp"
#include <cmath>
#include <iostream>
#include <random>
#include <string>

using namespace woj::mission;
namespace {
int checks=0,failures=0;
void expect(bool ok,const std::string& what) {
    ++checks;
    if(!ok){++failures;std::cout<<"FAIL "<<what<<'\n';}
}
// Spread of consecutive differences around their mean, as a share of the mean.
double unevenness(const std::vector<double>& t) {
    double mean=0,worst=0;
    for(std::size_t i=1;i<t.size();++i)mean+=t[i]-t[i-1];
    mean/=double(t.size()-1);
    for(std::size_t i=1;i<t.size();++i)worst=std::max(worst,std::abs(t[i]-t[i-1]-mean));
    return worst/mean;
}
}

int main() {
    // The counter: the first game's fps_overlay.c rules.
    {
        FpsCounter c;
        expect(c.label()=="FPS --","starts collecting");
        c.presented(true,1000);
        for(int i=1;i<=72;++i)c.presented(true,1000+std::uint64_t(i)*1000/144);  // 72 frames in 500 ms
        expect(c.ready() && c.label()=="FPS 144.0","144 frames a second after 500 ms: "+c.label());
        for(int i=1;i<=29;++i)c.presented(true,1500+std::uint64_t(i)*1000/60);
        expect(c.label()=="FPS 144.0","not refreshed before 500 ms");
        c.presented(true,2000);
        expect(c.label()=="FPS 60.0","then 60 frames a second: "+c.label());
        c.presented(true,2000+1501);
        expect(c.label()=="FPS --" && !c.ready(),"a gap over 1500 ms starts a fresh sample");
        c.presented(true,3501+1500);
        c.presented(true,3501+1500+500);
        expect(c.label()=="FPS 2.0","a 1500 ms gap does not reset: "+c.label());
        c.presented(false,6000);
        expect(c.label()=="FPS --","a frame outside flight resets");
        c.presented(true,7000);c.presented(true,6000);
        expect(c.label()=="FPS --","a clock that runs backwards resets");
        FpsCounter r;r.presented(true,0);
        for(int i=1;i<=3;++i)r.presented(true,std::uint64_t(i)*167);  // 3 frames in 501 ms
        expect(r.label()=="FPS 6.0","rounds to one decimal: "+r.label());
    }
    // Layout: fixed 24-pixel cells, 8 pixels from the top right, at every size.
    for(const auto& [w,h]:std::vector<std::pair<int,int>>{{640,480},{1920,1080},{3840,2160},{7680,4320}}) {
        const auto l=fps_layout(0,0,w,h,9);
        expect(l && l->width==9*24 && l->height==24 && l->x==w-8-9*24 && l->y==8,
               "fixed cells at "+std::to_string(w)+"x"+std::to_string(h));
    }
    expect(fps_layout(160,0,1600,1200,9)->x==160+1600-8-216,"follows a pillarboxed 4:3 picture");
    expect(!fps_layout(0,0,319,480,9) && !fps_layout(0,0,640,199,9),"the first game's 320x200 minimum");
    expect(!fps_layout(0,0,330,480,20),"text that does not fit is not drawn");
    {
        const auto l=*fps_layout(0,0,1920,1080,3);
        const auto lines=fps_lines(l,"F 1");
        // F has 3 strokes, 1 has 3, the space none; two pixels thick at scale 4.
        expect(lines.size()==12,"strokes doubled for two-pixel weight: "+std::to_string(lines.size()));
        bool inside=true;
        for(const auto& s:lines)for(int i:{0,2})inside=inside && s[i]>=l.x-1 && s[i]<=l.x+l.width && s[i+1]>=l.y-1 && s[i+1]<=l.y+l.height;
        expect(inside,"strokes stay in their cells");
        // Pixels: both ends of each stroke, the same wherever the label is.
        const auto a=fps_pixels(l,"FPS 1"),b=fps_pixels(*fps_layout(0,0,1280,720,3),"FPS 1");
        bool same=a.size()==b.size() && !a.empty();
        const int shift_x=l.x-fps_layout(0,0,1280,720,3)->x;
        for(std::size_t i=0;same && i<a.size();++i)same=a[i][0]==b[i][0]+shift_x && a[i][1]==b[i][1];
        expect(same,"the same pixels at 1920x1080 and 1280x720");
        bool ends=true;
        for(const auto& s:fps_lines(l,"F")) {
            bool first=false,last=false;
            for(const auto& p:fps_pixels(l,"F")){first=first||(p[0]==s[0]&&p[1]==s[1]);last=last||(p[0]==s[2]&&p[1]==s[3]);}
            ends=ends && first && last;
        }
        expect(ends,"both ends of every stroke are lit");
    }
    // Pacing. A 144 Hz display, swaps that return 0..0.6 ms after each refresh.
    {
        FramePacer p;p.configure(true,144,0);
        std::mt19937 random(7);std::uniform_real_distribution<double> late(0,0.0006),work(0.0002,0.004);
        const double period=1/143.98;  // reported as 144 Hz
        std::vector<double> naive,paced;
        double vblank=0.0123;
        for(int i=0;i<1440;++i) {   // ten seconds
            vblank+=period;
            const double returned=vblank+late(random);
            p.presented(returned);
            const double start=returned+work(random);  // events and fields before drawing
            const double t=p.blend_time(start,start);
            if(i>=1140){naive.push_back(start);paced.push_back(t);}
        }
        expect(p.locked() && p.mode()==FramePacer::Mode::refresh,"locks to a V-Sync refresh grid");
        expect(std::abs(1/p.period()-143.98)<0.02,"tracks the true period: "+std::to_string(1/p.period())+" Hz");
        expect(unevenness(naive)>0.3,"drawing times alone are uneven: "+std::to_string(unevenness(naive)));
        expect(unevenness(paced)<0.02,"blend times step evenly: "+std::to_string(unevenness(paced)));
        // A missed refresh: the next frame stands two periods on.
        vblank+=2*period;p.presented(vblank+0.0002);
        const double before=p.blend_time(vblank+0.001,0);
        vblank+=period;p.presented(vblank+0.0002);
        const double after=p.blend_time(vblank+0.001,0);
        expect(std::abs(after-before-period)<0.0003,"one period after a missed refresh");
    }
    {
        // V-Sync requested but swaps return every 2.5 ms (not waiting): no lock.
        FramePacer p;p.configure(true,144,0);
        for(int i=0;i<200;++i)p.presented(i*0.0025);
        expect(!p.locked() && (p.blend_time(0.5,0.5),p.mode()==FramePacer::Mode::now),"no lock when swaps ignore the refresh");
        // A 59.94 Hz display that reports 60 Hz.
        FramePacer q;q.configure(true,60,0);
        for(int i=0;i<2000;++i)q.presented(i/59.94+0.0003);
        expect(q.locked() && std::abs(1/q.period()-59.94)<0.01,"follows 59.94 Hz reported as 60: "+std::to_string(1/q.period()));
    }
    {
        // A cap without V-Sync: the scheduled frame times, whatever the wake-up jitter.
        FramePacer p;p.configure(false,144,1/120.0);
        std::mt19937 random(3);std::uniform_real_distribution<double> wake(0,0.0003);
        std::vector<double> paced;
        for(int i=0;i<240;++i) {const double due=i/120.0;p.presented(due+0.002);paced.push_back(p.blend_time(due+wake(random),due));}
        expect(p.mode()==FramePacer::Mode::cap && unevenness(paced)<1e-6,"a cap blends at its scheduled times");
        // A slow frame (measured on the GPU at 144, 26 November 2026): drawing
        // started more than an interval late, so it blends at its start; the
        // next frame's schedule is earlier than that and must not go back.
        FramePacer late;late.configure(false,144,1/144.0);
        const double t1=late.blend_time(6.4271,6.4271);
        const double t2=late.blend_time(6.442558,6.4341);      // 8.5 ms late: uses its start
        const double t3=late.blend_time(6.445350,6.442482);    // its schedule is 0.076 ms earlier
        expect(t2==6.442558 && t3>=t2 && t1<t2,"blend times never go backwards after a late frame");
        FramePacer u;u.configure(false,0,0);
        expect(u.blend_time(1.25,0)==1.25,"uncapped without V-Sync blends at the drawing time");
    }
    // Frame-time summary.
    {
        FrameTimes t;
        for(int i=0;i<99;++i)t.add(0.007);
        t.add(0.030);
        const auto s=t.summary();
        expect(s.frames==100 && std::abs(s.median-0.007)<1e-6 && std::abs(s.p99-0.007)<1e-6 && std::abs(s.longest-0.03)<1e-6 && s.hitches==1,
               "median, 99th percentile, longest and hitches");
    }
    std::cout<<checks-failures<<" of "<<checks<<" frame pacing checks passed\n";
    return failures?1:0;
}
