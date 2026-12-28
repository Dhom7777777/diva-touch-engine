cmake_minimum_required(VERSION 3.18)
project(DivaPvWeb LANGUAGES C CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "Configure with emcmake (Emscripten). Example: emcmake cmake -S web -B build-web")
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(SRC ${ROOT}/PortableDsc/src)
set(ENG ${ROOT}/engine)

add_library(web_zlib STATIC
    ${ENG}/Dependencies/zlib/src/adler32.c
    ${ENG}/Dependencies/zlib/src/crc32.c
    ${ENG}/Dependencies/zlib/src/inffast.c
    ${ENG}/Dependencies/zlib/src/inflate.c
    ${ENG}/Dependencies/zlib/src/inftrees.c
    ${ENG}/Dependencies/zlib/src/zutil.c)
target_include_directories(web_zlib PUBLIC ${ENG}/Dependencies/zlib/include)

add_executable(divapv
    WebMain.cpp
    WebStageVideo.cpp
    WebSong.cpp
    ${ROOT}/AndroidPort/app/src/main/cpp/Gles3Render2DBackend.cpp
    ${SRC}/Diva3DPvPlayer.cpp
    ${SRC}/Diva3DRenderer.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth3D/ObjSet.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth3D/ObjSetFile.cpp
    ${SRC}/Dsc.cpp
    ${SRC}/Gameplay.cpp
    ${SRC}/ChartImport.cpp
    ${SRC}/PlayPairs.cpp
    ${SRC}/PlaySession.cpp
    ${SRC}/ButtonAudio.cpp
    ${SRC}/PortableComfyPlatform.cpp
    ${SRC}/TextureDecode.cpp
    ${SRC}/PortableRenderer2D.cpp
    ${SRC}/SoftwareRender2DBackend.cpp
    ${SRC}/PortableTargetRenderHelper.cpp
    ${SRC}/PortableSfxEngine.cpp
    ${SRC}/PortableRenderSession.cpp
    ${SRC}/PortableCamera2D.cpp
    ${SRC}/PortableChrome.cpp
    ${SRC}/PortableFArc.cpp
    ${SRC}/ModSongPack.cpp
    ${SRC}/MenuMusic.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth2D/Aet/AetSet.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth2D/Aet/AetSetFile.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth2D/Aet/AetUtil.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth2D/SprSet.cpp
    ${ENG}/ComfyLib/src/Graphics/TexSet.cpp
    ${ENG}/ComfyLib/src/Graphics/Auth2D/Font/FontMap.cpp
    ${ENG}/ComfyLib/src/Database/Game/GmBtnSfxDB.cpp
    ${ENG}/ComfyLib/src/Database/Game/GmPvListDB.cpp
    ${ENG}/ComfyLib/src/Database/SprDB.cpp
    ${ENG}/ComfyLib/src/Database/SfxDB.cpp
    ${ENG}/ComfyLib/src/IO/Stream/FileSection.cpp
    ${ENG}/ComfyLib/src/IO/Stream/MemoryStream.cpp
    ${ENG}/ComfyLib/src/IO/Stream/MemoryWriteStream.cpp
    ${ENG}/ComfyLib/src/IO/Stream/Manipulator/StreamReader.cpp
    ${ENG}/ComfyLib/src/IO/Stream/Manipulator/StreamWriter.cpp
    ${ENG}/ComfyLib/src/Misc/StringParseHelper.cpp
    ${ENG}/ComfyEngine/src/Render/Core/Renderer2D/AetRenderer.cpp
    ${ENG}/ComfyEngine/src/Render/Core/Renderer2D/FontRenderer.cpp
    ${ENG}/ComfyEngine/src/Render/Core/Renderer2D/Detail/SpriteBatchData.cpp
    ${ENG}/ComfyEngine/src/Audio/Decoder/Detail/HevagDecoder.cpp
    ${ENG}/ComfyStudio/src/Editor/Chart/SortedTempoMap.cpp
    ${ENG}/ComfyStudio/src/Editor/Chart/SortedTargetList.cpp
    ${ENG}/ComfyStudio/src/Editor/Chart/RenderWindow/TargetRenderHelperEx.cpp)

target_include_directories(divapv PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${ROOT}/AndroidPort/app/src/main/cpp
    ${ROOT}/PortableDsc/include
    ${SRC}
    ${ENG}/ComfyLib/src
    ${ENG}/ComfyEngine/src
    ${ENG}/ComfyStudio/src
    ${ENG}/Dependencies/glm/include
    ${ENG}/Dependencies/stb/include
    ${ENG}/Dependencies/dr_libs)
target_compile_features(divapv PRIVATE cxx_std_17)
target_compile_options(divapv PRIVATE -O2 -fexceptions -Wno-switch -Wno-deprecated-declarations -Wno-abstract-final-class -Wno-unused-value)
target_link_libraries(divapv PRIVATE web_zlib)

target_link_options(divapv PRIVATE
    -O2 -fexceptions --profiling-funcs
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3=1
    -sGL_ENABLE_GET_PROC_ADDRESS=1
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=536870912 -sMAXIMUM_MEMORY=4294967296
    -sSTACK_SIZE=16777216
    -sFORCE_FILESYSTEM=1
    -sMODULARIZE=1 -sEXPORT_NAME=createDivaPv
    -sENVIRONMENT=web
    -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,FS,UTF8ToString,HEAPF32
    -sEXPORTED_FUNCTIONS=_main,_dt_init,_dt_set_quality,_dt_set_rom_root,_dt_has_3d,_dt_load,_dt_unload,_dt_resize,_dt_render,_dt_reset_physics,_dt_warmup,_dt_error,_dt_fps,_dt_frame_ms,_dt_draw_count,_dt_song_decode,_dt_song_pcm,_dt_song_rate,_dt_song_channels,_dt_song_free,_dt_set_f_miku,_dt_set_pv_branch,_dt_setenv,_dt_set_module,_dt_title_count,_dt_perf_take,_dt_title_slots,_dt_set_title_lines)

add_custom_command(TARGET divapv POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_SOURCE_DIR}/dist
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:divapv>/divapv.js $<TARGET_FILE_DIR:divapv>/divapv.wasm ${CMAKE_CURRENT_SOURCE_DIR}/dist/
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/index.html ${CMAKE_CURRENT_SOURCE_DIR}/dist/index.html)
