// Explicit synthetic states: verifies menu routing/rendering, not earned victories.
#include "main_menu.hpp"
#include "session.hpp"
#include <fstream>
#include <iostream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char**argv)try {
 if(argc!=5)return 2;const fs::path assets=fs::absolute(argv[1]),menus=fs::absolute(argv[2]),out=fs::absolute(argv[3]);fs::create_directories(out);
 std::ifstream ini(argv[4]);std::string text((std::istreambuf_iterator<char>(ini)),{});if(!ini)throw std::runtime_error("private config required");auto cfg=woj::display::parse(text).settings;auto bindings=woj::controls::parse(text).settings;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto* window=SDL_CreateWindow("Private menu fixtures",0,0,1024,768,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());validate_opengl_context();
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);Renderer renderer(window,world,assets/"hud.bin");renderer.set_presentation({false,false,false,0,false});
 woj::controls::Controls controls(bindings,window);woj::campaign::Profile profile;
 std::string route,page;int number=-1,checks=0;
 auto check=[&](bool ok,const char* why){if(!ok)throw std::runtime_error(why);++checks;};
 MainMenu::Host host;host.launch=[&](const std::string& k,int n,const std::string& p){route=k;number=n;page=p;};host.sound=[](const std::string&){};
 int writes=0;
 host.setting=[&](const auto&,const auto&,const auto&){++writes;};
 MainMenu menu(menus,profile,cfg,bindings,host);
 auto field=[&](bool confirm=false,bool back=false){woj::controls::FieldInput input;input.player.confirm=confirm;input.player.back=back;menu.field(input,{},controls,renderer);};
 auto mission_arrows=[&](int story,unsigned left,unsigned right) {
     const auto view=menu.view(controls);
     auto colour=[&](const char* glyph) {
         for(const auto& t:view.text)if(t.text==glyph)return t.colour;
         throw std::runtime_error("missing mission arrow");
     };
     check(profile.selected_story==story && colour("<")==left && colour(">")==right,"mission arrow colours at selection limits");
 };
 auto move_mission=[&](int delta) {
     woj::controls::Controls::Navigation move;move.adjust=delta;menu.field({},move,controls,renderer);
 };
 constexpr unsigned dim=0x454545,white=0xffffff;
 menu.open();field(true);mission_arrows(1,dim,dim);field(false,true);
 profile.started=true;profile.story_limit={3,2,1};
 field(true);mission_arrows(1,dim,white);
 move_mission(1);mission_arrows(2,white,white);
 move_mission(1);mission_arrows(3,white,dim);
 move_mission(-1);mission_arrows(2,white,white);field(false,true);
 profile.apply_password("PLINTH");field(true);mission_arrows(31,white,dim);
 move_mission(-1);mission_arrows(30,white,white);field(false,true);
 profile={};profile.new_game(1);
 // The volume and gamma meters stop at their limits. Mode, switches and subtitles cycle.
 auto arrows=[&](const Panel::Frontend& page,int row,unsigned left,unsigned right) {
     for(const auto& t:page.text) {
         if(t.text!="<" || row--!=0)continue;
         for(const auto& other:page.text)if(other.text==">" && other.y==t.y) {
             check(t.colour==left && other.colour==right,"option arrow colours");
             return;
         }
     }
     throw std::runtime_error("missing option arrows");
 };
 const auto original=cfg;
 cfg.music_volume=0;cfg.sfx_volume=4;cfg.speech_volume=8;
 menu.open("sound");
 const auto sound=menu.view(controls);
 arrows(sound,0,dim,white);arrows(sound,1,white,white);arrows(sound,2,white,dim);
 arrows(sound,3,white,white);arrows(sound,4,white,white);
 woj::controls::Controls::Navigation down,left,right;down.step=1;left.adjust=-1;right.adjust=1;
 menu.field({},left,controls,renderer);
 menu.open("game");menu.field({},down,controls,renderer);
 for(int gamma:{-4,0,4,8,10}) {
     cfg.gamma=gamma;
     arrows(menu.view(controls),1,gamma<=0?dim:white,gamma>=8?dim:white);
     if(gamma<=0 || gamma>=8)menu.field({},gamma<=0?left:right,controls,renderer);
 }
 check(writes==0,"blocked meter input must not rewrite settings");
 menu.open("subtitles");
 for(int i=0;i<4;++i)arrows(menu.view(controls),i,white,white);
 menu.open("screen");
 for(int offset:{-10,0,10}) {
     cfg.screen_x=offset;cfg.screen_y=-offset;
     const auto screen=menu.view(controls);
     arrows(screen,0,offset==-10?dim:white,offset==10?dim:white);
     for(const auto& t:screen.text) {
         if(t.text=="^")check(t.colour==(offset==10?dim:white),"screen up arrow");
         if(t.text=="v")check(t.colour==(offset==-10?dim:white),"screen down arrow");
     }
 }
 cfg=original;
 ControlEditor editor;editor.begin(text);
 auto options=[&]() {Panel::Frontend page;editor.view(page,controls);return page;};
 constexpr unsigned muted=0xababab,gold=0xffbc55;
 for(int i=0;i<woj::controls::flight_action_count+8;++i)editor.field({},down,controls,renderer);
 editor.draft.sensitivity_x=1;editor.draft.sensitivity_y=400;editor.draft.wheel_step_ms=60;
 const auto mouse=options();
 arrows(mouse,0,white,white);arrows(mouse,4,muted,white);arrows(mouse,5,white,muted);arrows(mouse,6,muted,gold);
 editor.field({},right,controls,renderer);arrows(options(),6,gold,gold);
 editor.begin(text);editor.field({},right,controls,renderer);
 editor.draft.deadzone=32000;editor.draft.counts_per_second=1;editor.draft.device="auto";
 const auto pad=options();
 arrows(pad,0,muted,controls.devices().empty()?muted:white);arrows(pad,1,white,white);
 arrows(pad,5,white,muted);arrows(pad,6,muted,white);
 editor.field({},down,controls,renderer);editor.draft.device="disconnected";
 arrows(options(),0,gold,gold);editor.field({},left,controls,renderer);
 check(editor.draft.device=="auto","disconnected device returns to Auto");
 controls.menu_settings(bindings);
 auto capture=[&](const char* name){s.panel.frontend=menu.view(controls);renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/(std::string(name)+".ppm"));check(glGetError()==GL_NO_ERROR,"menu GL error");};
 s.scenario.result=MissionResult::failure;s.scenario.objective[0]=ObjectiveState::failed;menu.begin_debrief(s,"story",30);capture("failure-stage0");field(false,true);check(menu.state()=="debrief0" && route.empty(),"Back ignores failure debrief");field(true);check(route=="menu" && page=="root","final mission failure returns root without ending");
 route.clear();s.scenario.result=MissionResult::success;s.scenario.objective[0]=ObjectiveState::complete;menu.begin_debrief(s,"story",30);field(true);check(menu.state()=="debrief1" && route.empty(),"success opens narrative before ending");capture("final-success-narrative");field(false,true);check(route.empty(),"Back ignores narrative");field(true);check(route=="movie" && number==9 && page=="root","ending follows narrative exit");
 menu.begin(s,"story",1);auto first=menu.view(controls);check(first.preview_depth==100000 && first.preview_angle==0,"craft starts at original arrival depth/yaw");capture("briefing-arrival");for(int i=0;i<43;++i)field();check(menu.view(controls).preview_depth==14000,"craft arrives after43 callbacks");capture("briefing-arrived");field(true);check(menu.state()=="loadout","briefing continues immediately");field(false,true);check(menu.state()=="briefing" && menu.view(controls).preview_depth==100000,"Back restarts arrival");
 menu.begin_debrief(s,"story",1);auto before=menu.view(controls);woj::controls::Controls::Navigation nav;nav.scroll=1;menu.field({},nav,controls,renderer);auto after=menu.view(controls);check(before.text[1].y-after.text[1].y==1,"manual down scroll is one source pixel");capture("statistics-scrolled");
 // Check the reserved space, blink boundaries, clipping and next page independently.
 auto notice=[&](bool reserved,bool lit) {
     bool seen=false,primary=false;
     for(const auto& t:menu.view(controls).text) {
         if(t.text=="Primary Objectives")primary=t.y==(reserved?91:69);
         if(t.text=="Secret mission available") {
             check(!seen && t.x==40 && t.y==69 && t.colour==white && t.clip_top==25 && t.clip_bottom==124 &&
                   t.tracking==fonts::menu_copy_tracking,"secret mission notice style");
             seen=true;
         }
         check(t.text.find("@Secret")==std::string::npos && t.text.find("available !")==std::string::npos,
               "secret mission formatting stays hidden");
     }
     check(primary && seen==lit,"secret mission notice visibility and objective spacing");
 };
 menu.begin_debrief(s,"story",2,true);
 for(int tick=0;tick<=65;++tick) {
     if(tick)field();
     if(tick==0 || tick==21 || tick==44 || tick==64)notice(true,false);
     if(tick==22 || tick==43 || tick==65)notice(true,true);
     if(tick==21)capture("secret-hidden");
     if(tick==22)capture("secret-visible");
 }
 field(true);
 check(menu.state()=="debrief1","story award continues to narrative");
 for(const auto& t:menu.view(controls).text)
     check(t.text.find("Secret mission available")==std::string::npos,"notice stays on statistics page");
 for(const auto& kind:{"story","bonus"}) {
     menu.begin_debrief(s,kind,2,std::string(kind)=="bonus");
     for(int i=0;i<22;++i)field();
     notice(false,false);
 }
 s.scenario.result=MissionResult::failure;
 menu.begin_debrief(s,"story",2,true);
 for(int i=0;i<22;++i)field();
 notice(false,false);
 s.scenario.result=MissionResult::success;
 // Use real briefing and equipment records for every campaign and bonus selection.
 unsigned routes_checked=0,weapons_checked=0;
 for(const std::string kind:{"story","bonus"})for(int index=1;index<=(kind=="story"?30:15);++index) {
     const auto copy=woj::display::read_text(menus/"briefings"/(kind+"-"+std::to_string(index)+".txt"));
     menu.begin(copy,kind,index);
     for(const auto& t:menu.view(controls).text)if(t.tracking==fonts::menu_copy_tracking)
         check(t.x+fonts::menu_body_width(t.text,t.tracking)<=461,"briefing line fits before scrollbar");
     menu.open("loadout");
     const auto initial=menu.view(controls);
     const auto count=std::count_if(initial.hits.begin(),initial.hits.end(),[](const auto& h){return h.action>=100;});
     check(count>0 && count<=7,"expected authored equipment count");
     for(int item=0;item<count;++item) {
         const auto current=menu.view(controls);
         check(current.preview_model && current.boxes.size()==1,"active weapon and one selection");
         const auto& box=current.boxes.front();
         check(box.x>=335 && box.x+box.w<=493 && box.y>=12 && box.y+box.h<=116,"weapon highlight fits upper pane");
         for(const auto& t:current.text)if(t.tracking==fonts::menu_copy_tracking)
             check(t.x+fonts::menu_body_width(t.text,t.tracking)<=461 && t.y>=132 && t.y+12<=220,
                   "entire description fits lower pane");
         woj::controls::Controls::Navigation next;next.step=1;menu.field({},next,controls,renderer);
         ++weapons_checked;
     }
     ++routes_checked;
 }
 check(routes_checked==45 && weapons_checked==168,"all mission and bonus equipment records checked");
 std::cout<<routes_checked<<" briefing routes, "<<weapons_checked<<" weapon descriptions and selection outlines fit\n";
 // Last-success fields, sixteen-bit counters, and primary seen bits are distinct.
 s.scenario.objective.fill(ObjectiveState::hidden);s.scenario.objective_total_mask=0x00030007;s.scenario.objective[0]=ObjectiveState::active;s.scenario.objective[1]=ObjectiveState::complete;s.scenario.objective[16]=ObjectiveState::complete;
 s.scenario.enemy_kills=258;s.scenario.civilian_kills=257;s.flight.statistic_hits=7;s.flight.statistic_shots=2;
 const auto record=s.performance();check(record.bytes[8]==0x32 && record.bytes[9]==0x21 && record.bytes[11]==1 && record.bytes[12]==2 && record.bytes[13]==94,"performance masks counts and wraps original bytes");
 profile.record_story(1,record);check(profile.summary().levels==std::array<int,3>{1,1,0},"Normal record promotes Easy frontier");
 FlightWorld test_world;test_world.space=true;Flight shot;shot.spawn({0,0,0},0);FlightInput fire;fire.primary_fire=true;
 shot.step(.02,fire,test_world);check(shot.statistic_shots==1 && shot.statistic_hits==0,"actual cannon creation counts a shot without a hit");
 shot.projectiles.clear();shot.projectiles.push_back({FlightWeapon::cannon,{10000,0,0},{0,0,0},1,-1});test_world.targets.push_back({7,{10000,0,0},100,true});shot.step(.02,{},test_world);
 check(shot.statistic_hits==1,"actor projectile contact counts one hit");
 shot.projectiles.clear();test_world.targets.clear();test_world.solids.push_back({{9000,-1000,-1000},{11000,1000,1000}});shot.projectiles.push_back({FlightWeapon::cannon,{8000,0,0},{200000,0,0},1,-1});shot.step(.02,{},test_world);
 check(shot.statistic_hits==1,"world projectile contact does not count as a hit");
 Flight blast;blast.spawn({0,0,0},0);test_world.solids.clear();test_world.targets.push_back({7,{10000,0,0},100,true});blast.blasts.push_back({{10000,0,0},0,0,{},BlastProfile{},FlightWeapon::bomb});
 blast.step(.02,{},test_world);check(blast.statistic_shots==2 && blast.statistic_hits==0,"blast volume creation and first actor contact count as shots");
 blast.step(.02,{},test_world);check(blast.statistic_shots==2,"same blast volume does not recount contact");
 blast.spawn({0,0,0},0);check(!blast.statistic_shots && !blast.statistic_hits,"restart clears mission shot statistics");
 std::cout<<checks<<" private menu fixture checks passed\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
