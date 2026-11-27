/*
 * i.MX6 PWMv2 register and FIFO subset.
 *
 * Copyright (C) 2026 OpenAI
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/timer/imx6_pwm.h"
#include "hw/core/register.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "migration/vmstate.h"
#include "qemu/host-utils.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "trace.h"

#define PWMCR   0x00
#define PWMSR   0x04
#define PWMIR   0x08
#define PWMSAR  0x0c
#define PWMPR   0x10
#define PWMCNR  0x14

#define PWMCR_SWR       (1U << 3)
#define PWMCR_BCTR      (1U << 21)
#define PWMCR_HCTR      (1U << 20)
#define PWMCR_DBGEN     (1U << 22)
#define PWMCR_STOPEN    (1U << 25)
#define PWMCR_DOZEN     (1U << 24)
#define PWMCR_WAITEN    (1U << 23)
#define PWMCR_REPEAT_SHIFT 1
#define PWMCR_REPEAT_MASK (3U << PWMCR_REPEAT_SHIFT)
#define PWMCR_FWM_SHIFT 26
#define PWMCR_FWM_MASK  (3U << PWMCR_FWM_SHIFT)
#define PWMIR_FIE       (1U << 0)
#define PWMIR_RIE       (1U << 1)
#define PWMIR_CIE       (1U << 2)
#define PWMCR_PRESCALER_SHIFT 4
#define PWMCR_PRESCALER_MASK  (0xfffU << PWMCR_PRESCALER_SHIFT)
#define PWMCR_CLKSRC_SHIFT    16
#define PWMCR_CLKSRC_MASK     (3U << PWMCR_CLKSRC_SHIFT)
#define PWMCR_CLKSRC_IPG_HIGH (2U << PWMCR_CLKSRC_SHIFT)
#define PWMCR_POUTC_SHIFT     18
#define PWMCR_POUTC_MASK      (3U << PWMCR_POUTC_SHIFT)
#define PWMSR_FWE       (1U << 6)
#define PWMSR_CMP       (1U << 5)
#define PWMSR_ROV       (1U << 4)
#define PWMSR_FE        (1U << 3)
#define PWMSR_FIFOAV    0x7

static void imx6_pwm_advance_events(IMX6PWMState *s, int64_t now);
static void imx6_pwm_schedule_event(IMX6PWMState *s);
static void imx6_pwm_check_compare(IMX6PWMState *s);
static void imx6_pwm_update_irq(IMX6PWMState *s);

static bool imx6_pwm_output_connected(IMX6PWMState *s)
{
    return (s->cr & PWMCR_POUTC_MASK) < (2U << PWMCR_POUTC_SHIFT);
}

static void imx6_pwm_set_output(IMX6PWMState *s, bool level,
                                const char *reason)
{
    unsigned poutc = (s->cr & PWMCR_POUTC_MASK) >> PWMCR_POUTC_SHIFT;
    uint16_t sample = s->active_valid ? s->active_sample : 0;

    if (s->output_level == level) {
        return;
    }
    s->output_level = level;
    qemu_set_irq(s->pwm_out, level);
    trace_imx6_pwm_output(DEVICE(s)->canonical_path, reason, level,
                          poutc, s->counter_base, sample);
}

static void imx6_pwm_output_event(IMX6PWMState *s, bool compare,
                                  const char *reason)
{
    unsigned poutc = (s->cr & PWMCR_POUTC_MASK) >> PWMCR_POUTC_SHIFT;

    if (poutc > 1) {
        return;
    }
    imx6_pwm_set_output(s, compare ? poutc == 1 : poutc == 0, reason);
}

static uint32_t imx6_pwm_counter_period(uint32_t pr)
{
    pr &= 0xffff;
    return pr >= 0xfffe ? 0x10000 : pr + 2;
}

static unsigned imx6_pwm_fifo_threshold(IMX6PWMState *s)
{
    unsigned fwm = (s->cr & PWMCR_FWM_MASK) >> PWMCR_FWM_SHIFT;

    return 3 - fwm;
}

static void imx6_pwm_fifo_count_changed(IMX6PWMState *s, unsigned old_count)
{
    unsigned threshold = imx6_pwm_fifo_threshold(s);

    /*
     * The manual specifies the downward crossing, not re-latching while the
     * FIFO remains below the selected watermark after a W1C clear.
     */
    if (old_count > threshold && s->fifo_count <= threshold) {
        s->sr |= PWMSR_FE;
        trace_imx6_pwm_event(DEVICE(s)->canonical_path, "fifo-empty",
                             s->counter_base, s->active_sample,
                             s->fifo_count, s->sr);
        imx6_pwm_update_irq(s);
    }
}

