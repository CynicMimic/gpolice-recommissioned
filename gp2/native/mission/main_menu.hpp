#pragma once
#include "campaign_profile.hpp"
#include "controls.hpp"
#include "controls_page.hpp"
#include "render.hpp"
#include "graphics_menu.hpp"
#include "menu_animation.hpp"
#include <functional>
#include <map>

namespace woj::mission {
class Session;
class MainMenu {
public:
    struct Host {
        std::function<void(const std::string&)> sound;
        std::function<void(const std::string&,int,const std::string&)> launch;
        std::function<void(const std::string&,const std::string&,const std::string&)> setting;
        std::function<void(int,int)> screen_position;
        std::function<std::string()> controls_begin;
        std::function<void(const ControlEditor&)> controls_save;
        std::function<display::Settings()> graphics_begin;
        std::function<void(const GraphicsMenu&)> graphics_validate,graphics_save;
        std::function<void(const display::Settings&)> preview_resolution;
        std::function<void(bool)> finish_preview;
    };
    MainMenu(const std::filesystem::path&,campaign::Profile&,display::Settings&,controls::Settings&,Host);
    void open(const std::string& page="root");
    void show_error(std::string message);
    void begin_debrief(Session&,const std::string& kind,int number,bool secret_mission=false);
    void begin(const std::string& text,const std::string& kind,int number);
    int craft(const std::string& kind,int number) const {return briefing_models_.at({kind,number}).model;}
    void begin(Session&,const std::string& kind,int number);
    bool active() const {return active_;}
    void close() {active_=false;}
    bool field(const controls::FieldInput&,const controls::Controls::Navigation&,controls::Controls&,const Renderer&);
    Panel::Frontend view(const controls::Controls&) const;
    const std::string& state() const {return page_;}
    int music() const {return page_=="credits"?8:page_=="briefing"?-2:page_=="loadout"?-3:page_=="debrief1"?-5:music_;} // -1 menu theme, >=0 Database music
    void text_input(const SDL_Event&);
    bool control_event(const SDL_Event& event,const controls::Controls& input,const Renderer& renderer) {
        return active_ && page_=="controls" && control_editor_.event(event,input,renderer);
    }
    unsigned music_revision() const {return music_revision_;}
private:
    std::filesystem::path assets_;
    campaign::Profile& profile_;
    display::Settings& settings_;
    controls::Settings& controls_;
    Host host_;
    std::string page_="root",notice_,password_,notice_parent_="root";
    ControlEditor control_editor_;
    GraphicsMenu graphics_;
    int graphics_top_=0,drag_=-1;
    double scroll_grab_=0;
    Uint64 preview_until_=0;
    void graphics_field(const controls::FieldInput&,const controls::Controls::Navigation&,controls::Controls&,const Renderer&);
    void graphics_view(Panel::Frontend&) const;
    void finish_graphics(bool keep);
    int notice_row_=0,overwrite_slot_=0;
    int selection_original_story_=1,selection_original_difficulty_=1;
    void save(int slot);
    bool active_=false,db_items_=false,deployed_=false;
    bool load_from_briefing_=false;
    Session* mission_=nullptr;
    int mission_number_=1,briefing_line_=0,scroll_target_=0,attract_next_=0;
    std::string mission_kind_;
    std::vector<std::string> briefing_lines_,credits_;
    MenuCraftPreview craft_preview_;
    std::uint16_t weapon_yaw_=0;
    struct Weapon {int index=0,fresh=0,group=0,model=0;};
    struct BriefingModel {int group=0,model=0;};
    std::vector<Weapon> equipped_;
    std::map<std::pair<std::string,int>,std::vector<Weapon>> loadouts_;
    std::map<std::pair<std::string,int>,BriefingModel> briefing_models_;
    std::map<int,std::string> movies_,music_labels_;
    unsigned music_revision_=0;
    std::map<int,std::string> weapon_labels_,weapon_descriptions_;
    void deploy();
    void lines(std::string);
    void next_debrief();
    int scroll_limit() const {return std::max(0,int(briefing_lines_.size())*11-99);}
    void page_down() {if(scroll_target_<=briefing_line_)scroll_target_=std::min(briefing_line_+88,scroll_limit());idle_=0;}
    int selected_=0,category_=0,db_selected_=0,music_=-1,art_=0;
    unsigned ticks_=0,idle_=0;
    int last_x_=-1,last_y_=-1,screen_original_x_=0,screen_original_y_=0;
    std::map<int,std::string> labels_,story_,bonus_;
    void activate(int row);
    void adjust(int delta);
    void back();
    void change(const std::string&,const std::string&,const std::string&);
    int count() const;
    int database_count() const;
    std::string database_label(int i) const;
};
}
