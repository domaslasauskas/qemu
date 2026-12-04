/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/dma/imx6_sdma.h"
#include "hw/core/irq.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/bswap.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "system/address-spaces.h"
#include "trace.h"

#define IMX6_SDMA_MMIO_SIZE       0x4000
#define IMX6_SDMA_REG_COUNT       (IMX6_SDMA_MMIO_SIZE / sizeof(uint32_t))
#define IMX6_SDMA_UNIMP_WORDS     (IMX6_SDMA_REG_COUNT / 64)

#define IMX6_SDMA_H_C0PTR         0x000
#define IMX6_SDMA_H_INTR          0x004
#define IMX6_SDMA_H_STATSTOP      0x008
#define IMX6_SDMA_H_START         0x00c
#define IMX6_SDMA_H_EVTOVR        0x010
#define IMX6_SDMA_H_DSPOVR        0x014
#define IMX6_SDMA_H_HOSTOVR       0x018
#define IMX6_SDMA_H_EVTPEND       0x01c
#define IMX6_SDMA_H_INTRMSK       0x02c
#define IMX6_SDMA_H_CONFIG        0x038
#define IMX6_SDMA_H_EVT_MIRROR    0x060
#define IMX6_SDMA_H_EVT_MIRROR2   0x064
#define IMX6_SDMA_CHN0ADDR        0x05c
#define IMX6_SDMA_CHN0ADDR_SMSZ   (1u << 14)
#define IMX6_SDMA_CHNPRI_0        0x100
#define IMX6_SDMA_CHNPRI_COUNT    32
#define IMX6_SDMA_CHNENBL0        0x200
#define IMX6_SDMA_EVENT_COUNT     48
#define IMX6_SDMA_H_CONFIG_MASK   0x00001813
#define IMX6_SDMA_CHNPRI_MASK     0x00000007
#define IMX6_SDMA_PM_BASE         0x1000
#define IMX6_SDMA_PM_END          0x2000
#define IMX6_SDMA_PM_SIZE         ((IMX6_SDMA_PM_END - \
                                    IMX6_SDMA_PM_BASE) * 2)
#define IMX6_SDMA_DM_BASE         0x0800
#define IMX6_SDMA_DM_END          0x1000
#define IMX6_SDMA_DM_SIZE         ((IMX6_SDMA_DM_END - \
                                    IMX6_SDMA_DM_BASE) * 4)
#define IMX6_SDMA_C0_SET_DM       0x01
#define IMX6_SDMA_C0_GET_DM       0x02
#define IMX6_SDMA_C0_SET_PM       0x04
#define IMX6_SDMA_C0_GET_PM       0x06
#define IMX6_SDMA_C0_GET_CTX      0x03
#define IMX6_SDMA_C0_SET_CTX      0x07
#define IMX6_SDMA_C0_CTX_CMD_MASK 0x07
#define IMX6_SDMA_C0_CTX_CH_SHIFT 3
#define IMX6_SDMA_CONTEXT_WORDS_24 24
#define IMX6_SDMA_CONTEXT_WORDS_32 32
#define IMX6_SDMA_BD_DONE         0x00010000
#define IMX6_SDMA_BD_INTERRUPT    0x00080000

G_STATIC_ASSERT(IMX6_SDMA_PM_SIZE == IMX6_SDMA_DM_SIZE);

enum IMX6SDMAChannel0Result {
    IMX6_SDMA_C0_OK,
    IMX6_SDMA_C0_NOT_READY,
    IMX6_SDMA_C0_BAD_DESCRIPTOR,
    IMX6_SDMA_C0_BAD_PM_RANGE,
    IMX6_SDMA_C0_GUEST_MEMORY_ERROR,
    IMX6_SDMA_C0_UNSUPPORTED_COMMAND,
    IMX6_SDMA_C0_BAD_DM_RANGE,
};

struct IMX6SDMAState {
    SysBusDevice parent_obj;

