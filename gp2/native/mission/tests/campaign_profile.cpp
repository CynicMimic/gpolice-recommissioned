#include "campaign_profile.hpp"
#include <iostream>
#include <algorithm>
#include <stdexcept>
using namespace woj::campaign;
int main() {
    int count=0;
    auto check=[&](bool ok,const char* text){if(!ok)throw std::runtime_error(text);++count;};
    Profile p;
    check(!p.started && p.difficulty==1 && p.mission_limit()==1,"fresh Normal profile");
    check(p.unlocked(0,0) && !p.unlocked(0,1) && !p.unlocked(1,0) && !p.unlocked(2,0),"fresh movie/music/mission unlocks");
    check(p.database[3]==7 && !p.unlocked(4,0),"fresh first three artwork images");
    p.new_game(2);p.complete_story(2,false);
    check(p.difficulty==2 && p.selected_story==3 && p.story_limit[2]==3 && p.story_limit[1]==3 && p.story_limit[0]==3 && p.last_completed==2,"Hard completion advances all limits");
    check(!p.unlocked(2,10) && p.database[3]==103,"ordinary story2 artwork without bonus objective unlock");
    p.complete_story(2,true);check(p.unlocked(2,10),"story2 bonus objectives unlock hoop bonus11");
    auto state=encode(p);check(encode(decode(state))==state,"runtime roundtrip");
    auto invalid=[&](std::string s){try{decode(s);}catch(const std::exception&){return true;}return false;};
    check(invalid(state+":0") && invalid(" "+state) && invalid(state.substr(1)),"noncanonical state refused");
    check(invalid("2:0:3:1:0:1:1:1:1:0:0:7:0:0:0:0"),"invalid difficulty refused");
    check(invalid("2:0:1:1:0:1:1:1:1024:0:0:7:0:0:0:0"),"out-of-range database bits refused");
    Profile cheats;check(cheats.apply_password("UTOPIA")==2 && cheats.mission_limit()==1 && !cheats.started,"UTOPIA does not unlock campaign");
    check(cheats.database[0]==0x3ff && cheats.database[1]==0xff && cheats.database[2]==0x7fff && cheats.database[7]==0x3ffff,"UTOPIA original masks");
    check(cheats.apply_password("AGENDA")==1 && cheats.selected_story==30 && cheats.difficulty==1 && cheats.story_limit[1]==30 && cheats.story_limit[2]==1,"AGENDA Normal-only progress");
    check(cheats.apply_password("PLINTH")==3 && cheats.selected_story==31,"PLINTH credits selection");
    check(!cheats.apply_password("SUPACAM") && !cheats.apply_password("BENIHILL") && !cheats.apply_password("TROUSERS"),"unreachable retail password entries rejected");
    Profile all;for(int i=1;i<=30;++i)all.complete_story(i,true);
    check(all.database[0]==0x3ff && all.database[1]==0xff && all.database[2]==0x7fff,"all story reward masks");
    check(all.database[3]==0x3ffff && all.database[4]==0x3ffff && all.database[5]==0x3ffff && all.database[6]==0x3ffff && all.database[7]==0x3ffff,"all artwork rewards");
    check(all.selected_story==31,"final success selects Credits");
    const auto before=encode(all);all.complete_bonus(15);check(encode(all)==before,"bonus never advances campaign");
    all.new_game(0);check(all.last_completed==30 && all.database[2]==0x7fff && all.story_limit[0]==31,"New Game preserves explicit completion and unlocks");
    cheats.apply_password("POLICE");check(cheats.story_limit[0]==31 && cheats.story_limit[1]==1 && cheats.last_completed==0,"password sets Normal frontier without inventing completion");
    Profile hard;hard.story_limit={20,20,1};hard.new_game(2);hard.complete_story(2);
    check(hard.story_limit==std::array<int,3>{20,3,3},"retail Hard frontier assigns both Hard and Normal");
    for(int n=1;n<=30;++n) {
        constexpr std::array<int,8> after{4,5,11,16,17,20,24,25};
        const auto it=std::find(after.begin(),after.end(),n);
        check(intermission_movie(n,true)==(n==30?9:it==after.end()?0:int(it-after.begin())+1),"story intermission map");
        check(intermission_movie(n,false)==(n==30?9:0),"failed objective suppresses intermediate movies but not final success ending");
    }
    Profile records;records.new_game(1);Performance r;r.seconds(123);r.bytes[8]=0x42;r.bytes[12]=9;
    records.performance[30].bytes[10]=3;records.performance[30].bytes[14]=77;
    records.record_story(1,r);check(records.performance[30].seconds()==123 && records.performance[30].bytes[10]==0x83 && records.performance[30].bytes[14]==77,"record preserves opaque fields and completion flags");
    r.seconds(200);r.bytes[12]=4;records.record_story(1,r);
    check(records.performance[30].seconds()==123 && records.performance[30].bytes[12]==4,"best time but latest counters");
    r.seconds(0);records.record_story(1,r);check(records.performance[30].seconds()==0,"subsecond success stores zero");
    r.seconds(80);records.record_story(1,r);check(records.performance[30].seconds()==80,"zero time permits replacement");
    records.difficulty=2;r.seconds(30);records.record_story(3,r);
    auto summary=records.summary();check(summary.levels==std::array<int,3>{3,3,3} && summary.seconds==std::array<std::uint32_t,3>{110,110,30},"Hard frontier promotes easier summaries with Normal fallback");
    records.difficulty=0;r.seconds(200);records.record_story(1,r);
    summary=records.summary();check(summary.seconds[0]==230 && summary.seconds[1]==110,"summary prefers own difficulty over faster harder record");
    const auto v3=encode(records);check(v3.substr(0,2)=="3:" && encode(decode(v3))==v3,"all 90 performance records roundtrip canonically");
    check(invalid(v3.substr(0,v3.size()-1)) && invalid(v3+"0"),"short and oversized record tables rejected");
    std::cout<<count<<" campaign profile checks passed\n";
}
