#ifndef GP_FRONTEND_BACKGROUND_H
#define GP_FRONTEND_BACKGROUND_H
#include "oem_resources.h"
/* Configure CPU master assets before rendering. A false option keeps the
 * original artwork; both choices use native textures and original UI logic. */
/* Completed-frame owner only; validates the new pack before replacing it. */
int gp_frontend_images_select(int use_art,const char *master_pack,char *error,size_t size);
int gp_frontend_images_configure(int use_art,const char *master_pack,char *error,size_t size);
/* Bind once after the original memory image exists. No borrowed memory-owner
 * is destroyed. Resource leases are acquired/released within individual calls. */
int gp_frontend_images_attach(const gp_oem_memory *memory);
void gp_frontend_images_detach(void); /* GL owner, before context destruction */
/* Native counterparts of the original100-slot image resource family. */
int gp_frontend_image_entry(uint32_t entry,uint32_t eax,uint32_t edx,uint32_t ebx,
                            uint32_t ecx,uint32_t stack,uint32_t *result);
/* Canonical original PC frontend asset format. Top bit is unused. */
int gp_frontend_bgr555(const uint8_t *source,size_t bytes,unsigned width,unsigned height,
                       uint8_t **rgba,char *error,size_t error_size);
/* Original loading routine scope; no frame timing or gameplay mutation. */
/* Query after original image draws, before final frontend composition. */
uint32_t gp_frontend_settings_backdrop(void);
int gp_frontend_main_menu_active(void);
void gp_frontend_loading_scope(int active);
int gp_frontend_loading_active(void);
int gp_frontend_loading_draw(uint32_t handle);
void gp_frontend_loading_frame(void);
#endif
