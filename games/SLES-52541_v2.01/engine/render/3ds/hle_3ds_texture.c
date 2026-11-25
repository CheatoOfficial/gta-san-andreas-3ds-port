/* PS2 GIF-packet raster conversion to a bounded Citro3D texture cache.
   texconv.c is the pack's validated PS2 raster decoder; this target asks it for a linear PSP-format intermediate,
   expands that to RGBA, then tiles it for the PICA texture unit. */
#include "hle_3ds_texture.h"
#include "hle_3ds_texture_layout.h"
#include "hle_3ds_texture_pack.h"

#include "hle.h"
#include "hle_plat.h"
#include "hle_3ds_profile.h"
#include "texconv.h"

#include <3ds.h>
#include <3ds/allocator/linear.h>
#include <stdint.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>

#ifndef HLE_3DS_TEXTURE_WHITE_DEBUG
#define HLE_3DS_TEXTURE_WHITE_DEBUG 0
#endif

#ifndef HLE_3DS_TEX_SLOTS
#define HLE_3DS_TEX_SLOTS HLE_3DS_DEFAULT_TEX_SLOTS
#endif
#ifndef HLE_3DS_TEX_MAX_BYTES
#define HLE_3DS_TEX_MAX_BYTES HLE_3DS_DEFAULT_TEX_BYTES
#endif
/* One converted base level plus palette/padding; Old policy never produces a level above 128x128. */
#define HLE_3DS_TEX_DECODE_BYTES (hle_3ds_active_profile->decode_bytes)

typedef struct {
    Hle3dsTexture texture;
    uint32_t pix, pal, opix, last_use, pinned_frame;
    uint32_t width, height, depth, format;
    size_t bytes;
    uint8_t valid, dirty, overlay;
} TextureSlot;

typedef struct {
    uint32_t raster, pix, pal, opix;
    uint32_t width, height, depth, format;
    TcPs2Raster source;
    TcPs2Info decoded;
    TcPolicy policy;
    TcPspTex plan;
} RasterInfo;

static TextureSlot *slots;
static uint8_t *decode_buffer;
static uint32_t decode_buffer_bytes;
static size_t cache_bytes, cache_peak_bytes;
static uint32_t use_clock, frame_serial = 1, gpu_done_serial; /* frames up to gpu_done_serial have finished on the GPU */
static unsigned decoded_count, decode_failures;
volatile unsigned hle_3ds_stage;             /* the hang watchdog's stage (hle_3ds_gfx.c: codes) */
static uint64_t decode_ticks;                 /* tc_convert + C3D_TexInit + decode_to_texture, summed (pressure log) */
static unsigned fail_bad_pointer, fail_bad_packet, fail_oversize;
static unsigned fail_pinned_cache, fail_no_slot, fail_tex_init, fail_convert;
/* A hint only: validate the slot and key on every use, since eviction and
   deferred invalidation may leave an index pointing at an unrelated slot.
   Sized well above the slot count: with ~240 live rasters in 256 direct-mapped hints most rasters shared one, and
   each miss scans every slot (~550 lookups per frame between prepare and the present). */
#define TEX_HINT_SLOTS 4096u
static uint16_t texture_hints[TEX_HINT_SLOTS];
static unsigned scaled_count, invalidated_count;

int hle_3ds_texture_init(void)
{
    if (slots) return 1;
    slots=calloc(HLE_3DS_TEX_SLOTS,sizeof(*slots));
    decode_buffer_bytes=HLE_3DS_TEX_DECODE_BYTES;
    decode_buffer=memalign(16,decode_buffer_bytes);
    if (slots && decode_buffer) return 1;
    free(slots); slots=NULL; free(decode_buffer); decode_buffer=NULL; return 0;
}
static uint32_t next_power_of_two(uint32_t value)
{
    uint32_t result = 8u;
    while (result < value && result < 1024u) result <<= 1;
    return result;
}