static void imx6_pwm_activate_next(IMX6PWMState *s)
{
    unsigned old_count = s->fifo_count;
    unsigned repeat;

    if (!s->fifo_count) {
        return;
    }
    s->active_sample = s->fifo[s->fifo_head];
    s->active_valid = true;
    s->fifo_head = (s->fifo_head + 1) % ARRAY_SIZE(s->fifo);
    s->fifo_count--;
    repeat = (s->cr & PWMCR_REPEAT_MASK) >> PWMCR_REPEAT_SHIFT;
    s->repeat_left = (1U << repeat) - 1;
    trace_imx6_pwm_fifo(DEVICE(s)->canonical_path, "activate",
                        s->active_sample, s->fifo_count);
    imx6_pwm_fifo_count_changed(s, old_count);
}

static void imx6_pwm_check_compare(IMX6PWMState *s)
{
    uint32_t period = imx6_pwm_counter_period(s->pr);
    uint16_t sample = s->active_valid ? s->active_sample : 0;

    if (!(s->cr & 1) || sample >= period || s->counter_base != sample) {
        return;
    }

    /* The reset sample is zero even when no FIFO word has been loaded. */
    imx6_pwm_output_event(s, true, "compare");
    if (s->active_valid && !(s->sr & PWMSR_CMP)) {
        s->sr |= PWMSR_CMP;
        trace_imx6_pwm_event(DEVICE(s)->canonical_path, "compare",
                             s->counter_base, sample,
                             s->fifo_count, s->sr);
        imx6_pwm_update_irq(s);
    }
}

static void imx6_pwm_rollover(IMX6PWMState *s)
{
    bool first_rollover = !(s->sr & PWMSR_ROV);

    s->counter_base = 0;
    if (first_rollover) {
        s->sr |= PWMSR_ROV;
        trace_imx6_pwm_event(DEVICE(s)->canonical_path, "rollover",
                             s->counter_base, s->active_sample,
                             s->fifo_count, s->sr);
    }

    if (s->active_valid) {
        if (s->repeat_left) {
            s->repeat_left--;
        } else {
            imx6_pwm_activate_next(s);
        }
    } else {
        imx6_pwm_activate_next(s);
    }
    if (!s->active_valid || !s->active_sample) {
        /* At sample zero, the compare action wins at the same counter edge. */
        imx6_pwm_output_event(s, true, "compare");
    } else {
        imx6_pwm_output_event(s, false, "rollover");
    }
    imx6_pwm_check_compare(s);
    if (first_rollover) {
        imx6_pwm_update_irq(s);
    }
}

static bool imx6_pwm_clock_running(IMX6PWMState *s)
{
    return (s->cr & 1) &&
           (s->cr & PWMCR_CLKSRC_MASK) == PWMCR_CLKSRC_IPG_HIGH &&
           clock_get(s->ipg_clk_highfreq) != 0;
}

static uint64_t imx6_pwm_clock_ticks(IMX6PWMState *s, uint64_t elapsed_ns)
{
    uint64_t lo = elapsed_ns << 32;
    uint64_t hi = elapsed_ns >> 32;
    uint64_t old_lo = lo;
    uint64_t period = clock_get(s->ipg_clk_highfreq);

    if (!period) {
        s->clock_phase = 0;
        return 0;
    }
    lo += s->clock_phase;
    if (lo < old_lo) {
        hi++;
    }
    s->clock_phase = divu128(&lo, &hi, period);
    return lo;
}

