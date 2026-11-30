/* Two independent SameBoy instances connected at the serial data pins.
 * See test_link_match.py for the build command and scripted controller input. */
#include <stdbool.h>
#include <stdint.h>
#include "Core/gb.h"

static GB_gameboy_t game[2];
static uint32_t pixels[2][160 * 144];
static uint64_t cycles[2], deadline;
static bool outgoing[2], connected;
static uint32_t edges[2];

static uint32_t rgb(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b)
{
    (void)gb;
    return 0xff000000u | (uint32_t)b << 16 | (uint32_t)g << 8 | r;
}

static void bit_start(GB_gameboy_t *gb, bool value)
{
    outgoing[gb == &game[1]] = value;
}

static bool bit_end(GB_gameboy_t *gb)
{
    unsigned side = gb == &game[1];
    ++edges[side];
    if (!connected) return true;
    GB_gameboy_t *peer = &game[1 - side];
    bool value = GB_serial_get_data_bit(peer);
    GB_serial_set_data_bit(peer, outgoing[side]);
    return value;
}

int pair_start(const char *rom, const char *boot)
{
    deadline = 0;
    connected = true;
    for (unsigned i = 0; i < 2; ++i) {
        cycles[i] = edges[i] = 0;
        outgoing[i] = true;
        GB_init(&game[i], GB_MODEL_CGB_E);
        GB_set_pixels_output(&game[i], pixels[i]);
        GB_set_rgb_encode_callback(&game[i], rgb);
        GB_set_turbo_mode(&game[i], true, true);
        GB_set_serial_transfer_bit_start_callback(&game[i], bit_start);
        GB_set_serial_transfer_bit_end_callback(&game[i], bit_end);
        if (GB_load_boot_rom(&game[i], boot) || GB_load_rom(&game[i], rom)) return 1;
    }
    /* Independent handhelds enter VBlank at different points. Start their
     * LCDs half a frame apart before running equal lengths of wall time. */
    unsigned head_start = 0;
    while (head_start < 70224) head_start += GB_run(&game[0]);
    return 0;
}

void pair_frames(unsigned mask0, unsigned mask1, unsigned frames)
{
    GB_set_key_mask(&game[0], mask0);
    GB_set_key_mask(&game[1], mask1);
    /* GB_run reports 8 MHz ticks for both normal and double-speed CPUs. */
    deadline += (uint64_t)frames * 140448;
    while (cycles[0] < deadline || cycles[1] < deadline) {
        unsigned side = cycles[0] > cycles[1];
        cycles[side] += GB_run(&game[side]);
    }
}

const uint32_t *pair_pixels(unsigned side) { return pixels[side]; }

uint32_t pair_gray(unsigned side, unsigned shade)
{
    /* Use the same RGB555 conversion and display correction as the LCD. */
    return GB_convert_rgb15(&game[side], shade | (shade << 5) | (shade << 10), false);
}

/* First displayed background tile for a cell, with its CGB VRAM-bank bit.
 * Reading the tilemap also identifies the wave when a hatch and a flame
 * change in successive LCD frames. This never reads or writes game RAM. */
unsigned pair_tile(unsigned side, unsigned cell)
{
    size_t length;
    uint16_t bank;
    const uint8_t *vram = GB_get_direct_access(&game[side], GB_DIRECT_ACCESS_VRAM, &length, &bank);
    unsigned offset = 0x1800 + cell / 9 * 64 + cell % 9 * 2;
    if (length < 0x4000) return 0;
    return vram[offset] | ((vram[offset + 0x2000] & 8) ? 0x100 : 0);
}

uint32_t pair_clock_edges(unsigned side) { return edges[side]; }
void pair_connect(bool on) { connected = on; }
void pair_stop(void) { GB_free(&game[0]); GB_free(&game[1]); }
