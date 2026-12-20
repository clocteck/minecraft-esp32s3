#pragma once
#include "s3r_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A handle names a mesh, not an instance. Zero is invalid. */
typedef uint32_t S3R_Model;
enum {
    S3R_MODEL_LIMIT = 64,
    S3R_MODEL_OK = 0,
    S3R_MODEL_INVALID = -1,
    S3R_MODEL_PHASE = -2,
    S3R_MODEL_FULL = -3
};

/* Input arrays are borrowed. Keep them valid until replacement or destroy.
   Face indices are zero-based and local to vertices. tex & 15 is a texture
   slot (0..14) or solid color (15). colors[i] is RGB565, NULL means white. */
typedef struct {
    const Vertex *vertices;
    int vertex_count;
    const Face *faces;
    int face_count;
    const uint16_t *colors;
} S3R_Mesh;

/* Local scale, then rotations around X, Y, Z (radians), then translation. */
typedef struct {
    float x,y,z;
    float rx,ry,rz;
    float sx,sy,sz;
} S3R_Transform;
#define S3R_TRANSFORM_IDENTITY {0,0,0, 0,0,0, 1,1,1}

/* Optional. Declare how many vertices and triangles at the end of
   each arena are reserved for application-managed ranges. Call after
   s3r_mesh_end and before submissions, ideally once per scene. (0,0)
   allows the model allocator to use the entire remaining arena.
   Between frames a successful call drops cached placements and keeps
   model handles. A frame exceeding the new budget returns MODEL_FULL.
   The next s3r_mesh_begin restores legacy peak-only placement. */
int s3r_model_reserve_tail(int vertices,int triangles);

/* Register after a successful s3r_mesh_end. The next s3r_mesh_begin
   invalidates all handles. Creation returns zero on failure. */
S3R_Model s3r_model_create(const S3R_Mesh *mesh);
int s3r_model_destroy(S3R_Model model);
/* After editing indices, materials or colors, call update before submitting.
   For position or UV edits alone, use update_vertices with unchanged count. */
int s3r_model_update(S3R_Model model,const S3R_Mesh *mesh);
int s3r_model_update_vertices(S3R_Model model,const Vertex *vertices,int count);
/* Each call adds an independent instance for this frame. NULL = identity.
   Call between s3r_batches and prepare_stream. Offscreen is a successful skip.
   Do not edit or submit models while drawing. End each frame with finish_counts. */
int s3r_model_submit(S3R_Model model,const S3R_Transform *transform);

#ifdef __cplusplus
}
#endif
