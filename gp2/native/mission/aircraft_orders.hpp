#pragma once

// The two MAING MOB command bytes track the last request and reply. Script
// action numbers and steering motion states are separate values.
namespace woj::mission {

struct AircraftOrders {
    enum Command { crash=1, idle=3, flee=4, fall=5, attack=6, escort=7, move=8, disable=9,
                   cargo=14, defend=20, intercept=21, offset=23 };
    int delivered=0, acknowledged=0;
    bool pending=false;

    // 800a2bf4. An order posted while falling is still visible to selectors.
    void post(int command) {
        delivered=command;
        pending=true;
    }

    // Original action numbers differ from the command bytes. Scripted
    // Kill and Crash go through different branches on the next pilot turn.
    bool post_action(unsigned action) {
        switch(action) {
        case 2:case 51:post(attack);break;
        case 3:post(escort);break;
        case 4:post(move);break;
        case 7:post(crash);break;
        case 8:post(flee);break;
        case 13:post(fall);break;
        default:return false;
        }
        return true;
    }

    // 80073974 bypasses the normal order dispatcher in the crash controller.
    bool ready() const { return pending && acknowledged!=crash; }

    // 80073dc4..80073e20. A failed search leaves the pending bit set.
    void accept(int command,bool found) {
        switch(command) {
        case fall:
            // The script asks for a fall. The pilot then enters command 1
            // with its body still registered in state 27.
            delivered=command=crash;
            break;
        case flee: case attack: case escort: case move: case cargo:
        case defend: case intercept: case offset:
            if(!found) {
                acknowledged=idle;
                return;
            }
            break;
        }
        acknowledged=command;
        pending=false;
    }

    // 800749a8 can enter Disable immediately before 80074b9c. Only a
    // transition INTO Crash replaces the posted order at 80074bbc.
    void lethal() {
        if(acknowledged!=crash) {
            accept(crash,false);
            delivered=crash;
        }
    }

    // Active MOB references only. Waypoints take a separate path.
    bool selectable(bool active,bool disabled,bool epp,bool direct) const {
        return active && (direct || (delivered!=crash && !(epp && disabled)));
    }

    // Retaining a target does not run the fresh group/team filter.
    bool loses_lock(int family,bool epp,bool active,bool disabled) const {
        return !active || (acknowledged==attack && family==1 && epp && disabled);
    }
};

} // namespace woj::mission
