/* Ported from the existing G-Police C055 mod, mod/src/strafe/.
 * Only host integration changed; motion/visual formulas retain their provenance. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "controls_strafe_reference.h"
int main(int argc,char **argv) {
    assert(gp_strafe_speed_target(0,0,196,1,7)==7560);
    assert(gp_strafe_speed_target(0,0,200,1,7)==7875);
    assert(gp_strafe_speed_target(0,0,230,1,3)==11875);
    assert(gp_strafe_speed_target(0,0,-196,2,7)==-3360);
    assert(gp_strafe_speed_target(0,0,-200,2,7)==-3500);
    assert(gp_strafe_speed_target(0,0,-230,2,6)==-5500);
    assert(gp_strafe_speed_target(1,0,196,1,7)==10800);
    assert(gp_strafe_speed_target(1,0,230,1,3)==15250);
    assert(gp_strafe_speed_target(1,0,-196,2,7)==-5880);
    assert(gp_strafe_speed_target(1,0,-230,2,6)==-8125);
    assert(gp_strafe_speed_target(0,8192,200,1,7)==9219);
    assert(gp_strafe_speed_target(0,-8192,200,1,7)==6531);
    assert(gp_strafe_speed_target(1,8192,200,1,7)==13170);
    assert(gp_strafe_speed_target(1,-8192,200,1,7)==9330);
    for(unsigned branch=0;branch<4;++branch) {
        assert(gp_strafe_speed_target(branch,1000,0,3,7)==0);
        assert(gp_strafe_speed_target(branch,1000,196,0,7)==0);
    }
    assert(gp_strafe_speed_target(2,0,200,1,3)==0);
    if(argc==2) {
        FILE *f=fopen(argv[1],"wb");assert(f);
        const int pitches[]={-32768,-16000,-8192,-1,0,1,8192,16000,32767};
        const int demands[]={-230,-200,-196,-125,-102,-100,0,100,102,125,196,200,230};
        for(unsigned branch=0;branch<2;++branch)
          for(unsigned p=0;p<sizeof(pitches)/sizeof(pitches[0]);++p)
            for(unsigned d=0;d<sizeof(demands)/sizeof(demands[0]);++d)
              for(unsigned mode=1;mode<=2;++mode)
                for(unsigned state=0;state<=7;++state) {
                    int32_t row[]={branch,pitches[p],demands[d],mode,state,
                        gp_strafe_speed_target(branch,pitches[p],demands[d],mode,state)};
                    assert(fwrite(row,sizeof(row),1,f)==1);
                }
        assert(!fclose(f));
    }
    puts("PASS: native speed targets cruise/boost/reverse/secondary/pitch/hover; 3744 original-code fixtures generated when requested.");
    return 0;
}
