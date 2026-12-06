/* The OEM 16x16 trac01 repeats this RGB6-expanded colour row. At runtime
 * palette setup can lift zero channels to one RGB6 step (4 after decode). */
#include "bloom_gamma_catalog.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bloom_catalog_fixture.h"
int main(void){
 unsigned char pixels[16*16*4],original[sizeof pixels];
 for(int y=0;y<16;y++)memcpy(pixels+y*sizeof row,row,sizeof row);
 memcpy(original,pixels,sizeof pixels);
 const gp_bloom_asset *a=gp_bloom_match(16,16,pixels,sizeof pixels);assert(a&&a->gain==1&&a->mask==-1);
 for(size_t i=0;i<sizeof pixels;i++)if((i&3)!=3&&!pixels[i])pixels[i]=4;
 const gp_bloom_asset *b=gp_bloom_match(16,16,pixels,sizeof pixels);assert(a==b);
 /* A real colour/coverage/layout change must not inherit the classification. */
 pixels[1]=8;assert(!gp_bloom_match(16,16,pixels,sizeof pixels));pixels[1]=4;
 pixels[3]=0;assert(!gp_bloom_match(16,16,pixels,sizeof pixels));pixels[3]=255;
 assert(!gp_bloom_match(32,8,pixels,sizeof pixels));
 assert(!gp_bloom_match(16,16,pixels,sizeof pixels-1));
 memset(pixels,255,sizeof pixels);assert(!gp_bloom_match(16,16,pixels,sizeof pixels));
 /* The matcher observes pixels; it must not modify source artwork. */
 assert(gp_bloom_match(16,16,original,sizeof original)==a);
 for(int y=0;y<16;y++)assert(!memcmp(original+y*sizeof row,row,sizeof row));
 /* Original gamma ranges from 0.61 to 2.01. The tracer's two final white
  * pixels use palette index zero, which original setup leaves unchanged. */
 for(unsigned level=6;level<=20;level++){
  float gamma=(float)((double)level*(double).1f+.01);
  for(size_t i=0;i<sizeof pixels;i++){
   if((i&3)==3||(i/4)%16>=14){pixels[i]=original[i];continue;}
   unsigned value=(unsigned)floor(65535*pow(original[i]/256.0,1.0/gamma));
   value>>=10;if(!value)value=1;pixels[i]=(unsigned char)(value*4);
  }
  assert(gp_bloom_match_gamma(16,16,pixels,sizeof pixels)==a);
  unsigned char saved=pixels[0];pixels[0]=253;
  assert(!gp_bloom_match_gamma(16,16,pixels,sizeof pixels));pixels[0]=saved;
  pixels[3]=0;assert(!gp_bloom_match_gamma(16,16,pixels,sizeof pixels));
 }
 assert(!gp_bloom_match_gamma(16,16,NULL,sizeof pixels));
 assert(!gp_bloom_match_gamma(16,16,pixels,sizeof pixels-1));
 puts("PASS: original and runtime tracer palettes match; other colour, alpha, dimensions and unknown white remain excluded");
 puts("PASS: all 15 original gamma levels retain tracer selection and reject changed artwork");
 return 0;
}
