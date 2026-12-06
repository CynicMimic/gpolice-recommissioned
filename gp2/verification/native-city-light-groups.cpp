#include "world.hpp"
#include <iostream>
int main(int argc,char**argv)try {
 if(argc!=2)return 2;auto world=woj::mission::load_world(std::filesystem::path(argv[1])/"world.bin");
 std::size_t groups=0,vertices=0,replacements=0;for(const auto&r:world.regions){groups+=r.geometry.light_groups.size();vertices+=r.geometry.vertices.size();for(const auto&v:r.replacements)replacements+=v.geometry.light_groups.size();}
 std::cout<<"regions "<<world.regions.size()<<" groups "<<groups<<" vertices "<<vertices<<" replacement_groups "<<replacements<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
