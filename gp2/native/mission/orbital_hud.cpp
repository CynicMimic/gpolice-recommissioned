#include "render.hpp"
#include "orbital_hud.hpp"
#include "hud_instruments.hpp"
#include "lap_display.hpp"
#include "target_scan.hpp"
#include <cmath>
namespace woj::mission {
void Renderer::orbital_hud(const Scenario& sc,const Flight& f,const Panel& p) const {
    glPushMatrix();glTranslatef(9*320.f/512,-1,0);glScalef(320.f/512,1,1);
    auto draw=[&](const OrbitalSprite& s) {
        auto found=textures_.find(s.material);if(found==textures_.end()||s.height<0)return;
        const auto& tex=found->second;scene_gl::bind_texture(GL_TEXTURE_2D,tex.name);scene_gl::enable(GL_TEXTURE_2D);
        glColor4f(1,1,1,(s.flags&1)?.5f:1);glBegin(GL_TRIANGLE_STRIP);
        for(const auto& corner:orbital_quad(s)) {
            glTexCoord2f((corner.u+.5f)/tex.width,(corner.v+.5f)/tex.height);glVertex2i(corner.x,corner.y);
        }
        glEnd();scene_gl::disable(GL_TEXTURE_2D);
    };
    // Interface halo (docs/BLOOM.md#interface-bloom): the instrument and
    // radar frames stay dark; markings, contacts and readouts glow.
    scene_gl::interface_emission(0);
    if(presentation_.hd_instruments) {
        scene_gl::disable(GL_TEXTURE_2D);
        hud_instruments::orbital_frame();
        scene_gl::interface_emission(SceneShader::hud_gain);
        // The lower scale reaches its stop at 9,500 and the upper at 19,000.
        const auto speed=hud_instruments::space_scale(false);
        const float lower=std::clamp(f.corsair.local[2]/9500.f,0.f,1.f);
        const float upper=std::clamp((f.corsair.local[2]-9500)/9500.f,0.f,1.f);
        hud_instruments::scale_cells(speed,speed.lower_start,speed.bottom,
                                    speed.bottom-(speed.bottom-speed.lower_start)*lower,speed.bottom,false);
        hud_instruments::scale_cells(speed,speed.top,speed.upper_end,
                                    speed.upper_end-(speed.upper_end-speed.top)*upper,speed.upper_end,false);
        hud_instruments::hull(hud_instruments::space_scale(true),f.hull);
    } else {
        const auto panels=orbital_panels(f.corsair.local[2],f.hull);
        for(auto it=panels.rbegin();it!=panels.rend();++it)draw(*it);
        for(const auto& panel:orbital_radar_panels())draw(panel);
    }
    scene_gl::interface_emission(SceneShader::hud_gain);
    glBegin(GL_TRIANGLES);
    for(const auto& v:std::array<std::array<int,6>,4>{{{319,91,329,99,329,91},{193,91,183,99,183,91},{319,165,329,157,329,165},{193,165,183,157,183,165}}}) {
        glColor3ub(0,0,0);glVertex2i(v[0],v[1]);glColor3ub(0,0,90);glVertex2i(v[2],v[3]);glVertex2i(v[4],v[5]);
    }
    glEnd();
    if(orbital_reticle_visible(p.external?(f.view_mode==5?5:1):2)) {
        const auto reticle=fov_point(f.reticle_x,f.reticle_y,true);
        if(presentation_.hd_instruments)
            hud_instruments::sight(reticle[0],reticle[1],21,13.5f,true);
        else for(const auto& r:orbital_reticle(reticle[0],reticle[1]))draw(r);
        glBegin(GL_LINES);
        for(const auto& l:orbital_aim_lines(reticle[0],reticle[1],f.inventory.secondary)) {
            glColor4ub(l.colour[0],l.colour[1],l.colour[2],128);glVertex2i(l.x0,l.y0);
            glColor4ub(0,0,0,128);glVertex2i(l.x1,l.y1);
        }
        glEnd();
    }
    const int waypoint=sc.waypointActor();
    if(waypoint>=0) {
        const auto& a=sc.actors.at(waypoint);
        if(!a.destroyed) {
            const steering::Vector delta{int(a.position.x)-int(f.position.x),
                                         int(a.position.y)-int(f.position.y),
                                         int(a.position.z)-int(f.position.z)};
            const auto sight=fov_point(f.reticle_x,f.reticle_y,true);
            const auto& targets=f.target_projections();
            const auto target=std::find_if(targets.begin(),targets.end(),
                [waypoint](const auto& t){return t.id==waypoint;});
            const auto cue=orbital_bearing(space_math_,f.corsair.basis,delta,sight[0],sight[1],
                f.view_mode,target!=targets.end() && target->visible,target!=targets.end()?target->depth:0);
            hud_instruments::ink(200,0,0);
            glBegin(GL_LINES);
            for(int i=0;i<cue.count;++i) {
                const auto& l=cue.lines[i];
                glVertex2i(l.x0,l.y0);glVertex2i(l.x1,l.y1);
            }
            glEnd();
        }
    }
    auto dot=[&](steering::Vector position,int side) {
        steering::Vector delta{};for(int k=0;k<3;++k)delta[k]=position[k]-int(k==0?f.position.x:k==1?f.position.y:f.position.z);
        if(steering::length(space_math_,delta)>=842200)return;
        const auto mark=orbital_contact(space_math_,f.corsair.basis,delta,side);
        hud_instruments::ink(mark.colour[0],mark.colour[1],mark.colour[2]);glBegin(GL_QUADS);
        glVertex2i(mark.x,mark.y);glVertex2i(mark.x+1,mark.y);glVertex2i(mark.x+1,mark.y+1);glVertex2i(mark.x,mark.y+1);glEnd();
    };
    for(const auto& actor:sc.actors)if(actor.active&&!actor.destroyed&&actor.id!=sc.player_id&&actor.model&&
        (actor.actor_class==1||actor.actor_class==3||actor.actor_class==4||actor.actor_class==5))
        dot({int(actor.position.x),int(actor.position.y),int(actor.position.z)},target_classification(actor.actor_class,actor.target_known(),actor.side));

    auto face=fonts::Auxiliary::orbital_narrow;
    auto text=[&](std::string_view s,int x,int y,int red,int green=0,int blue=0,bool right=false) {
        hud_instruments::ink(red,green,blue);
        if(remastered_fonts_)auxiliary_text(face,s,x,y,6,8,right,true);
        else instrument_text(s,x,y,right);
    };
    const auto name=[&](int slot)->std::string_view {return slot>=0&&size_t(slot)<p.weapon_names.size()?std::string_view(p.weapon_names[slot]):std::string_view("-----");};
    text(name(f.inventory.primary),58,185,255);text(std::to_string(f.inventory.slots[f.inventory.primary]),110,185,255);
    for(const auto& row:orbital_weapon_rows(f.inventory,f.armament.previous_secondary,f.armament.clock-f.armament.cycle_last))
        text(name(row.slot),426,row.y,row.red,row.green,row.blue);
    if(f.inventory.secondary>=0&&f.inventory.secondary_amount()>0)text(std::to_string(f.inventory.secondary_amount()),408,185,255);
    lap_display(true,sc.lap_mode,sc.source_clock(),sc.lap_start,sc.best_lap,sc.last_lap,sc.lap_target,
        [&](int x,int y,int r,int g,int b,std::string_view title,std::string_view value) {
            text(title,x,y,r,g,b);
            if(!value.empty())text(value,x,y+6,r,g,b);
        });
    face=fonts::Auxiliary::orbital_bold;
    auto target=[&](int id,bool right) {
        if(id<0||size_t(id)>=sc.actors.size()) {
            if(!right){text("  NO  ",175,14,200);text("TARGET",175,23,200);}return;
        }
        const auto& actor=sc.actors[id];const int side=target_classification(actor.actor_class,actor.target_known(),actor.side);
        constexpr const char* names[]={"G-POLICE","GANG","MARINE","CIVILIAN"};
        constexpr std::array<std::array<int,3>,4> colours{{{0,0,128},{0,128,0},{128,0,0},{64,128,128}}};
        auto colour=actor.target_known()?colours[std::clamp(side,0,3)]:std::array<int,3>{128,128,128};
        if(right&&!actor.target_known())colour=side<=1?std::array<int,3>{0,128,0}:side==2?std::array<int,3>{0,128,128}:colour;
        text(actor.target_known()?names[std::clamp(side,0,3)]:"UNKNOWN",right?333:175,14,colour[0],colour[1],colour[2],right);
        if(actor.target_known())text(orbital_target_name(actor.actor_class,actor.name),right?333:175,23,0,200,0,right);
        const bool epp=f.inventory.secondary==5 && (actor.actor_class==1||actor.actor_class==3||actor.actor_class==15);const int health=epp?actor.epp_resistance:actor.hull;
        const int percent=std::clamp(health*100/(actor.max_hull?actor.max_hull:1),0,100);
        const int x=right?(percent==100?358:352):(percent==100?149:percent==0?161:155);
        const int phase=pal_clock(p.elapsed_fields)%1024;
        const int pulse=(phase<=512?256-phase/2:(phase-512)/2)&255;
        text(std::to_string(percent),x,20,right && health>0?pulse:255,0,epp?255:0,right);
    };
    target(f.acquisition.current,false);target(waypoint,true);
    glPopMatrix();glColor3f(1,1,1);
}
}
