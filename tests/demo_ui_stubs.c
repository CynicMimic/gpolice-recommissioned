/* UI tests isolate file/game lifecycle, which demo-tools tests cover. */
#include "demo_tools.h"
unsigned gp_demo_tools_count(void){return 0;}
int demo_test_mode;
int gp_demo_tools_mode(void){return demo_test_mode;}
int gp_demo_tools_record_start(void){return 1;}
int gp_demo_tools_play_start(unsigned i){(void)i;return 0;}
void gp_demo_tools_stop(void){}
void gp_demo_tools_frontend(void){}
void gp_demo_tools_refresh(void){}
