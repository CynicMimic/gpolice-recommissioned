#pragma once

#include "steering.hpp"

namespace woj::mission {

struct RaptorLegPose {
    steering::Vector joint{};
    std::array<int,6> angles{};
};
RaptorLegPose raptor_leg_pose(const SteeringTables&,steering::Vector hip,steering::Vector foot,
                             int upper,int lower,unsigned side);
steering::Matrix raptor_foot_rotation(const SteeringTables&,int heading,steering::Vector normal);
steering::Matrix raptor_limb_matrix(const SteeringTables&,int yaw,int pitch);

// GAMERAPT 80111d38..80111d90, ground speed from one frame's stride. mult keeps
// 32 bits, and a landing at a run can overflow it before the divisions.
constexpr int raptor_stride_speed(int stride,int scale,int dt) {
    const int scaled=product32(stride,256);
    return product32(scaled<0?-scaled:scaled,scale)/1024/dt;
}

struct RaptorMotion {
    using V=steering::Vector;
    struct Track { int frame=0, frame_clock=0; };
    std::array<Track,2> tracks{};
    V root{},stride{},velocity{};
    int flags=0, gait_flags=0, frame=0, movement_direction=0;
    std::array<int,2> foot_raise{};
    std::array<steering::Vector,2> foot_normals{};
    bool draw_cockpit=true;
    int cockpit_x=0,cockpit_height=-500,cockpit_bank=0;
    int forward_command=0,side_command=0, forward=0,side=0,speed=0;
    int mode=9,side_mode=3, contact_phase=2, gait_scale=0, desired_speed=0;
    int heading=0,turn_rate=0,bank=0,pitch=0,aim=0,aim_rate=0,jet_angle=0,jet_charge=0;
    int clock=0,prior_pad=0,forward_release=-1000,turn_start=0,aim_start=0,jump_start=0;
    int jump_latch=0,turn_in_place=0;
    bool landing_sound=false,servo_restart=false;
    int servo_command=0,servo_pitch=0;
    unsigned servo_random=1;
    bool walking=false,started=false,head_identity=true,npc=false;
    int direction_mode=0;
    int npc_period=16,npc_roll=0,npc_yaw=0;
    bool npc_gait_rotation=false,npc_body_identity=true;
    steering::Matrix npc_upper{};

    steering::Matrix update(const SteeringTables&,unsigned pad,int elapsed,int ground_distance,
                            const std::function<void(RaptorMotion&)>& sample_feet={},const V* lock=nullptr);
    void advance_gait(const SteeringTables&,bool run,bool reverse,int now);
    int leg_height=500, hover_pitch=0, hover_roll=0,previous_side_mode=3;
    int ground_clearance=0,contact=1,jet_state=0,previous_speed=0,jet_frames=0;
    bool landing_recoil=false;
    void pose_legs();
    void steer(unsigned pad,int elapsed,int clearance);
    void follow(const SteeringTables&,const V& delta);
    void wall_impact(const SteeringTables&,const V& reflected);
    void jets(unsigned pad,bool tracking);
    static bool landing_contact(int mode,int phase,bool contact) {
        return contact && (mode==10 || (phase==4 && mode==2));
    }
    void command(unsigned pad,int dt,int clearance,bool landing_platform=false);
    void move(const SteeringTables&,int dt,const steering::Matrix& previous_body);
    void animate(const SteeringTables&,unsigned pad);
    steering::Matrix body(const SteeringTables&) const;
    std::map<std::uint32_t,steering::Matrix> local_rotations(const SteeringTables&) const;
    std::map<std::uint32_t,steering::Vector> standing_positions(const SteeringTables&) const;
    std::map<std::uint32_t,steering::Matrix> standing_rotations(const SteeringTables&) const;
    struct GaitPose {
        std::map<std::uint32_t,steering::Vector> positions;
        std::map<std::uint32_t,steering::Matrix> rotations;
    };
    GaitPose npc_pose(const SteeringTables&) const;
    GaitPose rendered_pose;
    Track model_track{};
    int model_stage=0,model_phase=0;
    struct GaitSound { int resource=0,volume=0,pan=15,pitch=256; };
    GaitSound gait_sound;
    int last_gait_sample=1247;
    bool model_running=false;
    void advance_model_gait(const SteeringTables&);
    GaitPose transition_pose(const SteeringTables&,bool opening,int phase,const GaitPose& previous) const;
    GaitPose jet_pose(const SteeringTables&,int state,int phase,const GaitPose& previous) const;
    GaitPose gait_pose(const SteeringTables&,bool run,bool reverse,int frame,int fraction) const;
    steering::Matrix head(const SteeringTables&,const steering::Matrix& chassis) const;
};
}
