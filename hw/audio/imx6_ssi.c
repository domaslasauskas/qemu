/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/audio/imx6_ssi.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_SSI_MMIO_SIZE       0x4000
#define IMX6_SSI_REG_COUNT       4
#define IMX6_SSI_UNIMP_WORDS     (IMX6_SSI_MMIO_SIZE / 4 / 64)
#define IMX6_SSI_TX_FIFO_DEPTH   15
#define IMX6_SSI_RX_FIFO_DEPTH   15

#define IMX6_SSI_STX0            0x00
#define IMX6_SSI_STX1            0x04
#define IMX6_SSI_SRX0            0x08
#define IMX6_SSI_SCR             0x10
#define IMX6_SSI_SISR            0x14
#define IMX6_SSI_SIER            0x18
#define IMX6_SSI_STCR            0x1c
#define IMX6_SSI_SRCR            0x20
#define IMX6_SSI_SFCSR           0x2c

#define IMX6_SSI_SCR_MASK        0x00001dff
#define IMX6_SSI_STCR_MASK       0x000003ff
#define IMX6_SSI_SRCR_MASK       0x000007ff
#define IMX6_SSI_SFCSR_RO_MASK   0xff00ff00
#define IMX6_SSI_SFCSR_TFCNT0_SHIFT 8
#define IMX6_SSI_SFCSR_RFCNT0_SHIFT 12
#define IMX6_SSI_SFCSR_TFCNT1_SHIFT 24
#define IMX6_SSI_SFCSR_RFCNT1_SHIFT 28
#define IMX6_SSI_SFCSR_RFWM1_SHIFT 20
#define IMX6_SSI_STCR_TFEN0       (1U << 7)
#define IMX6_SSI_STCR_TFEN1       (1U << 8)
#define IMX6_SSI_SRCR_RFEN0       (1U << 7)
#define IMX6_SSI_SRCR_RFEN1       (1U << 8)
#define IMX6_SSI_SCR_SSIEN        (1U << 0)
#define IMX6_SSI_SCR_TE           (1U << 1)
#define IMX6_SSI_SCR_RE           (1U << 2)
#define IMX6_SSI_SCR_TCH_EN       (1U << 8)
#define IMX6_SSI_SISR_TFE0        (1U << 0)
#define IMX6_SSI_SISR_TFE1        (1U << 1)
#define IMX6_SSI_SISR_RFF0        (1U << 2)
#define IMX6_SSI_SISR_RFF1        (1U << 3)
#define IMX6_SSI_SISR_RLS         (1U << 4)
#define IMX6_SSI_SISR_TLS         (1U << 5)
#define IMX6_SSI_SISR_ROE0        (1U << 10)
#define IMX6_SSI_SISR_ROE1        (1U << 11)
#define IMX6_SSI_SISR_TDE0        (1U << 12)
#define IMX6_SSI_SISR_TDE1        (1U << 13)
#define IMX6_SSI_SISR_RDR0        (1U << 14)
#define IMX6_SSI_SISR_RDR1        (1U << 15)
#define IMX6_SSI_SIER_TFE0IE      (1U << 0)
#define IMX6_SSI_SIER_TFE1IE      (1U << 1)
#define IMX6_SSI_SIER_RFF0IE      (1U << 2)
#define IMX6_SSI_SIER_RFF1IE      (1U << 3)
#define IMX6_SSI_SIER_RLSIE       (1U << 4)
#define IMX6_SSI_SIER_TLSIE       (1U << 5)
#define IMX6_SSI_SIER_ROE0IE      (1U << 10)
#define IMX6_SSI_SIER_ROE1IE      (1U << 11)
#define IMX6_SSI_SIER_TDE0IE      (1U << 12)
#define IMX6_SSI_SIER_TDE1IE      (1U << 13)
#define IMX6_SSI_SIER_RDR0IE      (1U << 14)
#define IMX6_SSI_SIER_RDR1IE      (1U << 15)
#define IMX6_SSI_SIER_TIE         (1U << 19)
#define IMX6_SSI_SIER_TDMAE       (1U << 20)
#define IMX6_SSI_SIER_RIE         (1U << 21)
#define IMX6_SSI_SIER_RDMAE       (1U << 22)
#define IMX6_SSI_SIER_MASK        0x01ffffff
#define IMX6_SSI_SFCSR_TFWM0_MASK 0xf
#define IMX6_SSI_SFCSR_RFWM0_SHIFT 4
#define IMX6_SSI_SFCSR_RFWM0_MASK 0xf

static uint64_t imx6_ssi_register_read_post(RegisterInfo *reg,
                                             uint64_t value);
static void imx6_ssi_register_write_post(RegisterInfo *reg, uint64_t value);

struct IMX6SSIState {
    SysBusDevice parent_obj;

