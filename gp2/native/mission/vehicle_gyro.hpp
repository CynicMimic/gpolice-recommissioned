#pragma once

#include <algorithm>
#include <cstdlib>
#include "steering.hpp"

namespace woj::mission {

// Digital actuators from GAMEGYRO's Venom branch. The downstream movement,
// attitude and collision stages are separate from this controller state.
struct VenomActuators {
    int throttle = 0, saved_reverse = 0, mode = 9, grade = 3;
    int strafe = 0, lift = 0, side = 3, previous_side = 3;
    int forward_release = 0, reverse_release = 0, previous_pad = 0;

    // GAMEGYRO 80111038..801113c4. Pitch is the original signed angle;
    // the host's nose-up angle has the opposite sign.
    int surge_velocity(int velocity, int pitch) const {
        const int forward = 11250 + pitch * 7500 / 32000;
        const int reverse = -6125 + pitch * 1750 / 32000;
        int target;
        if (grade == 1) {
            target = mode == 3 ? forward + 4000 : (forward + 4000) * throttle / 200;
        } else {
            target = mode == 6 ? reverse - 2000 : (-100 - throttle) * reverse / 100 - 2000;
            velocity -= velocity / 32;
        }
        const int step = std::abs(throttle) * (velocity > target ? 2 : 1);
        return velocity + std::clamp(target - velocity, -step, step);
    }

    void update(int pad, int clock, bool descending=false) {
        bool forward = (pad & 0x100) != 0, reverse = (pad & 0x20) != 0;
        if (forward) {
            if (mode != 3)
                mode = mode == 2 ? 3 : clock - forward_release < 300 ? 2 : 1;
        } else if (previous_pad & 0x100) {
            forward_release = clock;
        }
        if (reverse) {
            if (mode != 6)
                mode = mode == 5 ? 6 : clock - reverse_release < 300 ? 5 : 4;
        } else if (previous_pad & 0x20) {
            if (grade == 2) throttle = 0;
            reverse_release = clock;
            saved_reverse = throttle;
        }
        if (!forward && !reverse) mode = 9;

        const int strafe_buttons = pad & 12;
        const bool rising = (pad & 0x40) || strafe_buttons == 12;
        previous_side = side;
        if (strafe_buttons == 4) {
            side = 2;
            strafe = std::min(strafe + 20, 400);
        } else if (strafe_buttons == 8) {
            side = 1;
            strafe = std::max(strafe - 20, -400);
        } else {
            side = 3;
            strafe = strafe * 95 / 100;
        }
        lift = rising ? 325 : lift * 95 / 100;
        switch (mode) {
        case 1: throttle = grade == 3 ? 103 : throttle + 3; break;
        case 2: throttle = std::max(throttle, 125); break;
        case 3: throttle += 5; break;
        case 4: throttle = grade == 3 ? -103 : throttle - 3; break;
        case 5: throttle = std::min(throttle, -125); break;
        case 6: throttle -= 10; break;
        case 9:
            throttle -= throttle / 100;
            if (grade == 3 || (throttle >= -100 && throttle <= 100)) throttle = 0;
            break;
        }
        if (throttle > 100) {
            grade = 1;
            throttle = std::min(throttle, mode == 2 || mode == 3 ? 230 : 200);
        } else if (throttle < -100) {
            grade = 2;
            throttle = std::max(throttle, mode == 5 || mode == 6 ? -230 : -200);
        } else {
            grade = (rising || descending) ? 1 : 3;
        }
        previous_pad = pad;
    }
};

struct GyroHover;
// One mission field. A renewal leaves vertical speed unchanged, so its
// parameters can be sampled after traffic without delaying player motion.
struct GyroPass {
    unsigned clock;
    GyroHover* renewal=nullptr;
    std::array<int,2> glow{};
    bool exhaust=false;
    void finish(unsigned& seed,int view,bool boost,bool venom,unsigned enabled=3);
};

// GAMEGYRO idle vertical stage shared by the Havoc and Venom.
struct GyroHover {
    int period=0, start=0, strength=0;
    void select(unsigned& seed);
    int update(int velocity,int command,int clock,int pitch,int pad,bool rise,unsigned& seed,
               GyroPass* pass=nullptr);
};

// GAMEGYRO velocity stage, independently testable from the camera/attitude update.
struct VenomVelocity {
    steering::Vector velocity{};
    int local_surge=0, side_bank=0, bank_limit=8192;
    GyroHover hover;
    int saved_vertical=0, lifting=0;
    void update(const SteeringTables&, const VenomActuators&, const steering::Matrix&,
                int pitch, int& bank, int pad, int previous_pad, int clock, unsigned& seed, GyroPass* pass=nullptr);
};

struct VenomAttitude {
    int yaw=0,pitch=0,bank=0,pitch_rate=0,pitch_start=0,bank_start=0,pitch_delta=0;
    int rotor=-16384,yaw_step=0;
    void controls(int pad,int previous_pad,int clock,int elapsed);
    steering::Matrix orient(const SteeringTables&,const VenomActuators&,int side_bank,int bank_limit,int elapsed);
};

} // namespace woj::mission
