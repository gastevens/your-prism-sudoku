#ifndef PRISM_PAGE_H
#define PRISM_PAGE_H

#include <gb/gb.h>
#include <gb/cgb.h>

/* Keep image upload in the same bank as its ROM pointers. */
static void prism_load_page(uint8_t count, const uint8_t *tiles,
                            const uint8_t *map, const uint8_t *attributes) {
    VBK_REG = 0;
    set_bkg_data(0, count, tiles);
    VBK_REG = 1;
    set_bkg_tiles(0, 0, 20, 18, attributes);
    VBK_REG = 0;
    set_bkg_tiles(0, 0, 20, 18, map);
}

#endif
