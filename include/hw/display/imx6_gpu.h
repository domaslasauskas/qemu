/* SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef HW_DISPLAY_IMX6_GPU_H
#define HW_DISPLAY_IMX6_GPU_H

#include "hw/core/sysbus.h"
#include "qom/object.h"

#define TYPE_IMX6_GPU "imx6-gpu"
OBJECT_DECLARE_SIMPLE_TYPE(IMX6GPUState, IMX6_GPU)

#define IMX6_GPU_3D_BASE 0x00130000
#define IMX6_GPU_2D_BASE 0x00134000
#define IMX6_GPU_CORE_SIZE 0x00004000
#define IMX6_GPU_GC880_CONTEXT_SIZE 0x00010000

#endif
