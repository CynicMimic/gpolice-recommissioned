#ifndef GP_WORLD_OPTIONS_H
#define GP_WORLD_OPTIONS_H
#include <stdint.h>

typedef enum { GP_WORLD_ORIGINAL, GP_WORLD_PERCENT, GP_WORLD_UNLIMITED,
               GP_WORLD_ATMOSPHERE } GPWorldDrawMode;
typedef struct {
    GPWorldDrawMode draw_mode;
    unsigned draw_percent, draw_units, atmosphere_scale;
    int extend_civilian_range, full_detail;
} GPWorldOptions;
#define GP_WORLD_OPTIONS_DEFAULT { GP_WORLD_ORIGINAL,100,8388608,100,0,0 }
typedef struct { uint32_t cull,black,fade,gap; } GPWorldAtmosphere;
typedef struct { uint32_t quotient,remainder; } GPWorldDivision;
typedef struct { int32_t x,z; } GPWorldTile;
typedef struct { int32_t x,y,z; int16_t sx,sy; } GPWorldVertex;
typedef struct {
    uint64_t cameras, tile_frames, grid_frames, dome_frames, ground_wide_products;
    uint64_t fallbacks, coordinate_clamps, projection_overflows, invalid_divisors;
    uint64_t ratio_saturations, atmosphere_calls, atmosphere_invalid, merged_cells;
    uint64_t detail_decisions;
    uint32_t tiles, dome_panels[5];
    uint32_t selected_far, selected_fade, atmosphere_black;
    unsigned extended_active, atmosphere_active, civilian_active;
} GPWorldDiagnostics;

/* Validate before changing settings; NULL restores exact original selection.
 * Call after host memory initialization, before original game startup. */
int gp_world_options_configure(const GPWorldOptions *options);
GPWorldOptions gp_world_options_get(void);
GPWorldDiagnostics gp_world_options_diagnostics(void);
int gp_world_full_detail(void);
/* PROTOTYPE (3 December 2026): ground mesh choice at 0x476B5A. Nonzero selects
 * the near 25-vertex mesh. distance/threshold are the original signed operands. */
int gp_world_ground_near(uint32_t distance,uint32_t threshold);
/* GroundDetail: 0 full (near mesh at every distance under Full detail),
 * 1 sharp (switch at 4.5x the original distance; default since 4 December
 * 2026), 2 fast (2.25x). Has no effect without Full detail. */
void gp_world_ground_detail(int mode);
int gp_world_extended(void);
GPWorldAtmosphere gp_world_atmosphere_range(unsigned scale);
uint32_t gp_world_atmosphere_q14(int32_t delta,int32_t gap,int32_t band);
GPWorldDivision gp_world_divide(int64_t numerator,int32_t denominator,int saturate);
GPWorldDivision gp_world_projection(int32_t coordinate,int32_t factor,int32_t depth);
GPWorldDivision gp_world_ratio(int32_t half,uint32_t divisor);
GPWorldDivision gp_world_fade(int32_t delta);
uint32_t gp_world_camera(uint32_t argument_stack,uint32_t original_far);
unsigned gp_world_tiles_build(GPWorldTile *,unsigned capacity,unsigned width,unsigned depth,
    int32_t origin_x,int32_t origin_z,int32_t camera_x,int32_t camera_z);
void gp_world_grid_build(GPWorldVertex grid[289],const int32_t camera[3],
    const int16_t matrix[9],int32_t tile_x,int32_t tile_z,int32_t height,
    int16_t fx,int16_t fy,uint32_t *clamps,uint32_t *overflows);
void gp_world_object_transform(const int32_t position[3],const int32_t camera[3],
    const int16_t matrix[9],int32_t result[3]);
void gp_world_tiles_frame(uint32_t camera,uint32_t frame);
int gp_world_tile_pass(uint32_t pass,int32_t x,int32_t z);
void gp_world_grid_frame(int32_t height);
uint32_t gp_world_object_frame(uint32_t position,uint32_t frame);
unsigned gp_world_dome_build(GPWorldTile *,unsigned capacity,unsigned plane,
    unsigned width,unsigned depth,int32_t x,int32_t z,int32_t ceiling,
    int32_t camera_x,int32_t camera_y,int32_t camera_z);
unsigned gp_world_dome_begin(void);
uint32_t gp_world_dome_list(uint32_t frame,unsigned plane,uint32_t original);
void gp_world_dome_end(void);
uint32_t gp_world_traffic_far(int search);
unsigned gp_world_traffic_cap(void);
uint32_t gp_world_traffic_table(void);
#endif