static int raster_info(uint32_t raster, RasterInfo *info, int *error, int overlay)
{
    if (error) *error = TC_ERR_ARG;
    if (!raster || raster >= hle_ram_end || hle_ram_end - raster < 0x28u) return 0;
    memset(info, 0, sizeof(*info));
    info->raster = raster;
    info->pix = gw(raster + 0x04u);
    info->pal = gw(raster + 0x08u);
    info->width = gw(raster + 0x0Cu);
    info->height = gw(raster + 0x10u);
    info->depth = gw(raster + 0x14u);
    info->opix = gw(raster + 0x24u);
    /* The guest keeps the high byte of RenderWare's 16-bit format at +0x23. */
    info->format = (uint32_t)gb(raster + 0x23u) << 8;
    if (!info->pix || info->pix < 0x50u || info->pix >= hle_ram_end ||
        (info->pal && (info->pal < 0x50u || info->pal >= hle_ram_end || info->pal - 0x50u > hle_ram_end - 0x450u)) ||
        info->width == 0 || info->height == 0 || info->width > 1024u || info->height > 1024u)
        return 0;

    const uint32_t upload_address = info->pix - 0x50u;
    const uint8_t *pixel_upload = hle_ram + upload_address;
    const uint8_t *palette_upload = info->pal ? hle_ram + info->pal - 0x50u : NULL;
    int result = tc_ps2_from_packets(pixel_upload, hle_ram_end - upload_address, palette_upload,
                                     (int32_t)info->width, (int32_t)info->height, (int32_t)info->depth,
                                     info->format, &info->source);
    if (!result) result = tc_ps2_inspect(&info->source, &info->decoded);
    if (!result) {
        tc_policy_default(&info->policy);
        /* Compact 2D textures up to 256 px: the HUD/menu fonts are 256 px atlases, and halving them garbled the
           gothic zone and vehicle names. World textures stay at 64 px. */
        info->policy.max_dim = HLE_3DS_COMPACT ? (overlay ? 256 : 64) : 512;
        info->policy.max_levels = 1;
        info->policy.cache_bytes = 0;
        info->policy.swizzle = 0;       /* expand a simple linear intermediate to RGBA8 below */
        info->policy.decimate = HLE_3DS_COMPACT;
        info->policy.alpha = TC_AC_CLUT;
        info->policy.direct32 = TC_D32_8888;
        result = tc_plan(&info->decoded, &info->policy, &info->plan);
        /* Admit smaller complete images rather than spending the entire cache on a few large rasters.
           Keep 2D atlases separately so the world policy cannot force HUD text to world resolution. */
        if (HLE_3DS_COMPACT) {
            const size_t limit = overlay ? 131072u : 8192u;
            while (!result && (size_t)next_power_of_two(info->plan.level[0].width) *
                     next_power_of_two(info->plan.level[0].height) * 2u > limit && info->policy.max_dim > 8) {
                info->policy.max_dim /= 2;
                result = tc_plan(&info->decoded, &info->policy, &info->plan);
            }
        }
    }
    if (result) {
        if (error) *error = result;
        return 0;
    }
    if (error) *error = TC_OK;
    return 1;
}

static void psp_5551(uint16_t value, uint8_t out[4])
{
    const uint32_t r = value & 31u;
    const uint32_t g = (value >> 5) & 31u;
    const uint32_t b = (value >> 10) & 31u;
    out[0] = (uint8_t)((r << 3) | (r >> 2));
    out[1] = (uint8_t)((g << 3) | (g >> 2));
    out[2] = (uint8_t)((b << 3) | (b >> 2));
    out[3] = (value & 0x8000u) ? 255u : 0u;
}

/* row_bytes = level->bytes / level->rows, checked and divided once by the caller (the ARM11 has no divide
   instruction: two library divisions per texel were most of a texture's decode) */
