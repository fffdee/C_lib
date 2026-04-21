#ifndef MP3_CODEC_H
#define MP3_CODEC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MP3_CODEC_OK          0
#define MP3_CODEC_ERR_PARAM  -1
#define MP3_CODEC_ERR_MEMORY -2
#define MP3_CODEC_ERR_IO     -3
#define MP3_CODEC_ERR_FORMAT -4
#define MP3_CODEC_ERR_ENCODE -5
#define MP3_CODEC_ERR_DECODE -6

typedef struct {
    int sample_rate;
    int channels;
    int bitrate;
} mp3_encoder_config_t;

typedef struct mp3_encoder mp3_encoder_t;

typedef struct {
    int sample_rate;
    int channels;
    int layer;
    int avg_bitrate_kbps;
    size_t samples;
} mp3_decoder_info_t;

typedef struct mp3_decoder mp3_decoder_t;

typedef void (*mp3_encode_output_cb)(const uint8_t *data, size_t size, void *user_data);
typedef void (*mp3_decode_output_cb)(const int16_t *pcm, size_t frames, const mp3_decoder_info_t *info, void *user_data);

mp3_encoder_t *mp3_encoder_create(const mp3_encoder_config_t *config);
int mp3_encoder_encode_interleaved(mp3_encoder_t *enc, const int16_t *pcm, int frames, mp3_encode_output_cb output_cb, void *user_data);
int mp3_encoder_flush(mp3_encoder_t *enc, mp3_encode_output_cb output_cb, void *user_data);
int mp3_encoder_get_samples_per_frame(const mp3_encoder_t *enc);
void mp3_encoder_destroy(mp3_encoder_t *enc);

int mp3_encode_file(const char *wav_path, const char *mp3_path, const mp3_encoder_config_t *config);

mp3_decoder_t *mp3_decoder_create(void);
int mp3_decoder_decode_frame(mp3_decoder_t *dec, const uint8_t *mp3_data, size_t mp3_size, int *bytes_consumed, mp3_decode_output_cb output_cb, void *user_data);
void mp3_decoder_reset(mp3_decoder_t *dec);
void mp3_decoder_destroy(mp3_decoder_t *dec);

int mp3_decode_file(const char *mp3_path, const char *wav_path, mp3_decoder_info_t *info);

#ifdef __cplusplus
}
#endif

#endif
