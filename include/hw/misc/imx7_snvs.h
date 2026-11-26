/*
 * Copyright (c) 2017, Impinj, Inc.
 *
 * i.MX7 SNVS block emulation code
 *
 * Author: Andrey Smirnov <andrew.smirnov@gmail.com>
 *
 * This work is licensed under the terms of the GNU GPL, version 2 or later.
 * See the COPYING file in the top-level directory.
 */

#ifndef IMX7_SNVS_H
#define IMX7_SNVS_H

#include "hw/core/sysbus.h"
#include "qom/object.h"

#define TYPE_IMX7_SNVS "imx7.snvs"
OBJECT_DECLARE_SIMPLE_TYPE(IMX7SNVSState, IMX7_SNVS)

typedef struct IMX7SNVSStatePrivate IMX7SNVSStatePrivate;

struct IMX7SNVSState {
    /* <private> */
    SysBusDevice parent_obj;

    IMX7SNVSStatePrivate *impl;
    /* Kept for version 1 migration streams. */
    uint64_t tick_offset;
    uint64_t lpcr;
    bool start_at_zero;
    uint32_t initial_lpcr;
};

#endif /* IMX7_SNVS_H */
