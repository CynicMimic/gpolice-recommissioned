#include "spatial_audio.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    steering::Vector delta{},right{};
    int volume,left,channel_right,count=0;
    while(std::cin>>volume>>delta[0]>>delta[1]>>delta[2]>>right[0]>>right[1]>>right[2]>>left>>channel_right) {
        const auto level=spatial_level(tables,volume,delta,{},right);
        if(level.left!=left || level.right!=channel_right) {
            std::cerr<<"Case "<<count<<" expected "<<left<<" "<<channel_right<<" got "<<level.left<<" "<<level.right<<"\n";
            return 1;
        }
        ++count;
    }
    std::cout<<count<<" original stereo pairs matched\n";
    return count==0;
}
