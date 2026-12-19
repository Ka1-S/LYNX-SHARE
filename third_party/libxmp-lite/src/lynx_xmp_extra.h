/* LYNX addition (round 190nw): see lynx_xmp_extra.c. */
#ifndef LYNX_XMP_EXTRA_H
#define LYNX_XMP_EXTRA_H

#include "../include/libxmp-lite/xmp.h"

#ifdef __cplusplus
extern "C" {
#endif

double lynx_xmp_sample_rate(xmp_context ctx, int smp);
double lynx_xmp_frame_ms(xmp_context ctx);
int lynx_xmp_period_type(xmp_context ctx);
int lynx_xmp_sustain_loop(xmp_context ctx, int smp, int *start, int *end);
int lynx_xmp_sample_ended(xmp_context ctx, int chn); /* round 190ob */
int lynx_xmp_channel_pitch(xmp_context ctx, int chn, double *pitch, int *smp, double *pos); /* round 190om */
int lynx_xmp_player_mode(xmp_context ctx); /* round 190om */
int lynx_xmp_add_flow_mode(xmp_context ctx, int flags); /* round 190zz-b */
int lynx_xmp_flow_loop_pattern_reset(void); /* round 190zz-b */
void lynx_xmp_seed_random(xmp_context ctx, unsigned seed); /* round 191f */

#ifdef __cplusplus
}
#endif

#endif
