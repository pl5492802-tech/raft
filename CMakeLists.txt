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
    src3d/thunder_audio.cpp
)
set_target_properties(raft360 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(raft360 PRIVATE -Wall -Wextra -Werror)

# XSDK compiles GLSL into Xenos shader containers during the build.
xsdk_add_shaders(raft raft.vert raft.frag)
xsdk_add_xex(raft360)

# Xbox 360 XDK XAudio2 backend for thunder playback.
target_link_libraries(raft360 PRIVATE XAudio2)
