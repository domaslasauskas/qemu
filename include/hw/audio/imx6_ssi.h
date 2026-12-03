/* SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef HW_AUDIO_IMX6_SSI_H
#define HW_AUDIO_IMX6_SSI_H

#include "hw/core/sysbus.h"

#define TYPE_IMX6_SSI "imx6-ssi"
OBJECT_DECLARE_SIMPLE_TYPE(IMX6SSIState, IMX6_SSI)

void imx6_ssi_rx0_push(IMX6SSIState *ssi, uint32_t value);

#endif
