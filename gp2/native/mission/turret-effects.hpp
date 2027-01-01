#pragma once

namespace woj::mission {
// PAL 800af1d4 runs the base blast before inspecting the drawable. Only the
// secondary debris, head and additional part depend on the visibility test.
template<class Draw>
void turret_effects(unsigned flags, bool enabled, bool visible, bool override_view, Draw draw) {
    for(int i=0;i<17;++i)draw();
    if(!enabled || !(visible || override_view))return;
    for(int i=0;i<33;++i)draw();
    if(!(flags&16))return;
    for(int i=0;i<5;++i)draw();
    if(flags&32)for(int i=0;i<5;++i)draw();
}
}
