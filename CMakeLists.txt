cmake_minimum_required(VERSION 3.25)

project(raft360 C CXX)

add_executable(raft360
    main.c
    src3d/math3d.c
    src3d/camera.c
    src3d/water.c
    src3d/lighting.c
    src3d/shark_anim.c
    src3d/obj_loader.c
    src3d/gameplay.c
    # Temporary silent backend: XAudio2 headers are unavailable in Linux CI.
    src3d/thunder_audio_stub.cpp
)

set_target_properties(raft360 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(raft360 PRIVATE -Wall -Wextra -Werror)

xsdk_add_shaders(raft360 raft.vert raft.frag)
xsdk_add_xex(raft360)