static int psp_texel_rgba(const RasterInfo *raster, const uint8_t *buffer, uint32_t row_bytes, uint32_t x, uint32_t y,
                          uint8_t out[4])
{
    const TcPspLevel *level = &raster->plan.level[0];
    if (x >= level->width || y >= level->height) return 0;
    const uint8_t *row = buffer + level->offset + (size_t)y * row_bytes;
    switch (raster->plan.psm) {
    case TC_GU_T8: {
        if (x >= level->bufw || raster->plan.clut_psm == TC_GU_NONE) return 0;
        const uint32_t index = row[x];
        const uint8_t *clut = buffer + raster->plan.clut_offset;
        if (raster->plan.clut_psm == TC_GU_8888) {
            memcpy(out, clut + index * 4u, 4u);
            return 1;
        }
        uint16_t value;
        memcpy(&value, clut + index * 2u, sizeof(value));
        psp_5551(value, out);
        return 1;
    }
    case TC_GU_T4: {
        if (x >= level->bufw || raster->plan.clut_psm == TC_GU_NONE) return 0;
        const uint8_t packed = row[x >> 1];
        const uint32_t index = (x & 1u) ? packed >> 4 : packed & 15u;
        const uint8_t *clut = buffer + raster->plan.clut_offset;
        if (raster->plan.clut_psm == TC_GU_8888) {
            memcpy(out, clut + index * 4u, 4u);
            return 1;
        }
        uint16_t value;
        memcpy(&value, clut + index * 2u, sizeof(value));
        psp_5551(value, out);
        return 1;
    }
    case TC_GU_8888:
        if ((size_t)x * 4u + 4u > row_bytes) return 0;
        memcpy(out, row + x * 4u, 4u);
        return 1;
    case TC_GU_5650: {
        if ((size_t)x * 2u + 2u > row_bytes) return 0;
        uint16_t value;
        memcpy(&value, row + x * 2u, sizeof(value));
        const uint32_t r = value & 31u, g = (value >> 5) & 63u, b = (value >> 11) & 31u;
        out[0] = (uint8_t)((r << 3) | (r >> 2));
        out[1] = (uint8_t)((g << 2) | (g >> 4));
        out[2] = (uint8_t)((b << 3) | (b >> 2));
        out[3] = 255u;
        return 1;
    }
    case TC_GU_5551: {
        if ((size_t)x * 2u + 2u > row_bytes) return 0;
        uint16_t value;
        memcpy(&value, row + x * 2u, sizeof(value));
        psp_5551(value, out);
        return 1;
    }
    case TC_GU_4444: {
        if ((size_t)x * 2u + 2u > row_bytes) return 0;
        uint16_t value;
        memcpy(&value, row + x * 2u, sizeof(value));
        out[0] = (uint8_t)((value & 15u) * 17u);
        out[1] = (uint8_t)(((value >> 4) & 15u) * 17u);
        out[2] = (uint8_t)(((value >> 8) & 15u) * 17u);
        out[3] = (uint8_t)(((value >> 12) & 15u) * 17u);
        return 1;
    }
    default:
        return 0;
    }
}