    RegisterInfo *regs_info;
    RegisterAccessInfo *regs_access;
    uint32_t regs[IMX6_SDMA_REG_COUNT];
    uint64_t unimp_reads[IMX6_SDMA_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_SDMA_UNIMP_WORDS];
    uint32_t event_mirror[2];
    uint32_t channel_running;
    /* Same internal RAM is visible through the instruction and data maps. */
    uint8_t program_memory[IMX6_SDMA_PM_SIZE];
    qemu_irq irq;
};

static void imx6_sdma_event(void *opaque, int event, int level)
{
    IMX6SDMAState *s = IMX6_SDMA(opaque);
    uint32_t channel_mask;

    if (event < 0 || event >= IMX6_SDMA_EVENT_COUNT) {
        return;
    }

    trace_imx6_sdma_event(event, !!level);
    if (!level) {
        return;
    }

    s->event_mirror[event / 32] |= 1U << (event % 32);
    channel_mask = s->regs[(IMX6_SDMA_CHNENBL0 + event * 4) / 4];
    s->regs[IMX6_SDMA_H_EVTPEND / 4] |= channel_mask;
    trace_imx6_sdma_event_pending(event, channel_mask,
                                  s->regs[IMX6_SDMA_H_EVTPEND / 4]);
}

static bool imx6_sdma_is_known(hwaddr offset)
{
    if (offset >= IMX6_SDMA_CHNPRI_0 &&
        offset < IMX6_SDMA_CHNPRI_0 + IMX6_SDMA_CHNPRI_COUNT * 4) {
        return true;
    }
    if (offset >= IMX6_SDMA_CHNENBL0 &&
        offset < IMX6_SDMA_CHNENBL0 + IMX6_SDMA_EVENT_COUNT * 4) {
        return true;
    }

    switch (offset) {
    case IMX6_SDMA_H_C0PTR:
    case IMX6_SDMA_H_INTR:
    case IMX6_SDMA_H_STATSTOP:
    case IMX6_SDMA_H_START:
    case IMX6_SDMA_H_EVTOVR:
    case IMX6_SDMA_H_DSPOVR:
    case IMX6_SDMA_H_HOSTOVR:
    case IMX6_SDMA_H_EVTPEND:
    case IMX6_SDMA_H_INTRMSK:
    case IMX6_SDMA_H_CONFIG:
    case IMX6_SDMA_CHN0ADDR:
    case IMX6_SDMA_H_EVT_MIRROR:
    case IMX6_SDMA_H_EVT_MIRROR2:
        return true;
    default:
        return false;
    }
}

static bool imx6_sdma_first_unimp_access(IMX6SDMAState *s, hwaddr offset,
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

static uint64_t imx6_sdma_register_read_post(RegisterInfo *reg,
                                             uint64_t value)
{
    trace_imx6_sdma_register_read(reg->access->addr, value);
    return value;
}

static void imx6_sdma_register_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_sdma_register_write(reg->access->addr, value);
}

static void imx6_sdma_update_irq(IMX6SDMAState *s)
{
    qemu_set_irq(s->irq, s->regs[IMX6_SDMA_H_INTR / 4] != 0);
}

static void imx6_sdma_channel0_complete(IMX6SDMAState *s, uint32_t command,
                                        uint32_t count, uint32_t buffer_addr,
                                        uint32_t ext_addr, uint32_t result)
{
    uint32_t context_channel;
    uint32_t context_stride;

    if ((command & IMX6_SDMA_C0_CTX_CMD_MASK) ==
            IMX6_SDMA_C0_SET_CTX ||
        (command & IMX6_SDMA_C0_CTX_CMD_MASK) ==
            IMX6_SDMA_C0_GET_CTX) {
        context_channel = command >> IMX6_SDMA_C0_CTX_CH_SHIFT;
        context_stride = (s->regs[IMX6_SDMA_CHN0ADDR / 4] &
                          IMX6_SDMA_CHN0ADDR_SMSZ) ?
                         IMX6_SDMA_CONTEXT_WORDS_32 :
                         IMX6_SDMA_CONTEXT_WORDS_24;
        trace_imx6_sdma_context(command, context_channel, count, buffer_addr,
                                IMX6_SDMA_DM_BASE +
                                context_stride * context_channel, result);
    } else if (command == IMX6_SDMA_C0_SET_DM ||
        command == IMX6_SDMA_C0_GET_DM) {
        trace_imx6_sdma_channel0_dm(command, count, buffer_addr, ext_addr,
                                    result);
    } else {
        trace_imx6_sdma_channel0(command, count, buffer_addr, ext_addr,
                                 result);
    }
}