    MemoryRegion mmio;
    uint32_t regs[IMX6_SSI_REG_COUNT];
    uint32_t sier;
    uint32_t tx0_fifo[IMX6_SSI_TX_FIFO_DEPTH];
    uint8_t tx0_count;
    uint8_t tx1_count;
    bool tx0_tde;
    uint32_t tx0_shift_word;
    bool tx0_shift_valid;
    uint32_t rx0_fifo[IMX6_SSI_RX_FIFO_DEPTH];
    uint8_t rx0_head;
    uint8_t rx0_count;
    bool rx0_overrun;
    uint32_t rx1_fifo[IMX6_SSI_RX_FIFO_DEPTH];
    uint8_t rx1_head;
    uint8_t rx1_count;
    bool rx1_overrun;
    bool tls;
    bool rls;
    uint32_t rx0_input_word;
    uint32_t rx1_input_word;
    RegisterInfo reg_info[IMX6_SSI_REG_COUNT];
    RegisterInfo sier_reg_info;
    uint64_t unimp_reads[IMX6_SSI_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_SSI_UNIMP_WORDS];
    qemu_irq irq;
    qemu_irq tx0_dma_req;
    bool tx_dma_req_level;
    qemu_irq rx0_dma_req;
    bool rx0_dma_req_level;
};

static uint32_t imx6_ssi_sisr_read(IMX6SSIState *s)
{
    /* Side-effect-free projection used by IRQ logic and SISR MMIO reads. */
    uint32_t value = IMX6_SSI_SISR_TFE1 | IMX6_SSI_SISR_TDE1;
    uint32_t watermark = s->regs[3] & IMX6_SSI_SFCSR_TFWM0_MASK;
    uint32_t rx_watermark = (s->regs[3] >> IMX6_SSI_SFCSR_RFWM0_SHIFT) &
                            IMX6_SSI_SFCSR_RFWM0_MASK;
    uint32_t rx1_watermark = (s->regs[3] >> IMX6_SSI_SFCSR_RFWM1_SHIFT) &
                             IMX6_SSI_SFCSR_RFWM0_MASK;
    uint32_t empty_slots = IMX6_SSI_TX_FIFO_DEPTH - s->tx0_count;
    uint32_t tx1_watermark = (s->regs[3] >> 16) &
                             IMX6_SSI_SFCSR_TFWM0_MASK;
    uint32_t tx1_empty_slots = IMX6_SSI_TX_FIFO_DEPTH - s->tx1_count;

    /* TDE0 is set by a transfer into TXSR and cleared by an STX0 write. */
    if (s->tx0_tde) {
        value |= IMX6_SSI_SISR_TDE0;
    }
    if ((s->regs[0] & IMX6_SSI_SCR_TCH_EN) && s->tx1_count != 0) {
        value &= ~IMX6_SSI_SISR_TDE1;
    }
    /* TFE0 uses TFWM0 for enabled FIFO0; disabled mode keeps the reset bit. */
    if (!(s->regs[1] & IMX6_SSI_STCR_TFEN0) ||
        empty_slots >= watermark) {
        value |= IMX6_SSI_SISR_TFE0;
    }
    /* TFE1 is meaningful in two-channel mode and with FIFO1 enabled. */
    if ((s->regs[0] & IMX6_SSI_SCR_TCH_EN) &&
        (s->regs[1] & IMX6_SSI_STCR_TFEN1)) {
        if (tx1_empty_slots >= tx1_watermark) {
            value |= IMX6_SSI_SISR_TFE1;
        } else {
            value &= ~IMX6_SSI_SISR_TFE1;
        }
    }
    if (s->rx0_count) {
        value |= IMX6_SSI_SISR_RDR0;
    }
    if ((s->regs[0] & IMX6_SSI_SCR_TCH_EN) && s->rx1_count) {
        value |= IMX6_SSI_SISR_RDR1;
    }
    if ((s->regs[2] & IMX6_SSI_SRCR_RFEN0) && rx_watermark &&
        s->rx0_count >= rx_watermark) {
        value |= IMX6_SSI_SISR_RFF0;
    }
    if ((s->regs[0] & IMX6_SSI_SCR_TCH_EN) &&
        (s->regs[2] & IMX6_SSI_SRCR_RFEN1) && rx1_watermark &&
        s->rx1_count >= rx1_watermark) {
        value |= IMX6_SSI_SISR_RFF1;
    }
    if (s->rx0_overrun) {
        value |= IMX6_SSI_SISR_ROE0;
    }
    if (s->rx1_overrun) {
        value |= IMX6_SSI_SISR_ROE1;
    }
    if (s->tls) {
        value |= IMX6_SSI_SISR_TLS;
    }
    if (s->rls) {
        value |= IMX6_SSI_SISR_RLS;
    }
    return value;
}

