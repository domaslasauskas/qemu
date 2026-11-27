/*
 * i.MX6 PWMv2.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef HW_TIMER_IMX6_PWM_H
#define HW_TIMER_IMX6_PWM_H

#include "hw/core/sysbus.h"
#include "hw/core/register.h"
#include "hw/core/clock.h"
#include "qom/object.h"

typedef struct QEMUTimer QEMUTimer;

#define TYPE_IMX6_PWM "imx6-pwm"
OBJECT_DECLARE_SIMPLE_TYPE(IMX6PWMState, IMX6_PWM)

#define IMX6_PWM_MMIO_SIZE 0x4000

struct IMX6PWMState {
    SysBusDevice parent_obj;

    MemoryRegion iomem;
    qemu_irq irq;
    qemu_irq pwm_out;
    Clock *ipg_clk_highfreq;
    uint32_t cr;
    uint32_t sr;
    uint32_t ir;
    uint32_t pr;
    uint32_t counter_base;
    uint32_t counter_phase;
    uint32_t counter_old_cr;
    int64_t counter_last_ns;
    uint64_t clock_phase;
    QEMUTimer *event_timer;
    uint16_t active_sample;
    uint8_t repeat_left;
    bool active_valid;
    bool output_level;
    bool clock_source_unimp_reported;
    RegisterInfo regs[5];
    uint16_t fifo[4];
    uint8_t fifo_head;
    uint8_t fifo_count;
    uint64_t unimp_reads[64];
    uint64_t unimp_writes[64];
};

#endif /* HW_TIMER_IMX6_PWM_H */
