# uncharted-vita: Uncharted: Golden Abyss for the PS4. A2 draft.
#
# STATUS: not yet verified. It needs the OpenOrbis toolchain that ps4-kit uses (/opt/pacbrew/ps4/openorbis), which
# is not installed on the development host. Configure and build it on a host that has it, and record the result in
# docs/WORK_PLAN.md (task A2) before relying on it.
#
#   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
cmake_minimum_required(VERSION 3.20)
# CXX is enabled because ps4-kit's runtime (ps4kit_runtime, linked by ps4_kit_app)
# is C++20 and CI builds/caches the libc++ 21 sysroot.
project(uncharted_vita C CXX ASM)

# The PS4 toolchain, runtime and packaging come from ps4-kit (pinned in UPSTREAMS.md, fetched into upstream/).
set(PS4_KIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/upstream/ps4-kit" CACHE PATH "ps4-kit checkout")
if(NOT EXISTS "${PS4_KIT_DIR}/ps4-kit.cmake")
    message(FATAL_ERROR "ps4-kit not found at ${PS4_KIT_DIR}: run scripts/fetch-upstreams.sh first")
endif()
include("${PS4_KIT_DIR}/ps4-kit.cmake")

# The generated game code (task C1/C2): produced locally from the player's own copy by the recompiler.
# Absent in CI and in any checkout without the player's files; the build then links without it.
set(UV_RECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/game/library/decrypted/PCSA00029/recomp" CACHE PATH
    "The recompiler's output (tools/make_game.py)")
file(GLOB UV_GAME_SOURCES CONFIGURE_DEPENDS "${UV_RECOMP_DIR}/game.c" "${UV_RECOMP_DIR}/game_part*.c"
                                             "${UV_RECOMP_DIR}/mod_*.c")

# The imported abyssport runtime (scripts/import-abyssport.sh). Only the C files for now; the Windows-only files
# were removed by the import. Which of these build on the PS4 is what A2 and B4 settle, so this list is a starting point.
file(GLOB_RECURSE UV_RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/input/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/media/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/debug/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/gfx/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.c")

# LibAtrac9 (MIT, third_party/libatrac9): ATRAC9 audio decoder referenced by src/audio/ngs.c.
file(GLOB UV_ATRAC9_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libatrac9/*.c")
list(APPEND UV_RUNTIME_SOURCES ${UV_ATRAC9_SOURCES})

# PS4 platform layer (task B1 onward). Empty until B1 lands.
file(GLOB UV_PS4_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ps4/*.c")

set(UV_SOURCES ${UV_RUNTIME_SOURCES} ${UV_PS4_SOURCES})
if(UV_GAME_SOURCES)
    message(STATUS "uncharted-vita: linking the generated game (${UV_GAME_SOURCES})")
    list(APPEND UV_SOURCES ${UV_GAME_SOURCES})
else()
    message(STATUS "uncharted-vita: no generated game found under ${UV_RECOMP_DIR}; building without it")
endif()

# SDL3 headers (pinned in UPSTREAMS.md; CI downloads and checks them). The runtime uses SDL's GPU, timer and
# filesystem headers; the PS4 frontend will also use SDL's input and audio.
set(UV_SDL3_INCLUDE "" CACHE PATH "Directory holding SDL3/SDL.h (SDL 3.4.20 include/)")
if(NOT UV_SDL3_INCLUDE)
    message(WARNING "uncharted-vita: UV_SDL3_INCLUDE is not set; the runtime's SDL includes will not be found")
endif()

# The runtime as objects: the compile check builds this (task B4). The app (link, eboot, Mesa and the sysroot) is
# built only when UV_BUILD_APP is on, once the frontend and the PS4 sysroot exist.
# zlib 1.3.1 headers (pinned in UPSTREAMS.md via abyssport; CI downloads and checks them): the game's archives
# (PSARC) and the film decoder's and image code's zlib use.
set(UV_ZLIB_INCLUDE "" CACHE PATH "Directory holding zlib.h (zlib 1.3.1)")

add_library(uv_runtime OBJECT ${UV_SOURCES})
target_include_directories(uv_runtime PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}                       # third_party/... includes
    src src/recomp src/platform src/core src/gfx src/debug src/audio src/input src/media src/game src/ui
    ${UV_SDL3_INCLUDE} ${UV_ZLIB_INCLUDE})
# The C headers come only from the PS4 sides, in this order: the libc overlay (ps4-kit's, copied into the sysroot by
# CI; ours for sys/endian.h), the OpenOrbis headers, and clang's own. Joined -isystem<dir> forms: CMake would
# otherwise merge the separate -isystem arguments and leave bare paths. -nostdinc stops the host's /usr/include, which
# the Linux driver otherwise searches after the sysroot (it gave glibc's execinfo.h to the runtime).
get_filename_component(_uv_openorbis "$ENV{OPENORBIS}" ABSOLUTE)
if(NOT EXISTS "${_uv_openorbis}/include")
    set(_uv_openorbis "/opt/pacbrew/ps4/openorbis")
endif()
execute_process(COMMAND ${CMAKE_C_COMPILER} -print-resource-dir OUTPUT_VARIABLE _uv_resource OUTPUT_STRIP_TRAILING_WHITESPACE)
set(UV_PS4_SYSROOT "$ENV{PS4_SYSROOT}" CACHE PATH "The PS4 sysroot (ps4-kit's libc overlay is copied into it)")
message(STATUS "uncharted-vita: openorbis=${_uv_openorbis} resource=${_uv_resource} sysroot=${UV_PS4_SYSROOT}")
target_compile_options(uv_runtime PRIVATE
    -nostdinc
    "-isystem${UV_PS4_SYSROOT}/libc-overlay"
    "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
    "-isystem${_uv_openorbis}/include"
    "-isystem${_uv_resource}/include"
    -ffp-contract=off -march=btver2)
target_compile_definitions(uv_runtime PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)

# Asset-free B2 probe. The object target is compile-checked in CI; the executable
# target is opt-in for a local OpenOrbis/ps4-kit environment and console deployment.
option(UV_COMPILE_B2_PROBE "Compile the asset-free B2 console probe" OFF)
option(UV_BUILD_B2_PROBE_APP "Link the standalone B2 probe as a PS4 app" OFF)
set(UV_ICON_PNG "" CACHE FILEPATH "Optional 512x512 PS4 icon0.png to stage beside eboot.bin")

# ps4-kit currently creates eboot.bin but does not build a PKG or stage sce_sys metadata.
# Keep icon staging explicit and opt-in until the project has a real package target.
function(uv_stage_ps4_icon target)
    if(UV_ICON_PNG)
        if(NOT EXISTS "${UV_ICON_PNG}")
            message(FATAL_ERROR "UV_ICON_PNG does not exist: ${UV_ICON_PNG}")
        endif()
        set(_icon_dir "${CMAKE_CURRENT_BINARY_DIR}/${target}_eboot/sce_sys")
        add_custom_target(${target}_icon ALL
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_icon_dir}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${UV_ICON_PNG}" "${_icon_dir}/icon0.png"
            DEPENDS ${target}_eboot
            COMMENT "Staging PS4 icon0.png for ${target}")
    endif()
endfunction()
# ps4-kit wraps libc functions (e.g. getaddrinfo, fstatvfs, statvfs) whose plain
# names stay unresolved in create-fself unless their libc members are pulled in.
function(uv_ps4_kit_app target)
    foreach(_fn ${PS4_KIT_APP_WRAPS})
        target_link_options(${target} PRIVATE --undefined=${_fn})
    endforeach()
    ps4_kit_app(${target})
    uv_stage_ps4_icon(${target})
endfunction()

if(UV_COMPILE_B2_PROBE OR UV_BUILD_B2_PROBE_APP)
    add_library(uv_b2_probe_objects OBJECT
        ps4/platform_ps4.c
        tests/ps4/b2_fault_probe.c)
    target_include_directories(uv_b2_probe_objects PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/ps4
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
        ${PS4_KIT_DIR}/runtime)
    target_compile_options(uv_b2_probe_objects PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_b2_probe_objects PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)
    if(UV_BUILD_B2_PROBE_APP)
        add_executable(uv_b2_fault_probe $<TARGET_OBJECTS:uv_b2_probe_objects>)
        uv_ps4_kit_app(uv_b2_fault_probe)
    endif()
endif()

# Asset-free D1 frontend bring-up app: boot trace, /data/uncharted-ps4 dirs,
# platform smoke check, and VideoOut clear on buffer slots 12-13.
option(UV_COMPILE_D1_FRONTEND "Compile the minimal D1 PS4 frontend" OFF)
option(UV_BUILD_D1_APP "Link the minimal D1 PS4 boot app" OFF)
if(UV_COMPILE_D1_FRONTEND OR UV_BUILD_D1_APP)
    add_library(uv_d1_objects OBJECT
        ps4/platform_ps4.c
        ps4/frontend/ps4_main.c
        ps4/frontend/uv_videoout.c)
    target_include_directories(uv_d1_objects PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4/frontend
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
        ${PS4_KIT_DIR}/runtime)
    target_compile_options(uv_d1_objects PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_d1_objects PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)
    if(UV_BUILD_D1_APP)
        add_executable(uv_d1_boot $<TARGET_OBJECTS:uv_d1_objects>)
        target_link_libraries(uv_d1_boot PRIVATE -lSceVideoOut)
        uv_ps4_kit_app(uv_d1_boot)
    endif()
endif()

# E5/F1/G1 bring-up subsystems (Vulkan format/state mapping, AudioOut sink, DualShock 4 input).
option(UV_COMPILE_SUBSYSTEMS "Compile PS4 E5/F1/G1 subsystem objects" OFF)
if(UV_COMPILE_SUBSYSTEMS)
    add_library(uv_ps4_subsystems OBJECT
        ps4/gpu/uv_vk_formats.c
        ps4/gpu/uv_sdl_gpu_shim.c
        ps4/audio/uv_audio_ps4.c
        ps4/audio/uv_vita_audio.c
        ps4/input/uv_pad_ps4.c
        ps4/input/uv_vita_input.c
        ps4/input/uv_vita_motion.c
        ps4/frontend/uv_app_entry.c
        ps4/frontend/uv_videoout.c
        ps4/frontend/uv_frontend_bridge.c
        ps4/frontend/uv_sdl_stubs.c)
    target_include_directories(uv_ps4_subsystems PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4/frontend
        ${PS4_KIT_DIR}/runtime
        ${UV_SDL3_INCLUDE})
    target_compile_options(uv_ps4_subsystems PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_ps4_subsystems PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)
endif()

# Asset-free E5 Vulkan probe app: links ps4-kit's cached RADV (libvulkan_radeon.a),
# initializes Vulkan 1.1, and dumps Liverpool limits + E2 format properties to boot-trace.log.
option(UV_BUILD_E5_VK_PROBE_APP "Link the E5 Vulkan probe app (requires PS4_MESA_BUILD)" OFF)
if(UV_BUILD_E5_VK_PROBE_APP)
    add_executable(uv_e5_vk_probe
        ps4/platform_ps4.c
        ps4/frontend/ps4_main.c
        ps4/frontend/uv_videoout.c
        ps4/gpu/uv_vk_formats.c
        ps4/gpu/uv_vk_probe.cpp
        ps4/gpu/uv_vk_shim.cpp
        ps4/gpu/uv_sdl_gpu_shim.c)
    target_include_directories(uv_e5_vk_probe PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4/frontend
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
        ${PS4_KIT_DIR}/runtime
        ${PS4_KIT_DIR}/gpu
        ${PS4_MESA_SRC}/include
        ${UV_SDL3_INCLUDE})
    target_compile_definitions(uv_e5_vk_probe PRIVATE
        _POSIX_THREAD_SAFE_FUNCTIONS
        UV_ENABLE_E5_VK_PROBE=1)
    set_source_files_properties(ps4/gpu/uv_vk_probe.cpp ps4/gpu/uv_vk_shim.cpp PROPERTIES
        COMPILE_OPTIONS "-std=c++20")
    ps4_kit_link_mesa(uv_e5_vk_probe)
    uv_ps4_kit_app(uv_e5_vk_probe)
endif()

# M1 / Package 00.02: asset-free full-runtime link check & boot app (no game dump needed).
option(UV_BUILD_M1_RUNTIME_APP "Link the full uv_runtime with M1 boot entry and no-game stubs" OFF)
if(UV_BUILD_M1_RUNTIME_APP)
    set(_uv_m1_runtime_srcs ${UV_RUNTIME_SOURCES})
    list(REMOVE_ITEM _uv_m1_runtime_srcs "${CMAKE_CURRENT_SOURCE_DIR}/src/core/main.c")
    add_library(uv_m1_core_main OBJECT src/core/main.c)
    target_include_directories(uv_m1_core_main PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        src src/recomp src/platform src/core src/gfx src/debug src/audio src/input src/media src/game src/ui
        ${UV_SDL3_INCLUDE} ${UV_ZLIB_INCLUDE})
    target_compile_options(uv_m1_core_main PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_m1_core_main PRIVATE
        _POSIX_THREAD_SAFE_FUNCTIONS
        main=uv_runtime_main)

    add_library(uv_m1_runtime_objs OBJECT ${_uv_m1_runtime_srcs})
    target_include_directories(uv_m1_runtime_objs PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        src src/recomp src/platform src/core src/gfx src/debug src/audio src/input src/media src/game src/ui
        ${UV_SDL3_INCLUDE} ${UV_ZLIB_INCLUDE})
    target_compile_options(uv_m1_runtime_objs PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_m1_runtime_objs PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)

    add_executable(uv_m1_runtime
        $<TARGET_OBJECTS:uv_m1_runtime_objs>
        $<TARGET_OBJECTS:uv_m1_core_main>
        ps4/platform_ps4.c
        ps4/frontend/uv_m1_main.c
        ps4/frontend/uv_nogame_stubs.c
        ps4/frontend/uv_videoout.c
        ps4/frontend/uv_frontend_bridge.c
        ps4/frontend/uv_sdl_stubs.c
        ps4/audio/uv_audio_ps4.c
        ps4/audio/uv_vita_audio.c
        ps4/input/uv_pad_ps4.c
        ps4/input/uv_vita_input.c
        ps4/input/uv_vita_motion.c
        ps4/gpu/uv_vk_formats.c
        ps4/gpu/uv_vk_shim.cpp
        ps4/gpu/uv_sdl_gpu_shim.c)
    target_include_directories(uv_m1_runtime PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4/frontend
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
        ${PS4_KIT_DIR}/runtime
        ${PS4_KIT_DIR}/gpu
        ${PS4_MESA_SRC}/include
        ${UV_SDL3_INCLUDE}
        ${UV_ZLIB_INCLUDE})
    target_compile_definitions(uv_m1_runtime PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)
    set_source_files_properties(ps4/gpu/uv_vk_shim.cpp PROPERTIES COMPILE_OPTIONS "-std=c++20")
    target_link_options(uv_m1_runtime PRIVATE --error-limit=0)
    target_link_libraries(uv_m1_runtime PRIVATE -lSceAudioOut -lScePad -lSceUserService -lSceVideoOut)
    ps4_kit_link_mesa(uv_m1_runtime)
    uv_ps4_kit_app(uv_m1_runtime)
endif()

option(UV_BUILD_APP "Link the app (needs the PS4 sysroot, Mesa and the frontend)" OFF)
if(UV_BUILD_APP)
    set(_uv_app_runtime_srcs ${UV_RUNTIME_SOURCES})
    list(REMOVE_ITEM _uv_app_runtime_srcs "${CMAKE_CURRENT_SOURCE_DIR}/src/core/main.c")
    add_library(uv_app_core_main OBJECT src/core/main.c)
    target_include_directories(uv_app_core_main PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        src src/recomp src/platform src/core src/gfx src/debug src/audio src/input src/media src/game src/ui
        ${UV_SDL3_INCLUDE} ${UV_ZLIB_INCLUDE})
    target_compile_options(uv_app_core_main PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_app_core_main PRIVATE
        _POSIX_THREAD_SAFE_FUNCTIONS
        main=uv_runtime_main)

    add_library(uv_app_runtime_objs OBJECT ${_uv_app_runtime_srcs} ${UV_PS4_SOURCES} ${UV_GAME_SOURCES})
    target_include_directories(uv_app_runtime_objs PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        src src/recomp src/platform src/core src/gfx src/debug src/audio src/input src/media src/game src/ui
        ${UV_SDL3_INCLUDE} ${UV_ZLIB_INCLUDE})
    target_compile_options(uv_app_runtime_objs PRIVATE
        -nostdinc
        "-isystem${UV_PS4_SYSROOT}/libc-overlay"
        "-isystem${CMAKE_CURRENT_SOURCE_DIR}/ps4/libc-overlay"
        "-isystem${_uv_openorbis}/include"
        "-isystem${_uv_resource}/include"
        -ffp-contract=off -march=btver2)
    target_compile_definitions(uv_app_runtime_objs PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)

    add_executable(uncharted_vita
        $<TARGET_OBJECTS:uv_app_runtime_objs>
        $<TARGET_OBJECTS:uv_app_core_main>
        ps4/frontend/uv_app_entry.c
        ps4/frontend/uv_videoout.c
        ps4/frontend/uv_frontend_bridge.c
        ps4/frontend/uv_sdl_stubs.c
        ps4/audio/uv_audio_ps4.c
        ps4/audio/uv_vita_audio.c
        ps4/input/uv_pad_ps4.c
        ps4/input/uv_vita_input.c
        ps4/input/uv_vita_motion.c
        ps4/gpu/uv_vk_formats.c
        ps4/gpu/uv_vk_shim.cpp
        ps4/gpu/uv_sdl_gpu_shim.c)
    target_include_directories(uncharted_vita PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4
        ${CMAKE_CURRENT_SOURCE_DIR}/ps4/frontend
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
        ${PS4_KIT_DIR}/runtime
        ${PS4_KIT_DIR}/gpu
        ${PS4_MESA_SRC}/include
        ${UV_SDL3_INCLUDE}
        ${UV_ZLIB_INCLUDE})
    target_compile_definitions(uncharted_vita PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS)
    set_source_files_properties(ps4/gpu/uv_vk_shim.cpp PROPERTIES COMPILE_OPTIONS "-std=c++20")
    target_link_libraries(uncharted_vita PRIVATE -lSceAudioOut -lScePad -lSceUserService -lSceVideoOut)
    ps4_kit_link_mesa(uncharted_vita)
    uv_ps4_kit_app(uncharted_vita)
endif()
