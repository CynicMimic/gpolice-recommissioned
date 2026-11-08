/* Integer coverage union prevents alpha from accumulating at stroke joins.
   Built lazily per glyph/scale; fixed storage, no renderer or heap ownership. */
#define TEXT_MAX_CELL 192
#define TEXT_MAX_RECTS 512
struct text_rect { unsigned char x,y,w,h; };
struct text_coverage {
    unsigned short count,lines;
    unsigned char ready,failed;
    struct text_rect rect[TEXT_MAX_RECTS];
};
static struct text_coverage coverage[49];
static unsigned char coverage_mask[TEXT_MAX_CELL][TEXT_MAX_CELL];
static unsigned coverage_scale;
static unsigned text_stroke_percent=150;
static unsigned text_thickness(unsigned scale) {
    return (((scale+2)/3)*text_stroke_percent+50)/100;
}

static void coverage_pixel(int x,int y,unsigned cell) {
    if(x>=0 && y>=0 && (unsigned)x<cell && (unsigned)y<cell)
        coverage_mask[y][x]=1;
}
static void coverage_line(int x0,int y0,int x1,int y1,unsigned cell) {
    int dx=x1>x0?x1-x0:x0-x1,sx=x0<x1?1:-1;
    int dy=y1>y0?y0-y1:y1-y0,sy=y0<y1?1:-1;
    int err=dx+dy;
    for(;;) {
        coverage_pixel(x0,y0,cell);
        if(x0==x1 && y0==y1) break;
        int twice=2*err;
        if(twice>=dy) {err+=dy;x0+=sx;}
        if(twice<=dx) {err+=dx;y0+=sy;}
    }
}
static struct text_coverage *coverage_get(unsigned glyph,unsigned scale) {
    if(coverage_scale!=scale) {
        memset(coverage,0,sizeof(coverage));
        coverage_scale=scale;
    }
    struct text_coverage *out=&coverage[glyph];
    if(out->ready) return out;
    out->ready=1;
    memset(coverage_mask,0,sizeof(coverage_mask));
    unsigned cell=6*scale,thickness=text_thickness(scale);
    unsigned first=text_glyphs[glyph].first,count=text_glyphs[glyph].count;
    for(unsigned j=0;j<count;++j) {
        const unsigned char *p=text_segments[first+j];
        int x0=(int)scale/2+(p[0]*(int)scale+1)/2;
        int y0=(int)scale/2+(p[1]*(int)scale+1)/2;
        int x1=(int)scale/2+(p[2]*(int)scale+1)/2;
        int y1=(int)scale/2+(p[3]*(int)scale+1)/2;
        int dx=x1-x0,dy=y1-y0,ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
        for(unsigned k=0;k<thickness;++k) {
            int offset=(int)k-(int)(thickness/2);
            int ox=ay>ax?offset:0,oy=ay>ax?0:offset;
            coverage_line(x0+ox,y0+oy,x1+ox,y1+oy,cell);
        }
    }
    /* Each row is split into disjoint half-open runs. Merge only an exact
       same-width run directly above; every covered pixel belongs to one rect. */
    unsigned previous[TEXT_MAX_CELL/2],current[TEXT_MAX_CELL/2],previous_count=0;
    for(unsigned y=0;y<cell;++y) {
        unsigned current_count=0;
        for(unsigned x=0;x<cell;) {
            if(!coverage_mask[y][x]) {++x;continue;}
            unsigned start=x;
            while(x<cell && coverage_mask[y][x]) ++x;
            unsigned w=x-start,index=out->count;
            for(unsigned p=0;p<previous_count;++p) {
                struct text_rect *r=&out->rect[previous[p]];
                if(r->x==start && r->w==w) {index=previous[p];++r->h;break;}
            }
            if(index==out->count) {
                if(out->count==TEXT_MAX_RECTS) {out->failed=1;return out;}
                out->rect[index]=(struct text_rect){(unsigned char)start,(unsigned char)y,(unsigned char)w,1};
                ++out->count;
            }
            if(current_count==TEXT_MAX_CELL/2) {out->failed=1;return out;}
            current[current_count++]=index;
        }
        memcpy(previous,current,current_count*sizeof(*current));
        previous_count=current_count;
    }
    for(unsigned i=0;i<out->count;++i) {
        const struct text_rect *r=&out->rect[i];
        out->lines+=(r->w<r->h?r->w:r->h);
    }
    return out;
}
