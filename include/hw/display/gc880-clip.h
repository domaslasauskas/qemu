/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GC880 homogeneous clipping helper. */
#ifndef HW_DISPLAY_GC880_CLIP_H
#define HW_DISPLAY_GC880_CLIP_H

#include <math.h>
#include <stdbool.h>

typedef struct GC880ClipVertex {
    float position[4];
    float varying[16][4];
} GC880ClipVertex;

/* Clip one triangle against w >= limit; output holds at most four vertices. */
static inline unsigned int gc880_clip_triangle_w(
    const GC880ClipVertex input[3], float limit, GC880ClipVertex output[4])
{
    unsigned int output_count = 0;

    for (unsigned int i = 0; i < 3; i++) {
        const GC880ClipVertex *a = &input[i];
        const GC880ClipVertex *b = &input[(i + 1) % 3];
        bool a_inside = a->position[3] >= limit;
        bool b_inside = b->position[3] >= limit;

        if (a_inside != b_inside) {
            float t = (limit - a->position[3]) /
                      (b->position[3] - a->position[3]);
            GC880ClipVertex *intersection;

            if (!isfinite(t) || output_count >= 4) {
                return 0;
            }
            intersection = &output[output_count++];
            for (unsigned int c = 0; c < 4; c++) {
                intersection->position[c] = a->position[c] +
                    (b->position[c] - a->position[c]) * t;
            }
            intersection->position[3] = limit;
            for (unsigned int varying = 0; varying < 16; varying++) {
                for (unsigned int c = 0; c < 4; c++) {
                    intersection->varying[varying][c] =
                        a->varying[varying][c] +
                        (b->varying[varying][c] -
                         a->varying[varying][c]) * t;
                }
            }
        }
        if (b_inside) {
            if (output_count >= 4) {
                return 0;
            }
            output[output_count++] = *b;
        }
    }
    return output_count;
}

#endif
