#include "hal/hal_audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

struct hal_audio {
    FILE *fp;
    int sample_rate;
    int channels;
    int bits_per_sample;
    uint32_t data_size;
};

static void write_le16(FILE *fp, uint16_t v) {
    fputc(v & 0xFF, fp);
    fputc((v >> 8) & 0xFF, fp);
}

static void write_le32(FILE *fp, uint32_t v) {
    fputc(v & 0xFF, fp);
    fputc((v >> 8) & 0xFF, fp);
    fputc((v >> 16) & 0xFF, fp);
    fputc((v >> 24) & 0xFF, fp);
}

static void write_wav_header(hal_audio_t *audio) {
    uint32_t byte_rate = (uint32_t)audio->sample_rate * audio->channels * (audio->bits_per_sample / 8);
    uint16_t block_align = (uint16_t)(audio->channels * (audio->bits_per_sample / 8));

    fwrite("RIFF", 1, 4, audio->fp);
    write_le32(audio->fp, 36 + audio->data_size);
    fwrite("WAVE", 1, 4, audio->fp);

    fwrite("fmt ", 1, 4, audio->fp);
    write_le32(audio->fp, 16);
    write_le16(audio->fp, 1);
    write_le16(audio->fp, (uint16_t)audio->channels);
    write_le32(audio->fp, (uint32_t)audio->sample_rate);
    write_le32(audio->fp, byte_rate);
    write_le16(audio->fp, block_align);
    write_le16(audio->fp, (uint16_t)audio->bits_per_sample);

    fwrite("data", 1, 4, audio->fp);
    write_le32(audio->fp, audio->data_size);
}

static hal_audio_t *hal_audio_open_internal(int sample_rate, int channels, int bits_per_sample, const char *filename) {
    hal_audio_t *audio = (hal_audio_t *)calloc(1, sizeof(hal_audio_t));
    if (!audio) return NULL;

    audio->sample_rate = sample_rate;
    audio->channels = channels;
    audio->bits_per_sample = bits_per_sample;
    audio->data_size = 0;

    audio->fp = fopen(filename, "wb");
    if (!audio->fp) { free(audio); return NULL; }

    fseek(audio->fp, 44, SEEK_SET);
    return audio;
}

hal_audio_t *hal_audio_open(int sample_rate, int channels, int bits_per_sample) {
    return hal_audio_open_internal(sample_rate, channels, bits_per_sample, "output.wav");
}

hal_audio_t *hal_audio_open_file(int sample_rate, int channels, int bits_per_sample, const char *filename) {
    return hal_audio_open_internal(sample_rate, channels, bits_per_sample, filename);
}

int hal_audio_write(hal_audio_t *audio, const int16_t *data, size_t frames) {
    if (!audio || !audio->fp) return -1;
    size_t samples = frames * audio->channels;
    size_t written = fwrite(data, sizeof(int16_t), samples, audio->fp);
    audio->data_size += (uint32_t)(written * sizeof(int16_t));
    return (int)written;
}

void hal_audio_close(hal_audio_t *audio) {
    if (!audio) return;
    if (audio->fp) {
        fseek(audio->fp, 0, SEEK_SET);
        write_wav_header(audio);
        fclose(audio->fp);
    }
    free(audio);
}
