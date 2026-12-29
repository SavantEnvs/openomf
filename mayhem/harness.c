// One libFuzzer harness per untrusted-data parser of OpenOMF, selected at compile time with
// -DFUZZ_<NAME>. The path-based sd_*_load() loaders get the input as a temporary file (their real
// entry point); memory-based entry points get the bytes directly. A loader that reports an error
// means "not a valid file": the input is rejected (-1) so it is not kept in the corpus.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "formats/af.h"
#include "formats/altpal.h"
#include "formats/bk.h"
#include "formats/chr.h"
#include "formats/error.h"
#include "formats/fonts.h"
#include "formats/internal/memreader.h"
#include "formats/language.h"
#include "formats/palette.h"
#include "formats/pcx.h"
#include "formats/pic.h"
#include "formats/pilot.h"
#include "formats/rec.h"
#include "formats/score.h"
#include "formats/script.h"
#include "formats/setup.h"
#include "formats/sounds.h"
#include "formats/tournament.h"
#include "game/gui/text/enums.h"
#include "game/gui/text/text_layout.h"
#include "game/utils/serial.h"
#include "game/utils/settings.h"
#include "resources/fonts.h"
#include "resources/resource_paths.h"
#include "utils/config.h"
#include <confuse.h>
#include "utils/allocator.h"
#include "utils/log.h"
#include "utils/path.h"
#include "formats/vga_image.h"
#include "utils/str.h"

#define PILOT_BLOCK_LENGTH 428 // same value as src/formats/pilot.c:12 (private there)

#if defined(FUZZ_REC) || defined(FUZZ_AF) || defined(FUZZ_BK) || defined(FUZZ_TRN) || defined(FUZZ_CHR) ||           \
    defined(FUZZ_PIC) || defined(FUZZ_PCX) || defined(FUZZ_PCXFONT) || defined(FUZZ_SOUNDS) ||                      \
    defined(FUZZ_LANGUAGE) || defined(FUZZ_SCORE) || defined(FUZZ_SETUP) || defined(FUZZ_FONT) ||                   \
    defined(FUZZ_ALTPAL) || defined(FUZZ_GIMP) || defined(FUZZ_CONF)
#define FILE_TARGET 1
#endif

#ifdef FILE_TARGET
// The basename must stay short: sd_tournament_load copies it into a char[14] (tournament.h filename),
// as the game does with names like "ARENA0.TRN", and aborts on a longer one.
// Writes the input to a fresh temp file in $TMPDIR (default /tmp); returns 0 on success.
static int stage(const uint8_t *data, size_t size, char *name, size_t name_len) {
    const char *dir = getenv("TMPDIR");
    snprintf(name, name_len, "%s/omf-XXXXXX", dir && *dir ? dir : "/tmp");
    int fd = mkstemp(name);
    if(fd < 0) {
        return -1;
    }
    size_t off = 0;
    while(off < size) {
        ssize_t n = write(fd, data + off, size - off);
        if(n <= 0) {
            close(fd);
            unlink(name);
            return -1;
        }
        off += (size_t)n;
    }
    close(fd);
    return 0;
}
#endif

// The engine calls log_init() at start-up; the loaders log through it and assert it exists.
#if defined(FUZZ_CONF)
// Not declared in config.h; config.c:50 defines it with external linkage.
int conf_init_internal(const char *filename);
extern cfg_t *cfg;
#endif

#if defined(FUZZ_TEXTLAYOUT)
// A fixed bitmap font with 224 glyphs (' '..0xFF, like fonts.c font_load: 224 surfaces, glyph index
// = char - ' '), of varying widths and no pixel data (layout only reads w/h). Built once, read-only.
static font layout_font;
#endif

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc;
    (void)argv;
    log_init();
    log_set_level(LOG_ERROR);
