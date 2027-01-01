#pragma once
// [Graphics] FrameRate: smooth motion above the PAL field rate. See docs/FRAME-RATE.md.
//
// The game still advances in 20 ms PAL fields. Between two fields the
// renderer draws positions and orientations blended from the previous field
// to the current one. FrameInterpolation::apply writes the blended values into
// the live state for one draw and restores the exact originals afterwards, so
// the simulation, its random sequences and every recorded route never see a
// blended value. Only drawn transforms are blended: animation frames, effect
// ages, HUD text, the radar and sounds keep the field rate.
#include "session.hpp"
#include <cstdint>
#include <optional>
#include <vector>

namespace woj::mission {

// Rotation helpers shared with the checks. Matrices are the original Q14
// int16 bases. A pair that is not a rigid rotation, or that turns by more than
// `max_turn` radians in one field, is not blended.
std::optional<steering::Matrix> blend_basis(const steering::Matrix& from,const steering::Matrix& to,double t,
                                            double max_turn=1.5707963267948966);
// Native camera angles (yaw, pitch, roll in radians) blended as one rotation.
void blend_angles(double from_yaw,double from_pitch,double from_roll,
                  double& yaw,double& pitch,double& roll,double t);

class FrameInterpolation {
public:
    struct ActorPose {
        bool drawn=false;
        int model=0;
        Vec3 position{};
        double yaw=0;
        steering::Matrix orientation{};
        std::optional<steering::Matrix> asteroid_pose;
    };
    struct FlightPose {
        Vec3 position{};
        double yaw=0,pitch=0,roll=0;
        steering::Matrix corsair{},venom{};
        int view_mode=0;
        Vec3 flyby_eye{};
        int camera_distance=0,camera_eased_distance=0,camera_height=0,camera_tilt=0;
        int entry_orbit=-1;
        Vec3 raptor_head_offset{};
        // GAMERAPT body, head and cockpit angles and the Rhino body angles (16-bit).
        int raptor_heading=0,raptor_hover_pitch=0,raptor_hover_roll=0,raptor_bank=0,raptor_aim=0;
        int raptor_cockpit_height=0,raptor_cockpit_bank=0,raptor_jet_angle=0;
        int rhino_heading=0,rhino_surface_roll=0,rhino_body_roll=0,rhino_air_roll=0;
        int rhino_surface_pitch=0,rhino_body_pitch=0,rhino_air_pitch=0;
        int reticle_x=0,reticle_y=0,acquisition_x=0,acquisition_y=0;
        std::vector<TargetProjection> targets;
    };
    struct Civilian { bool active=false; int model=0; steering::Vector position{}; int yaw=0; };
    struct Moving { std::int64_t key[4]{}; Vec3 position{}; };
    struct Effect { std::int64_t key[4]{}; Vec3 origin{}; steering::Matrix basis{}; bool use_basis=false; };
    struct Piece { std::int64_t key[4]{}; steering::Vector position{}; steering::Matrix basis{}; };
    struct Rock { int shape=0; bool visible=false; steering::Vector position{}; steering::Matrix basis{}; };
    // Only the two scripted endpoints need sub-field motion deadlines.
    struct Track {
        int id=-1, last=0, next=0;
        steering::Vector position{},fraction{},velocity{};
        int body=0; // Next timed infantry body update, independent of the steering deadline.
        steering::Vector at(int clock) const;
        std::optional<steering::Vector> across_body(const Track& later,int clock) const;
    };
    struct Snapshot {
        int script_clock=0,script_mode=0;
        int previous_eye=-1,previous_subject=-1,subject_clock=-1;
        steering::Vector offset{};
        std::optional<steering::Vector> draw_aim;
        Track eye,subject;
        bool flying=false, shutter_view=false, external=false, released_marker=false;
        bool movie_marker=false;
        PlayerVehicle vehicle=PlayerVehicle::havoc;
        int shake_yaw=0,shake_pitch=0;
        unsigned elapsed_fields=0;
        std::uint64_t fields=0;
        FlightPose flight;
        std::vector<ActorPose> actors;
        std::vector<Civilian> civilians;
        std::vector<Moving> projectiles,rounds;
        std::vector<Effect> effects,wide_effects;
        std::vector<Piece> fragments,wide_fragments;
        std::vector<Piece> asteroids;   // key[0] is the asteroid ID
        std::vector<Rock> debris;
        SpaceDust dust;
    };
    // Diagnostics for the last apply().
    struct Stats {
        double alpha=1;
        bool blended=false;  // false: the current field was drawn unchanged
        int actors=0,snapped=0,effects=0,pieces=0,shots=0;
    };

    // Call immediately before every Session::field.
    void before_field(const Session& s,bool shutter=false) {
        if(shutter && valid_)older_=std::move(previous_);
        else older_.reset();
        previous_=capture(s);valid_=true;
    }
    bool draw(Session&,Renderer&,display::BlurMode,double alpha,const SDL_Point* cursor=nullptr);

    // Remastered flight blur (docs/FRONTEND-BLUR.md#remastered-flight-blur).
    // `fields` is how long the shutter stays open before the presented pose,
    // in 20 ms fields; `rotation` the share of the camera's own turn in it.
    struct Shutter {double fields=0,rotation=0;};
    // speed: the player's speed in original world units per second; impact:
    // the camera-shake impact, 0..1.
    static Shutter shutter(double speed,double impact);
    // The player's speed at the presented time, from the stored fields.
    double speed(const Session&,double alpha) const;
    // Forget the previous field, for example after the loop skipped time.
    void reset() {valid_=false;older_.reset();}

    // Restores the exact pre-draw state when it goes out of scope.
    class Applied {
        Session* session_=nullptr;
        Snapshot original_;
        friend class FrameInterpolation;
    public:
        Applied()=default;
        Applied(Applied&& o) noexcept:session_(o.session_),original_(std::move(o.original_)) {o.session_=nullptr;}
        Applied(const Applied&)=delete;
        Applied& operator=(const Applied&)=delete;
        Applied& operator=(Applied&&)=delete;
        ~Applied();
    };
    // alpha 0 draws the previous field, 1 the current one (no change). Values
    // outside 0..1 are clamped.
    [[nodiscard]] Applied apply(Session&,double alpha,bool exposure_sample=false);
    const Stats& stats() const {return stats_;}

    // Movement larger than this in one field is a cut or a teleport and is
    // drawn at once instead of blended (original world units).
    static constexpr double teleport=60000;

private:
    bool can_expose(const Session&) const;
    Snapshot previous_;
    std::optional<Snapshot> older_;
    bool valid_=false;
    Stats stats_;
    // Current shot velocities (units per second) for shots fired during the field.
    struct Velocities { std::vector<Vec3> projectiles,rounds; } velocities_;
    static Snapshot capture(const Session&);
    static void write(Session&,const Snapshot&);
    Snapshot blend(const Snapshot& current,const Snapshot& previous,double alpha,bool exposure_sample);
};

} // namespace woj::mission
