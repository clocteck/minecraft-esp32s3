#pragma once
#include "s3r_types.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Compatibility constants for the low-level renderer. Sizes in W and H
   are now runtime values. File-scope arrays must use S3R_MAX_*. */
#define S3R_DYNAMIC_MESH 1
#define S3R_SHARE_POSITIONS 1
#define MAX_VERTS 32768
#define MAX_TRIS 20480
#define EXTRA_VERTS 7800
#define EXTRA_TRIS 12600
extern const S3R_Resolution *s3r_active;
#define W (s3r_active->width)
#define H (s3r_active->height)
#define S3R_FOCAL (s3r_active->focal)
#define S3R_BANDS (s3r_active->bands)
#define STREAM_BYTES S3R_MAX_STREAM_BYTES
#ifdef S3R_SPLIT_MESH
extern Vertex *verts;
extern Face *faces;
#else
extern Vertex verts[MAX_VERTS];
extern Face faces[MAX_TRIS+4096];
#endif
extern uint16_t (*textures)[1024];
float rsin(float radians);
float rcos(float radians);
#ifdef __cplusplus
}
#endif
