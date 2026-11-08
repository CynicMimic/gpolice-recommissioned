#ifndef GP_SHADOW_SILHOUETTE_H
#define GP_SHADOW_SILHOUETTE_H
#include "receiver-mesh.h"
/* Exact planar union of source triangles, split at vertex/edge intersections.
 * Nonoverlapping trapezoids keep constant opacity without a raster mask. */
enum { GP_SILHOUETTE_PIECES=4096, GP_SILHOUETTE_EDGES=3072,
       GP_SILHOUETTE_LEVELS=65536 };
typedef struct {double x0,z0,x1,z1;} GPShadowEdge;
typedef struct {double p[4][2];} GPShadowTrapezoid;
typedef struct {
    GPShadowTrapezoid pieces[GP_SILHOUETTE_PIECES];
    size_t count;
    GPShadowEdge edges[GP_SILHOUETTE_EDGES];
    double levels[GP_SILHOUETTE_LEVELS];
} GPShadowSilhouette;
int gp_shadow_silhouette_build(GPShadowSilhouette *s,const double (*v)[3],unsigned nv,
    const uint16_t (*tri)[3],unsigned nt,const int32_t origin[3],const int16_t basis[9]);
/* Append one receiver triangle clipped to the union, preserving its plane.
 * Caller commits count only on success; output may be partial on failure. */
int gp_shadow_silhouette_receive(const GPShadowSilhouette *s,const double receiver[3][3],
    double ceiling,double lift,unsigned opacity,GPShadowReceiverTriangle *out,
    size_t capacity,size_t *count);
#endif