static int decode_to_texture(RasterInfo *raster, C3D_Tex *texture, int *alpha_class)
{
    uint8_t *destination = (uint8_t *)C3D_Tex2DGetImagePtr(texture, 0, NULL);
    if (!destination) return TC_ERR_ARG;
    const TcPspLevel *level = &raster->plan.level[0];
    if (texture->width && texture->height && (!level->rows || level->bytes % level->rows)) return TC_ERR_FORMAT;
    const uint32_t row_bytes = level->rows ? level->bytes / level->rows : 0u;
    /* hle_3ds_texture_texel_index per texel, with the tile row and the Morton bits of dy hoisted out of the x loop
       (the bits of x / dy from 8-entry tables): the same index; the profile's compact flag and the format too */
    static const uint8_t morton_x[8] = {0x00, 0x01, 0x04, 0x05, 0x10, 0x11, 0x14, 0x15};
    const int compact = HLE_3DS_COMPACT;
    const GPU_TEXCOLOR format = texture->fmt;
    const uint32_t tiles_x = texture->width >> 3;
    /* CLUT textures (most of the game's): every palette entry expanded and packed once, then one table lookup per
       texel. The same values as psp_texel_rgba + the packing below: taken only when no texel can fail (x < bufw for
       every clamped x) and every entry an index can select lies inside the decoded buffer (the per-texel path would
       read those same bytes). */
    const int clut_psm8 = raster->plan.psm == TC_GU_T8, clut_psm4 = raster->plan.psm == TC_GU_T4;
    const unsigned entries = clut_psm8 ? 256u : 16u, entry_bytes = raster->plan.clut_psm == TC_GU_8888 ? 4u : 2u;
    if (!HLE_3DS_TEXTURE_WHITE_DEBUG && (clut_psm8 || clut_psm4) && raster->plan.clut_psm != TC_GU_NONE &&
        level->width && level->height && level->width <= level->bufw &&
        (uint64_t)raster->plan.clut_offset + (uint64_t)entries * entry_bytes <= raster->plan.total_bytes) {
        uint32_t table[256];
        const uint8_t *clut = decode_buffer + raster->plan.clut_offset;
        for (unsigned i = 0; i < entries; ++i) {
            uint8_t color[4];
            if (entry_bytes == 4u) memcpy(color, clut + i * 4u, 4u);
            else {
                uint16_t value;
                memcpy(&value, clut + i * 2u, sizeof(value));
                psp_5551(value, color);
            }
            table[i] = compact ? (uint32_t)(format == GPU_RGB565 ? hle_3ds_pack_rgb565(color) :
                                            format == GPU_RGBA5551 ? hle_3ds_pack_rgba5551(color) :
                                                                     hle_3ds_pack_rgba4(color))
                               : (uint32_t)color[3] | (uint32_t)color[2] << 8 | (uint32_t)color[1] << 16 |
                                     (uint32_t)color[0] << 24;   /* the ABGR byte order below, little-endian */
        }
        for (uint32_t y = 0; y < texture->height; ++y) {
            const uint32_t source_y = y < level->height ? y : level->height - 1u;
            const uint8_t *row = decode_buffer + level->offset + (size_t)source_y * row_bytes;
            const uint32_t dy = texture->height - 1u - y;
            const uint32_t row_tile = (dy >> 3) * tiles_x, morton_y = (uint32_t)morton_x[dy & 7u] << 1;
            for (uint32_t x = 0; x < texture->width; ++x) {
                const uint32_t source_x = x < level->width ? x : level->width - 1u;
                const uint32_t ci = clut_psm8 ? row[source_x]
                                              : (source_x & 1u) ? (uint32_t)row[source_x >> 1] >> 4 : row[source_x >> 1] & 15u;
                const uint32_t index = (row_tile + (x >> 3)) * 64u + (morton_x[x & 7u] | morton_y);
                if (compact) { const uint16_t packed = (uint16_t)table[ci]; memcpy(destination + index * 2u, &packed, 2u); }
                else memcpy(destination + index * 4u, &table[ci], 4u);
            }
        }
    } else
    for (uint32_t y = 0; y < texture->height; ++y) {
        const uint32_t source_y = y < level->height ? y : level->height - 1u;
        const uint32_t dy = texture->height - 1u - y;
        const uint32_t row_tile = (dy >> 3) * tiles_x, morton_y = (uint32_t)morton_x[dy & 7u] << 1;
        for (uint32_t x = 0; x < texture->width; ++x) {
            const uint32_t source_x = x < level->width ? x : level->width - 1u;
            uint8_t color[4];
            if (!psp_texel_rgba(raster, decode_buffer, row_bytes, source_x, source_y, color)) return TC_ERR_FORMAT;
#if HLE_3DS_TEXTURE_WHITE_DEBUG
            /* Diagnostic-only: replace converted texels to prove texture fetch/binding. */
            color[0] = 255u;
            color[1] = 255u;
            color[2] = 255u;
            color[3] = 255u;
#endif
            const uint32_t index = (row_tile + (x >> 3)) * 64u + (morton_x[x & 7u] | morton_y);
            if (compact) {
                uint16_t packed = format == GPU_RGB565 ? hle_3ds_pack_rgb565(color) :
                    format == GPU_RGBA5551 ? hle_3ds_pack_rgba5551(color) : hle_3ds_pack_rgba4(color);
                memcpy(destination + index * 2u, &packed, sizeof(packed));
                continue;
            }
            const uint32_t offset = index * 4u;
            /* PICA GPU_RGBA8 image memory uses ABGR byte order (Epic REGTA's upload convention). */
            destination[offset + 0u] = color[3];
            destination[offset + 1u] = color[2];
            destination[offset + 2u] = color[1];
            destination[offset + 3u] = color[0];
        }
    }
    *alpha_class = raster->plan.alpha_class;
    ++decoded_count;
    if (level->width < raster->width || level->height < raster->height) ++scaled_count;
    if (decoded_count <= 8u) {
        LOG("Citro3D texture decoded %u: raster=%08x %ux%u fmt=%04x kind=%u psm=%u swz=%u -> %ux%u "
            "alpha=%u gpu_format=%u\n",
            decoded_count, raster->raster, raster->width, raster->height, raster->format, raster->decoded.kind,
            raster->plan.psm, raster->plan.swizzled, level->width, level->height, raster->plan.alpha_class,
            (unsigned)texture->fmt);
        hle_plat_log_flush();
    }
    return TC_OK;
}

