// Loader-only checks use no SDL, configuration, cards or game state.
#include "world.hpp"
#include <iostream>
int main(int argc,char**argv)try {
 if(argc!=2)return 2;auto world=woj::mission::load_world(argv[1]);
 std::size_t translucent=0;for(const auto& region:world.regions)for(auto f:region.geometry.face_flags)translucent+=bool(f&0x100);
 std::cout<<world.regions.size()<<" regions, "<<translucent<<" translucent city triangles, "<<world.texture_blends.size()<<" texture blend modes\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
