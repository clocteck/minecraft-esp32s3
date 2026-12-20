#pragma once
#include "raster.h"
#ifdef __cplusplus
extern "C" {
#endif
void project_and_bin(Target *target,int nv,int nt,float yaw,float offset);
void prepare_frame(Target *target,int nv,int nt,float yaw,float offset);
void project_slice(int half);
void bin_faces(void);
void raster_band(int half);
Counts finish_counts(void);
#ifdef __cplusplus
}
#endif