static void slot_drop(TextureSlot *slot)
{
    if (!slot->valid) return;
    C3D_TexDelete(&slot->texture.tex);
    if (cache_bytes >= slot->bytes) cache_bytes -= slot->bytes;
    memset(slot, 0, sizeof(*slot));
}

/* A slot is busy while this frame uses it or while a submitted frame that used it may still be on the GPU. */
static int slot_busy(const TextureSlot *slot)
{
    return slot->pinned_frame == frame_serial || (int32_t)(slot->pinned_frame - gpu_done_serial) > 0;
}

static TextureSlot *find_slot(uint32_t raster, int overlay)
{
    const unsigned hint = ((raster >> 4) * 2654435761u ^ (unsigned)overlay * 0x9du) >> 20 & (TEX_HINT_SLOTS - 1u);
    const unsigned index = texture_hints[hint];
    if (slots && index && index <= HLE_3DS_TEX_SLOTS) {
        TextureSlot *slot = &slots[index - 1u];
        if (slot->valid && !slot->dirty && slot->texture.raster == raster && slot->overlay == overlay)
            return slot;
    }
    TextureSlot *stale = NULL;
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i)
        if (slots[i].valid && slots[i].texture.raster == raster && slots[i].overlay == overlay) {
            if (!slots[i].dirty) { texture_hints[hint] = (uint16_t)(i + 1u); return &slots[i]; }
            if (!stale) stale = &slots[i];
        }
    return stale;
}

static TextureSlot *choose_slot(void)
{
    TextureSlot *oldest = NULL;
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i) {
        if (!slots[i].valid) return &slots[i];
        if (slot_busy(&slots[i])) continue;
        if (!oldest || slots[i].last_use < oldest->last_use) oldest = &slots[i];
    }
    return oldest;
}

/* Byte-budget eviction must ignore empty slots; deleting an empty slot makes no progress. */
static TextureSlot *choose_victim(void)
{
    TextureSlot *oldest = NULL;
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i) {
        if (!slots[i].valid || slot_busy(&slots[i])) continue;
        if (!oldest || slots[i].last_use < oldest->last_use) oldest = &slots[i];
    }
    return oldest;
}

