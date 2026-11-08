#include "receiver-mesh.h"

#include <limits.h>
#include <string.h>

typedef struct {
    int32_t x, z;
    GPShadowReceiverHit hit;
    int found;
} Point;

typedef struct {
    const GPShadowMask *mask;
    const GPShadowReceiverOptions *options;
    GPShadowReceiverQuery query;
    void *query_context;
    GPShadowReceiverTriangle *output;
    size_t capacity, count;
    GPShadowReceiverScratch *scratch;
    GPShadowReceiverStats stats;
    GPShadowReceiverResult result;
    unsigned units;
} Builder;

static int normal_valid(const int16_t n[3], unsigned minimum_y)
{
    int64_t length;
    if (n[1] < (int)minimum_y) return 0;
    length = (int64_t)n[0]*n[0] + (int64_t)n[1]*n[1] +
             (int64_t)n[2]*n[2];
    /* Ten percent squared-length tolerance includes normal quantization but
     * prevents a malformed tiny/huge vector from passing the slope gate. */
    return length >= INT64_C(241591910) && length <= INT64_C(295279001);
}

static void coordinates(const Builder *b, unsigned x, unsigned z, Point *p)
{
    p->x = (int32_t)((int64_t)b->mask->x +
        ((int64_t)x * GP_SHADOW_MASK_STEP + b->units/2u) / b->units);
    p->z = (int32_t)((int64_t)b->mask->z +
        ((int64_t)z * GP_SHADOW_MASK_STEP + b->units/2u) / b->units);
}

static int probe(Builder *b, unsigned x, unsigned z, Point *point)
{
    uint32_t hash = ((uint32_t)x * UINT32_C(0x8da6b343)) ^
                    ((uint32_t)z * UINT32_C(0xd8163841));
    unsigned slot, attempt;
    GPShadowReceiverCachedProbe *available = NULL;
    int result;
    coordinates(b,x,z,point);
    hash ^= hash >> 16;
    /* Bounded lookup prevents pathological collisions from making the cache
     * itself unbounded work. If no free slot is nearby, simply do not cache. */
    for (attempt=0; attempt<8; ++attempt) {
        GPShadowReceiverCachedProbe *cached;
        slot = (hash + attempt) & (GP_SHADOW_RECEIVER_CACHE - 1u);
        cached = &b->scratch->probes[slot];
        if (!cached->used) { available = cached; break; }
        if (cached->x == x && cached->z == z) {
            point->hit = cached->hit;
            point->found = cached->found;
            ++b->stats.cache_hits;
            return 1;
        }
    }
    if (b->stats.probes >= b->options->max_probes) {
        b->result = GP_SHADOW_RECEIVER_PROBE_BUDGET;
        return 0;
    }
    ++b->stats.probes;
    memset(&point->hit,0,sizeof point->hit);
    result = b->query(b->query_context,point->x,point->z,&point->hit);
    if (result < 0 || result > 1) {
        b->result = GP_SHADOW_RECEIVER_QUERY_FAILED;
        return 0;
    }
    point->found = result && normal_valid(point->hit.normal,
                                           b->options->min_normal_y);
    if (available) {
        available->x = (uint16_t)x;
        available->z = (uint16_t)z;
        available->hit = point->hit;
        available->found = (uint8_t)point->found;
        available->used = 1;
    }
    return 1;
}

static int consistent(const Builder *b, const Point points[9])
{
    unsigned i,j;
    for (i=0;i<9;++i) if (!points[i].found) return 0;
    /* Symmetric tangent-plane checks keep a ridge or a roof-to-floor jump
     * from being accepted just because its corners happen to interpolate. */
    for (i=0;i<9;++i) {
        const int16_t *n = points[i].hit.normal;
        int64_t limit = (int64_t)b->options->height_tolerance * n[1];
        for (j=0;j<9;++j) {
            int64_t error = ((int64_t)points[j].x-points[i].x)*n[0] +
                ((int64_t)points[j].hit.y-points[i].hit.y)*n[1] +
                ((int64_t)points[j].z-points[i].z)*n[2];
            if (error < -limit || error > limit) return 0;
        }
    }
    return 1;
}

