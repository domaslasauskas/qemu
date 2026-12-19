/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/display/gc880-clip.h"

static void test_gc880_clip_triangle_crosses_w(void)
{
    const float limit = 0.1f;
    GC880ClipVertex input[3] = { 0 };
    GC880ClipVertex output[4] = { 0 };
    unsigned int count;

    input[0].position[0] = -1.0f;
    input[0].position[3] = 0.05f;
    input[0].varying[0][0] = 0.0f;
    input[1].position[0] = 1.0f;
    input[1].position[3] = 0.2f;
    input[1].varying[0][0] = 3.0f;
    input[2].position[1] = 1.0f;
    input[2].position[3] = 0.2f;
    input[2].varying[0][0] = 6.0f;

    count = gc880_clip_triangle_w(input, limit, output);
    g_assert_cmpuint(count, ==, 4);
    g_assert_cmpfloat_with_epsilon(output[0].position[0], -1.0f / 3.0f,
                                   0.00001f);
    g_assert_cmpfloat(output[0].position[3], ==, limit);
    g_assert_cmpfloat_with_epsilon(output[0].varying[0][0], 1.0f,
                                   0.00001f);
    g_assert_cmpfloat(output[1].position[0], ==, 1.0f);
    g_assert_cmpfloat(output[1].varying[0][0], ==, 3.0f);
    g_assert_cmpfloat(output[2].position[1], ==, 1.0f);
    g_assert_cmpfloat(output[2].varying[0][0], ==, 6.0f);
    g_assert_cmpfloat_with_epsilon(output[3].varying[0][0], 2.0f,
                                   0.00001f);
    g_assert_cmpfloat(output[3].position[3], ==, limit);
}

static void test_gc880_clip_triangle_outside(void)
{
    GC880ClipVertex input[3] = { 0 };
    GC880ClipVertex output[4] = { 0 };

    for (unsigned int i = 0; i < ARRAY_SIZE(input); i++) {
        input[i].position[3] = 0.05f;
    }
    g_assert_cmpuint(gc880_clip_triangle_w(input, 0.1f, output), ==, 0);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/gc880-clip/crossing-w",
                    test_gc880_clip_triangle_crosses_w);
    g_test_add_func("/gc880-clip/outside-w",
                    test_gc880_clip_triangle_outside);
    return g_test_run();
}
