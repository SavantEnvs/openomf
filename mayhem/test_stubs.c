// Stand-ins for the engine pieces the extra upstream unit suites (text markup, sound tracker) link
// against but never exercise. Compiled into the unit-test runner only (build.sh section 2), never into a
// fuzz target.
//  - text.c draws glyphs through the renderer (video_draw_full); the markup tests only build documents.
//  - audio_sources.c references the opus and PSM music loaders (libopusfile, libxmp) and the mod manager's
//    music lookup; the sound tracker test selects AUDIO_SOURCES_NULL, so none of them is reached. They
//    report "nothing loaded" / "no mod music", as the real ones do for a missing file.
#include "audio/music_sources/opus_source.h"
#include "audio/music_sources/psm_source.h"
#include "resources/modmanager.h"
#include "video/video.h"

void video_draw_full(const surface *src_surface, int x, int y, int w, int h, int remap_offset, int remap_rounds,
                     int palette_offset, int palette_limit, int opacity, unsigned int flip_mode, unsigned int options) {
    (void)src_surface; (void)x; (void)y; (void)w; (void)h; (void)remap_offset; (void)remap_rounds;
    (void)palette_offset; (void)palette_limit; (void)opacity; (void)flip_mode; (void)options;
}

bool opus_load_memory(music_source *src, int channels, int sample_rate, const unsigned char *buffer, size_t buflen) {
    (void)src; (void)channels; (void)sample_rate; (void)buffer; (void)buflen;
    return false;
}

bool psm_load(music_source *src, int channels, int sample_rate, int resampler, const char *file) {
    (void)src; (void)channels; (void)sample_rate; (void)resampler; (void)file;
    return false;
}

unsigned int modmanager_count_music(str *name) {
    (void)name;
    return 0;
}

bool modmanager_get_music(str *name, unsigned int index, unsigned char **buf, size_t *buflen) {
    (void)name; (void)index; (void)buf; (void)buflen;
    return false;
}