static int texture_prepare(uint32_t raster, int *alpha_class, int overlay)
{
    if (!hle_3ds_texture_init()) return 0;
    if (!HLE_3DS_COMPACT) overlay = 0;
    if (alpha_class) *alpha_class = 0;
    if (!raster) return 1;
    if (raster >= hle_ram_end || hle_ram_end - raster < 0x28u) {
        ++decode_failures; ++fail_bad_pointer; return 0;
    }

    const uint32_t pix = gw(raster + 0x04u), pal = gw(raster + 0x08u), opix = gw(raster + 0x24u);
    TextureSlot *slot = find_slot(raster, overlay);
    if (slot && !slot->dirty && slot->pix == pix && slot->pal == pal && slot->opix == opix &&
        slot->width == gw(raster + 0x0Cu) && slot->height == gw(raster + 0x10u) &&
        slot->depth == gw(raster + 0x14u) && slot->format == ((uint32_t)gb(raster + 0x23u) << 8)) {
        slot->last_use = ++use_clock;
        slot->pinned_frame = frame_serial;
        if (alpha_class) *alpha_class = slot->texture.alpha_class;
        return 1;
    }
    if (slot && slot_busy(slot)) {
        /* Batches in this frame still resolve by raster, so replacing their
           snapshot would change what they draw. A previous submitted frame,
           however, already holds the old GPU address and can coexist with a
           fresh slot until its completion fence retires the old one. */
        if (slot->pinned_frame == frame_serial) { ++decode_failures; ++fail_pinned_cache; return 0; }
        slot->dirty = 1;
        slot = NULL;
    }
    if (slot) slot_drop(slot);

    RasterInfo info;
    int error = 0;
    if (!raster_info(raster, &info, &error, overlay)) {
        ++decode_failures; ++fail_bad_packet;
        if (decode_failures <= 8u) {
            const uint32_t raster_pix = gw(raster + 0x04u);
            const uint32_t raster_pal = gw(raster + 0x08u);
            const uint32_t raster_opix = gw(raster + 0x24u);
            LOG("Citro3D texture packet rejected: raster=%08x %ux%u depth=%u fmt=%04x rc=%d\n",
                raster, gw(raster + 0x0Cu), gw(raster + 0x10u), gw(raster + 0x14u),
                (uint32_t)gb(raster + 0x23u) << 8, error);
            LOG("Citro3D texture reject detail: pix=%08x pal=%08x opix=%08x ram_end=%08x\n",
                raster_pix, raster_pal, raster_opix, hle_ram_end);
            hle_plat_log_flush();
        }
        return 0;
    }

    const uint32_t texture_width = next_power_of_two(info.plan.level[0].width);
    const uint32_t texture_height = next_power_of_two(info.plan.level[0].height);
    const size_t bytes = (size_t)texture_width * texture_height * (HLE_3DS_COMPACT ? 2u : 4u);
    if (!texture_width || !texture_height || bytes > HLE_3DS_TEX_MAX_BYTES) {
        ++decode_failures; ++fail_oversize; return 0;
    }

    while (cache_bytes + bytes > HLE_3DS_TEX_MAX_BYTES) {
        const size_t bytes_before = cache_bytes;
        TextureSlot *victim = choose_victim();
        if (!victim) { ++decode_failures; ++fail_pinned_cache; return 0; }
        slot_drop(victim);
        if (cache_bytes >= bytes_before) { ++decode_failures; ++fail_pinned_cache; return 0; }
    }
    slot = choose_slot();
    if (!slot) { ++decode_failures; ++fail_no_slot; return 0; }
    if (slot->valid) slot_drop(slot);
    const unsigned stage_before = hle_3ds_stage;
    hle_3ds_stage = 10;
    const uint64_t decode_t0 = svcGetSystemTick();
    error = info.plan.total_bytes > decode_buffer_bytes ? TC_ERR_SIZE :
        tc_convert(&info.decoded, &info.policy, &info.plan, decode_buffer, decode_buffer_bytes);
    if (error) { ++decode_failures; ++fail_convert; return 0; }
    const GPU_TEXCOLOR gpu_format = !HLE_3DS_COMPACT ? GPU_RGBA8 :
        info.plan.alpha_class == TC_ALPHA_OPAQUE ? GPU_RGB565 :
        info.plan.alpha_class == TC_ALPHA_CUTOUT ? GPU_RGBA5551 : GPU_RGBA4;
    if (!C3D_TexInit(&slot->texture.tex, (u16)texture_width, (u16)texture_height, gpu_format)) {
        ++decode_failures; ++fail_tex_init;
        return 0;
    }
    int alpha = 0;
    error = decode_to_texture(&info, &slot->texture.tex, &alpha);
    decode_ticks += svcGetSystemTick() - decode_t0;
    hle_3ds_stage = stage_before;
    if (error) {
        C3D_TexDelete(&slot->texture.tex);
        memset(slot, 0, sizeof(*slot));
        ++decode_failures; ++fail_convert;
        if (decode_failures <= 8u) {
            LOG("Citro3D texture conversion failed: raster=%08x rc=%d\n", raster, error);
            hle_plat_log_flush();
        }
        return 0;
    }
    C3D_TexFlush(&slot->texture.tex);
    slot->texture.raster = raster;
    slot->texture.image_width = info.plan.level[0].width;
    slot->texture.image_height = info.plan.level[0].height;
    slot->texture.uv_scale_u = (float)info.plan.level[0].width / (float)texture_width;
    slot->texture.uv_scale_v = (float)info.plan.level[0].height / (float)texture_height;
    slot->texture.alpha_class = (uint8_t)alpha;
    slot->pix = info.pix;
    slot->pal = info.pal;
    slot->opix = info.opix;
    slot->width = info.width; slot->height = info.height; slot->depth = info.depth; slot->format = info.format;
    slot->overlay = (uint8_t)overlay;
    slot->bytes = bytes;
    slot->last_use = ++use_clock;
    slot->pinned_frame = frame_serial;
    slot->valid = 1;
    cache_bytes += bytes;
    if (cache_bytes > cache_peak_bytes) cache_peak_bytes = cache_bytes;
    if (alpha_class) *alpha_class = alpha;
    return 1;
}