static void imx6_ssi_update_irq(IMX6SSIState *s)
{
    uint32_t scr = s->regs[0];
    uint32_t stcr = s->regs[1];
    uint32_t srcr = s->regs[2];
    uint32_t status = imx6_ssi_sisr_read(s);
    bool irq = false;
    bool rx0_irq = false;
    bool rx1_irq = false;
    bool tx1_irq = false;
    bool last_slot_irq;
    bool dma_req;
    bool rx_dma_req;

    if ((scr & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE)) ==
        (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE) &&
        (s->sier & IMX6_SSI_SIER_TIE)) {
        if (stcr & IMX6_SSI_STCR_TFEN0) {
            irq = (status & IMX6_SSI_SISR_TFE0) &&
                  (s->sier & IMX6_SSI_SIER_TFE0IE);
        } else {
            irq = (status & IMX6_SSI_SISR_TDE0) &&
                  (s->sier & IMX6_SSI_SIER_TDE0IE);
        }
    }

    if ((scr & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE |
                IMX6_SSI_SCR_TCH_EN)) ==
        (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE |
         IMX6_SSI_SCR_TCH_EN) && (s->sier & IMX6_SSI_SIER_TIE)) {
        if (stcr & IMX6_SSI_STCR_TFEN1) {
            tx1_irq = (status & IMX6_SSI_SISR_TFE1) &&
                      (s->sier & IMX6_SSI_SIER_TFE1IE);
        } else {
            tx1_irq = (status & IMX6_SSI_SISR_TDE1) &&
                      (s->sier & IMX6_SSI_SIER_TDE1IE);
        }
    }

    if (s->sier & IMX6_SSI_SIER_RIE) {
        rx0_irq = ((status & IMX6_SSI_SISR_ROE0) &&
                   (s->sier & IMX6_SSI_SIER_ROE0IE)) ||
                  ((srcr & IMX6_SSI_SRCR_RFEN0) ?
                   ((status & IMX6_SSI_SISR_RFF0) &&
                    (s->sier & IMX6_SSI_SIER_RFF0IE)) :
                   ((status & IMX6_SSI_SISR_RDR0) &&
                    (s->sier & IMX6_SSI_SIER_RDR0IE)));
        if (scr & IMX6_SSI_SCR_TCH_EN) {
            rx1_irq = ((status & IMX6_SSI_SISR_ROE1) &&
                       (s->sier & IMX6_SSI_SIER_ROE1IE)) ||
                      ((srcr & IMX6_SSI_SRCR_RFEN1) ?
                       ((status & IMX6_SSI_SISR_RFF1) &&
                        (s->sier & IMX6_SSI_SIER_RFF1IE)) :
                       ((status & IMX6_SSI_SISR_RDR1) &&
                        (s->sier & IMX6_SSI_SIER_RDR1IE)));
        }
    }

    last_slot_irq = ((status & IMX6_SSI_SISR_TLS) &&
                     (s->sier & IMX6_SSI_SIER_TIE) &&
                     (s->sier & IMX6_SSI_SIER_TLSIE)) ||
                    ((status & IMX6_SSI_SISR_RLS) &&
                     (s->sier & IMX6_SSI_SIER_RIE) &&
                     (s->sier & IMX6_SSI_SIER_RLSIE));

    qemu_set_irq(s->irq, irq || tx1_irq || rx0_irq || rx1_irq ||
                 last_slot_irq);
    trace_imx6_ssi_irq(irq || tx1_irq || rx0_irq || rx1_irq ||
                       last_slot_irq);
    trace_imx6_ssi_rx_irq(rx0_irq || rx1_irq);

    /* TDMAE is shared: either transmitter FIFO can request service. */
    dma_req = (s->sier & IMX6_SSI_SIER_TDMAE) &&
              (((stcr & IMX6_SSI_STCR_TFEN0) ?
                (status & IMX6_SSI_SISR_TFE0) :
                (status & IMX6_SSI_SISR_TDE0)) ||
               ((scr & IMX6_SSI_SCR_TCH_EN) &&
                ((stcr & IMX6_SSI_STCR_TFEN1) ?
                 (status & IMX6_SSI_SISR_TFE1) :
                 (status & IMX6_SSI_SISR_TDE1))));

    if (s->tx_dma_req_level != dma_req) {
        s->tx_dma_req_level = dma_req;
        qemu_set_irq(s->tx0_dma_req, dma_req);
        trace_imx6_ssi_dma_req(dma_req);
    }

    rx_dma_req = (s->sier & IMX6_SSI_SIER_RDMAE) &&
                 (((srcr & IMX6_SSI_SRCR_RFEN0) ?
                   (status & IMX6_SSI_SISR_RFF0) :
                   (status & IMX6_SSI_SISR_RDR0)) ||
                  ((scr & IMX6_SSI_SCR_TCH_EN) &&
                   ((srcr & IMX6_SSI_SRCR_RFEN1) ?
                    (status & IMX6_SSI_SISR_RFF1) :
                    (status & IMX6_SSI_SISR_RDR1))));
    if (s->rx0_dma_req_level != rx_dma_req) {
        s->rx0_dma_req_level = rx_dma_req;
        qemu_set_irq(s->rx0_dma_req, rx_dma_req);
        trace_imx6_ssi_rx_dma_req(rx_dma_req);
    }
}

