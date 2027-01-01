// Neutral PAL runs. Arguments are private imported asset directories in the
// order below. Compare the real Session, including its script and steering.
#include "session.hpp"
#include "frame_interpolation.hpp"
#include "render.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace woj::mission {
struct ScenarioProbe {
    static bool latched(const Scenario& s,int id) {return s.triggers.at(id).fired;}
    static bool follows(const Scenario& s,int eye,int target) {
        return s.viewpoint==eye && s.view_target==target && s.view_mode!=0;
    }
};
}
using namespace woj::mission;

int main(int argc,char** argv) try {
    if(argc!=15) {
        std::cerr<<"Supply Story 1 2 3 9 16 29, Bonus 3, Movie 3 4 5 6 7, Story 7, Movie 1 directories\n";
        return 2;
    }
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    for(int arg=1;arg<argc;++arg) {
        const std::filesystem::path dir=argv[arg];
        auto world=load_world(dir/"world.bin");
        MissionAudio audio(dir/"audio");
        Session session(world,dir,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
        session.set_presentation_extent(4./3);
        session.set_fov_degrees(90);
        session.set_gameplay_follows_display(true);
        auto& s=session.scenario;
        int field=0;
        auto require=[&](bool ok,const char* reason) {
            if(!ok)throw std::runtime_error(dir.string()+" at field "+std::to_string(field)+" "+reason);
        };
        auto to=[&](int f) {while(field<f){session.field(0);++field;}};
        auto done=[&](int id){return ScenarioProbe::latched(s,id);};
        // Eye and Q14 forward row observed on SCES-01625 at the nearest
        // sampled field. Allow for different PAL draw and simulation phases.
        auto look=[&](int eye,int target,Vec3 p,Vec3 forward,double degrees) {
            require(ScenarioProbe::follows(s,eye,target),"wrong tracking pair");
            auto camera=s.scriptedView();
            require(camera.has_value(),"missing tracking view");
            const auto e=camera->eye;
            require(std::hypot(e.x-p.x,e.y-p.y,e.z-p.z)<1800,"eye displaced");
            const auto& b=camera->basis;
            double dot=forward.x*b[6]+forward.y*b[7]+forward.z*b[8];
            double lengths=std::hypot(forward.x,forward.y,forward.z)*std::hypot(double(b[6]),double(b[7]),double(b[8]));
            require(dot>lengths*std::cos(degrees*3.14159265359/180),"wrong aim");
        };
        // Draw at a completed PAL camera update inside a native field.
        // This exercises the real interpolation and its restoration guard.
        auto between=[&](int when,int eye,int subject,Vec3 position,Vec3 direction) {
            const int next=(when*50+1039)/1040;
            require(next>field,"out-of-order subfield check");
            to(next-1);
            FrameInterpolation blend;
            blend.before_field(session);
            const int start=s.source_clock();
            to(next);
            const int end=s.source_clock();
            const auto before=s.scriptedView();
            require(start<when && when<end && before.has_value(),"no interpolation interval");
            {
                auto guard=blend.apply(session,double(when-start)/(end-start));
                require(blend.stats().blended,"missed intermediate draw");
                look(eye,subject,position,direction,0.04);
                const auto p=s.scriptedView()->eye;
                require(p.x==position.x && p.y==position.y && p.z==position.z,"subfield eye");
            }
            const auto after=s.scriptedView();
            require(after && before->basis==after->basis && before->eye.x==after->eye.x &&
                    before->eye.y==after->eye.y && before->eye.z==after->eye.z,"draw changed camera");
        };
        switch(arg) {
        case 1:
            to(521);require(done(70)&&done(71)&&done(72),"lost completed camera events");break;
        case 2:
            to(228);look(6,8,{6518100,12280,3029022},{-13021,4815,-8701},4);break;
        case 3: {
            to(160);
            auto v=scene_view(session.flight,session.panel.external,s.scriptedView());
            require(s.entry==Scenario::Entry::chase &&
                    std::hypot(v.eye.x-6818350,v.eye.y-18746,v.eye.z-2481635)<1200,"chase position");
            break;
        }
        case 4:
            to(520);require(done(1)&&done(3)&&std::count(s.fired.begin(),s.fired.end(),2)==2,"nested cancellation");break;
        case 5:
            to(279);look(71,5,{4575047,36750,8039966},{-2802,-737,16126},2);break;
        case 6:
            to(359);look(40,38,{1767904,-1000,-688428},{-14542,1153,7457},4);break;
        case 7:
            to(1154);look(25,5,{2548163,14699,1923831},{-607,-7281,-14664},2);
            to(1226);look(25,16,{1586859,2005,2445980},{8516,9098,10638},3);
            to(1506);look(24,31,{2260868,11898,2494978},{14186,-3796,7264},2);
            to(1749);look(25,10,{1995776,65952,2013867},{-213,-3221,16062},2);
            // A timed release followed by a fresh tracking command reuses
            // marker 25 at a new position in the same field.
            between(36539,25,10,{1995776,65952,2013867},{-1791,-3674,15865});
            require(done(11) && done(12) && ScenarioProbe::follows(s,25,20),"credit cut restoration");
            between(36559,25,20,{1505963,2000,2472618},{164,6957,14832});
            to(1854);look(25,20,{1505963,4710,2490182},{192,7700,14460},2);
            to(2045);look(25,14,{2255853,28840,2637343},{12734,-10271,-886},2);
            to(2238);look(19,41,{1778893,25766,1589410},{1704,-4990,15512},2);
            to(2496);look(25,6,{2133109,67852,2067238},{-15039,-106,6501},2);
            to(2599);look(25,13,{1860608,24506,1817600},{-15546,5102,842},2);
            to(2817);look(12,44,{1717069,3958,2029626},{105,-53,16384},2);
            to(3009);look(25,18,{1962164,15522,2140537},{-15754,22,4497},2);
            to(3201);look(25,17,{2130603,-9084,2394112},{15755,4494,0},2);
            to(3372);look(25,7,{2342527,-14081,1868988},{12077,10554,-3346},5);
            between(70340,25,7,{2342592,-14014,1866270},{9483,7930,-10755});
            to(3585);look(25,23,{1645909,142090,1887915},{7701,-14461,108},2);
            to(3680);require(ScenarioProbe::follows(s,25,23),"early credit cut");
            to(3681);require(ScenarioProbe::follows(s,25,11),"interrupted credit cut");
            to(3776);look(25,11,{2693120,17360,1520640},{15395,-4536,3294},2);
            to(3969);look(21,56,{2146116,125276,1585156},{-20,-16374,543},2);
            between(85042,25,8,{2614613,86581,2601642},{-288,5348,15485});
            to(4161);look(25,8,{2583713,77198,2601463},{14150,5968,5708},2);
            to(4446);look(25,22,{2064042,3382,2081792},{14080,7541,3650},2);
            to(4626);look(25,15,{1695968,36340,2502209},{-16382,0,278},2);
            require(s.entry_letterbox_open<0,"credit masks opened early");
            to(4645);require(!s.scriptedCamera() && done(42),"credits did not return control");
            require(s.entry_letterbox_open>96000 && s.entry_letterbox_open<=int(s.source_clock()),
                    "missing credit mask release");
            break;
        case 8: {
            to(670);look(22,17,{5240490,16360,2407424},{3606,6816,14456},2);
            to(768);look(22,17,{5240490,16360,2407424},{-16214,-1168,2038},1);
            to(1154);require(s.actors.at(11).hull==3000,"stray rounds hit the next turret");
            // A lost group lock costs a callback before the new target
            // is selected. Check both sides of every change of victim.
            auto target=[&](int field,int id,int victim) {
                to(field);
                require(s.actors.at(id).steering.chosen==victim,"transport target change");
            };
            target(1169,26,6);
            require(s.actors.at(26).steering.next_callback==24550,"transport entered view early");
            target(1183,26,-1);target(1186,26,9);
            to(1200);require(s.actors.at(11).hull==2811,"missing three-round turret burst");
            target(1217,26,-1);target(1219,26,10);
            target(1260,26,-1);target(1263,26,11);
            to(1440);look(25,26,{5251371,12843,2408273},{16252,1472,1459},0.09);
            // The transport fires at 30050, 30250 and 30450. The
            // first two separate hits take the gun from 300 to zero.
            to(1444);require(s.actors.at(27).guns.ready_at<=30035,"early transport fire");
            to(1445);require(s.actors.at(27).guns.ready_at==30250,"first transport volley");
            to(1458);require(s.actors.at(12).active && s.actors.at(12).hull==100,"first turret hit");
            to(1466);require(!s.actors.at(12).active && s.actors.at(27).guns.ready_at==30650,"turret exchange");
            target(1467,27,-1);target(1469,27,11);
            to(1530);look(16,27,{5150673,4848,2387502},{15585,2328,4485},2);
            to(1606);require(s.actors.at(11).active,"early transport turn");
            to(1608);require(!s.actors.at(11).active,"late transport turn");
            // PAL finish 48999 still looks at 32. E16 changes the subject
            // at 49000, between native clocks 48984 and 49004.
            to(2355);
            FrameInterpolation cut;
            cut.before_field(session);
            require(!done(16) && s.source_clock()==48984,"early subject change");
            to(2356);
            require(done(16) && s.source_clock()==49004,"late subject change");
            for(int when:{48999,49000,48984,49004,48999}) {
                {
                    auto guard=cut.apply(session,double(when-48984)/20);
                    if(when<49000)look(34,32,{4436992,45207,1457838},{-785,-1812,16264},.04);
                    else look(34,84,{4436992,45207,1457838},{-11779,-800,11360},.04);
                }
                require(done(16) && ScenarioProbe::follows(s,34,84),"draw rewound the cut");
            }
            to(3175);require(!done(28) && !done(29),"premature interception");
            to(3177);require(done(28) && !done(29),"interception order");
            to(3184);require(done(29),"missing second volley");
            to(3260);require(done(28) && done(29) && !done(30),"late interception");
            to(3271);require(!done(30),"premature final attack");
            to(3272);require(done(30) && !done(31),"delayed final attack");
            // The central section runs command 1 on its own deadline.
            const auto& struck=s.actors.at(62);
            to(3361);
            require(struck.sinking.owner==1 && struck.steering.state==30 && struck.hull==-1 &&
                    struck.steering.next_callback==69950,"ship command");
            to(3370);require(struck.hull==-127,"two cannon hits during descent");
            to(3371);require(struck.hull==-1 && struck.steering.motion.velocity[1]==-16,"ship hull reset");
            to(3450);
            for(int id:{61,62,63}) {
                const auto& part=s.actors.at(id);
                require(part.active && part.hull<=0 && part.position.y<part.spawn.y &&
                        part.sinking.owner==1 && part.steering.state==30 &&
                        part.steering.motion.velocity[1]==-148,"separate hulls");
            }
            to(3511);
            require(!done(31) && struck.steering.state==31 &&
                    struck.steering.next_callback==73050,"early final explosion");
            to(3512);
            require(done(31) && struck.steering.position[1]==25834,"delayed final explosion");
            for(int id:{61,62,63})require(!s.actors.at(id).active,"section survived final Kill");
            to(3557);
            require(!done(2) && done(28) && done(29) && done(30) && done(31),"final battle incomplete");
            break;
        }
        case 9:
            to(778);require(s.actors.at(4).position.z==5697126,"lost road travel at appearance");
            to(1599);look(4,5,{3631938,50549,5861483},{-1013,9643,-13206},3);
            between(34875,4,5,{3637191,50549,5868044},{-10531,11551,-4909});
            // At the fast pan use PAL 34945 against field 1680 (34944).
            to(1680);look(4,5,{3638293,50549,5865199},{-12555,10469,1112},1);
            to(1868);look(6,30,{3007865,4950,7276203},{3099,-4843,15342},1);break;
        case 10:
            to(336);require(!done(2)&&!done(5),"early movie cut");
            to(337);require(done(5)&&ScenarioProbe::follows(s,12,72),"missing clock 7000 cut");
            to(1564);require(s.actors.at(61).steering.next_callback==32570,"last flight moved early");
            to(1722);look(24,61,{4952405,78904,8083114},{-15576,891,-5002},0.08);break;
        case 11:
            to(1259);look(18,45,{3807915,59752,5938859},{16189,1073,-2279},2);
            to(1890);require(s.actors.at(81).guns.ready_at<=int(s.source_clock()),"premature reply");
            to(1891);require(s.actors.at(81).guns.ready_at>int(s.source_clock()),"missing reply");
            // The dense PAL trace first shows Outside at 42520. The
            // earlier ten-field sample saw it at 42593.
            to(2018);
            require(done(11) && !done(13) && s.actors.at(81).position.y>20000,"missing evasive climb");
            to(2043);require(!done(13),"early exit from scripted volume");
            to(2045);require(done(13),"late exit from scripted volume");
            to(2091);
            require(done(13),"fighter did not leave the scripted volume");
            break;
        case 12:
            to(32);look(6,5,{1236950,34727,2176896},{-15355,-5716,1},1);
            to(112);look(6,5,{1159142,32688,2176524},{-15748,-4519,175},1);
            to(270);look(10,13,{926038,18926,2179074},{14669,7297,-66},2);
            to(463);look(11,86,{494250,-25400,2180438},{-16384,23,-64},2);
            to(671);look(37,38,{619116,-52199,1935595},{-10213,134,-12810},2);
            to(882);look(9,104,{6224897,3090,5683543},{-289,8645,13914},2);
            to(1120);look(39,90,{5576787,53406,6515445},{-13842,-8343,-2688},2);
            to(1452);look(12,14,{5480672,-19121,5983448},{7127,-14751,137},2);
            between(32623,12,14,{5486582,-30510,5983573},{13195,-9712,12});
            to(1891);look(40,41,{850602,4302,2312537},{15372,-2964,-4833},2);
            break;
        case 13:
            to(645);require(!done(95),"paired laser fired before binding");
            to(678);require(done(95),"second target survived");
            to(794);look(61,67,{4327352,2177,2182869},{-15950,3179,-1976},2);
            to(884);look(61,67,{4314806,2000,2180098},{-14812,7003,3},2);
            to(918);require(done(96) && done(2) && !s.scriptedCamera(),"tracking did not release");
            break;
        case 14:
            to(895);look(43,46,{858536,-30536,805509},{-16370,526,-418},1);
            to(1073);look(8,10,{680459,-32468,767260},{-4544,5783,-14640},1);
            require(s.actors.at(10).guns.ready_at>int(s.source_clock()),"missing return fire");
            to(1080);require(!s.actors.at(11).active && s.actors.at(10).hull==2320,"first missile");
            to(1115);look(8,10,{675454,-32468,758851},{6380,14323,4753},1);
            to(1121);require(s.actors.at(10).hull==2140,"second missile");
            to(1312);require(s.actors.at(54).lethal_clock==27250,"transport hit timing");
            to(1394);require(ScenarioProbe::follows(s,55,54),"early target switch");
            to(1395);require(ScenarioProbe::follows(s,55,56),"late target switch");
            to(1554);look(55,56,{1308330,39010,473429},{-10506,-5370,-11367},1);
            require(done(26),"transport did not fall");
            to(1593);require(s.actors.at(51).steering.last_clock>=33100 &&
                             s.actors.at(50).steering.next_callback==33200 &&
                             s.actors.at(52).steering.next_callback==33200,"formation departure order");
            to(1971);look(49,50,{214015,0,288085},{1507,8726,13784},0.05);
            break;
        }
        std::cout<<"PASS "<<arg<<" at "<<s.source_clock()<<std::endl;
    }
    SDL_Quit();
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