/*
 * The bounded channel-0 loader supports ordinary guest RAM only.  Preflight
 * the full range before issuing a DMA access so a bad later segment cannot
 * leave a partially copied buffer or descriptor.  This deliberately excludes
 * MMIO and device-backed RAM because their accesses can have side effects.
 */
static bool imx6_sdma_guest_range_is_ram(uint32_t addr, uint32_t len,
                                         bool is_write)
{
    hwaddr current = addr;
    hwaddr remaining = len;
    uint64_t end = (uint64_t)addr + len;

    if (!len || end > (uint64_t)UINT32_MAX + 1) {
        return false;
    }

    RCU_READ_LOCK_GUARD();
    while (remaining) {
        hwaddr translated;
        hwaddr chunk = remaining;
        MemoryRegion *mr = address_space_translate(&address_space_memory,
                                                   current, &translated,
                                                   &chunk, is_write,
                                                   MEMTXATTRS_UNSPECIFIED);

        if (!mr || !chunk || !memory_region_is_ram(mr) ||
            memory_region_is_ram_device(mr) ||
            (is_write && memory_region_is_rom(mr))) {
            return false;
        }
        current += chunk;
        remaining -= chunk;
    }
    return true;
}

static uint32_t imx6_sdma_run_channel0(IMX6SDMAState *s)
{
    uint8_t ccb_data[8];
    uint8_t bd_data[12];
    uint8_t copy[IMX6_SDMA_PM_SIZE];
    uint32_t ccb_addr = s->regs[IMX6_SDMA_H_C0PTR / 4];
    uint32_t bd_addr;
    uint32_t mode;
    uint32_t count = 0;
    uint32_t status = 0;
    uint32_t command = 0;
    uint32_t buffer_addr = 0;
    uint32_t ext_addr = 0;
    uint32_t bytes;
    uint32_t memory_offset;
    uint32_t context_channel;
    uint32_t context_stride;
    uint64_t context_word_addr;
    uint32_t bd_done;
    MemTxResult tx_result;
    bool copy_from_guest;

    if (!ccb_addr || !(s->regs[IMX6_SDMA_CHNPRI_0 / 4] &
                       IMX6_SDMA_CHNPRI_MASK) ||
        !(s->regs[IMX6_SDMA_H_EVTOVR / 4] & 1) ||
        !(s->regs[IMX6_SDMA_H_DSPOVR / 4] & 1)) {
        imx6_sdma_channel0_complete(s, 0, 0, 0, 0,
                                    IMX6_SDMA_C0_NOT_READY);
        return IMX6_SDMA_C0_NOT_READY;
    }

    if ((ccb_addr & 3) ||
        !imx6_sdma_guest_range_is_ram(ccb_addr, sizeof(ccb_data), false) ||
        address_space_read(&address_space_memory, ccb_addr,
                           MEMTXATTRS_UNSPECIFIED, ccb_data,
                           sizeof(ccb_data)) != MEMTX_OK) {
        goto guest_memory_error;
    }

    bd_addr = ldl_le_p(ccb_data);
    if (!bd_addr || (bd_addr & 3) ||
        !imx6_sdma_guest_range_is_ram(bd_addr, sizeof(bd_data), false) ||
        !imx6_sdma_guest_range_is_ram(bd_addr, sizeof(uint32_t), true) ||
        address_space_read(&address_space_memory, bd_addr,
                           MEMTXATTRS_UNSPECIFIED, bd_data,
                           sizeof(bd_data)) != MEMTX_OK) {
        goto guest_memory_error;
    }

    mode = ldl_le_p(bd_data);
    count = mode & 0xffff;
    status = (mode >> 16) & 0xff;
    command = mode >> 24;
    buffer_addr = ldl_le_p(bd_data + 4);
    ext_addr = ldl_le_p(bd_data + 8);

    if (!(mode & IMX6_SDMA_BD_DONE) || !count) {
        imx6_sdma_channel0_complete(s, command, count, buffer_addr, ext_addr,
                                    IMX6_SDMA_C0_BAD_DESCRIPTOR);
        return IMX6_SDMA_C0_BAD_DESCRIPTOR;
    }

    if (command == IMX6_SDMA_C0_SET_DM ||
        command == IMX6_SDMA_C0_GET_DM) {
        copy_from_guest = command == IMX6_SDMA_C0_SET_DM;
        if (ext_addr < IMX6_SDMA_DM_BASE ||
            ext_addr >= IMX6_SDMA_DM_END ||
            count > IMX6_SDMA_DM_END - ext_addr) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: channel-0 DM range 0x%08x + %u words is "
                          "outside 0x%04x..0x%04x\n", TYPE_IMX6_SDMA,
                          ext_addr, count, IMX6_SDMA_DM_BASE,
                          IMX6_SDMA_DM_END);
            imx6_sdma_channel0_complete(s, command, count, buffer_addr,
                                        ext_addr,
                                        IMX6_SDMA_C0_BAD_DM_RANGE);
            return IMX6_SDMA_C0_BAD_DM_RANGE;
        }
        bytes = count * 4;
        memory_offset = (ext_addr - IMX6_SDMA_DM_BASE) * 4;
    } else if ((command & IMX6_SDMA_C0_CTX_CMD_MASK) ==
                   IMX6_SDMA_C0_SET_CTX ||
               (command & IMX6_SDMA_C0_CTX_CMD_MASK) ==
                   IMX6_SDMA_C0_GET_CTX) {
        copy_from_guest = (command & IMX6_SDMA_C0_CTX_CMD_MASK) ==
                          IMX6_SDMA_C0_SET_CTX;
        context_channel = command >> IMX6_SDMA_C0_CTX_CH_SHIFT;
        context_stride = (s->regs[IMX6_SDMA_CHN0ADDR / 4] &
                          IMX6_SDMA_CHN0ADDR_SMSZ) ?
                         IMX6_SDMA_CONTEXT_WORDS_32 :
                         IMX6_SDMA_CONTEXT_WORDS_24;
        context_word_addr = IMX6_SDMA_DM_BASE +
                            (uint64_t)context_stride * context_channel;
        if (context_word_addr >= IMX6_SDMA_DM_END ||
            count > context_stride ||
            count > IMX6_SDMA_DM_END - context_word_addr) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: context range channel %u + %u words "
                          "exceeds %u-word context page\n", TYPE_IMX6_SDMA,
                          context_channel, count, context_stride);
            imx6_sdma_channel0_complete(s, command, count, buffer_addr,
                                        ext_addr,
                                        IMX6_SDMA_C0_BAD_DM_RANGE);
            return IMX6_SDMA_C0_BAD_DM_RANGE;
        }
        bytes = count * 4;
        memory_offset = (context_word_addr - IMX6_SDMA_DM_BASE) * 4;
    } else if (command == IMX6_SDMA_C0_SET_PM ||
               command == IMX6_SDMA_C0_GET_PM) {
        copy_from_guest = command == IMX6_SDMA_C0_SET_PM;
        if (ext_addr < IMX6_SDMA_PM_BASE ||
            ext_addr >= IMX6_SDMA_PM_END ||
            count > IMX6_SDMA_PM_END - ext_addr) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: channel-0 PM range 0x%08x + %u shorts is "
                          "outside 0x%04x..0x%04x\n", TYPE_IMX6_SDMA,
                          ext_addr, count, IMX6_SDMA_PM_BASE,
                          IMX6_SDMA_PM_END);
            imx6_sdma_channel0_complete(s, command, count, buffer_addr,
                                        ext_addr,
                                        IMX6_SDMA_C0_BAD_PM_RANGE);
            return IMX6_SDMA_C0_BAD_PM_RANGE;
        }
        bytes = count * 2;
        memory_offset = (ext_addr - IMX6_SDMA_PM_BASE) * 2;
    } else {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unsupported channel-0 command 0x%02x\n",
                      TYPE_IMX6_SDMA, command);
        imx6_sdma_channel0_complete(s, command, count, buffer_addr, ext_addr,
                                    IMX6_SDMA_C0_UNSUPPORTED_COMMAND);
        return IMX6_SDMA_C0_UNSUPPORTED_COMMAND;
    }

    if (!imx6_sdma_guest_range_is_ram(buffer_addr, bytes,
                                      !copy_from_guest)) {
        goto guest_memory_error;
    }

    if (copy_from_guest) {
        tx_result = address_space_read(&address_space_memory, buffer_addr,
                                       MEMTXATTRS_UNSPECIFIED, copy, bytes);
        if (tx_result == MEMTX_OK) {
            memcpy(s->program_memory + memory_offset, copy, bytes);
        }
    } else {
        memcpy(copy, s->program_memory + memory_offset, bytes);
        tx_result = address_space_write(&address_space_memory, buffer_addr,
                                        MEMTXATTRS_UNSPECIFIED, copy, bytes);
    }

    if (tx_result != MEMTX_OK) {
        goto guest_memory_error;
    }

    bd_done = mode & ~IMX6_SDMA_BD_DONE;
    stl_le_p(bd_data, bd_done);
    if (address_space_write(&address_space_memory, bd_addr,
                            MEMTXATTRS_UNSPECIFIED, bd_data, sizeof(uint32_t)) !=
        MEMTX_OK) {
        goto guest_memory_error;
    }

    if (status & (IMX6_SDMA_BD_INTERRUPT >> 16)) {
        s->regs[IMX6_SDMA_H_INTR / 4] |= 1;
        imx6_sdma_update_irq(s);
    }

    imx6_sdma_channel0_complete(s, command, count, buffer_addr, ext_addr,
                                IMX6_SDMA_C0_OK);
    return IMX6_SDMA_C0_OK;

