#pragma once
#include "controls.hpp"
#include "render.hpp"

namespace woj::mission {
class ControlEditor {
public:
    enum Result {editing,cancel,accept};
    void begin(std::string ini);
    bool event(const SDL_Event&,const controls::Controls&,const Renderer&);
    Result field(const controls::FieldInput&,const controls::Controls::Navigation&,controls::Controls&,const Renderer&);
    void view(Panel::Frontend&,const controls::Controls&) const;
    std::vector<display::Change> changes() const;
    std::string opened,message;
    controls::Settings draft;
private:
    // Tabs use rows 0 and 1. Options have negative item IDs, actions use their actual enum.
    std::vector<int> items_;
    controls::Settings initial_;
    bool pad_=false,capture_=false,capture_ready_=false,consumed_=false,drag_=false,delete_=false;
    bool escape_=false,enter_=false;
    int row_=0,top_=0,column_=0;
    std::string device_label_;
    void tab(bool gamepad);
    void preview(controls::Controls&);
    void defaults();
    void assign(int column,int code);
    void adjust(int option,int direction,controls::Controls&);
    std::string option_value(int option) const;
    int footer() const {return 2+int(items_.size());}
};
}
