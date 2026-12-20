#pragma once
#include "engine.h"
#include "s3r.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {uint16_t v0,v1,t0,t1;uint16_t packed,shared;} Range;
#ifdef S3R_SHARE_POSITIONS
extern uint8_t position_source[MAX_VERTS] __attribute__((aligned(4)));
#endif
/* Compaction only occurs for a disjoint static span whose faces own
   no texture coordinates. Keep the same XYZ floats in the same arena. */
typedef struct __attribute__((__may_alias__)) {float x,y,z;} PackedXYZ;
typedef char PackedSizeCheck[sizeof(PackedXYZ)==12?1:-1];
static inline const PackedXYZ *packed_base(int first){
    return (const PackedXYZ *)(const void *)(verts+first);
}
static inline Vertex read_vertex(int i,int first){
    if(first<0)return verts[i];
    PackedXYZ v=packed_base(first)[i-first];
    return (Vertex){v.x,v.y,v.z,0,0};
}
typedef uint16_t PixelX;
typedef struct {PixelX x0,x1;uint8_t y0,y1;uint16_t nearest,fast;} Bounds;
/* Minecraft profile. Conservative screen bounds for a box in camera space.
   The last two arguments are the closest and farthest depths. */
Bounds s3r_chunk_bounds(float x0,float x1,float y0,float y1,float nearZ,float farZ);
typedef struct {
    Bounds boxes[1200];
    int seam,reject,micro,no_hiz,long_range,packed_verts;
    Range batches[1200];
    int n,split,nv,nt,storage;
#ifdef S3R_DYNAMIC_MESH
    int stored_vertices,groups;
#endif
    int simplified,submitted,visible,culled,lod,dropped;
    unsigned v_offset[TEX_COUNT]; /* Per-material vertical scroll, 16.16 texels */
    float x,y,z,c,s,up,forward;
} View;
extern View view;
extern uint16_t face_colors[MAX_TRIS];
void prepare_view(Target *t);
void prepare_stream(Target *t);
void project_batches(int core);
void stream_draw(int half);

/* A single shared scene, built once, with two workers for one frame.
   Wire textures before building. Slot 15 is reserved for solid colors. */
extern uint16_t s3r_background[S3R_MAX_HEIGHT][S3R_MAX_WIDTH] __attribute__((aligned(16))), s3r_clear_lines[S3R_MAX_HEIGHT];
#ifdef __cplusplus
}
#endif