void imx6_ssi_rx0_push(IMX6SSIState *s, uint32_t value)
{
    unsigned int limit;
    unsigned int tail;

    if ((s->regs[0] & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_RE)) !=
        (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_RE)) {
        trace_imx6_ssi_rx0_input(value, false, s->rx0_count);
        return;
    }

    limit = (s->regs[2] & IMX6_SSI_SRCR_RFEN0) ?
            IMX6_SSI_RX_FIFO_DEPTH : 1;
    if (s->rx0_count >= limit) {
        s->rx0_overrun = true;
        trace_imx6_ssi_rx0_input(value, true, s->rx0_count);
    } else {
        tail = (s->rx0_head + s->rx0_count) % IMX6_SSI_RX_FIFO_DEPTH;
        s->rx0_fifo[tail] = value;
        s->rx0_count++;
        trace_imx6_ssi_rx0_input(value, false, s->rx0_count);
    }
    imx6_ssi_update_irq(s);
}

static void imx6_ssi_rx1_push(IMX6SSIState *s, uint32_t value)
{
    unsigned int limit;
    unsigned int tail;

    if ((s->regs[0] & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_RE |
                       IMX6_SSI_SCR_TCH_EN)) !=
        (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_RE | IMX6_SSI_SCR_TCH_EN)) {
        trace_imx6_ssi_rx1_input(value, false, s->rx1_count, false);
        return;
    }

    limit = (s->regs[2] & IMX6_SSI_SRCR_RFEN1) ?
            IMX6_SSI_RX_FIFO_DEPTH : 1;
    if (s->rx1_count >= limit) {
        s->rx1_overrun = true;
        trace_imx6_ssi_rx1_input(value, true, s->rx1_count, true);
    } else {
        tail = (s->rx1_head + s->rx1_count) % IMX6_SSI_RX_FIFO_DEPTH;
        s->rx1_fifo[tail] = value;
        s->rx1_count++;
        trace_imx6_ssi_rx1_input(value, false, s->rx1_count, true);
    }
    imx6_ssi_update_irq(s);
}

static void imx6_ssi_get_rx0_input_word(Object *obj, Visitor *v,
                                        const char *name, void *opaque,
                                        Error **errp)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    uint32_t value = s->rx0_input_word;

    visit_type_uint32(v, name, &value, errp);
}

static void imx6_ssi_set_rx0_input_word(Object *obj, Visitor *v,
                                        const char *name, void *opaque,
                                        Error **errp)
{
    uint32_t value;

    if (!visit_type_uint32(v, name, &value, errp)) {
        return;
    }
    IMX6_SSI(obj)->rx0_input_word = value;
    imx6_ssi_rx0_push(IMX6_SSI(obj), value);
}

static void imx6_ssi_get_rx1_input_word(Object *obj, Visitor *v,
                                        const char *name, void *opaque,
                                        Error **errp)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    uint32_t value = s->rx1_input_word;

    visit_type_uint32(v, name, &value, errp);
}

static void imx6_ssi_set_rx1_input_word(Object *obj, Visitor *v,
                                        const char *name, void *opaque,
                                        Error **errp)
{
    uint32_t value;

    if (!visit_type_uint32(v, name, &value, errp)) {
        return;
    }
    IMX6_SSI(obj)->rx1_input_word = value;
    imx6_ssi_rx1_push(IMX6_SSI(obj), value);
}

static void imx6_ssi_get_tx0_shifted_word(Object *obj, Visitor *v,
                                          const char *name, void *opaque,
                                          Error **errp)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    uint32_t value = s->tx0_shift_word;

    visit_type_uint32(v, name, &value, errp);
}

static void imx6_ssi_get_tx0_shifted_valid(Object *obj, Visitor *v,
                                          const char *name, void *opaque,
                                          Error **errp)
{
    bool value = IMX6_SSI(obj)->tx0_shift_valid;

    visit_type_bool(v, name, &value, errp);
}

static void imx6_ssi_set_tx0_shift(Object *obj, Visitor *v,
                                   const char *name, void *opaque,
                                   Error **errp)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    bool value;

    if (!visit_type_bool(v, name, &value, errp) || !value) {
        return;
    }

    if ((s->regs[0] & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE)) ==
        (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE) && s->tx0_count) {
        s->tx0_shift_word = s->tx0_fifo[0];
        s->tx0_shift_valid = true;
        s->tx0_count--;
        s->tx0_tde = true;
        memmove(&s->tx0_fifo[0], &s->tx0_fifo[1],
                s->tx0_count * sizeof(s->tx0_fifo[0]));
        s->tx0_fifo[s->tx0_count] = 0;
        trace_imx6_ssi_tx0_fifo(s->tx0_count, false);
        imx6_ssi_update_irq(s);
    }
    trace_imx6_ssi_tx0_shift(s->tx0_shift_word, s->tx0_count,
                             s->tx0_shift_valid);
}

static void imx6_ssi_get_tx_last_slot(Object *obj, Visitor *v,
                                      const char *name, void *opaque,
                                      Error **errp)
{
    bool value = IMX6_SSI(obj)->tls;

    visit_type_bool(v, name, &value, errp);
}

