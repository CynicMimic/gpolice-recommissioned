#include "../music.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
namespace {
using Field = std::array<double, 2*882>;
Field field(MissionMusic& music, int mood, bool radio = false) {
    Field result{};
    music.mix(result.data(),882,mood,radio);
    return result;
}
double peak(const Field& f) {
    double p = 0;
    for (double x : f) p = std::max(p,std::abs(x));
    return p;
}
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
}

int main(int argc, char** argv) {
    if (argc!=2) {std::cerr<<"Pass the imported Mission 1 audio directory\n";return 2;}
    MissionMusic test(argv[1]), control(argv[1]);
    for (int i=0;i<125;++i) {
        check(field(test,0)==field(control,0),"reset/stream output differs");
    }
    check(peak(field(test,0))>100,"calm soundtrack is silent");
    const auto original=field(control,0);
    test.reset(); control.reset();
    for (int i=0;i<126;++i) {field(test,0);field(control,0);}
    for (int i=0;i<100;++i) check(peak(field(test,0,true))==0,"music leaks over radio");
    for (int i=0;i<32;++i) check(peak(field(test,0))==0,"missing retail post-radio gap");
    // The post-radio lead-in is 0.65 seconds; 33 whole fields leave half
    // a field of genuinely resumed samples. Compare with an interrupted
    // control starting from the same point and a different radio duration.
    field(control,0,true);
    for (int i=0;i<32;++i) field(control,0);
    for (int i=0;i<80;++i)
        check(field(test,0)==field(control,0),"radio advanced the saved soundtrack position");
    for (int i=0;i<200;++i) field(test,6);
    const auto combat=field(test,6);
    check(peak(combat)>100 && combat!=original,"combat soundtrack selection failed");
    test.reset();control.reset();
    for(int i=0;i<150;++i) check(field(test,0)==field(control,0),"mission restart failed to rewind");
    std::cout<<"PAL calm/combat music, radio priority, saved position and restart passed\n";
}