#if defined(FUZZ_TEXTLAYOUT)
    memset(&layout_font, 0, sizeof(layout_font));
    vector_create(&layout_font.surfaces, sizeof(surface));
    for(int i = 0; i < 224; i++) {
        surface *s = vector_append_ptr(&layout_font.surfaces);
        memset(s, 0, sizeof(*s));
        s->w = 3 + (i * 5) % 7;
        s->h = 8;
    }
    layout_font.w = 8;
    layout_font.h = 8;
    layout_font.size = FONT_BIG;
#elif defined(FUZZ_CHR)
    // sd_chr_load() reads the tournament (trn_load) and its pictures from the game's resource directory,
    // as the game does. That directory is a read-only fixture set (mayhem/chr_resources: a tournament
    // ARENA0.TRN with 3 enemies and a PILOTS.PIC with 2 photos, both built with the project's own
    // sd_tournament/sd_pic code), found through the project's own OPENOMF_RESOURCE_PATH lookup.
    const char *tmp = getenv("TMPDIR");
    setenv("OPENOMF_STATE_PATH", tmp && *tmp ? tmp : "/tmp", 0);
    setenv("OPENOMF_CONFIG_PATH", tmp && *tmp ? tmp : "/tmp", 0);
    setenv("OPENOMF_RESOURCE_PATH", CHR_RESOURCE_DIR, 0);
    if(!resource_path_init()) {
        fprintf(stderr, "fuzz_chr: resource_path_init() failed for %s\n", getenv("OPENOMF_RESOURCE_PATH"));
        abort();
    }
#elif defined(FUZZ_CONF)
    // settings_init() registers every option and parses an (empty, temporary) config file once.
    char init_name[4096];
    const char *dir = getenv("TMPDIR");
    snprintf(init_name, sizeof(init_name), "%s/omf-XXXXXX", dir && *dir ? dir : "/tmp");
    int fd = mkstemp(init_name);
    if(fd < 0) {
        return 0;
    }
    close(fd);
    settings_init(init_name);
    cfg_free(cfg);
    cfg = NULL;
    unlink(init_name);
#endif
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
#ifdef FILE_TARGET
    char name[4096];
    if(stage(data, size, name, sizeof(name)) != 0) {
        return 0;
    }
    path p;
    path_from_c(&p, name);
    int ret = SD_SUCCESS;
#endif

#if defined(FUZZ_REC)
    sd_rec_file f;
    sd_rec_create(&f);
    ret = sd_rec_load(&f, &p);
    sd_rec_free(&f);
#elif defined(FUZZ_AF)
    sd_af_file f;
    sd_af_create(&f);
    ret = sd_af_load(&f, &p);
    sd_af_free(&f);
#elif defined(FUZZ_BK)
    // A BK file starts with a 9-byte header (id, unknown, width, height: formats/bk.c sd_bk_load);
    // with fewer bytes there is no header to parse and sd_bk_load would read a width/height of 0.
    if(size < 9) {
        unlink(name);
        return -1;
    }
    sd_bk_file f;
    sd_bk_create(&f);
    ret = sd_bk_load(&f, &p);
    sd_bk_free(&f);
#elif defined(FUZZ_TRN)
    sd_tournament_file f;
    sd_tournament_create(&f);
    ret = sd_tournament_load(&f, &p);
    sd_tournament_free(&f);
#elif defined(FUZZ_CHR)
    sd_chr_file f;
    sd_chr_create(&f);
    ret = sd_chr_load(&f, &p);
    if(ret == SD_SUCCESS) { // on error sd_chr_load releases everything itself (chr.c error_1/error_2)
        sd_chr_free(&f);
    }
#elif defined(FUZZ_PIC)
    sd_pic_file f;
    sd_pic_create(&f);
    ret = sd_pic_load(&f, &p);
    sd_pic_free(&f);
#elif defined(FUZZ_PCX)
    pcx_file f;
    memset(&f, 0, sizeof(f));
    ret = pcx_load(&f, &p);
    if(ret == SD_SUCCESS) {
        pcx_free(&f);
    }