static void imx6_ssi_set_tx_last_slot(Object *obj, Visitor *v,
                                      const char *name, void *opaque,
                                      Error **errp)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    bool value;
    bool accepted;

    if (!visit_type_bool(v, name, &value, errp) || !value) {
        return;
    }

    /* A true property write injects an event; false does not clear status. */
    accepted = (s->regs[0] & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE)) ==
               (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE);
    if (accepted) {
        s->tls = true;
        imx6_ssi_update_irq(s);
    }
    trace_imx6_ssi_last_slot_input(true, accepted, s->tls);
}

static void imx6_ssi_get_rx_last_slot(Object *obj, Visitor *v,
                                      const char *name, void *opaque,
                                      Error **errp)
{
    bool value = IMX6_SSI(obj)->rls;

    visit_type_bool(v, name, &value, errp);
}

static void imx6_ssi_set_rx_last_slot(Object *obj, Visitor *v,
                                      const char *name, void *opaque,
                                      Error **errp)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    bool value;
    bool accepted;

    if (!visit_type_bool(v, name, &value, errp) || !value) {
        return;
    }

    accepted = (s->regs[0] & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_RE)) ==
               (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_RE);
    if (accepted) {
        s->rls = true;
        imx6_ssi_update_irq(s);
    }
    trace_imx6_ssi_last_slot_input(false, accepted, s->rls);
}