static uint8_t alpha_at(const Builder *b, unsigned root_x, unsigned root_z,
                        unsigned x, unsigned z)
{
    unsigned dx=x-root_x*b->units, dz=z-root_z*b->units;
    unsigned ix=b->units-dx, iz=b->units-dz;
    size_t base=(size_t)root_z*GP_SHADOW_MASK_SIDE+root_x;
    const uint8_t *a=b->mask->alpha+base;
    uint32_t value=(uint32_t)a[0]*ix*iz+(uint32_t)a[1]*dx*iz+
        (uint32_t)a[GP_SHADOW_MASK_SIDE]*ix*dz+
        (uint32_t)a[GP_SHADOW_MASK_SIDE+1]*dx*dz;
    return (uint8_t)((value+b->units*b->units/2u)/(b->units*b->units));
}

static int emit(Builder *b, const Point p[9], const uint8_t alpha[4],
                int count_accepted)
{
    static const unsigned indices[2][3]={{0,6,2},{2,6,8}};
    static const unsigned alphas[2][3]={{0,2,1},{1,2,3}};
    unsigned t,v;
    size_t required = 0;
    for (t=0;t<2;++t)
        if (alpha[alphas[t][0]] || alpha[alphas[t][1]] || alpha[alphas[t][2]])
            ++required;
    if (required > b->capacity-b->count) {
        b->result=GP_SHADOW_RECEIVER_CAPACITY;
        return 0;
    }
    for (t=0;t<2;++t) {
        GPShadowReceiverTriangle *out;
        if (!(alpha[alphas[t][0]] || alpha[alphas[t][1]] || alpha[alphas[t][2]]))
            continue;
        out=&b->output[b->count++];
        memset(out,0,sizeof *out);
        for (v=0;v<3;++v) {
            const Point *point=&p[indices[t][v]];
            out->v[v].xyz[0]=point->x;
            out->v[v].xyz[1]=point->hit.y;
            out->v[v].xyz[2]=point->z;
            out->v[v].alpha=alpha[alphas[t][v]];
        }
    }
    if (count_accepted) ++b->stats.accepted_cells;
    return 1;
}

static int64_t plane_at(const Point *p, const int16_t normal[3])
{
    return (int64_t)p->x*normal[0]+(int64_t)p->hit.y*normal[1]+
           (int64_t)p->z*normal[2];
}

static int defer_constant_cell(Builder *b, unsigned x, unsigned z,
                               const Point p[9], const uint8_t alpha[4])
{
    GPShadowReceiverMergeCell *saved;
    int64_t plane;
    unsigned i;
    if (alpha[0]!=alpha[1] || alpha[0]!=alpha[2] || alpha[0]!=alpha[3])
        return 0;
    plane=plane_at(&p[0],p[0].hit.normal);
    for (i=1;i<9;++i)
        if (memcmp(p[i].hit.normal,p[0].hit.normal,sizeof p[0].hit.normal) ||
            plane_at(&p[i],p[0].hit.normal)!=plane)
            return 0;
    saved=&b->scratch->merge_cells[z*(GP_SHADOW_MASK_SIDE-1u)+x];
    saved->plane=plane;
    memcpy(saved->normal,p[0].hit.normal,sizeof saved->normal);
    saved->alpha=alpha[0];
    saved->available=1;
    ++b->stats.accepted_cells;
    return 1;
}

static int same_cell(const GPShadowReceiverMergeCell *a,
                     const GPShadowReceiverMergeCell *b)
{
    return b->available && a->plane==b->plane && a->alpha==b->alpha &&
           !memcmp(a->normal,b->normal,sizeof a->normal);
}

static int merge_rectangles(Builder *b)
{
    const unsigned side=GP_SHADOW_MASK_SIDE-1u;
    unsigned x,z;
    for (z=0;z<side;++z) for (x=0;x<side;++x) {
        GPShadowReceiverMergeCell *saved=&b->scratch->merge_cells[z*side+x];
        unsigned width=1,height=1,dx,dz;
        Point points[9];
        uint8_t alpha[4];
        if (!saved->available) continue;
        while (x+width<side && same_cell(saved,saved+width)) ++width;
        while (z+height<side) {
            for (dx=0;dx<width;++dx)
                if (!same_cell(saved,saved+height*side+dx)) break;
            if (dx!=width) break;
            ++height;
        }
        memset(points,0,sizeof points);
        memset(alpha,saved->alpha,sizeof alpha);
        for (dz=0;dz<2;++dz) for (dx=0;dx<2;++dx) {
            Point *p=&points[dz*6u+dx*2u];
            int64_t numerator,y;
            coordinates(b,(x+dx*width)*b->units,(z+dz*height)*b->units,p);
            numerator=saved->plane-(int64_t)p->x*saved->normal[0]-
                      (int64_t)p->z*saved->normal[2];
            y=numerator/saved->normal[1];
            /* Every outer corner was an original exact-plane cell sample;
             * retain defensive checks rather than accepting rounded heights. */
            if (numerator%saved->normal[1] || y<INT32_MIN || y>INT32_MAX) {
                b->result=GP_SHADOW_RECEIVER_INVALID;
                return 0;
            }
            p->hit.y=(int32_t)y;
        }
        if (!emit(b,points,alpha,0)) return 0;
        for (dz=0;dz<height;++dz) for (dx=0;dx<width;++dx)
            saved[dz*side+dx].available=0;
    }
    return 1;
}