static void imx6_pwm_advance_events(IMX6PWMState *s, int64_t now)
{
    uint64_t input_ticks = 0;
    uint64_t counter_ticks = 0;
    uint32_t divider = ((s->cr & PWMCR_PRESCALER_MASK) >>
                        PWMCR_PRESCALER_SHIFT) + 1;
    uint32_t period = imx6_pwm_counter_period(s->pr);
    bool output_connected = imx6_pwm_output_connected(s);

    if (now > s->counter_last_ns &&
        (s->cr & PWMCR_CLKSRC_MASK) == PWMCR_CLKSRC_IPG_HIGH) {
        input_ticks = imx6_pwm_clock_ticks(s,
                                           now - s->counter_last_ns);
        if (s->cr & 1) {
            input_ticks += s->counter_phase;
            counter_ticks = input_ticks / divider;
            s->counter_phase = input_ticks % divider;
        }
    }
    s->counter_last_ns = now;

    while (counter_ticks) {
        bool need_rollover = output_connected || !(s->sr & PWMSR_ROV) ||
            (s->active_valid && (s->repeat_left || s->fifo_count)) ||
            (!s->active_valid && s->fifo_count);
        uint64_t to_rollover = need_rollover ?
            period - s->counter_base : UINT64_MAX;
        uint64_t to_compare = UINT64_MAX;
        uint64_t next;

        if (s->active_valid && (output_connected ||
                                !(s->sr & PWMSR_CMP)) &&
            s->active_sample < period) {
            if (s->active_sample > s->counter_base) {
                to_compare = s->active_sample - s->counter_base;
            } else {
                to_compare = period - s->counter_base + s->active_sample;
            }
        } else if (output_connected && !s->active_valid) {
            /* The reset sample is zero, so its compare coincides with wrap. */
            to_compare = period - s->counter_base;
        }
        next = MIN(to_rollover, to_compare);

        if (next == UINT64_MAX) {
            s->counter_base = (s->counter_base + counter_ticks) % period;
            counter_ticks = 0;
            break;
        }

        if (counter_ticks < next) {
            s->counter_base += counter_ticks;
            counter_ticks = 0;
            break;
        }

        s->counter_base += next;
        counter_ticks -= next;
        if (next == to_rollover) {
            imx6_pwm_rollover(s);
        } else {
            imx6_pwm_check_compare(s);
        }

        /*
         * Once the latched status is set and there are no samples/repeats
         * left, later periods have no guest-visible event to process.
         */
        if (!output_connected &&
            (s->sr & PWMSR_ROV) && (s->sr & PWMSR_CMP) &&
            (!s->active_valid || (!s->repeat_left && !s->fifo_count))) {
            s->counter_base = (s->counter_base + counter_ticks) % period;
            counter_ticks = 0;
        }
    }
    imx6_pwm_schedule_event(s);
}

