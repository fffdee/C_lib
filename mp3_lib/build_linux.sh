#!/bin/bash
set -e

BUILD_DIR="build"

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

echo "========================================="
echo "  MP3 Lib Build"
echo "========================================="
echo ""
echo "Options:"
echo "  HAL_PLATFORM       = linux (default) | mcu"
echo "  HAL_USE_STATIC_MEM = ON | OFF (default)"
echo "  HAL_STATIC_HEAP_SIZE = 262144 (default, 256KB)"
echo ""
echo "Usage examples:"
echo "  bash build_linux.sh"
echo "  bash build_linux.sh STATIC=ON"
echo "  bash build_linux.sh STATIC=ON HEAP=524288"
echo ""

STATIC_MEM=OFF
HEAP_SIZE=262144

for arg in "$@"; do
    case $arg in
        STATIC=ON|static=on) STATIC_MEM=ON ;;
        STATIC=OFF|static=off) STATIC_MEM=OFF ;;
        HEAP=*) HEAP_SIZE=${arg#HEAP=} ;;
    esac
done

echo "Building with:"
echo "  HAL_USE_STATIC_MEM  = $STATIC_MEM"
echo "  HAL_STATIC_HEAP_SIZE = $HEAP_SIZE"
echo ""

cmake .. \
    -DCMAKE_BUILD_TYPE=Debug \
    -DHAL_PLATFORM=linux \
    -DHAL_USE_STATIC_MEM=$STATIC_MEM \
    -DHAL_STATIC_HEAP_SIZE=$HEAP_SIZE \
    -DENABLE_ALSA=ON

cmake --build . -j$(nproc)

echo ""
echo "Build complete!"
echo "  mp3_demo : $BUILD_DIR/mp3_demo"
echo "  mp3_play : $BUILD_DIR/mp3_play"
echo ""
echo "To run mp3_demo (WAV->MP3->WAV):"
echo "  1. Place a WAV file as 'test.wav' in the working directory"
echo "  2. Run: ./build/mp3_demo"
echo "  3. Output: output.mp3 (encoded) -> output.wav (decoded)"
echo ""
echo "To run mp3_play (MP3 playback via ALSA):"
echo "  1. Run: ./build/mp3_play output.mp3"
echo "  2. Or:  ./build/mp3_play <any_mp3_file>"
