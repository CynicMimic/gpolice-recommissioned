#ifndef GP_VEHICLE_SOURCES_H
#define GP_VEHICLE_SOURCES_H
#include <stddef.h>
#include <stdint.h>
typedef struct gp_vehicle_source {
    uint32_t location;
    size_t bytes;
    const char *name;
    const double (*vertices)[3];
    const uint16_t (*triangles)[3];
    unsigned nv,nt;
    /* Original SHP polygon order, with compact immutable geometry per face.
     * Archive aliases share these arrays; fragments have no further faces but
     * retain shape_scale. Ad hoc/player meshes leave shape_scale zero. */
    const struct gp_vehicle_source *faces;
    unsigned nf;
    uint16_t shape_scale;
} gp_vehicle_source;
const gp_vehicle_source *gp_vehicle_source_find(uint32_t location,size_t bytes);
/* Tagged unloaded OEM handles contain the same archive location. */
const gp_vehicle_source *gp_vehicle_source_archive(uint32_t location);
/* UINT32_MAX draws the whole model. Invalid selections never become a hull. */
const gp_vehicle_source *gp_vehicle_source_select(const gp_vehicle_source *,uint32_t face);
#endif
