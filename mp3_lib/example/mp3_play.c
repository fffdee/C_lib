#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <signal.h>

#include "minimp3/minimp3.h"
#include "minimp3/minimp3_ex.h"
#include "hal/hal_file.h"
#include "hal/hal_memory.h"
#include "hal/hal_system.h"

#ifndef MINIMP3_NO_ALSA
#include <alsa/asoundlib.h>
#endif

#include "hal/hal_audio.h"

#define DEFAULT_INPUT_MP3  "output.mp3"

#ifndef MINIMP3_NO_ALSA
typedef struct {
    snd_pcm_t *pcm;
    int channels;
    int sample_rate;
} alsa_playback_t;

static int alsa_init(alsa_playback_t *playback, int sample_rate, int channels) {
    int err;
    snd_pcm_hw_params_t *params;

    playback->channels = channels;
    playback->sample_rate = sample_rate;

    err = snd_pcm_open(&playback->pcm, "default", SND_PCM_STREAM_PLAYBACK, 0);
    if (err < 0) {
        fprintf(stderr, "[ALSA] Cannot open PCM device: %s\n", snd_strerror(err));
        return -1;
    }

    snd_pcm_hw_params_malloc(&params);
    snd_pcm_hw_params_any(playback->pcm, params);
    snd_pcm_hw_params_set_access(playback->pcm, params, SND_PCM_ACCESS_RW_INTERLEAVED);
    snd_pcm_hw_params_set_format(playback->pcm, params, SND_PCM_FORMAT_S16_LE);
    snd_pcm_hw_params_set_rate_near(playback->pcm, params, (unsigned int *)&sample_rate, 0);
    snd_pcm_hw_params_set_channels(playback->pcm, params, (unsigned int)channels);

    unsigned int buffer_time = 500000; /* 500ms */
    unsigned int period_time = 125000; /* 125ms */
    snd_pcm_hw_params_set_buffer_time_near(playback->pcm, params, &buffer_time, 0);
    snd_pcm_hw_params_set_period_time_near(playback->pcm, params, &period_time, 0);

    err = snd_pcm_hw_params(playback->pcm, params);
    snd_pcm_hw_params_free(params);

    if (err < 0) {
        fprintf(stderr, "[ALSA] Cannot set HW params: %s\n", snd_strerror(err));
        snd_pcm_close(playback->pcm);
        return -1;
    }

    err = snd_pcm_prepare(playback->pcm);
    if (err < 0) {
        fprintf(stderr, "[ALSA] Cannot prepare PCM: %s\n", snd_strerror(err));
        snd_pcm_close(playback->pcm);
        return -1;
    }

    return 0;
}

static int alsa_write(alsa_playback_t *playback, const int16_t *data, size_t frames) {
    int16_t *buf = (int16_t *)data;
    size_t remaining = frames;
    snd_pcm_sframes_t committed = 0;

    while (remaining > 0) {
        snd_pcm_sframes_t frames_per_write = remaining > 1024 ? 1024 : remaining;
        snd_pcm_sframes_t err = snd_pcm_writei(playback->pcm, buf, frames_per_write);

        if (err == -EAGAIN) {
            snd_pcm_wait(playback->pcm, 100);
            continue;
        } else if (err == -EPIPE) {
            snd_pcm_prepare(playback->pcm);
            continue;
        } else if (err < 0) {
            fprintf(stderr, "[ALSA] Write error: %s\n", snd_strerror((int)err));
            snd_pcm_prepare(playback->pcm);
            continue;
        }

        committed += err;
        buf += err * playback->channels;
        remaining -= (size_t)err;
    }

    return 0;
}

static void alsa_close(alsa_playback_t *playback) {
    if (playback->pcm) {
        snd_pcm_drain(playback->pcm);
        snd_pcm_close(playback->pcm);
    }
}
#endif

#ifndef MINIMP3_NO_ALSA
static volatile int g_interrupt = 0;
static void signal_handler(int sig) {
    (void)sig;
    g_interrupt = 1;
}
#endif

