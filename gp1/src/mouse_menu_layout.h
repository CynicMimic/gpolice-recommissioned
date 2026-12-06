#ifndef GP_MOUSE_MENU_LAYOUT_H
#define GP_MOUSE_MENU_LAYOUT_H
#include <stdint.h>
/* Settled OEM Mouse layout: 434995 selects y=40+84=124; 43580F..
 * 436291 skips four keyboard-axis rows and places ten actions at16px.
 * End-of-list y=380; 4362A0 draws Defaults at(x=90+26,y+8),
 * 4362EF draws OK at(x=90+20+380,y+38), and43634F draws Cancel
 * at(x=90+20+5,y+38). These rectangles cover their visible labels.
 * Original42D008 adds the cursor's16px hotspot, so do not offset again. */
static const uint32_t gp_mouse_bottom_rectangles[3][4]={
    {116,388,316,402}, /* table14 -> selected18: Restore defaults */
    {490,418,510,432}, /* table15 -> selected19: OK */
    {115,418,166,432}  /* table16 -> selected20: Cancel */
};
#endif