#elif defined(FUZZ_PCXFONT)
    pcx_font f;
    memset(&f, 0, sizeof(f));
    ret = pcx_load_font(&f, &p);
    if(ret == SD_SUCCESS) {
        // As resources/fonts.c pcx_font_load() does: decode every glyph into a width x glyph_height image.
        for(int i = 0; i < f.glyph_count; i++) {
            sd_vga_image img;
            if(sd_vga_image_create(&img, f.glyphs[i].width, f.glyph_height) == SD_SUCCESS) {
                pcx_font_decode(&f, &img, i, 1);
                sd_vga_image_free(&img);
            }
        }
        pcx_font_free(&f);
    }
#elif defined(FUZZ_SOUNDS)
    sd_sound_file f;
    sd_sounds_create(&f);
    ret = sd_sounds_load(&f, &p);
    sd_sounds_free(&f);
#elif defined(FUZZ_LANGUAGE)
    sd_language f;
    sd_language_create(&f);
    ret = sd_language_load(&f, &p, true);
    sd_language_free(&f);
#elif defined(FUZZ_SCORE)
    sd_score f;
    sd_score_create(&f);
    ret = sd_score_load(&f, &p);
    sd_score_free(&f);
#elif defined(FUZZ_SETUP)
    sd_setup_file f;
    sd_setup_create(&f);
    ret = sd_setup_load(&f, &p);
    sd_setup_free(&f);
#elif defined(FUZZ_FONT)
    sd_font f;
    sd_font_create(&f);
    ret = sd_font_load(&f, &p, 8); // GRAPHCHR.DAT is 8 pixels high (CHRSMAL.DAT: 6)
    if(ret == SD_SUCCESS) {
        // As resources/fonts.c font_load() does: decode all 224 glyphs into a font_h x font_h image.
        sd_vga_image img;
        if(sd_vga_image_create(&img, 8, 8) == SD_SUCCESS) {
            for(int i = 0; i < 224; i++) {
                sd_font_decode(&f, &img, i, 1);
            }
            sd_vga_image_free(&img);
        }
    }
    sd_font_free(&f);
#elif defined(FUZZ_ALTPAL)
    altpal_file f;
    altpal_create(&f);
    ret = altpals_load(&f, &p);
    altpal_free(&f);
#elif defined(FUZZ_GIMP)
    vga_palette pal;
    memset(&pal, 0, sizeof(pal));
    ret = palette_from_gimp_palette(&pal, &p);
#elif defined(FUZZ_SCRIPT)
    // Animation string: the parser takes a NUL-terminated C string.
    char *s = omf_calloc(size + 1, 1);
    memcpy(s, data, size);
    script sc;
    script_create(&sc);
    int invalid_pos = 0;
    int ret = script_decode(&sc, s, &invalid_pos);
    if(ret == SD_SUCCESS) {
        str out;
        str_create(&out);
        script_encode(&sc, &out);
        str_free(&out);
    }
    script_free(&sc);
    omf_free(s);
    return ret == SD_SUCCESS ? 0 : -1;
#elif defined(FUZZ_SERIAL)
    // Netplay / save-game serial reader: the first byte of each step picks the read, as the ctrl
    // event code does with its own fields.
    serial s;
    serial_create_from(&s, (const char *)data, size);
    while(s.rpos < s.wpos) {
        uint8_t op = serial_read_uint8(&s) % 9;
        switch(op) {
            case 0: (void)serial_read_int8(&s); break;
            case 1: (void)serial_read_int16(&s); break;
            case 2: (void)serial_read_uint16(&s); break;
            case 3: (void)serial_read_int32(&s); break;
            case 4: (void)serial_read_uint32(&s); break;
            case 5: (void)serial_read_float(&s); break;
            case 6: {
                str dst;
                str_create(&dst);
                serial_read_str(&s, &dst);
                str_free(&dst);
                break;
            }
            case 7: {
                uint8_t sel = s.rpos < s.wpos ? serial_read_uint8(&s) : 0;
                uint8_t buf[64];
                serial_read_bytes(&s, buf, 1 + (sel % sizeof(buf)));
                break;
            }
            default: {
                serial c;
                serial_copy(&c, &s);
                serial_free(&c);
                break;
            }
        }
    }
    serial_free(&s);
    return 0;
