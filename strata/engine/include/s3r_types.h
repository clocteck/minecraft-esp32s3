#pragma once
#include <stdint.h>
#include <stddef.h>

#define S3R_MAX_WIDTH 320
#define S3R_MAX_HEIGHT 240
#define S3R_MAX_BANDS 10
#define S3R_MAX_STREAM_BYTES 16384
#define S3R_MAX_PIXELS (S3R_MAX_WIDTH*S3R_MAX_HEIGHT)
#define TEX_COUNT 16
#define SHARED_LIGHTS (81*4)

typedef struct {float x,y,z;} V;
static inline V pt(float x,float y,float z){V v={x,y,z}; return v;}
typedef struct {float x,y,z,u,v;} Vertex;
/* Low 4 bits of tex select the material. High 12 bits select a shared
   lighting slot (1..80 normals, 81 emissive, repeated at 4 ambient levels). Zero leaves the color unchanged. */
typedef struct {uint16_t a,b,c,tex;} Face;

typedef struct {uint32_t submitted, covered, fragments, passed;} Counts;
typedef struct {
    int width, height, bands;
    int stream_bytes;   /* bytes for each worker */
    int plane_bytes;    /* bytes each for RGB565 and Z16 */
    float focal;
} S3R_Resolution;
typedef struct {
    uint16_t *color;
    void *stream[2]; /* aligned per-worker scratch for fused projection/draw */
    uint16_t *depth[S3R_MAX_BANDS]; /* Up to 24 rows each. The final band ends at height. */
    uint16_t *tile[2];  /* optional worker-local internal RGB565 storage */
    uint16_t *atlas[TEX_COUNT]; /* hot copies, or NULL to use backing atlas */
    uint32_t *hit[2]; /* optional per-core coverage bitsets in internal RAM */
    void *projected;  /* optional aligned 16-byte slots for projected vertices */
    int point_capacity;
    uint8_t *rows;    /* 0..H, with 255 reserved for clipped vertices */
    uint8_t *hot_light,*light;
    int light_capacity;
    int nt;
    /* Optional depth-aware compositing. Write only columns [left,right)
       and min(24, active_height - y0) rows of the provided strip. */
    void (*post_strip)(uint16_t *dst,const uint16_t *z,int y0,int left,int right);
    /* Managed by s3r_target_init. Stream workers can also use split depth
       bands directly through the low-level API. */
    uint16_t *depth_storage;
    size_t color_bytes,depth_bytes,stream_bytes;
} Target;
