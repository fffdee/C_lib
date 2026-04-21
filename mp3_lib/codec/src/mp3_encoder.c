#include "mp3_codec.h"
#include "shine/layer3.h"
#include "hal/hal_file.h"
#include "hal/hal_audio.h"
#include "hal/hal_memory.h"
#include <string.h>

#define MAX_CHANNELS 2
#define MAX_SAMPLES_PER_FRAME 1152

struct mp3_encoder {
    shine_t shine;
    int channels;
    int sample_rate;
    int samples_per_frame;
    int16_t pcm_buf[MAX_SAMPLES_PER_FRAME * MAX_CHANNELS];
};

mp3_encoder_t *mp3_encoder_create(const mp3_encoder_config_t *config) {
    if (!config) return NULL;
    if (config->sample_rate <= 0 || config->channels <= 0 || config->bitrate <= 0) return NULL;

    shine_config_t shine_cfg;
    shine_set_config_mpeg_defaults(&shine_cfg.mpeg);

    shine_cfg.wave.samplerate = config->sample_rate;
    shine_cfg.wave.channels = (enum channels)config->channels;
    shine_cfg.mpeg.bitr = config->bitrate;

    if (config->channels > 1)
        shine_cfg.mpeg.mode = JOINT_STEREO;
    else
        shine_cfg.mpeg.mode = MONO;

    if (shine_check_config(shine_cfg.wave.samplerate, shine_cfg.mpeg.bitr) < 0) {
        return NULL;
    }

    shine_t s = shine_initialise(&shine_cfg);
    if (!s) return NULL;

    mp3_encoder_t *enc = (mp3_encoder_t *)hal_malloc(sizeof(mp3_encoder_t));
    if (!enc) {
        shine_close(s);
        return NULL;
    }

    enc->shine = s;
    enc->channels = config->channels;
    enc->sample_rate = config->sample_rate;
    enc->samples_per_frame = shine_samples_per_pass(s);

    return enc;
}

int mp3_encoder_encode_interleaved(mp3_encoder_t *enc, const int16_t *pcm, int frames, mp3_encode_output_cb output_cb, void *user_data) {
    if (!enc || !pcm || frames <= 0 || !output_cb) return MP3_CODEC_ERR_PARAM;

    int offset = 0;
    while (offset < frames) {
        int remaining = frames - offset;
        int to_encode = remaining < enc->samples_per_frame ? remaining : enc->samples_per_frame;

        memset(enc->pcm_buf, 0, sizeof(enc->pcm_buf));
        memcpy(enc->pcm_buf, pcm + offset * enc->channels, (size_t)(to_encode * enc->channels) * sizeof(int16_t));

        int written = 0;
        unsigned char *mp3_data = shine_encode_buffer_interleaved(enc->shine, enc->pcm_buf, &written);
        if (written > 0) {
            output_cb(mp3_data, (size_t)written, user_data);
        }

        offset += to_encode;
    }

    return MP3_CODEC_OK;
}

int mp3_encoder_flush(mp3_encoder_t *enc, mp3_encode_output_cb output_cb, void *user_data) {
    if (!enc || !output_cb) return MP3_CODEC_ERR_PARAM;

    int written = 0;
    unsigned char *mp3_data = shine_flush(enc->shine, &written);
    if (written > 0) {
        output_cb(mp3_data, (size_t)written, user_data);
    }

    return MP3_CODEC_OK;
}

int mp3_encoder_get_samples_per_frame(const mp3_encoder_t *enc) {
    if (!enc) return -1;
    return enc->samples_per_frame;
}

void mp3_encoder_destroy(mp3_encoder_t *enc) {
    if (!enc) return;
    shine_close(enc->shine);
    hal_free(enc);
}

static void file_output_cb(const uint8_t *data, size_t size, void *user_data) {
    hal_file_t *file = (hal_file_t *)user_data;
    hal_file_write(data, 1, size, file);
}

