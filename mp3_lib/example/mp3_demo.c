#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "mp3_codec.h"
#include "hal/hal_system.h"

#define INPUT_WAV   "test.wav"
#define OUTPUT_MP3  "output.mp3"
#define OUTPUT_WAV  "output.wav"
#define ENCODE_BITRATE 128

static const char *err_str(int code) {
    switch (code) {
        case MP3_CODEC_OK:          return "OK";
        case MP3_CODEC_ERR_PARAM:   return "Invalid parameter";
        case MP3_CODEC_ERR_MEMORY:  return "Out of memory";
        case MP3_CODEC_ERR_IO:      return "IO error";
        case MP3_CODEC_ERR_FORMAT:  return "Unsupported format";
        case MP3_CODEC_ERR_ENCODE:  return "Encode error";
        case MP3_CODEC_ERR_DECODE:  return "Decode error";
        default:                    return "Unknown error";
    }
}

static int encode_wav_to_mp3(void) {
    printf("=== Step 1: WAV -> MP3 (encode) ===\n");

    mp3_encoder_config_t config = {
        .sample_rate = 0,
        .channels    = 0,
        .bitrate     = ENCODE_BITRATE
    };

    uint32_t start_time = hal_get_tick_ms();

    printf("[Encoder] Encoding at %dkbps ...\n", ENCODE_BITRATE);

    int ret = mp3_encode_file(INPUT_WAV, OUTPUT_MP3, &config);
    if (ret != MP3_CODEC_OK) {
        fprintf(stderr, "[Encoder] Failed: %s (code=%d)\n", err_str(ret), ret);
        return -1;
    }

    uint32_t elapsed = hal_get_tick_ms() - start_time;
    printf("[Encoder] Done! %s, elapsed: %u ms\n\n", OUTPUT_MP3, elapsed);
    return 0;
}

static int decode_mp3_to_wav(void) {
    printf("=== Step 2: MP3 -> WAV (decode) ===\n");

    mp3_decoder_info_t info;
    memset(&info, 0, sizeof(info));

    uint32_t start_time = hal_get_tick_ms();

    int ret = mp3_decode_file(OUTPUT_MP3, OUTPUT_WAV, &info);
    if (ret != MP3_CODEC_OK) {
        fprintf(stderr, "[Decoder] Failed: %s (code=%d)\n", err_str(ret), ret);
        return -1;
    }

    uint32_t elapsed = hal_get_tick_ms() - start_time;

    printf("[Decoder] Decoded: %dHz, %dch, layer=%d, avg_bitrate=%dkbps, samples=%zu\n",
           info.sample_rate, info.channels, info.layer, info.avg_bitrate_kbps, info.samples);

    size_t frames = info.samples / (size_t)info.channels;
    printf("[Decoder] Done! %s (%zu frames), elapsed: %u ms\n\n", OUTPUT_WAV, frames, elapsed);
    return 0;
}

int main(void) {
    printf("MP3 Encode & Decode Verification\n");
    printf("================================\n\n");

    printf("Input  WAV: %s\n", INPUT_WAV);
    printf("Output MP3: %s\n", OUTPUT_MP3);
    printf("Output WAV: %s\n", OUTPUT_WAV);
    printf("Bitrate:    %d kbps\n\n", ENCODE_BITRATE);

    if (encode_wav_to_mp3() != 0) {
        fprintf(stderr, "Encoding failed!\n");
        return 1;
    }

    if (decode_mp3_to_wav() != 0) {
        fprintf(stderr, "Decoding failed!\n");
        return 1;
    }

    printf("All done! Verify: %s -> %s -> %s\n", INPUT_WAV, OUTPUT_MP3, OUTPUT_WAV);
    return 0;
}