static int play_mp3_file(const char *filename) {
#ifndef MINIMP3_NO_ALSA
    printf("=== MP3 Audio Player ===\n");
    printf("Input file: %s\n\n", filename);

    hal_file_t *file = hal_file_open(filename, HAL_FILE_READ);
    if (!file) {
        fprintf(stderr, "[Player] Cannot open '%s'\n", filename);
        return -1;
    }

    hal_file_seek(file, 0, HAL_SEEK_END);
    long file_size = hal_file_tell(file);
    hal_file_seek(file, 0, HAL_SEEK_SET);

    printf("[Player] File size: %ld bytes\n", file_size);

    uint8_t *mp3_data = (uint8_t *)hal_malloc((size_t)file_size);
    if (!mp3_data) {
        fprintf(stderr, "[Player] Out of memory\n");
        hal_file_close(file);
        return -1;
    }

    if (hal_file_read(mp3_data, 1, (size_t)file_size, file) != (size_t)file_size) {
        fprintf(stderr, "[Player] Failed to read MP3 data\n");
        hal_free(mp3_data);
        hal_file_close(file);
        return -1;
    }
    hal_file_close(file);

    mp3dec_t mp3d;
    mp3dec_init(&mp3d);

    mp3dec_file_info_t info;
    memset(&info, 0, sizeof(info));

    uint32_t start_time = hal_get_tick_ms();

    int ret = mp3dec_load_buf(&mp3d, mp3_data, (size_t)file_size, &info, NULL, NULL);
    if (ret != 0 || info.samples == 0) {
        fprintf(stderr, "[Player] Failed to decode MP3 (ret=%d)\n", ret);
        hal_free(mp3_data);
        if (info.buffer) {
            hal_free(info.buffer);
        }
        return -1;
    }

    printf("[Player] Format: %dHz, %dch, layer=%d, avg_bitrate=%dkbps\n",
           info.hz, info.channels, info.layer, info.avg_bitrate_kbps);
    printf("[Player] Total samples: %zu\n", info.samples);
    printf("[Player] Duration: %.1f seconds\n\n",
           (float)info.samples / (float)(info.hz * info.channels));

    alsa_playback_t alsa;
    if (alsa_init(&alsa, info.hz, info.channels) < 0) {
        fprintf(stderr, "[Player] Failed to open audio device (ALSA)\n");
        fprintf(stderr, "[Player] Saving to 'playback.wav' instead\n");
        hal_audio_t *audio = hal_audio_open_file(info.hz, info.channels, 16, "playback.wav");
        if (audio) {
            size_t frames = info.samples / info.channels;
            hal_audio_write(audio, info.buffer, frames);
            hal_audio_close(audio);
            printf("[Player] Saved to playback.wav\n");
        }
        hal_free(mp3_data);
        hal_free(info.buffer);
        return -1;
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("[Player] Playing... (Press Ctrl+C to stop)\n");

    size_t total_frames = info.samples / info.channels;
    size_t frames_per_callback = 1152;
    size_t offset = 0;
    uint32_t play_start = hal_get_tick_ms();

    while (offset < total_frames && !g_interrupt) {
        size_t frames_to_play = frames_per_callback;
        if (offset + frames_to_play > total_frames) {
            frames_to_play = total_frames - offset;
        }

        int16_t *pcm_ptr = info.buffer + offset * info.channels;
        alsa_write(&alsa, pcm_ptr, frames_to_play);
        offset += frames_to_play;

        uint32_t elapsed = hal_get_tick_ms() - play_start;
        float progress = (float)offset / (float)total_frames * 100.0f;
        float elapsed_sec = (float)elapsed / 1000.0f;
        float total_sec = (float)total_frames / (float)info.hz;
        printf("\r[Player] [%-20s] %5.1f%%  %06.1f / %06.1f sec",
               "", progress, elapsed_sec, total_sec);
        fflush(stdout);
    }

    printf("\n\n");

    alsa_close(&alsa);
    hal_free(mp3_data);
    hal_free(info.buffer);

    if (g_interrupt) {
        printf("[Player] Playback interrupted by user\n");
    } else {
        uint32_t elapsed = hal_get_tick_ms() - start_time;
        printf("[Player] Done! Total time: %.1f sec, elapsed: %u ms\n",
               (float)info.samples / (float)(info.hz * info.channels), elapsed);
    }

    return 0;

#else
    (void)filename;
    fprintf(stderr, "[Player] ALSA support not compiled in\n");
    fprintf(stderr, "[Player] Please rebuild with ALSA library support\n");
    return -1;
#endif
}

int main(int argc, char *argv[]) {
    const char *input_file = DEFAULT_INPUT_MP3;

    if (argc > 1) {
        input_file = argv[1];
    }

    printf("\n");
    printf("MP3 Audio Player Demo\n");
    printf("=====================\n");
    printf("\n");
    printf("This demo decodes MP3 and plays audio via ALSA.\n");
    printf("\n");

    if (play_mp3_file(input_file) != 0) {
        fprintf(stderr, "Playback failed!\n");
        return 1;
    }

    return 0;
}