#pragma pack(push, 1)
typedef struct {
    char     riff[4];
    uint32_t riff_size;
    char     wave[4];
    char     fmt[4];
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
} wav_header_t;
#pragma pack(pop)

static int find_data_chunk(hal_file_t *file) {
    char chunk_id[4];
    uint32_t chunk_size;
    while (1) {
        if (hal_file_read(chunk_id, 1, 4, file) != 4) return -1;
        if (hal_file_read(&chunk_size, 4, 1, file) != 1) return -1;
        if (memcmp(chunk_id, "data", 4) == 0) {
            return (int)chunk_size;
        }
        if (chunk_size & 1) chunk_size++;
        hal_file_seek(file, (long)chunk_size, HAL_SEEK_CUR);
    }
}

int mp3_encode_file(const char *wav_path, const char *mp3_path, const mp3_encoder_config_t *config) {
    if (!wav_path || !mp3_path) return MP3_CODEC_ERR_PARAM;

    hal_file_t *infile = hal_file_open(wav_path, HAL_FILE_READ);
    if (!infile) return MP3_CODEC_ERR_IO;

    wav_header_t wav;
    if (hal_file_read(&wav, sizeof(wav_header_t), 1, infile) != 1) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_FORMAT;
    }

    if (memcmp(wav.riff, "RIFF", 4) != 0 || memcmp(wav.wave, "WAVE", 4) != 0) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_FORMAT;
    }

    if (wav.audio_format != 1 || wav.bits_per_sample != 16) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_FORMAT;
    }

    if (wav.fmt_size > 16) {
        hal_file_seek(infile, (long)(wav.fmt_size - 16), HAL_SEEK_CUR);
    }

    int data_size = find_data_chunk(infile);
    if (data_size < 0) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_FORMAT;
    }

    mp3_encoder_config_t enc_cfg;
    if (config) {
        enc_cfg = *config;
    } else {
        enc_cfg.sample_rate = (int)wav.sample_rate;
        enc_cfg.channels = (int)wav.channels;
        enc_cfg.bitrate = 128;
    }

    if (enc_cfg.sample_rate == 0) enc_cfg.sample_rate = (int)wav.sample_rate;
    if (enc_cfg.channels == 0) enc_cfg.channels = (int)wav.channels;
    if (enc_cfg.bitrate == 0) enc_cfg.bitrate = 128;

    mp3_encoder_t *enc = mp3_encoder_create(&enc_cfg);
    if (!enc) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_ENCODE;
    }

    hal_file_t *outfile = hal_file_open(mp3_path, HAL_FILE_WRITE);
    if (!outfile) {
        mp3_encoder_destroy(enc);
        hal_file_close(infile);
        return MP3_CODEC_ERR_IO;
    }

    int samples_per_frame = mp3_encoder_get_samples_per_frame(enc);
    int16_t *pcm_buffer = (int16_t *)hal_malloc((size_t)(samples_per_frame * wav.channels) * sizeof(int16_t));
    if (!pcm_buffer) {
        hal_file_close(outfile);
        mp3_encoder_destroy(enc);
        hal_file_close(infile);
        return MP3_CODEC_ERR_MEMORY;
    }

    int total_samples = data_size / (int)sizeof(int16_t);
    int total_frames = total_samples / (int)wav.channels;
    int offset = 0;

    while (offset < total_frames) {
        int frames_to_read = total_frames - offset;
        if (frames_to_read > samples_per_frame) frames_to_read = samples_per_frame;

        int samples_read = hal_file_read(pcm_buffer, sizeof(int16_t),
                                          (size_t)(frames_to_read * wav.channels), infile);
        if (samples_read <= 0) break;

        int frames_read = samples_read / wav.channels;
        mp3_encoder_encode_interleaved(enc, pcm_buffer, frames_read, file_output_cb, outfile);
        offset += frames_read;
    }

    mp3_encoder_flush(enc, file_output_cb, outfile);

    hal_free(pcm_buffer);
    hal_file_close(outfile);
    hal_file_close(infile);
    mp3_encoder_destroy(enc);

    return MP3_CODEC_OK;
}
