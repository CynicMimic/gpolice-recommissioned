#ifndef GP_REFERENCE_VEHICLES_H
#define GP_REFERENCE_VEHICLES_H
#include "vehicle_sources.h"
#include "shadow_surfaces_before_opt.h"
typedef struct reference_vehicle_shadows reference_vehicle_shadows;
reference_vehicle_shadows *reference_vehicle_shadows_create(void);
void reference_vehicle_shadows_destroy(reference_vehicle_shadows *s);
void reference_vehicle_shadows_begin(reference_vehicle_shadows *s);
void reference_vehicle_shadows_camera(reference_vehicle_shadows *s,const gp_native_shadow_camera *camera);
int reference_vehicle_shadows_add(reference_vehicle_shadows *s,uint32_t identity,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale);
void reference_vehicle_shadows_surface(reference_vehicle_shadows *s,const gp_render_vertex *v,size_t n,
    const uint32_t *indices,size_t count);
int reference_vehicle_shadows_submit(reference_vehicle_shadows *s,unsigned opacity,int trace);
int reference_mesh_receive_shape(gp_native_shadow_mesh *,const reference_surfaces *,const GPShadowSilhouette *,double,unsigned);
int reference_silhouette_build(GPShadowSilhouette *,const double (*)[3],unsigned,const uint16_t (*)[3],unsigned,const int32_t [3],const int16_t [9]);
#endif
