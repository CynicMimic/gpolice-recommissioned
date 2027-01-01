#pragma once

// Ordinary urban role 14. Linked ship sections
// have a different controller. The caller owns movement and gun checks.
namespace woj::mission {

enum class RollEffect { none, smoke, remove };

template<class Draw>
RollEffect transport_roll(int elapsed, bool visible, Draw draw) {
    // MAING 800772f4 checks expiry before testing whether to emit smoke.
    if(elapsed>=5000) {
        // 800765f8 calls the visible breakup first. 80063bc0 then requests
        // five bursts with a pair of draws each, before the loss notice.
        if(visible)for(int i=0;i<50;++i)draw();
        for(int i=0;i<5;++i) { draw(); draw(); }
        return RollEffect::remove;
    }
    // 80077488..800774d4. Three position samples and one effect draw
    // follow a successful test. Neither branch needs a drawable flag.
    if(draw()%(elapsed+1)<=1200)return RollEffect::none;
    for(int i=0;i<4;++i)draw();
    return RollEffect::smoke;
}

} // namespace woj::mission