static const RegisterAccessInfo imx6_ssi_reg_access[IMX6_SSI_REG_COUNT] = {
    {
        .name = "SCR",
        .addr = IMX6_SSI_SCR,
        .rsvd = ~((uint64_t)IMX6_SSI_SCR_MASK),
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
    {
        .name = "STCR",
        .addr = IMX6_SSI_STCR,
        .reset = 0x00000200,
        .rsvd = ~((uint64_t)IMX6_SSI_STCR_MASK),
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
    {
        .name = "SRCR",
        .addr = IMX6_SSI_SRCR,
        .reset = 0x00000200,
        .rsvd = ~((uint64_t)IMX6_SSI_SRCR_MASK),
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
    {
        .name = "SFCSR",
        .addr = IMX6_SSI_SFCSR,
        .reset = 0x00810081,
        .ro = IMX6_SSI_SFCSR_RO_MASK,
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ssi_sier_reg_access = {
    .name = "SIER",
    .addr = IMX6_SSI_SIER,
    .reset = 0x00003003,
    .rsvd = ~((uint64_t)IMX6_SSI_SIER_MASK),
    .post_read = imx6_ssi_register_read_post,
    .post_write = imx6_ssi_register_write_post,
};

static int imx6_ssi_reg_index(hwaddr offset)
{
    unsigned int i;

    for (i = 0; i < IMX6_SSI_REG_COUNT; i++) {
        if (imx6_ssi_reg_access[i].addr == offset) {
            return i;
        }
    }
    return -1;
}

static bool imx6_ssi_first_unimp_access(IMX6SSIState *s, hwaddr offset,
                                        bool is_write)
{
    uint64_t *accesses = is_write ? s->unimp_writes : s->unimp_reads;
    unsigned int reg = offset / sizeof(uint32_t);
    uint64_t mask = 1ULL << (reg % 64);

    if (accesses[reg / 64] & mask) {
        return false;
    }
    accesses[reg / 64] |= mask;
    return true;
}

static uint64_t imx6_ssi_register_read_post(RegisterInfo *reg,
                                             uint64_t value)
{
    IMX6SSIState *s = reg->opaque;

    if (reg->access->addr == IMX6_SSI_SFCSR) {
        value |= (uint32_t)s->tx0_count << IMX6_SSI_SFCSR_TFCNT0_SHIFT;
        value |= (uint32_t)s->rx0_count << IMX6_SSI_SFCSR_RFCNT0_SHIFT;
        value |= (uint32_t)s->tx1_count << IMX6_SSI_SFCSR_TFCNT1_SHIFT;
        value |= (uint32_t)s->rx1_count << IMX6_SSI_SFCSR_RFCNT1_SHIFT;
    }
    trace_imx6_ssi_register_read(reg->access->addr, value);
    return value;
}

static void imx6_ssi_register_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6SSIState *s = reg->opaque;

    if (reg->access->addr == IMX6_SSI_SCR &&
        !(value & IMX6_SSI_SCR_SSIEN)) {
        s->tx0_count = 0;
        memset(s->tx0_fifo, 0, sizeof(s->tx0_fifo));
        s->tx0_shift_word = 0;
        s->tx0_shift_valid = false;
        s->tx0_tde = true;
        s->tx1_count = 0;
        s->rx0_head = 0;
        s->rx0_count = 0;
        s->rx0_overrun = false;
        s->rx1_head = 0;
        s->rx1_count = 0;
        s->rx1_overrun = false;
        s->tls = false;
        s->rls = false;
    }
    trace_imx6_ssi_register_write(reg->access->addr, value);
    imx6_ssi_update_irq(s);
}

static bool imx6_ssi_valid_access(hwaddr offset, unsigned size, bool is_write)
{
    if (((offset == IMX6_SSI_STX0 || offset == IMX6_SSI_STX1) && is_write) ||
        ((offset == IMX6_SSI_SRX0 || offset == IMX6_SSI_SRX0 + 4) &&
         !is_write)) {
        if ((size == 1 || size == 2 || size == 4) &&
            !(offset & (size - 1))) {
            return true;
        }
    }

    if (size == 4 && !(offset & 3)) {
        return true;
    }

    qemu_log_mask(LOG_GUEST_ERROR,
                  "%s: invalid %s at offset 0x%" HWADDR_PRIx
                  " size %u (requires aligned 32-bit access)\n",
                  TYPE_IMX6_SSI, is_write ? "write" : "read", offset, size);
    trace_imx6_ssi_invalid_access(offset, size, is_write);
    return false;
}

static uint64_t imx6_ssi_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6SSIState *s = opaque;
    int index;

    if (!imx6_ssi_valid_access(offset, size, false)) {
        return 0;
    }

    if (offset == IMX6_SSI_SRX0 || offset == IMX6_SSI_SRX0 + 4) {
        uint32_t value = 0;

        if (offset == IMX6_SSI_SRX0 && s->rx0_count) {
            value = s->rx0_fifo[s->rx0_head];
            s->rx0_head = (s->rx0_head + 1) % IMX6_SSI_RX_FIFO_DEPTH;
            s->rx0_count--;
            imx6_ssi_update_irq(s);
        } else if (offset == IMX6_SSI_SRX0 + 4 && s->rx1_count &&
                   (s->regs[0] & IMX6_SSI_SCR_TCH_EN)) {
            value = s->rx1_fifo[s->rx1_head];
            s->rx1_head = (s->rx1_head + 1) % IMX6_SSI_RX_FIFO_DEPTH;
            s->rx1_count--;
            imx6_ssi_update_irq(s);
        }
        trace_imx6_ssi_register_read(offset, value);
        return value;
    }

    index = imx6_ssi_reg_index(offset);
    if (index >= 0) {
        return register_read(&s->reg_info[index], UINT32_MAX,
                             TYPE_IMX6_SSI, false);
    }

    if (offset == IMX6_SSI_SIER) {
        return register_read(&s->sier_reg_info, UINT32_MAX,
                             TYPE_IMX6_SSI, false);
    }

    if (offset == IMX6_SSI_SISR) {
        uint32_t value = imx6_ssi_sisr_read(s);

        trace_imx6_ssi_register_read(offset, value);
        /* The manual defines both last-slot flags as clear-on-read. */
        if (value & (IMX6_SSI_SISR_TLS | IMX6_SSI_SISR_RLS)) {
            s->tls = false;
            s->rls = false;
            imx6_ssi_update_irq(s);
        }
        return value;
    }

    if (imx6_ssi_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size %u\n", TYPE_IMX6_SSI, offset, size);
        trace_imx6_ssi_unimplemented(offset, false);
    }
    return 0;
}

static void imx6_ssi_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6SSIState *s = opaque;
    int index;

    if (!imx6_ssi_valid_access(offset, size, true)) {
        return;
    }

    if (offset == IMX6_SSI_SISR) {
        if (value & (IMX6_SSI_SISR_ROE0 | IMX6_SSI_SISR_ROE1)) {
            if (value & IMX6_SSI_SISR_ROE0) {
                s->rx0_overrun = false;
            }
            if (value & IMX6_SSI_SISR_ROE1) {
                s->rx1_overrun = false;
            }
            trace_imx6_ssi_register_write(offset, value);
            imx6_ssi_update_irq(s);
        } else if (imx6_ssi_first_unimp_access(s, offset, true)) {
            qemu_log_mask(LOG_UNIMP,
                          "%s: unimplemented write at offset 0x%"
                          HWADDR_PRIx " size %u value 0x%" PRIx64 "\n",
                          TYPE_IMX6_SSI, offset, size, value);
            trace_imx6_ssi_unimplemented(offset, true);
        }
        return;
    }

    if (offset == IMX6_SSI_STX0 &&
        (s->regs[0] & IMX6_SSI_SCR_SSIEN)) {
        unsigned limit = (s->regs[1] & IMX6_SSI_STCR_TFEN0) ?
                         IMX6_SSI_TX_FIFO_DEPTH : 1;

        s->tx0_tde = false;
        if (s->tx0_count < limit) {
            s->tx0_fifo[s->tx0_count] = value;
            s->tx0_count++;
            trace_imx6_ssi_tx0_fifo((uint32_t)s->tx0_count, false);
        } else {
            trace_imx6_ssi_tx0_fifo((uint32_t)s->tx0_count, true);
        }
        imx6_ssi_update_irq(s);
        return;
    }

    if (offset == IMX6_SSI_STX1 && !(s->regs[0] & IMX6_SSI_SCR_TCH_EN)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "%s: STX1 write outside two-channel mode\n",
                      TYPE_IMX6_SSI);
        trace_imx6_ssi_invalid_access(offset, size, true);
        return;
    }

    if (offset == IMX6_SSI_STX1 &&
        (s->regs[0] & IMX6_SSI_SCR_SSIEN)) {
        unsigned limit = (s->regs[1] & IMX6_SSI_STCR_TFEN1) ?
                         IMX6_SSI_TX_FIFO_DEPTH : 1;

        if (s->tx1_count < limit) {
            s->tx1_count++;
            trace_imx6_ssi_tx1_fifo(s->tx1_count, false);
        } else {
            trace_imx6_ssi_tx1_fifo(s->tx1_count, true);
        }
        imx6_ssi_update_irq(s);
        return;
    }

    index = imx6_ssi_reg_index(offset);
    if (index >= 0) {
        register_write(&s->reg_info[index], value, UINT32_MAX,
                       TYPE_IMX6_SSI, false);
        return;
    }

    if (offset == IMX6_SSI_SIER) {
        register_write(&s->sier_reg_info, value, UINT32_MAX,
                       TYPE_IMX6_SSI, false);
        return;
    }

    if (imx6_ssi_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%"
                      HWADDR_PRIx " size %u value 0x%" PRIx64 "\n",
                      TYPE_IMX6_SSI, offset, size, value);
        trace_imx6_ssi_unimplemented(offset, true);
    }
}

