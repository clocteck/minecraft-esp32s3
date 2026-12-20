#pragma once
#include <stdint.h>

enum {
    FX_STEP, FX_SPLASH, FX_STONE, FX_WOOD, FX_PLACE, FX_JUMP,
    FX_HIT, FX_BOW, FX_ROAR, FX_BREATH, FX_MENU, FX_CRAFT,
    FX_HURT, FX_WIN, FX_WIND, FX_SURF, FX_COUNT
};

/* The S3 queues an effect and plays its preprocessed PCM. */
void fx(int kind);
/* Only the PC asset baker builds the dry 16 kHz sources. */
void noise_reset(void);
void noise_play(int kind);
void noise_fill(int16_t *out,int count);
