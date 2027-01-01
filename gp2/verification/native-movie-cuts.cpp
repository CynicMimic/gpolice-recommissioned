// Neutral European PAL films. Sample cuts before, at and after their deadline.
// Physical actor and target IDs are native. PAL supplies the clock and pose.
#include "session.hpp"
#include "frame_interpolation.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static int deadline(const Scenario& s) {return s.movie_target_clock_;}
    static bool follows(const Scenario& s,int eye,int target) {
        return s.viewpoint==eye && s.view_target==target && s.view_mode!=0;
    }
};
}
namespace {
using namespace woj::mission;
struct Cut {
    int movie,sample,due,eye,subject,next_eye,next_subject;
    Vec3 position,direction;
};
constexpr Cut cuts[]{
    {1,32992,33000,55,56,49,50,{1308330,39010,473429},{-11902,-5644,-9742}},
    {2,11981,12000,4,79,42,52,{3972446,18387,7168332},{8542,0,13981}},
    {3,12983,13000,16,8,22,17,{5177974,7306,2384594},{-14909,-3255,5963}},
    {3,29999,30000,25,26,16,27,{5252024,12776,2408265},{16239,1542,1536}},
    {4,15999,16000,9,13,7,4,{4028074,-24624,5561344},{3407,3241,-15694}},
    {5,11994,12000,13,25,14,34,{4733609,48829,7745538},{790,-15083,6347}},
    {5,18991,19000,16,87,17,87,{5580117,4022,6429697},{-11374,2714,11475}},
    {5,19993,20000,17,87,19,87,{5387264,39492,6503765},{16203,-2401,378}},
    {5,22403,22420,19,87,20,21,{5413555,-16545,6426292},{11674,4999,10351}},
    {5,25419,25420,20,21,22,23,{4791977,25080,7906987},{-13582,1148,9090}},
    {6,7994,8000,14,15,12,13,{3967317,-24624,5619370},{13340,9509,189}},
    {6,22320,22321,16,17,18,45,{4547240,-32528,4490581},{-36,5675,-15371}},
    {7,26710,26723,39,90,12,14,{5576021,52589,6544036},{-12523,-7486,-7453}},
    {7,33620,33624,12,14,40,41,{5486582,-30510,5983573},{13211,-9691,12}},
    {8,5998,6000,18,78,55,82,{-340142,140321,29417},{-9994,-11533,-5960}},
    {8,25984,26000,13,5,31,74,{519001,-116094,-534758},{169,-1,16383}},
    {8,36991,37000,31,74,40,32,{198491,34768,94451},{-15629,-4787,1127}},
};
double distance(Vec3 a,Vec3 b) {return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);}
double length(Vec3 v) {return std::hypot(v.x,v.y,v.z);}
double angle(const CameraView& c,Vec3 v) {
    const auto& m=c.basis;
    const Vec3 f{double(m[6]),double(m[7]),double(m[8])};
    const auto dot=f.x*v.x+f.y*v.y+f.z*v.z;
    return std::acos(std::clamp(dot/(length(f)*length(v)),-1.,1.))*180/3.141592653589793;
}
}
int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=9)throw std::runtime_error("Supply private Movie 1 through Movie 8 directories");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    for(int movie=1;movie<=8;++movie) {
        const std::filesystem::path assets=argv[movie];
        auto world=load_world(assets/"world.bin");
        MissionAudio audio(assets/"audio");
        Session session(world,assets,audio,false);
        auto& g=session.scenario;
        for(const auto& row:cuts)if(row.movie==movie) {
            auto require=[&](bool ok,const char* hint) {
                if(!ok)throw std::runtime_error("Movie "+std::to_string(movie)+" clock "+
                                                std::to_string(row.sample)+" "+hint);
            };
            FrameInterpolation blend;
            int lo=-1,hi=int(g.source_clock());
            while(hi<row.due && g.result==MissionResult::flying && session.fields<5500) {
                lo=hi;blend.before_field(session);session.field(0);hi=int(g.source_clock());
            }
            require(lo>=0 && lo<row.sample && row.sample<row.due && row.due<=hi,"wrong fields");
            require(ScenarioProbe::deadline(g)==row.due,"unexpected command clock");
            require(ScenarioProbe::follows(g,row.next_eye,row.next_subject),"upper camera");
            const auto upper=g.scriptedView().value();
            const auto& old=g.actors.at(row.subject);
            const auto active=old.active;
            const auto position=old.position;
            for(int clock:{row.sample,row.due,hi,lo,row.due-1,row.due,row.sample}) {
                {
                    auto draw=blend.apply(session,double(clock-lo)/(hi-lo));
                    const bool prior=clock<row.due;
                    require(ScenarioProbe::follows(g,prior?row.eye:row.next_eye,
                                                   prior?row.subject:row.next_subject),"cut timing");
                    require(old.active==active,"draw changed actor lifetime");
                    const auto view=g.scriptedView().value();
                    if(clock==row.sample) {
                        require(distance(view.eye,row.position)<=4,"eye position");
                        require(angle(view,row.direction)<0.04,"forward direction");
                    }
                }
                require(ScenarioProbe::follows(g,row.next_eye,row.next_subject),"cut restoration");
                const auto after=g.scriptedView().value();
                require(after.basis==upper.basis && distance(after.eye,upper.eye)==0,"pose restoration");
                require(old.active==active && distance(old.position,position)==0,"actor restoration");
            }
            std::cout<<"PASS movie "<<movie<<" sample "<<row.sample<<" cut "<<row.due
                     <<" from "<<row.eye<<" to "<<row.next_eye<<'\n';
        }
    }
    SDL_Quit();
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