#elif defined(FUZZ_PILOT)
    // The pilot record is embedded in PIC/TRN/CHR files as a memory block. Callers (sd_pilot_load,
    // formats/pilot.c) hand it a block of exactly PILOT_BLOCK_LENGTH bytes and the memread_* helpers
    // do not bounds-check, so a shorter block is not a valid call.
    if(size < PILOT_BLOCK_LENGTH) {
        return -1;
    }
    char *buf = omf_calloc(size + 1, 1);
    memcpy(buf, data, size);
    memreader *mr = memreader_open(buf, (long)size);
    sd_pilot pilot;
    sd_pilot_create(&pilot);
    sd_pilot_load_from_mem(mr, &pilot);
    sd_pilot_free(&pilot);
    memreader_close(mr);
    omf_free(buf);
    return 0;
#elif defined(FUZZ_TEXTLAYOUT)
    // Text markup/layout (game/gui/text/text_layout.c): the string-to-glyph-layout step the GUI
    // runs for every label, menu entry and language string. The first 14 bytes pick the layout
    // parameters (missing bytes read as 0), the rest is the text.
    uint8_t hdr[14] = {0};
    memcpy(hdr, data, size < sizeof(hdr) ? size : sizeof(hdr));
    const uint8_t *txt = size > sizeof(hdr) ? data + sizeof(hdr) : data + size;
    size_t txt_len = size > sizeof(hdr) ? size - sizeof(hdr) : 0;
    char *s = omf_calloc(txt_len + 1, 1);
    memcpy(s, txt, txt_len);
    str buf;
    str_from_c(&buf, s);
    text_margin margin = {hdr[10], hdr[11], hdr[12], hdr[13]};
    text_layout layout;
    text_layout_create(&layout);
    text_layout_compute(&layout, &buf, &layout_font, (uint16_t)(hdr[0] | hdr[1] << 8), (uint16_t)(hdr[2] | hdr[3] << 8),
                        (text_vertical_align)(hdr[4] % 3), (text_horizontal_align)(hdr[5] % 3), margin,
                        (text_row_direction)(hdr[6] % 2), hdr[7], hdr[8], hdr[9] & 1);
    text_layout_free(&layout);
    str_free(&buf);
    omf_free(s);
    return 0;
#elif defined(FUZZ_CONF)
    // Config file (libconfuse via utils/config.c): the options are registered once by settings_init()
    // (LLVMFuzzerInitialize); each input is parsed with conf_init_internal(), the parse step conf_init()
    // runs first, and the values are then read out into the settings struct and written back.
    // conf_init() itself is not called: on a rejected file it parses a second time and overwrites the
    // global cfg without freeing the first (config.c:65-72), a ~38 KB leak per rejected input that
    // would take the target to the 2 GB RSS limit within a minute. Every field of the settings struct
    // is overwritten by settings_load(), and cfg is freed below, so no state survives an input.
    ret = conf_init_internal(name);
    if(ret == 0) {
        settings_load();
        ret = conf_write_config(name);
    }
    cfg_free(cfg);
    cfg = NULL;
#elif defined(FUZZ_PNG)
    // Mod/menu images: paletted PNG from memory (two-pass: size, then pixels), as the mod manager does.
    sd_vga_image img;
    vga_palette pal;
    memset(&pal, 0, sizeof(pal));
    int ret = sd_vga_image_from_png_in_memory(&img, data, size, true, &pal);
    if(ret == SD_SUCCESS) {
        sd_vga_image_free(&img);
    }
    return ret == SD_SUCCESS ? 0 : -1;
#else
#error "define one FUZZ_<NAME>"
#endif

#ifdef FILE_TARGET
    unlink(name);
    return ret == SD_SUCCESS ? 0 : -1;
#endif
}
