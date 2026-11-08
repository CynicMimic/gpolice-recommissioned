/* Ported from the existing G-Police C055 mod, mod/src/strafe/.
 * Only host integration changed; motion/visual formulas retain their provenance. */
#include "controls_strafe_reference.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
static void require(int yes,const char *message) {if(!yes){fprintf(stderr,"FAIL: %s\n",message);exit(1);}}
static double dot(const int16_t *a,const int16_t *b) {return ((double)a[0]*b[0]+(double)a[1]*b[1]+(double)a[2]*b[2])/268435456.0;}
int main(void) {
    unsigned cases=0;
    for(unsigned original=0;original<65536;++original) {
        uint16_t response=(uint16_t)original;unsigned saved=~0u;
        gp_strafe_visual_response_begin(&response,&saved,0);
        require(response==original,"idle response remains native");
        response^=0x5142u;uint16_t native_update=response;
        gp_strafe_visual_response_end(&response,saved);
        require(response==native_update,"idle native cockpit writes survive");
        for(int angle=-1820;angle<=1820;angle+=3640) {
            response=(uint16_t)original;
            gp_strafe_visual_response_begin(&response,&saved,angle);
            require(response==(uint16_t)((int16_t)original-angle/8),"active response uses native bank gain");
            response^=0x5142u;
            gp_strafe_visual_response_end(&response,saved);
            require(response==original,"active visual response restores native word");
        }
    }
    puts("PASS: all 65536 cockpit response values preserve idle native writes and scope both lean directions");
    for(unsigned a=0;a<65536;++a) require(gp_strafe_visual_index((int)a)==((a+8u)%65536u)/16u,"all native angle indices wrap after rounding");
    for(int a=-8;a<=8;++a) require(gp_strafe_visual_index(a)==(a==8?1u:0u),"near-zero negative angles wrap to exact zero");
    int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384},out[9];
    gp_strafe_visual_roll(identity,out,2845,16135);
    require(out[1]>0 && out[3]<0 && out[8]==16384,"positive native bank raises right side and keeps nose fixed");
    for(int h=0;h<12;++h)for(int p=-2;p<=2;++p)for(int b=-2;b<=2;++b)for(int a=-3;a<=3;++a) {
        double heading=h*0.5235987755982988,pitch=p*0.2617993877991494,bank=b*0.2617993877991494;
        double sy=sin(heading),cy=cos(heading),sp=sin(pitch),cp=cos(pitch);
        double cb=cos(bank),sb=sin(bank),r[3]={cy,0,-sy},u[3]={sy*sp,cp,cy*sp};
        int16_t source[9];for(unsigned i=0;i<3;++i){source[i]=(int16_t)lround((cb*r[i]+sb*u[i])*16384);source[3+i]=(int16_t)lround((-sb*r[i]+cb*u[i])*16384);}
        source[6]=(int16_t)lround(sy*cp*16384);source[7]=(int16_t)lround(-sp*16384);source[8]=(int16_t)lround(cy*cp*16384);
        int sine=(int)lround(sin(a*0.06981317007977318)*16384),cosine=(int)lround(cos(a*0.06981317007977318)*16384);
        int16_t saved[9];memcpy(saved,source,sizeof saved);gp_strafe_visual_roll(source,out,sine,cosine);
        require(!memcmp(source,saved,sizeof saved),"source simulation basis is unchanged");
        require(!memcmp(source+6,out+6,6),"nose/forward vector remains byte exact");
        if(!a)require(!memcmp(out,source,sizeof out),"zero lean is byte exact");
        for(unsigned i=0;i<3;++i){require(fabs(dot(out+i*3,out+i*3)-1)<0.0004,"unit basis preserved");for(unsigned j=i+1;j<3;++j)require(fabs(dot(out+i*3,out+j*3))<0.0002,"basis remains orthogonal");}
        for(unsigned row=0;row<3;++row){int32_t v[3]={source[row*3],source[row*3+1],source[row*3+2]},result[3];gp_strafe_visual_rotate(source,v,result,sine,cosine);for(unsigned i=0;i<3;++i)require(abs(result[i]-out[row*3+i])<=2,"child orientation agrees with rolled root");}
        int32_t v[3]={2300,-1500,700},rotated[3],restored[3];gp_strafe_visual_rotate(source,v,rotated,sine,cosine);gp_strafe_visual_rotate(source,rotated,restored,-sine,cosine);
        for(unsigned i=0;i<3;++i)require(abs(restored[i]-v[i])<=2,"attachment position rotation is reversible within native quantization");
        ++cases;
    }
    printf("PASS: %u matrix/attachment cases, byte-exact zero and forward axis, sign, source preservation, orthogonality, inverse position\n",cases);
    return 0;
}
