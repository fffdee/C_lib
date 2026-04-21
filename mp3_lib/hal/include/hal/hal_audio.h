#ifndef HAL_AUDIO_H
#define HAL_AUDIO_H

#include <stddef.h>
#include <stdint.h>

typedef struct hal_audio hal_audio_t;

hal_audio_t *hal_audio_open(int sample_rate, int channels, int bits_per_sample);
hal_audio_t *hal_audio_open_file(int sample_rate, int channels, int bits_per_sample, const char *filename);
int hal_audio_write(hal_audio_t *audio, const int16_t *data, size_t frames);
void hal_audio_close(hal_audio_t *audio);

#endif