const Hle3dsTexture *hle_3ds_texture_get(uint32_t raster)
{
    TextureSlot *slot = find_slot(raster, 0);
    if (!slot) return NULL;
    slot->last_use = ++use_clock;
    return &slot->texture;
}

int hle_3ds_texture_prepare(uint32_t raster, int *alpha_class) { return texture_prepare(raster, alpha_class, 0); }
int hle_3ds_texture_prepare_2d(uint32_t raster) { return texture_prepare(raster, NULL, 1); }
const Hle3dsTexture *hle_3ds_texture_get_2d(uint32_t raster)
{
    TextureSlot *slot = find_slot(raster, HLE_3DS_COMPACT ? 1 : 0);
    if (!slot) return NULL;
    slot->last_use = ++use_clock;
    return &slot->texture;
}

void hle_3ds_texture_frame_reset(void)
{
    ++frame_serial;
}

/* Called once the previous frame has finished on the GPU (right after C3D_FrameBegin returns). */
void hle_3ds_texture_gpu_synced(void)
{
    gpu_done_serial = frame_serial - 1u;
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i)
        if (slots[i].valid && slots[i].dirty && !slot_busy(&slots[i])) slot_drop(&slots[i]);
}

void hle_3ds_texture_forget(uint32_t raster)
{
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i) {
        TextureSlot *slot = &slots[i];
        if (!slot->valid || slot->texture.raster != raster) continue;
        slot->dirty = 1;
        ++invalidated_count;
        /* Keep the old snapshot for batches that already reference it. New prepare calls must not reuse it. */
        if (!slot_busy(slot)) slot_drop(slot);
    }
}

void hle_3ds_texture_report(unsigned frame)
{
    unsigned valid = 0, pinned = 0;
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i) {
        if (!slots[i].valid) continue;
        ++valid;
        if (slots[i].pinned_frame == frame_serial) ++pinned;
    }
    LOG("Citro3D texture pressure frame %u: slots=%u/%u pinned=%u cache=%u/%u KiB peak=%u KiB linear_free=%u KiB ",
        frame, valid, HLE_3DS_TEX_SLOTS, pinned,
        (unsigned)(cache_bytes / 1024u), (unsigned)(HLE_3DS_TEX_MAX_BYTES / 1024u),
        (unsigned)(cache_peak_bytes / 1024u), (unsigned)(linearSpaceFree() / 1024u));
    LOG("decoded=%u failures=%u badptr=%u badpacket=%u oversize=%u pinned_fail=%u noslot=%u texinit=%u convert=%u scaled=%u invalidated=%u\n",
        decoded_count, decode_failures, fail_bad_pointer, fail_bad_packet, fail_oversize,
        fail_pinned_cache, fail_no_slot, fail_tex_init, fail_convert, scaled_count, invalidated_count);
    LOG("Citro3D texture decode time: %.1f ms since the last pressure line\n",
        (double)decode_ticks * 1000.0 / (double)SYSCLOCK_ARM11);
    decode_ticks = 0;
}

void hle_3ds_texture_shutdown(void)
{
    for (unsigned i = 0; slots && i < HLE_3DS_TEX_SLOTS; ++i) slot_drop(&slots[i]);
    free(slots); slots=NULL; free(decode_buffer); decode_buffer=NULL;
    cache_bytes = 0;
    LOG("Citro3D texture cache: decoded=%u failures=%u\n", decoded_count, decode_failures);
}