guest_memory_error:
    qemu_log_mask(LOG_GUEST_ERROR,
                  "%s: channel-0 guest memory access failed\n",
                  TYPE_IMX6_SDMA);
    imx6_sdma_channel0_complete(s, command, count, buffer_addr, ext_addr,
                                IMX6_SDMA_C0_GUEST_MEMORY_ERROR);
    return IMX6_SDMA_C0_GUEST_MEMORY_ERROR;
}

static void imx6_sdma_start_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);

    s->regs[reg->access->addr / sizeof(uint32_t)] = 0;
    trace_imx6_sdma_register_write(reg->access->addr, value);
    if (value & 1) {
        imx6_sdma_run_channel0(s);
    }
}

static void imx6_sdma_h_intr_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);

    trace_imx6_sdma_register_write(reg->access->addr, value);
    imx6_sdma_update_irq(s);
}

static uint64_t imx6_sdma_status_read_post(RegisterInfo *reg,
                                           uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);

    /* No channel execution is modeled, so no channel reports running. */
    value = s->channel_running;
    return imx6_sdma_register_read_post(reg, value);
}

static uint64_t imx6_sdma_event_mirror_read_post(RegisterInfo *reg,
                                                 uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);
    unsigned int bank = reg->access->addr == IMX6_SDMA_H_EVT_MIRROR ? 0 : 1;

    value = s->event_mirror[bank];
    s->event_mirror[bank] = 0;
    return imx6_sdma_register_read_post(reg, value);
}

