#ifndef GP_NATIVE_SESSION_H
#define GP_NATIVE_SESSION_H
#include "oem_resources.h"
#include "engine_texture_slot.h"
/* Explicit diagnostic engine session. Near/far describe the prepared engine
 * depth domain, not the output window size. Zero viewport dimensions retain
 * the original caller's logical dimensions; positive values select game view.
 * Frontend remains the original640x480. No CFG or original file is changed. */
typedef struct {int game_width,game_height;float near_depth,far_depth;} gp_native_session_options;
int gp_native_session_attach(const gp_oem_memory *memory,const gp_native_session_options *options);
void gp_native_session_detach(void); /* before gp_render_close, on GL owner */
/* Frontend only: next mission uses these dimensions. */
int gp_native_session_refresh(char *error,size_t size);
int gp_native_session_resize(int width,int height);
int gp_native_session_enabled(void);
/* Lease callbacks stay valid until resource reset/session detach; release all
 * acquired blobs before either. The caller never owns the underlying owner. */
int gp_native_session_resources(gp_engine_resources *out);
void gp_native_session_require_frame(uint32_t entry);
/* Guarded engine entry replacement. A handled entry returns1 and writes the
 * original EAX result. Unrecognized active entries abort with their address. */
int gp_native_session_entry(uint32_t entry,uint32_t eax,uint32_t edx,uint32_t ebx,uint32_t ecx,uint32_t *result);
/* The integrator calls this before original mission setup calls to 469F04 at
 * 46A1B6/46A349. The literal 640x480 frontend call at 469DDC is untouched. */
void gp_native_session_dimensions(uint32_t *width,uint32_t *height,uint32_t source_site);
void gp_native_session_mode_event(uint32_t source_site,uint32_t original_mode);
int gp_native_session_register_texture(uint32_t handle,uint32_t flags);
int gp_native_session_texture_link(uint32_t handle,uint32_t index,gp_engine_texture_slot_link *out);
int gp_native_session_texture(uint32_t handle,gp_engine_texture *out);
int gp_native_session_texture_for_token(uint32_t token,gp_engine_texture *out);
#endif
