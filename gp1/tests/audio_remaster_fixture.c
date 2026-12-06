#include "recomp_types.h"
#include "win32hle.h"
#include "host.h"
#include "audio_remaster.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
uint32_t gp_load_snapshot(const char *path);

/* Only allocation is replaced. The adapter calls the actual lifted loader. */
void sub_004AA0D7(void) {
    g_eax=hle_va(hle_alloc(g_eax));
    g_esp+=4;
}

extern void sub_004D6AE4(void);
extern void sub_004A7E6C(void);

/* A second path renders a scaled WAV through the lifted OEM loader. Compare
 * its output with pack-off and pack-unavailable playback at both OEM rates. */
static uint32_t original_crc(uint32_t stack, void *source, int rate, int bits, int direct) {
    memset(hle_ptr(0x57985c),0,0xa10);
    MEM8(0x57e428)=1;
    MEM8(0x579854)=5;
    MEM16(0x8007f6)=bits;
    MEM32(0x8007ec)=rate;
    /* The OEM low-rate WAV converter downsamples its input in place. */
    uint32_t payload_length;
    memcpy(&payload_length,(char *)source+40,4);
    void *working=hle_alloc(44+payload_length);
    assert(working);
    memcpy(working,source,44+payload_length);
    g_esp=stack; g_eax=hle_va(working); g_edx=0;
    if (direct) sub_004A7E6C(); else gp_audio_remaster_load();
    assert(g_eax==0 && g_esp==stack+4);
    void *data=hle_ptr(MEM32(0x57985c));
    uint32_t crc=crc32(0,data,MEM32(0x579864));
    hle_free(data);
    hle_free(working);
    return crc;
}

int main(int argc,char **argv) {
    assert(argc==5);
    gp_audio_remaster_configure(argv[1]);
    const int enabled=atoi(argv[4]);
    assert(gp_audio_remaster_rate(22050)==(enabled?44100:22050));
    assert(gp_audio_remaster_rate(11025)==11025);


    recomp_host_init();
    assert(gp_load_snapshot(argv[2]));
    uint32_t stack=hle_va(hle_alloc(65536))+65000;
    g_esp=stack; sub_004D6AE4();
    assert(!g_eax && MEM32(0x800780));
    FILE *input=fopen(argv[3],"rb");
    assert(input);
    unsigned size,frames[2],checks[8],count=0,originals=0;
    while(fread(&size,sizeof size,1,input)==1) {
        assert(fread(frames,sizeof *frames,2,input)==2);
        assert(fread(checks,sizeof *checks,8,input)==8);
        void *source=hle_alloc(size);
        assert(source && fread(source,1,size,input)==size);
        if (size==4116 || size==4380 || size==4424) {
            gp_audio_remaster_select(0);
            uint32_t frames32;
            memcpy(&frames32,(char*)source+40,4);
            if (!memcmp(source,"RIFF",4) && frames32 <= size-44) {
                uint32_t crc=crc32(0,source,44+frames32);
                int gain=crc==0x54b1c231u?158:crc==0xb7bf8352u?188:1000;
                void *reference=hle_alloc(size);
                assert(reference);
                for (unsigned mode=0;mode<8;mode++) {
                    int quiet=mode>=4;
                    int rate=mode%2?11025:22050, bits=mode%4>=2?8:16;
                    assert(gp_audio_remaster_rate(rate)==(unsigned)rate);
                    memcpy(reference,source,size);
                    int16_t *samples=(int16_t*)((char*)reference+44);
                    if (quiet) for (unsigned k=0;k<frames32/2;k++)
                        samples[k]=(samples[k]*gain+(samples[k]<0?-500:500))/1000;
                    gp_audio_scanner_reduction(quiet);
                    uint32_t want=original_crc(stack,reference,rate,bits,1);
                    uint32_t got=original_crc(stack,source,rate,bits,0);
                    if(got!=want) fprintf(stderr,"source %08x mode %u gain %d expected %08x got %08x\n",crc,mode,gain,want,got);
                    assert(got==want);
                    ++originals;
                }
                hle_free(reference);
            }
            gp_audio_remaster_select(1);
        }
        for(unsigned i=0;enabled && i<8;i++) {
            gp_audio_scanner_reduction(i>=4);
            unsigned rate=gp_audio_remaster_rate((i%2)?11025:22050);
            memset(hle_ptr(0x57985c),0,0xa10);
            MEM8(0x57e428)=1;
            MEM8(0x579854)=5;
            MEM16(0x8007f6)=i%4<2?16:8;
            MEM32(0x8007ec)=rate;
            g_esp=stack;
            g_eax=hle_va(source);
            g_edx=0;
            gp_audio_remaster_load();
            assert(g_esp==stack+4 && g_eax==0);
            unsigned n=MEM32(0x579864);
            const unsigned char *codes=hle_ptr(MEM32(0x57985c));
            assert(n==frames[i%2] && MEM16(0x579868)==rate);
            assert(!(MEM8(0x57986b)&8));
            assert(crc32(0,codes,n)==checks[i]);
            hle_free((void *)codes);
            ++count;
        }
        hle_free(source);
    }
    assert(feof(input) && count==(enabled?6208u:0u) && originals>=24);
    fclose(input);
    printf("%u remaster loads and %u original PCM checks passed.\n",count,originals);
    return 0;
}