static void imx6_sdma_statusstop_write_post(RegisterInfo *reg,
                                             uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);

    s->regs[reg->access->addr / sizeof(uint32_t)] = 0;
    trace_imx6_sdma_register_write(reg->access->addr, value);
}

static uint64_t imx6_sdma_unimplemented_read_post(RegisterInfo *reg,
                                                  uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_sdma_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size 4\n", TYPE_IMX6_SDMA, offset);
        trace_imx6_sdma_unimplemented(offset, false);
    }
    return 0;
}

static uint64_t imx6_sdma_unimplemented_write_pre(RegisterInfo *reg,
                                                  uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_sdma_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size 4 value 0x%" PRIx64 "\n",
                      TYPE_IMX6_SDMA, offset, value);
        trace_imx6_sdma_unimplemented(offset, true);
    }
    return 0;
}

static bool imx6_sdma_valid_access(void *opaque, hwaddr offset,
                                   unsigned size, bool is_write,
                                   MemTxAttrs attrs)
{
    (void)opaque;
    (void)attrs;

    if (size == sizeof(uint32_t) && !(offset & (sizeof(uint32_t) - 1))) {
        return true;
    }

    qemu_log_mask(LOG_GUEST_ERROR,
                  "%s: invalid %s at offset 0x%" HWADDR_PRIx
                  " size %u (requires aligned 32-bit access)\n",
                  TYPE_IMX6_SDMA, is_write ? "write" : "read", offset, size);
    trace_imx6_sdma_invalid_access(offset, size, is_write);
    return false;
}