static void imx6_pwm_schedule_event(IMX6PWMState *s)
{
    uint32_t period;
    uint32_t divider;
    uint64_t to_counter_tick = UINT64_MAX;
    uint64_t to_rollover;
    uint64_t to_compare;
    uint64_t input_ticks;
    uint64_t delay_ns;
    int64_t now;
    bool output_connected = imx6_pwm_output_connected(s);

    if (!s->event_timer || !imx6_pwm_clock_running(s)) {
        if (s->event_timer) {
            timer_del(s->event_timer);
        }
        return;
    }

    period = imx6_pwm_counter_period(s->pr);
    divider = ((s->cr & PWMCR_PRESCALER_MASK) >>
               PWMCR_PRESCALER_SHIFT) + 1;
    to_rollover = period - s->counter_base;
    if (output_connected || !(s->sr & PWMSR_ROV) ||
        (s->active_valid && (s->repeat_left || s->fifo_count)) ||
        (!s->active_valid && s->fifo_count)) {
        to_counter_tick = to_rollover;
    }
    if (s->active_valid && (output_connected || !(s->sr & PWMSR_CMP)) &&
        s->active_sample < period) {
        if (s->active_sample > s->counter_base) {
            to_compare = s->active_sample - s->counter_base;
        } else {
            to_compare = period - s->counter_base + s->active_sample;
        }
        to_counter_tick = MIN(to_counter_tick, to_compare);
    } else if (output_connected && !s->active_valid) {
        /* The reset sample is zero, so its compare coincides with wrap. */
        to_counter_tick = MIN(to_counter_tick, to_rollover);
    }

    if (to_counter_tick == UINT64_MAX) {
        timer_del(s->event_timer);
        return;
    }

    input_ticks = to_counter_tick * divider;
    if (input_ticks > s->counter_phase) {
        input_ticks -= s->counter_phase;
    } else {
        input_ticks = 1;
    }
    delay_ns = clock_ticks_to_ns(s->ipg_clk_highfreq, input_ticks);
    now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (now >= INT64_MAX - 1 || delay_ns >= INT64_MAX - now - 1) {
        timer_mod_ns(s->event_timer, INT64_MAX);
    } else {
        /*
         * clock_ticks_to_ns() rounds down, so leave a nanosecond for the
         * final input tick to become visible to clock_ns_to_ticks().
         */
        timer_mod_ns(s->event_timer, now + MAX(delay_ns, 1) + 1);
    }
}

static void imx6_pwm_event_timer(void *opaque)
{
    IMX6PWMState *s = opaque;

    imx6_pwm_advance_events(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static uint64_t imx6_pwm_counter_read(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);
    uint32_t source = (s->cr & PWMCR_CLKSRC_MASK) >> PWMCR_CLKSRC_SHIFT;
    uint32_t count;

    if ((s->cr & 1) && source != 2 && !s->clock_source_unimp_reported) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: PWM clock source %u has no connected input\n",
                      TYPE_IMX6_PWM, source);
        s->clock_source_unimp_reported = true;
    } else if (source == 2) {
        s->clock_source_unimp_reported = false;
    }

    count = s->counter_base;
    return count;
}

static uint64_t imx6_pwm_cr_pre_write(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);

    s->counter_old_cr = s->cr;
    imx6_pwm_advance_events(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    return value;
}

static uint64_t imx6_pwm_pr_pre_write(RegisterInfo *reg, uint64_t value)
{
    imx6_pwm_advance_events(IMX6_PWM(reg->opaque),
                            qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    return value;
}

static uint64_t imx6_pwm_status_read(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);

    return (value & ~PWMSR_FIFOAV) | s->fifo_count;
}

static void imx6_pwm_update_irq(IMX6PWMState *s)
{
    bool level = ((s->sr & PWMSR_FE) && (s->ir & PWMIR_FIE)) ||
                 ((s->sr & PWMSR_ROV) && (s->ir & PWMIR_RIE)) ||
                 ((s->sr & PWMSR_CMP) && (s->ir & PWMIR_CIE));

    trace_imx6_pwm_irq(DEVICE(s)->canonical_path,
                       level, s->sr, s->ir);
    qemu_set_irq(s->irq, level);
}

static void imx6_pwm_reset_state(IMX6PWMState *s, uint32_t preserve_cr)
{
    unsigned i;

    if (s->event_timer) {
        timer_del(s->event_timer);
    }
    for (i = 0; i < ARRAY_SIZE(s->regs); i++) {
        register_reset(&s->regs[i]);
    }
    s->cr = preserve_cr;
    memset(s->fifo, 0, sizeof(s->fifo));
    s->fifo_head = 0;
    s->fifo_count = 0;
    s->active_sample = 0;
    s->active_valid = false;
    s->repeat_left = 0;
    s->counter_base = 0;
    s->counter_phase = 0;
    s->clock_phase = 0;
    s->counter_old_cr = 0;
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    s->clock_source_unimp_reported = false;
    imx6_pwm_set_output(s, false, "reset");
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    imx6_pwm_update_irq(s);
    trace_imx6_pwm_reset(DEVICE(s)->canonical_path);
}

