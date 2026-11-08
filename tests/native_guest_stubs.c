/* Renderer fixtures link the real bridge but never execute guest game code.
 * Disabled shadow frame hooks must not turn that into a generated-game link. */
#include "recomp_types.h"

const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
