// Engine-side symbols that the data-format loaders reference but that live in the SDL/game
// layer (video/vga_state.c pulls in the whole game state; modmanager.c needs zip + settings).
// The harnesses run the loaders without a running engine and without any installed mod, so:
//  - the "set base palette" calls (global VGA state, used only when a palette is shown) are no-ops;
//  - modmanager_* report "no mod active", which is what the real functions return with no mods installed.
#include "resources/modmanager.h"
#include "video/vga_state.h"

void vga_state_set_base_palette_from_range(const vga_palette *src, vga_index dst_start, vga_index src_start,
                                           vga_index count) {
    (void)src;
    (void)dst_start;
    (void)src_start;
    (void)count;
}

void vga_state_set_base_palette_index(vga_index index, const vga_color *color) {
    (void)index;
    (void)color;
}

bool modmanager_get_player_pics(sd_pic_file *pic) {
    (void)pic;
    return false;
}

bool modmanager_get_tournament_mod(const char *tournament_name, sd_tournament_file *tourn_data) {
    (void)tournament_name;
    (void)tourn_data;
    return false;
}
