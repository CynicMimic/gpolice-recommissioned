#pragma once
#include <vector>
#include <algorithm>
#include <cstdint>

namespace woj::mission::steering {
struct TeamThreat {int actor;std::uint32_t clock;int priority=0;};
// 800a19c0. A joining pilot and a protected formation both contribute
// their active attackers. Prepend new nodes in traversal order. Existing
// nodes keep their place and priority, with the later timestamp.
template<class Active>
void merge_threats(std::vector<TeamThreat>& team,const std::vector<TeamThreat>& list,Active active) {
    for(const auto& threat:list) {
        if(!active(threat.actor))continue;
        auto found=std::find_if(team.begin(),team.end(),
            [&](const TeamThreat& row){return row.actor==threat.actor;});
        if(found==team.end())team.insert(team.begin(),{threat.actor,threat.clock,0});
        else found->clock=std::max(found->clock,threat.clock);
    }
}
inline void boost_threats(std::vector<TeamThreat>& threats,const std::vector<int>& targets,int amount) {
    for(int target:targets)for(auto& threat:threats)if(threat.actor==target) {threat.priority+=amount;break;}
}
template<class Strength>
void rank_threats(std::vector<TeamThreat>& threats,Strength strength) {
    std::stable_sort(threats.begin(),threats.end(),[&](const auto& a,const auto& b) {
        return strength(a.actor)+a.priority>strength(b.actor)+b.priority;
    });
}
// MAING 800a4908 operates in the team's original linked-list order.
struct Defender {
    int id=-1, actor_class=0, strength=0, command=0, target=-1, leader=-1;
    bool assigned=false;
    int pending_target=-1;
};
inline void release_defenders(std::vector<Defender>& roster,int team_leader,int interceptor) {
    for(auto& d:roster)if(d.leader==interceptor) {
        d.leader=-1;
        if(d.id==interceptor) {d.assigned=true;d.pending_target=team_leader;}
        else d.target=team_leader;
    }
}
inline bool allocate_defenders(std::vector<Defender>& roster,int team_leader,int threat,int threat_strength) {
    int interceptor=-1;
    for(const auto& d:roster)if(d.target==threat) {interceptor=d.id;break;}
    if(interceptor<0) {
        int strength=0;
        for(auto& d:roster) {
            if(2*threat_strength<strength)break;
            if(d.id==team_leader || d.actor_class!=1 || d.command==6 || d.leader>=0)continue;
            if(interceptor<0) {
                interceptor=d.id;d.leader=d.id;d.assigned=true;d.pending_target=threat;
            } else {d.leader=interceptor;d.target=interceptor;}
            strength+=d.strength;
        }
    } else {
        int strength=0;
        for(const auto& d:roster)if(d.id==interceptor || d.leader==interceptor)strength+=d.strength;
        if(strength<=threat_strength)for(auto& d:roster) {
            if(2*threat_strength<strength)break;
            if(d.id==team_leader || d.actor_class!=1 || d.leader>=0)continue;
            d.leader=interceptor;d.target=interceptor;strength+=d.strength;
        }
    }
    for(const auto& d:roster)if(d.leader<0 && d.id!=team_leader)return true;
    return false;
}
}