static const MemoryRegionOps imx6_ssi_ops = {
    .read = imx6_ssi_read,
    .write = imx6_ssi_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
        .unaligned = true,
    },
    .impl = {
        .min_access_size = 1,
        .max_access_size = 4,
        .unaligned = true,
    },
};

static void imx6_ssi_reset(DeviceState *dev)
{
    IMX6SSIState *s = IMX6_SSI(dev);
    unsigned int i;

    for (i = 0; i < IMX6_SSI_REG_COUNT; i++) {
        register_reset(&s->reg_info[i]);
    }
    register_reset(&s->sier_reg_info);
    s->tx0_count = 0;
    s->tx1_count = 0;
    memset(s->tx0_fifo, 0, sizeof(s->tx0_fifo));
    s->tx0_shift_word = 0;
    s->tx0_shift_valid = false;
    s->tx0_tde = true;
    s->rx0_head = 0;
    s->rx0_count = 0;
    s->rx0_overrun = false;
    s->rx1_head = 0;
    s->rx1_count = 0;
    s->rx1_overrun = false;
    s->tls = false;
    s->rls = false;
    s->rx0_input_word = 0;
    s->rx1_input_word = 0;
    memset(s->rx0_fifo, 0, sizeof(s->rx0_fifo));
    memset(s->rx1_fifo, 0, sizeof(s->rx1_fifo));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    imx6_ssi_update_irq(s);
    trace_imx6_ssi_reset();
}

static int imx6_ssi_post_load(void *opaque, int version_id)
{
    IMX6SSIState *s = opaque;

    (void)version_id;
    if (s->tx0_count > IMX6_SSI_TX_FIFO_DEPTH ||
        s->tx1_count > IMX6_SSI_TX_FIFO_DEPTH ||
        s->rx0_count > IMX6_SSI_RX_FIFO_DEPTH ||
        s->rx0_head >= IMX6_SSI_RX_FIFO_DEPTH ||
        s->rx1_count > IMX6_SSI_RX_FIFO_DEPTH ||
        s->rx1_head >= IMX6_SSI_RX_FIFO_DEPTH) {
        return -EINVAL;
    }
    imx6_ssi_update_irq(s);
    return 0;
}