static const MemoryRegionOps imx6_sdma_ops = {
    .read = register_read_memory,
    .write = register_write_memory,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .accepts = imx6_sdma_valid_access,
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
};

static const RegisterAccessInfo imx6_sdma_default = {
    .name = "UNIMPLEMENTED",
    .pre_write = imx6_sdma_unimplemented_write_pre,
    .post_read = imx6_sdma_unimplemented_read_post,
};

static const RegisterAccessInfo imx6_sdma_rw = {
    .name = "SDMA_REGISTER",
    .post_read = imx6_sdma_register_read_post,
    .post_write = imx6_sdma_register_write_post,
};

static const RegisterAccessInfo imx6_sdma_h_intr = {
    .name = "H_INTR",
    .w1c = UINT32_MAX,
    .post_read = imx6_sdma_register_read_post,
    .post_write = imx6_sdma_h_intr_write_post,
};

static const RegisterAccessInfo imx6_sdma_h_evtpend = {
    .name = "H_EVTPEND",
    .w1c = UINT32_MAX,
    .post_read = imx6_sdma_register_read_post,
    .post_write = imx6_sdma_register_write_post,
};

static const RegisterAccessInfo imx6_sdma_h_evt_mirror = {
    .name = "H_EVT_MIRROR",
    .ro = UINT32_MAX,
    .post_read = imx6_sdma_event_mirror_read_post,
};

static const RegisterAccessInfo imx6_sdma_command = {
    .name = "SDMA_COMMAND",
    .post_read = imx6_sdma_status_read_post,
    .post_write = imx6_sdma_statusstop_write_post,
};

static const RegisterAccessInfo imx6_sdma_start = {
    .name = "H_START",
    .post_write = imx6_sdma_start_write_post,
};

static void imx6_sdma_set_access(IMX6SDMAState *s, hwaddr offset,
                                 const RegisterAccessInfo *access)
{
    s->regs_access[offset / sizeof(uint32_t)] = *access;
    s->regs_access[offset / sizeof(uint32_t)].addr = offset;
}

static void imx6_sdma_reset(DeviceState *dev)
{
    IMX6SDMAState *s = IMX6_SDMA(dev);

    memset(s->regs, 0, sizeof(s->regs));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    memset(s->event_mirror, 0, sizeof(s->event_mirror));
    memset(s->program_memory, 0, sizeof(s->program_memory));
    s->channel_running = 0;
    qemu_set_irq(s->irq, 0);
    trace_imx6_sdma_reset();
}

static int imx6_sdma_post_load(void *opaque, int version_id)
{
    IMX6SDMAState *s = opaque;

    (void)version_id;
    imx6_sdma_update_irq(s);
    return 0;
}

