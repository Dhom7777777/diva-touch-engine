#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
[ -d ffmpeg ] || git clone -q --depth 1 --branch n6.1.1 https://github.com/FFmpeg/FFmpeg ffmpeg
cd ffmpeg
emconfigure ./configure --target-os=none --arch=x86_32 --enable-cross-compile --disable-asm --disable-stripping \
  --disable-programs --disable-doc --disable-debug --disable-runtime-cpudetect --disable-autodetect \
  --disable-everything --enable-decoder=mpeg2video --enable-parser=mpegvideo \
  --disable-avdevice --disable-avformat --disable-swresample --disable-swscale --disable-avfilter \
  --disable-network --disable-pthreads --disable-w32threads --disable-os2threads \
  --cc=emcc --cxx=em++ --ar=emar --ranlib=emranlib --nm=emnm --objcc=emcc --dep-cc=emcc
emmake make -j4
cd ..
emcc -O3 m2vdec.c -Iffmpeg ffmpeg/libavcodec/libavcodec.a ffmpeg/libavutil/libavutil.a \
  -sMODULARIZE=1 -sEXPORT_NAME=createM2v -sENVIRONMENT=worker -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=33554432 -sMAXIMUM_MEMORY=2147483648 \
  -sEXPORTED_FUNCTIONS=_m2v_open,_m2v_seek,_m2v_lowres,_m2v_avail,_m2v_next,_m2v_rgba,_m2v_width,_m2v_height,_m2v_fps,_malloc,_free \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 -o m2vdec.js
