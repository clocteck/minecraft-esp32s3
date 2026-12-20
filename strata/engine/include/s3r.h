#pragma once
#include "s3r_types.h"
#include "s3r_model.h"
#ifdef __cplusplus
extern "C" {
#endif

#define S3R_VERSION "1.3.2"
enum { S3R_OK=0, S3R_INVALID=-1, S3R_BUSY=-2, S3R_CAPACITY=-3, S3R_NOT_READY=-4 };

/* Single scene. Control calls run on one owner thread between frames.
   Only the two stream_draw calls may execute in parallel. */
const S3R_Resolution *s3r_resolution_info(int width,int height);
const S3R_Resolution *s3r_get_resolution(void);
int s3r_set_resolution(int width,int height);
int s3r_target_set_resolution(Target *target,int width,int height);
/* Capacities are in bytes. Color & depth must be disjoint and 4-byte
   aligned. Each worker gets its own pointer-aligned workspace. */
int s3r_target_init(Target *target,uint16_t *color,size_t color_bytes,
                    uint16_t *depth,size_t depth_bytes,
                    void *worker0,void *worker1,size_t worker_bytes);
int s3r_init(uint16_t (*atlas)[1024],uint16_t fog_rgb565);
uint16_t *s3r_background_row(int y);
/* Stream path only. Borrow a tightly packed RGB565 panorama and wrap
   horizontally. width >= active width, 0 <= offset < width, 0 <= rows
   <= active height. Remaining rows use ground. Caller keeps this memory
   valid and unchanged while bound. NULL restores the ordinary background.
   Reset by mesh_begin, init and changes of resolution. Between frames. */
int s3r_set_panorama(const uint16_t *image,int width,int rows,int offset,uint16_t ground);
int s3r_set_split(int column); /* multiple of four, 0 resets to center */
/* Optional, per-scene texture quality. 0 keeps affine UV, 1 divides per
   pixel, 8 and 16 correct at span boundaries. Set between frames.
   Maps are 32x32 tangent-space unit normals scaled by 127, row major.
   Supply the same U/V orientation as the texture. +Z is flat. Borrowed
   until replacement, NULL unbinds. s3r_init resets both options. */
typedef struct {int8_t x,y,z;} S3R_Normal;
int s3r_normal_map(int material,const S3R_Normal *map);
int s3r_set_perspective(int span);
/* Build or refresh the selected RGB565 mip pyramids from the atlas.
   Call after loading or editing textures. Bit i controls material i. */
int s3r_set_mipmaps(unsigned materials);
int s3r_texture_scroll(int material,uint32_t offset_v_q16);

/* Static scene. Primitive colors are 0xRRGGBB. */
void s3r_environment(uint16_t fog_rgb565);
void s3r_mesh_begin(void);
void group(int range);
void tri(V a,V b,V c,unsigned rgb);
void quad(V a,V b,V c,V d,unsigned rgb);
void box(V lower,V upper,unsigned rgb);
void mapped(V a,V b,V c,V d,int material,float tilesU,float tilesV);
int s3r_mesh_end(int bake_static_shadows);
float rsin(float radians);
float rcos(float radians);

typedef struct {
    float x,y,z,yaw,pitch,sun;
    float range_scale,detail_scale,far_limit,lod_near;
    int full;
} S3R_Frame;
#define S3R_FRAME_DEFAULT {0,0,0,0,0,0,1,1,100,6,0}
/* Validates the target, selects visible static groups, opens submissions.
   NULL camera uses S3R_FRAME_DEFAULT. Submit models before drawing. */
int s3r_begin_frame(Target *target,const S3R_Frame *camera);
int s3r_render(Target *target,Counts *result);
int s3r_cancel_frame(void);

/* Ground contact ellipse in world space. Positive yaw turns +Z toward +X.
   The receiving plane through (x,y,z) has derivatives dy/dx and dy/dz.
   tolerance is a vertical distance, opacity is in [0,1]. */
enum { S3R_SHADOW_BACKDROP=1 };
typedef struct {
    float x,y,z,radius_x,radius_z,yaw;
    float slope_x,slope_z,tolerance,opacity;
    unsigned flags;
} S3R_Shadow;
/* Static entries persist until s3r_mesh_begin. Submit while building.
   Per-frame entries are cleared by s3r_batches or s3r_begin_frame.
   Both calls copy their input. Shadows never write the depth buffer. */
/* Toggle contact shadows between frames. Submitted entries are
   retained while disabled. Enabled at initialization. */
int s3r_set_shadows(int enabled);
/* 0 = original soft fill, 1 = higher contrast and stronger contact.
   Apply between frames and refresh s3r_light before the next render. */
int s3r_set_contrast(int strong);
int s3r_static_shadow(const S3R_Shadow *shadow);
int s3r_shadow(const S3R_Shadow *shadow);

/* Low-level workflow for custom buffers or a dual-core scheduler.
   After s3r_begin_frame, start here at prepare_stream. */
void s3r_camera(float x,float y,float z,float yaw,float pitch);
void s3r_batches(int full,float range_scale,float detail_scale,float far_limit,float lod_near);
void s3r_light(Target *target,float azimuth_rad);
void prepare_stream(Target *target);
void stream_draw(int half);
Counts finish_counts(void);

/* Pass the submitted frame's immutable mode even if the next frame has
   changed size. dst receives rows*320 RGB565 pixels, starting at row y. */
int s3r_scale_rows(uint16_t *dst,const uint16_t *src,const S3R_Resolution *mode,
                   int y,int rows);
#ifdef __cplusplus
}
#endif