static void imx6_pwm_cr_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);
    uint32_t old_cr = s->counter_old_cr;

    if (value & PWMCR_SWR) {
        uint32_t preserve = value & (PWMCR_DBGEN | PWMCR_STOPEN |
                                     PWMCR_DOZEN | PWMCR_WAITEN);

        imx6_pwm_reset_state(s, preserve);
    } else if (!(old_cr & 1) && (value & 1)) {
        s->counter_base = 0;
        s->counter_phase = 0;
        s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        if (imx6_pwm_output_connected(s)) {
            imx6_pwm_set_output(s, true, "enable");
        }
        imx6_pwm_activate_next(s);
        imx6_pwm_check_compare(s);
    } else if ((old_cr & 1) && !(value & 1)) {
        s->counter_base = 0;
        s->counter_phase = 0;
        s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    } else if ((old_cr ^ value) & (PWMCR_PRESCALER_MASK |
                                   PWMCR_CLKSRC_MASK)) {
        s->counter_phase = 0;
        if ((old_cr ^ value) & PWMCR_CLKSRC_MASK) {
            s->clock_phase = 0;
        }
        s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    }
    imx6_pwm_schedule_event(s);
}

static void imx6_pwm_clock_update(void *opaque, ClockEvent event)
{
    IMX6PWMState *s = IMX6_PWM(opaque);

    if (event & ClockPreUpdate) {
        imx6_pwm_advance_events(s,
                                qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
        s->clock_phase = 0;
    }
    if (event & ClockUpdate) {
        imx6_pwm_schedule_event(s);
    }
}

static void imx6_pwm_pr_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);

    s->counter_base = 0;
    s->counter_phase = 0;
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    imx6_pwm_check_compare(s);
    imx6_pwm_schedule_event(s);
}

static const RegisterAccessInfo imx6_pwm_regs[] = {
    { .name = "PWMCR", .addr = PWMCR, .rsvd = ~0x0fffffffU,
      .pre_write = imx6_pwm_cr_pre_write,
      .post_write = imx6_pwm_cr_post_write },
    { .name = "PWMSR", .addr = PWMSR, .ro = PWMSR_FIFOAV,
      .w1c = 0x78, .reset = PWMSR_FE, .rsvd = ~0x7fU,
      .post_read = imx6_pwm_status_read },
    { .name = "PWMIR", .addr = PWMIR, .rsvd = ~0x7U },
    { .name = "PWMPR", .addr = PWMPR, .reset = 0xfffe,
      .pre_write = imx6_pwm_pr_pre_write,
      .post_write = imx6_pwm_pr_post_write,
      .rsvd = ~0xffffU },
    { .name = "PWMCNR", .addr = PWMCNR, .ro = UINT32_MAX,
      .rsvd = ~0xffffU, .post_read = imx6_pwm_counter_read },
};

static RegisterInfo *imx6_pwm_reg(IMX6PWMState *s, hwaddr offset)
{
    switch (offset) {
    case PWMCR:
        return &s->regs[0];
    case PWMSR:
        return &s->regs[1];
    case PWMIR:
        return &s->regs[2];
    case PWMPR:
        return &s->regs[3];
    case PWMCNR:
        return &s->regs[4];
    default:
        return NULL;
    }
}

static bool imx6_pwm_first_unimp(IMX6PWMState *s, hwaddr offset,
                                 bool is_write)
{
    uint64_t *accesses = is_write ? s->unimp_writes : s->unimp_reads;
    unsigned reg = offset / sizeof(uint32_t);
    uint64_t mask = 1ULL << (reg % 64);

    if (accesses[reg / 64] & mask) {
        return false;
    }
    accesses[reg / 64] |= mask;
    return true;
}