static int cell(Builder *b, unsigned root_x, unsigned root_z,
                unsigned x, unsigned z, unsigned extent, unsigned depth)
{
    Point points[9];
    uint8_t alpha[4];
    unsigned i,j,found=0,half=extent/2u;
    alpha[0]=alpha_at(b,root_x,root_z,x,z);
    alpha[1]=alpha_at(b,root_x,root_z,x+extent,z);
    alpha[2]=alpha_at(b,root_x,root_z,x,z+extent);
    alpha[3]=alpha_at(b,root_x,root_z,x+extent,z+extent);
    if (!(alpha[0] || alpha[1] || alpha[2] || alpha[3])) {
        ++b->stats.empty_cells;
        return 1;
    }
    for (j=0;j<3;++j) for (i=0;i<3;++i) {
        if (!probe(b,x+i*half,z+j*half,&points[j*3u+i])) return 0;
        found+=(unsigned)points[j*3u+i].found;
    }
    if (consistent(b,points)) {
        if (!depth && defer_constant_cell(b,root_x,root_z,points,alpha))
            return 1;
        return emit(b,points,alpha,1);
    }
    if (!found || depth == b->options->max_depth) {
        ++b->stats.dropped_cells;
        return 1;
    }
    ++b->stats.subdivided_cells;
    for (j=0;j<2;++j) for (i=0;i<2;++i)
        if (!cell(b,root_x,root_z,x+i*half,z+j*half,half,depth+1u)) return 0;
    return 1;
}

GPShadowReceiverResult gp_shadow_receiver_mesh(
    const GPShadowMask *mask, const GPShadowReceiverOptions *options,
    GPShadowReceiverQuery query, void *query_context,
    GPShadowReceiverTriangle *output, size_t capacity, size_t *count,
    GPShadowReceiverScratch *scratch, GPShadowReceiverStats *stats)
{
    Builder b;
    unsigned x,z;
    const int64_t width=(GP_SHADOW_MASK_SIDE-1u)*(int64_t)GP_SHADOW_MASK_STEP;
    if (count) *count=0;
    if (stats) memset(stats,0,sizeof *stats);
    if (!mask || !options || !query || (!output && capacity) || !count ||
        !scratch || options->max_depth>GP_SHADOW_RECEIVER_MAX_DEPTH ||
        options->height_tolerance>65536u || options->min_normal_y<1u ||
        options->min_normal_y>16384u || !options->max_probes ||
        options->max_probes>GP_SHADOW_RECEIVER_MAX_PROBES ||
        (int64_t)mask->x+width>INT32_MAX ||
        (int64_t)mask->z+width>INT32_MAX)
        return GP_SHADOW_RECEIVER_INVALID;
    memset(&b,0,sizeof b);
    memset(scratch,0,sizeof *scratch);
    b.mask=mask; b.options=options; b.query=query;
    b.query_context=query_context; b.output=output; b.capacity=capacity;
    b.scratch=scratch; b.units=1u<<(options->max_depth+1u);
    for (z=0;z<GP_SHADOW_MASK_SIDE-1u;++z)
        for (x=0;x<GP_SHADOW_MASK_SIDE-1u;++x)
            if (!cell(&b,x,z,x*b.units,z*b.units,b.units,0)) {
                if (stats) *stats=b.stats;
                return b.result;
            }
    if (!merge_rectangles(&b)) {
        if (stats) *stats=b.stats;
        return b.result;
    }
    *count=b.count;
    if (stats) *stats=b.stats;
    return GP_SHADOW_RECEIVER_OK;
}
