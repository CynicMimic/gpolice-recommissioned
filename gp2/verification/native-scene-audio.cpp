#include "spatial_audio.hpp"
#include <iostream>
using namespace woj::mission;

int main() {
    int emitter,heavy,disabled,dying,index,nominal,expected_resource,expected_volume,expected_pitch;
    steering::Vector delta,velocity,listener;
    int count=0;
    while(std::cin>>emitter>>heavy>>disabled>>dying>>index>>nominal) {
        for(auto* vector:{&delta,&velocity,&listener})for(int& component:*vector)std::cin>>component;
        if(!(std::cin>>expected_resource>>expected_volume>>expected_pitch))return 2;
        const int volume=engine_volume(EngineEmitter(emitter),heavy,disabled,delta);
        const int resource=volume<0 ? 0 : disabled ? 1222 : dying ? 1227 : engine_resource(index);
        const int pitch=volume<0 ? 0 : engine_pitch(nominal,delta,velocity,listener);
        if(resource!=expected_resource || std::max(0,volume)!=expected_volume || pitch!=expected_pitch) {
            std::cerr<<"Case "<<count<<" expected "<<expected_resource<<" "<<expected_volume<<" "<<expected_pitch
                     <<" got "<<resource<<" "<<volume<<" "<<pitch<<"\n";
            return 1;
        }
        ++count;
    }
    std::cout<<count<<" original scene sound requests matched\n";
    return count==0;
}
