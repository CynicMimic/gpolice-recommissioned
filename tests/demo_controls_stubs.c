#include "../src/demo_tools.h"
int gp_demo_tools_mode(void){return 0;}
void gp_demo_tools_hotkeys(const uint8_t keys[256],int focused,unsigned generation){(void)keys;(void)focused;(void)generation;}
void gp_demo_tools_live_input(uint32_t output,const uint8_t keys[256],const struct gp_input_sample *sample,int focused,unsigned generation){(void)output;(void)keys;(void)sample;(void)focused;(void)generation;}