static uint64_t imx6_pwm_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6PWMState *s = IMX6_PWM(opaque);
    RegisterInfo *reg = imx6_pwm_reg(s, offset);
    uint64_t value = 0;

    imx6_pwm_advance_events(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    if (reg) {
        value = register_read(reg, UINT32_MAX, TYPE_IMX6_PWM, false);
    } else if (offset == PWMSAR) {
        if (s->cr & 1) {
            uint16_t sample = s->active_valid ? s->active_sample : 0;

            if (s->cr & PWMCR_BCTR) {
                sample = bswap16(sample);
            }
            if (s->cr & PWMCR_HCTR) {
                value = (uint32_t)sample << 16;
            } else {
                value = sample;
            }
        } else {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: PWMSAR read while disabled\n", TYPE_IMX6_PWM);
        }
    } else if (imx6_pwm_first_unimp(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size %u\n", TYPE_IMX6_PWM, offset, size);
        trace_imx6_pwm_unimplemented(DEVICE(s)->canonical_path,
                                     offset, false);
    }

    trace_imx6_pwm_read(DEVICE(s)->canonical_path, offset,
                        value);
    return value;
}

static void imx6_pwm_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6PWMState *s = IMX6_PWM(opaque);
    RegisterInfo *reg = imx6_pwm_reg(s, offset);

    imx6_pwm_advance_events(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    if (reg) {
        if (offset == PWMCNR) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: write to read-only PWMCNR\n", TYPE_IMX6_PWM);
            trace_imx6_pwm_invalid_access(DEVICE(s)->canonical_path,
                                          offset, value);
        }
        register_write(reg, value, UINT32_MAX, TYPE_IMX6_PWM, false);
        if (offset == PWMIR || offset == PWMSR) {
            imx6_pwm_update_irq(s);
        }
        imx6_pwm_schedule_event(s);
    } else if (offset == PWMSAR) {
        if (s->fifo_count == ARRAY_SIZE(s->fifo)) {
            s->sr |= PWMSR_FWE;
            trace_imx6_pwm_fifo(DEVICE(s)->canonical_path,
                                "full", value & 0xffff, s->fifo_count);
        } else {
            uint16_t sample = (value >> ((s->cr & PWMCR_HCTR) ? 16 : 0)) &
                              0xffff;
            sample = (s->cr & PWMCR_BCTR) ? bswap16(sample) : sample;
            unsigned old_count = s->fifo_count;
            unsigned tail = (s->fifo_head + s->fifo_count) %
                            ARRAY_SIZE(s->fifo);

            s->fifo[tail] = sample;
            s->fifo_count++;
            trace_imx6_pwm_fifo(DEVICE(s)->canonical_path,
                                "push", sample, s->fifo_count);
            imx6_pwm_fifo_count_changed(s, old_count);
        }
        imx6_pwm_update_irq(s);
        imx6_pwm_schedule_event(s);
    } else if (imx6_pwm_first_unimp(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size %u value 0x%" PRIx64 "\n", TYPE_IMX6_PWM,
                      offset, size, value);
        trace_imx6_pwm_unimplemented(DEVICE(s)->canonical_path,
                                     offset, true);
    }

    trace_imx6_pwm_write(DEVICE(s)->canonical_path, offset,
                         value);
}

