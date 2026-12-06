#pragma once
#include "world.hpp"
#include <map>

namespace woj::mission {
struct HierarchyPose {
    steering::Matrix basis;
    steering::Vector position;
};
inline std::map<std::uint32_t,HierarchyPose> hierarchy_pose(const std::vector<HierarchyNode>& nodes,
        const std::map<std::uint32_t,steering::Matrix>& rotations={}) {
    std::vector<HierarchyPose> poses;
    std::map<std::uint32_t,HierarchyPose> result;
    for(const auto& node:nodes) {
        const auto found=rotations.find(node.name);
        const auto& local=found==rotations.end()?node.basis:found->second;
        HierarchyPose pose{local,node.position};
        if(node.parent>=0) {
            const auto& parent=poses.at(node.parent);
            for(int row=0;row<3;++row) for(int col=0;col<3;++col) {
                std::int64_t sum=0;
                for(int k=0;k<3;++k) sum+=std::int64_t(local[row*3+k])*parent.basis[k*3+col];
                pose.basis[row*3+col]=std::int16_t(sum>>14);
            }
            for(int col=0;col<3;++col) {
                std::int64_t sum=0;
                for(int k=0;k<3;++k) sum+=std::int64_t(node.position[k])*parent.basis[k*3+col];
                pose.position[col]=parent.position[col]+int(sum>>14);
            }
        }
        poses.push_back(pose);
        result.emplace(node.name,pose);
    }
    return result;
}
}
