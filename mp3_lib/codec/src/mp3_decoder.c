#include "mp3_codec.h"
#include "minimp3/minimp3.h"
#include "minimp3/minimp3_ex.h"
#include "hal/hal_file.h"
#include "hal/hal_audio.h"
#include "hal/hal_memory.h"
#include <string.h>

struct mp3_decoder {
    mp3dec_t mp3d;
};

mp3_decoder_t *mp3_decoder_create(void) {
    mp3_decoder_t *dec = (mp3_decoder_t *)hal_malloc(sizeof(mp3_decoder_t));
    if (!dec) return NULL;

    mp3dec_init(&dec->mp3d);
    return dec;
}

int mp3_decoder_decode_frame(mp3_decoder_t *dec, const uint8_t *mp3_data, size_t mp3_size, int *bytes_consumed, mp3_decode_output_cb output_cb, void *user_data) {
    if (!dec || !mp3_data || mp3_size == 0 || !output_cb) return MP3_CODEC_ERR_PARAM;

    mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    mp3dec_frame_info_t frame_info;

    int samples = mp3dec_decode_frame(&dec->mp3d, mp3_data, (int)mp3_size, pcm, &frame_info);

    if (bytes_consumed) {
        *bytes_consumed = frame_info.frame_bytes;
    }

    if (samples == 0) {
        if (frame_info.frame_bytes == 0) return MP3_CODEC_ERR_DECODE;
        return MP3_CODEC_OK;
    }

    mp3_decoder_info_t info;
    info.sample_rate = frame_info.hz;
    info.channels = frame_info.channels;
    info.layer = frame_info.layer;
    info.avg_bitrate_kbps = frame_info.bitrate_kbps;
    info.samples = (size_t)(samples * frame_info.channels);

    output_cb(pcm, (size_t)samples, &info, user_data);

    return MP3_CODEC_OK;
}

void mp3_decoder_reset(mp3_decoder_t *dec) {
    if (!dec) return;
    mp3dec_init(&dec->mp3d);
}

void mp3_decoder_destroy(mp3_decoder_t *dec) {
    if (!dec) return;
    hal_free(dec);
}

int mp3_decode_file(const char *mp3_path, const char *wav_path, mp3_decoder_info_t *out_info) {
    if (!mp3_path || !wav_path) return MP3_CODEC_ERR_PARAM;

    hal_file_t *infile = hal_file_open(mp3_path, HAL_FILE_READ);
    if (!infile) return MP3_CODEC_ERR_IO;

    hal_file_seek(infile, 0, HAL_SEEK_END);
    long file_size = hal_file_tell(infile);
    hal_file_seek(infile, 0, HAL_SEEK_SET);

    if (file_size <= 0) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_IO;
    }

    uint8_t *mp3_data = (uint8_t *)hal_malloc((size_t)file_size);
    if (!mp3_data) {
        hal_file_close(infile);
        return MP3_CODEC_ERR_MEMORY;
    }

    if (hal_file_read(mp3_data, 1, (size_t)file_size, infile) != (size_t)file_size) {
        hal_free(mp3_data);
        hal_file_close(infile);
        return MP3_CODEC_ERR_IO;
    }
    hal_file_close(infile);

    mp3dec_t mp3d;
    mp3dec_init(&mp3d);

    mp3dec_file_info_t info;
    memset(&info, 0, sizeof(info));

    int ret = mp3dec_load_buf(&mp3d, mp3_data, (size_t)file_size, &info, NULL, NULL);
    hal_free(mp3_data);

    if (ret != 0 || info.samples == 0) {
        if (info.buffer) hal_free(info.buffer);
        return MP3_CODEC_ERR_DECODE;
    }

    hal_audio_t *audio = hal_audio_open_file(info.hz, info.channels, 16, wav_path);
    if (!audio) {
        hal_free(info.buffer);
        return MP3_CODEC_ERR_IO;
    }

    size_t frames = info.samples / (size_t)info.channels;
    hal_audio_write(audio, info.buffer, frames);
    hal_audio_close(audio);

    if (out_info) {
        out_info->sample_rate = info.hz;
        out_info->channels = info.channels;
        out_info->layer = info.layer;
        out_info->avg_bitrate_kbps = info.avg_bitrate_kbps;
        out_info->samples = info.samples;
    }

    hal_free(info.buffer);
    return MP3_CODEC_OK;
}