static const VMStateDescription vmstate_imx6_ssi = {
    .name = TYPE_IMX6_SSI,
    .version_id = 8,
    .minimum_version_id = 1,
    .post_load = imx6_ssi_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6SSIState, IMX6_SSI_REG_COUNT),
        VMSTATE_UINT32_ARRAY_V(tx0_fifo, IMX6SSIState,
                               IMX6_SSI_TX_FIFO_DEPTH, 8),
        VMSTATE_UINT8_V(tx0_count, IMX6SSIState, 2),
        VMSTATE_UINT32_V(tx0_shift_word, IMX6SSIState, 8),
        VMSTATE_BOOL_V(tx0_shift_valid, IMX6SSIState, 8),
        VMSTATE_BOOL_V(tx0_tde, IMX6SSIState, 8),
        VMSTATE_UINT32_V(sier, IMX6SSIState, 3),
        VMSTATE_UINT32_ARRAY_V(rx0_fifo, IMX6SSIState,
                               IMX6_SSI_RX_FIFO_DEPTH, 4),
        VMSTATE_UINT8_V(rx0_head, IMX6SSIState, 4),
        VMSTATE_UINT8_V(rx0_count, IMX6SSIState, 4),
        VMSTATE_BOOL_V(rx0_overrun, IMX6SSIState, 4),
        VMSTATE_UINT8_V(tx1_count, IMX6SSIState, 5),
        VMSTATE_BOOL_V(tls, IMX6SSIState, 6),
        VMSTATE_BOOL_V(rls, IMX6SSIState, 6),
        VMSTATE_UINT32_ARRAY_V(rx1_fifo, IMX6SSIState,
                               IMX6_SSI_RX_FIFO_DEPTH, 7),
        VMSTATE_UINT8_V(rx1_head, IMX6SSIState, 7),
        VMSTATE_UINT8_V(rx1_count, IMX6SSIState, 7),
        VMSTATE_BOOL_V(rx1_overrun, IMX6SSIState, 7),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_ssi_init(Object *obj)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    unsigned int i;

    for (i = 0; i < IMX6_SSI_REG_COUNT; i++) {
        s->reg_info[i] = (RegisterInfo) {
            .data = &s->regs[i],
            .data_size = sizeof(s->regs[i]),
            .access = &imx6_ssi_reg_access[i],
            .opaque = s,
        };
    }
    s->sier_reg_info = (RegisterInfo) {
        .data = &s->sier,
        .data_size = sizeof(s->sier),
        .access = &imx6_ssi_sier_reg_access,
        .opaque = s,
    };

    memory_region_init_io(&s->mmio, OBJECT(s), &imx6_ssi_ops, s,
                          TYPE_IMX6_SSI, IMX6_SSI_MMIO_SIZE);
    sysbus_init_mmio(sbd, &s->mmio);
    sysbus_init_irq(sbd, &s->irq);
    qdev_init_clock_in(DEVICE(s), "ssi1", NULL, NULL, 0);
    qdev_init_gpio_out_named(DEVICE(s), &s->tx0_dma_req, "tx0-dma-req", 1);
    qdev_init_gpio_out_named(DEVICE(s), &s->rx0_dma_req, "rx0-dma-req", 1);
}

static void imx6_ssi_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_ssi_reset);
    dc->vmsd = &vmstate_imx6_ssi;
    dc->desc = "i.MX6 SSI (FIFO0/1 RX, FIFO0/1 TX and TLS/RLS subset)";
    object_class_property_add(klass, "rx0-input-word", "uint32",
                              &uint32_type_info,
                              imx6_ssi_get_rx0_input_word,
                              imx6_ssi_set_rx0_input_word,
                              NULL, NULL);
    object_class_property_set_description(klass, "rx0-input-word",
        "Host-side decoded RX0 sample input; no board codec source is connected");
    object_class_property_add(klass, "rx1-input-word", "uint32",
                              &uint32_type_info,
                              imx6_ssi_get_rx1_input_word,
                              imx6_ssi_set_rx1_input_word,
                              NULL, NULL);
    object_class_property_set_description(klass, "rx1-input-word",
        "Host-side decoded RX1 sample input in two-channel mode; no board codec source is connected");
    object_class_property_add(klass, "tx0-shift", "bool",
                              &bool_type_info,
                              NULL, imx6_ssi_set_tx0_shift,
                              NULL, NULL);
    object_class_property_set_description(klass, "tx0-shift",
        "Host-injected shift-complete event moves one FIFO0 word to TXSR; no serial clock or wire output is modeled");
    object_class_property_add(klass, "tx0-shifted-word", "uint32",
                              &uint32_type_info,
                              imx6_ssi_get_tx0_shifted_word,
                              NULL, NULL, NULL);
    object_class_property_set_description(klass, "tx0-shifted-word",
        "Most recent FIFO0 word moved into TXSR by the host shift event; not proof of pin-level output");
    object_class_property_add(klass, "tx0-shifted-valid", "bool",
                              &bool_type_info,
                              imx6_ssi_get_tx0_shifted_valid,
                              NULL, NULL, NULL);
    object_class_property_set_description(klass, "tx0-shifted-valid",
        "Whether TXSR contains a modeled word; no physical output is implied");
    object_class_property_add(klass, "tx-last-slot", "bool",
                              &bool_type_info,
                              imx6_ssi_get_tx_last_slot,
                              imx6_ssi_set_tx_last_slot,
                              NULL, NULL);
    object_class_property_set_description(klass, "tx-last-slot",
        "Host-injected TX last-slot event while SSIEN and TE are enabled; no frame timing is modeled");
    object_class_property_add(klass, "rx-last-slot", "bool",
                              &bool_type_info,
                              imx6_ssi_get_rx_last_slot,
                              imx6_ssi_set_rx_last_slot,
                              NULL, NULL);
    object_class_property_set_description(klass, "rx-last-slot",
        "Host-injected RX last-slot event while SSIEN and RE are enabled; no frame timing is modeled");
}

static const TypeInfo imx6_ssi_info = {
    .name = TYPE_IMX6_SSI,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6SSIState),
    .instance_init = imx6_ssi_init,
    .class_init = imx6_ssi_class_init,
};

static void imx6_ssi_register_types(void)
{
    type_register_static(&imx6_ssi_info);
}

type_init(imx6_ssi_register_types)
