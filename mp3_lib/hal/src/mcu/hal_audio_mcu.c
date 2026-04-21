#include "hal/hal_audio.h"

struct hal_audio {
    int dummy;
};

hal_audio_t *hal_audio_open(int sample_rate, int channels, int bits_per_sample) { return NULL; }
hal_audio_t *hal_audio_open_file(int sample_rate, int channels, int bits_per_sample, const char *filename) { return NULL; }
int hal_audio_write(hal_audio_t *audio, const int16_t *data, size_t frames) { return -1; }
void hal_audio_close(hal_audio_t *audio) {}
