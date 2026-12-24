#ifndef FAIR_NATIVE_VIDEO_H
#define FAIR_NATIVE_VIDEO_H
#include <stdint.h>
#define FAIR_COPPER_WORDS 512
/* The start-up screen: the same, with a colour 0 for each line. */
#define FAIR_SKY_WORDS (FAIR_COPPER_WORDS+200*10)
/* Returns words written. One list per frame buffer and interlace field. */
int fair_native_copper(uint16_t *out,uint32_t planes,uint32_t null_sprite,uint32_t pointer,
                      int detail,int field,int aga,const uint32_t *palette);
int fair_sky_copper(uint16_t *out,uint32_t planes,uint32_t null_sprite,uint32_t pointer,
                      int detail,int field,int aga,const uint32_t *palette,const uint32_t *sky);
#endif