static const MemoryRegionOps imx6_pwm_ops = {
    .read = imx6_pwm_read,
    .write = imx6_pwm_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void imx6_pwm_reset(DeviceState *dev)
{
    imx6_pwm_reset_state(IMX6_PWM(dev), 0);
}

static void imx6_pwm_init(Object *obj)
{
    IMX6PWMState *s = IMX6_PWM(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    unsigned i;
    static const size_t offsets[] = {
        offsetof(IMX6PWMState, cr),
        offsetof(IMX6PWMState, sr),
        offsetof(IMX6PWMState, ir),
        offsetof(IMX6PWMState, pr),
        offsetof(IMX6PWMState, counter_base),
    };

    for (i = 0; i < ARRAY_SIZE(imx6_pwm_regs); i++) {
        s->regs[i].data = (char *)s + offsets[i];
        s->regs[i].data_size = sizeof(uint32_t);
        s->regs[i].access = &imx6_pwm_regs[i];
        s->regs[i].opaque = s;
    }

    memory_region_init_io(&s->iomem, obj, &imx6_pwm_ops, s, TYPE_IMX6_PWM,
                          IMX6_PWM_MMIO_SIZE);
    sysbus_init_mmio(sbd, &s->iomem);
    sysbus_init_irq(sbd, &s->irq);
    qdev_init_gpio_out_named(DEVICE(obj), &s->pwm_out, "pwm-out", 1);
    s->event_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                  imx6_pwm_event_timer, s);
    s->ipg_clk_highfreq = qdev_init_clock_in(DEVICE(obj),
                                             "ipg_clk_highfreq",
                                             imx6_pwm_clock_update, s,
                                             ClockPreUpdate | ClockUpdate);
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

static void imx6_pwm_unrealize(DeviceState *dev)
{
    IMX6PWMState *s = IMX6_PWM(dev);

    if (s->event_timer) {
        timer_free(s->event_timer);
        s->event_timer = NULL;
    }
}

static int imx6_pwm_pre_save(void *opaque)
{
    IMX6PWMState *s = opaque;

    imx6_pwm_advance_events(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    return 0;
}

static int imx6_pwm_post_load(void *opaque, int version_id)
{
    IMX6PWMState *s = opaque;

    if (s->fifo_head >= ARRAY_SIZE(s->fifo) ||
        s->fifo_count > ARRAY_SIZE(s->fifo) || s->repeat_left > 7) {
        return -EINVAL;
    }
    if (version_id < 3) {
        s->counter_base = 0;
        s->counter_phase = 0;
    }
    if (version_id < 4) {
        s->active_sample = 0;
        s->active_valid = false;
        s->repeat_left = 0;
        if ((s->cr & 1) && s->fifo_count) {
            imx6_pwm_activate_next(s);
        }
    }
    if (version_id < 5) {
        s->output_level = false;
    }
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    timer_del(s->event_timer);
    qemu_set_irq(s->pwm_out, s->output_level);
    imx6_pwm_update_irq(s);
    imx6_pwm_schedule_event(s);
    return 0;
}

static const VMStateDescription vmstate_imx6_pwm = {
    .name = TYPE_IMX6_PWM,
    .version_id = 5,
    .minimum_version_id = 1,
    .pre_save = imx6_pwm_pre_save,
    .post_load = imx6_pwm_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(cr, IMX6PWMState),
        VMSTATE_UINT32(sr, IMX6PWMState),
        VMSTATE_UINT32(ir, IMX6PWMState),
        VMSTATE_UINT32(pr, IMX6PWMState),
        VMSTATE_UINT16_ARRAY(fifo, IMX6PWMState, 4),
        VMSTATE_UINT8(fifo_head, IMX6PWMState),
        VMSTATE_UINT8(fifo_count, IMX6PWMState),
        VMSTATE_CLOCK_V(ipg_clk_highfreq, IMX6PWMState, 2),
        VMSTATE_UINT32_V(counter_base, IMX6PWMState, 3),
        VMSTATE_UINT32_V(counter_phase, IMX6PWMState, 3),
        VMSTATE_UINT16_V(active_sample, IMX6PWMState, 4),
        VMSTATE_UINT8_V(repeat_left, IMX6PWMState, 4),
        VMSTATE_BOOL_V(active_valid, IMX6PWMState, 4),
        VMSTATE_UINT64_V(clock_phase, IMX6PWMState, 4),
        VMSTATE_TIMER_PTR_V(event_timer, IMX6PWMState, 4),
        VMSTATE_BOOL_V(output_level, IMX6PWMState, 5),
        VMSTATE_END_OF_LIST()
    }
};

static void imx6_pwm_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_pwm_reset);
    dc->vmsd = &vmstate_imx6_pwm;
    dc->unrealize = imx6_pwm_unrealize;
    dc->desc = "i.MX6 PWMv2 register, FIFO, counter and output subset";
}

static const TypeInfo imx6_pwm_info = {
    .name = TYPE_IMX6_PWM,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6PWMState),
    .instance_init = imx6_pwm_init,
    .class_init = imx6_pwm_class_init,
};

static void imx6_pwm_register_types(void)
{
    type_register_static(&imx6_pwm_info);
}

type_init(imx6_pwm_register_types)