static void imx6_sdma_init(Object *obj)
{
    IMX6SDMAState *s = IMX6_SDMA(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    RegisterInfoArray *reg_array;
    unsigned int i;

    s->regs_info = g_new0(RegisterInfo, IMX6_SDMA_REG_COUNT);
    s->regs_access = g_new0(RegisterAccessInfo, IMX6_SDMA_REG_COUNT);
    for (i = 0; i < IMX6_SDMA_REG_COUNT; i++) {
        s->regs_access[i] = imx6_sdma_default;
        s->regs_access[i].addr = i * sizeof(uint32_t);
    }

    imx6_sdma_set_access(s, IMX6_SDMA_H_C0PTR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_INTR, &imx6_sdma_h_intr);
    imx6_sdma_set_access(s, IMX6_SDMA_H_STATSTOP, &imx6_sdma_command);
    imx6_sdma_set_access(s, IMX6_SDMA_H_START, &imx6_sdma_start);
    imx6_sdma_set_access(s, IMX6_SDMA_H_EVTOVR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_DSPOVR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_HOSTOVR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_EVTPEND, &imx6_sdma_h_evtpend);
    imx6_sdma_set_access(s, IMX6_SDMA_H_INTRMSK, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_CONFIG, &imx6_sdma_rw);
    s->regs_access[IMX6_SDMA_H_CONFIG / 4].rsvd = ~((uint64_t)IMX6_SDMA_H_CONFIG_MASK);
    imx6_sdma_set_access(s, IMX6_SDMA_CHN0ADDR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_EVT_MIRROR,
                         &imx6_sdma_h_evt_mirror);
    imx6_sdma_set_access(s, IMX6_SDMA_H_EVT_MIRROR2,
                         &imx6_sdma_h_evt_mirror);
    s->regs_access[IMX6_SDMA_H_EVT_MIRROR2 / 4].rsvd = 0xffff0000;

    for (i = 0; i < IMX6_SDMA_CHNPRI_COUNT; i++) {
        hwaddr offset = IMX6_SDMA_CHNPRI_0 + i * 4;

        imx6_sdma_set_access(s, offset, &imx6_sdma_rw);
        s->regs_access[offset / 4].rsvd = ~((uint64_t)IMX6_SDMA_CHNPRI_MASK);
    }
    for (i = 0; i < IMX6_SDMA_EVENT_COUNT; i++) {
        imx6_sdma_set_access(s, IMX6_SDMA_CHNENBL0 + i * 4,
                             &imx6_sdma_rw);
    }

    for (i = 0; i < IMX6_SDMA_REG_COUNT; i++) {
        g_assert(imx6_sdma_is_known(s->regs_access[i].addr) ==
                 (s->regs_access[i].name != imx6_sdma_default.name));
    }

    reg_array = register_init_block32(DEVICE(obj), s->regs_access,
                                      IMX6_SDMA_REG_COUNT, s->regs_info,
                                      s->regs, &imx6_sdma_ops, false,
                                      IMX6_SDMA_MMIO_SIZE);
    sysbus_init_mmio(sbd, &reg_array->mem);
    /* SPI 2 is routed by the shared i.MX6 GIC; this subset never asserts it. */
    sysbus_init_irq(sbd, &s->irq);
    qdev_init_gpio_in_named(DEVICE(s), imx6_sdma_event, "event",
                            IMX6_SDMA_EVENT_COUNT);
}

static void imx6_sdma_finalize(Object *obj)
{
    IMX6SDMAState *s = IMX6_SDMA(obj);

    g_free(s->regs_access);
    g_free(s->regs_info);
}

static const VMStateDescription vmstate_imx6_sdma = {
    .name = TYPE_IMX6_SDMA,
    .version_id = 3,
    .minimum_version_id = 1,
    .post_load = imx6_sdma_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6SDMAState, IMX6_SDMA_REG_COUNT),
        VMSTATE_UINT32(channel_running, IMX6SDMAState),
        VMSTATE_UINT32_ARRAY_V(event_mirror, IMX6SDMAState, 2, 3),
        VMSTATE_UINT8_ARRAY_V(program_memory, IMX6SDMAState,
                              IMX6_SDMA_PM_SIZE, 2),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_sdma_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_sdma_reset);
    dc->vmsd = &vmstate_imx6_sdma;
    dc->desc = "i.MX6 SDMA (captured Linux init and channel-0 copy subset)";
}

static const TypeInfo imx6_sdma_info = {
    .name = TYPE_IMX6_SDMA,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6SDMAState),
    .instance_init = imx6_sdma_init,
    .instance_finalize = imx6_sdma_finalize,
    .class_init = imx6_sdma_class_init,
};

static void imx6_sdma_register_types(void)
{
    type_register_static(&imx6_sdma_info);
}

type_init(imx6_sdma_register_types)
