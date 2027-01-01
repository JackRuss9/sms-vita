cmake_minimum_required(VERSION 3.20)

# Super Mario Sunshine for the PS Vita: the PC port (sms-port/, unchanged
# apart from patches/sms-port/*.patch, applied by build.sh) built with VitaSDK,
# plus the Vita runtime in vita/.
#
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
#   cmake --build build          (or just ./build.sh)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VITASDK})
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "VitaSDK toolchain")
endif()
project(sms_vita VERSION 0.1.0 LANGUAGES C CXX)


if(NOT VITA)
  message(FATAL_ERROR "Configure with VitaSDK: -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake (or use ./build.sh)")
endif()
if(EXISTS "$ENV{VITASDK}/share/vita.cmake")
  include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
endif()

set(SMS_VITA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/vita)
set(SMS_VITA_TITLEID "SMSV00001" CACHE STRING "The VPK's title ID (9 characters)")

# The game assumes 32-bit pointers, which the Vita has.
set(SMS_ARCH 32 CACHE STRING "" FORCE)
# The GameCube compiler's char is signed; ARM's is not.
add_compile_options(-fsigned-char)
# VitaSDK's compiler makes enums as small as their values (ABI tag
# enum_size: Packed); the GameCube compiler's are 4 bytes, and the game lays
# structures holding enums over its files (vertex formats, ...). The port is
# built with 4-byte enums; vita/src keeps VitaSDK's (system interfaces).
add_compile_options(-fno-short-enums)
# Host headers newlib does not have (dlfcn.h, execinfo.h, sys/mman.h), searched
# after the system's, so the port's own wrappers' #include_next reaches them.
add_compile_options("SHELL:-idirafter ${SMS_VITA_DIR}/include")
# No libdl: dlopen/dlsym are vita/src/posix_shims.cpp.
set(CMAKE_DL_LIBS "")
set(SMS_GX_BUILD_TESTS OFF CACHE BOOL "" FORCE)
# SMS_VITA_O3=1 ./build.sh (build-o3/): -O3 instead of the port's -O2 for
# everything (after the build type's flags on the command line, so it wins).
option(SMS_VITA_O3 "Compile with -O3" OFF)
set(SMS_VITA_BUILD_TAG "")
if(SMS_VITA_O3)
  add_compile_options(-O3)
  set(SMS_VITA_BUILD_TAG ", -O3")
endif()
set(SMS_VITA_LTO "OFF" CACHE STRING "Link-time optimisation: OFF, GX (graphics layer) or ALL")
if(SMS_VITA_LTO STREQUAL "ALL")  # (before the port's targets, so all of them get it)
  add_compile_options(-flto=auto -ffat-lto-objects)
  # the game's operator new hands out 8-aligned blocks (decomp patch
  # zzzzzzzz-vita-9B): what GCC assumes once it inlines across files
  add_compile_definitions(SMS_VITA_NEW_ALIGN8)
endif()
add_subdirectory(sms-port ${CMAKE_BINARY_DIR}/port)
# SMS_VITA_LTO=1 ./build.sh (build-lto/): link-time optimisation for the
# graphics layer (sms_gx, the render thread's code): calls between its files
# can be inlined. Fat objects keep the plain code too.
# SMS_VITA_LTO=2 ./build.sh (build-lto-all/): for everything compiled here,
# the game's code too. Save states then load the position only:
# tools/savestate_ranges.py finds the game's data in the link map by the
# archive members it came from, which link-time optimisation renames (it
# warns and writes no ranges; the port falls back to portable states).
if(SMS_VITA_LTO STREQUAL "GX")
  target_compile_options(sms_gx PRIVATE -flto=auto -ffat-lto-objects)
  target_link_options(sms PRIVATE -flto=auto -O2)
  string(APPEND SMS_VITA_BUILD_TAG ", LTO graphics")
elseif(SMS_VITA_LTO STREQUAL "ALL")
  target_link_options(sms PRIVATE -flto=auto -O2)
  string(APPEND SMS_VITA_BUILD_TAG ", LTO all")
  # (the game's code: sms-port/CMakeLists.txt, before its operator new rename)
endif()
# vita-elf-create cannot convert position-independent code (its GOT
# relocations, R_ARM_BASE_PREL), which sms_gx asks for on desktop hosts.
set_target_properties(sms_gx PROPERTIES POSITION_INDEPENDENT_CODE OFF)

# The graphics libraries (vita/deps.sh, run by build.sh): vitaGL and what it needs.
set(SMS_VITA_DEPS "${CMAKE_CURRENT_SOURCE_DIR}/deps/prefix" CACHE PATH "Where vita/deps.sh built vitaGL")
if(NOT EXISTS "${SMS_VITA_DEPS}/lib/libvitaGL.a")
  message(FATAL_ERROR "vitaGL is missing from ${SMS_VITA_DEPS}: run ./build.sh (it builds it first)")
endif()

target_sources(sms PRIVATE
  ${SMS_VITA_DIR}/src/null_gl.cpp
  ${SMS_VITA_DIR}/src/posix_shims.cpp
  ${SMS_VITA_DIR}/src/printf_c99.cpp
  ${SMS_VITA_DIR}/src/text_pad.c
  ${SMS_VITA_DIR}/src/vita_gl.cpp
  ${SMS_VITA_DIR}/src/vita_log.cpp
  ${SMS_VITA_DIR}/src/vita_main.cpp
  ${SMS_VITA_DIR}/src/vita_menu.cpp
  ${SMS_VITA_DIR}/src/vita_pad.cpp
  ${SMS_VITA_DIR}/src/vita_perf.cpp)
set_source_files_properties(
  ${SMS_VITA_DIR}/src/posix_shims.cpp ${SMS_VITA_DIR}/src/printf_c99.cpp ${SMS_VITA_DIR}/src/vita_main.cpp
  ${SMS_VITA_DIR}/src/vita_perf.cpp ${SMS_VITA_DIR}/src/vita_pad.cpp
  TARGET_DIRECTORY sms PROPERTIES COMPILE_OPTIONS -fshort-enums)
# The commit built (build.sh passes it), logged at start-up. The property is
# set in the directory of the target that compiles the file (sms, in port/).
set(SMS_VITA_COMMIT "unknown" CACHE STRING "commit being built")
set_source_files_properties(${SMS_VITA_DIR}/src/vita_main.cpp TARGET_DIRECTORY sms PROPERTIES
  COMPILE_DEFINITIONS "SMS_VITA_COMMIT=\"${SMS_VITA_COMMIT}${SMS_VITA_BUILD_TAG}\"")
# vitaGL's header (and its GL types) only here; the graphics layer has its own.
set_source_files_properties(${SMS_VITA_DIR}/src/vita_gl.cpp ${SMS_VITA_DIR}/src/vita_menu.cpp TARGET_DIRECTORY sms
  PROPERTIES COMPILE_OPTIONS -fshort-enums INCLUDE_DIRECTORIES "${SMS_VITA_DEPS}/include")
set_source_files_properties(${SMS_VITA_DIR}/src/null_gl.cpp TARGET_DIRECTORY sms PROPERTIES
  INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/sms-port/platform/gx/third_party")
# The profiling build (SMS_VITA_PROFILE=1 ./build.sh, in build-profile/): every
# function of the port reports entry and exit to vita/src/vita_prof.cpp, whose
# sampler logs the busiest functions. The C++ library's headers are left out.
option(SMS_VITA_PROFILE "Build with the sampling profiler (slower)" OFF)
if(SMS_VITA_PROFILE)
  foreach(t sms_game sms_gx sms)
    # Without exception tables: with them, the instrumented functions'
    # cleanup code was entered with no exception in flight while a stage
    # loaded (std::terminate). Nothing in the port catches an exception.
    # The small helpers called per word, byte or vertex are left out too
    # (-exclude-function-list matches names): instrumented, each call cost
    # more than its work and the profile showed them (be32, zoneCount...)
    # far above what they cost in the normal build.
    target_compile_options(${t} PRIVATE -finstrument-functions
      "$<$<CXX_COMPILER_ID:GNU>:-finstrument-functions-exclude-file-list=include/c++,/bits/>"
      "$<$<CXX_COMPILER_ID:GNU>:-finstrument-functions-exclude-function-list=be16,be32,zoneCount,ZoneTimer,hostArg,sext11,xff,xfMemF,loadComp,readVec,readClr,readIdx,fetch,physToPtr,hashRotl,countVerts,bpPlain,bpTexReg,layoutFor,glcCap,primitiveIndices,primitiveEnd,arrayElem,writeCP,markXfMemDirty,onXfMemChange,monoSeconds>"
      $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
  endforeach()
  target_sources(sms PRIVATE ${SMS_VITA_DIR}/src/vita_prof.cpp)
  set_source_files_properties(
    ${SMS_VITA_DIR}/src/vita_prof.cpp ${SMS_VITA_DIR}/src/vita_perf.cpp ${SMS_VITA_DIR}/src/posix_shims.cpp
    ${SMS_VITA_DIR}/src/printf_c99.cpp ${SMS_VITA_DIR}/src/vita_main.cpp ${SMS_VITA_DIR}/src/vita_pad.cpp
    ${SMS_VITA_DIR}/src/vita_gl.cpp ${SMS_VITA_DIR}/src/vita_menu.cpp
    TARGET_DIRECTORY sms PROPERTIES COMPILE_OPTIONS "-fshort-enums;$<$<CXX_COMPILER_ID:GNU>:-fno-instrument-functions>")
endif()
# Padding at the end of the code segment, when vita-elf-create needs the room
# (vita/src/text_pad.c; build.sh measures and sets it).
set(SMS_VITA_TEXT_PAD 0 CACHE STRING "Bytes of read-only padding (set by build.sh)")
set_source_files_properties(${SMS_VITA_DIR}/src/text_pad.c TARGET_DIRECTORY sms PROPERTIES
  COMPILE_DEFINITIONS "SMS_VITA_TEXT_PAD=${SMS_VITA_TEXT_PAD}")
# Per-thread CPU in the log (vita/src/vita_perf.cpp).
target_link_options(sms PRIVATE -Wl,--wrap=pthread_create -Wl,-q)
# Objects with 4-byte enums and VitaSDK's libraries (packed enums) meet at the
# link; nothing passes enum-sized fields between them.
target_link_options(sms PRIVATE -Wl,--no-enum-size-warning)
# The save states' pictures (sms_gx's gx_savestate_overlay.cpp): platform/
# savestate only refers to them weakly, which does not take that object out
# of the library.
target_link_options(sms PRIVATE -Wl,-u,GXPC_SaveStateThumbnail -Wl,-u,GXPC_SetSaveStateApi)
# newlib here has no C99 printf formats (%zu): the printf family is wrapped
# to rewrite them (vita/src/printf_c99.cpp).
foreach(fn printf fprintf sprintf snprintf vprintf vfprintf vsprintf vsnprintf)
  target_link_options(sms PRIVATE -Wl,--wrap=${fn})
endforeach()
# SceShaccCgExt reads module information (sceKernelGetModuleInfo), whose stub
# library is named differently across VitaSDK versions.
find_library(SMS_VITA_MODULEMGR NAMES SceKernelModulemgr_stub SceKernelModuleMgr_stub SceModulemgr_stub
  PATHS "$ENV{VITASDK}/arm-vita-eabi/lib" NO_DEFAULT_PATH)
if(NOT SMS_VITA_MODULEMGR)
  set(SMS_VITA_MODULEMGR "")
endif()
target_link_libraries(sms PRIVATE
  ${SMS_VITA_DEPS}/lib/libvitaGL.a
  ${SMS_VITA_DEPS}/lib/libvitashark.a
  ${SMS_VITA_DEPS}/lib/libSceShaccCgExt.a
  ${SMS_VITA_DEPS}/lib/libmathneon.a
  taihen_stub
  SceShaccCg_stub
  SceGxm_stub
  SceDisplay_stub
  SceCommonDialog_stub
  SceAppMgr_stub
  SceCtrl_stub
  SceTouch_stub
  SceAudio_stub
  SceLibKernel_stub
  ${SMS_VITA_MODULEMGR}
  # (libstdc++ sees no threads here: std::thread throws and std::mutex does
  # nothing; forcing them on crashed at start-up. Code that needs them uses
  # pthreads directly, as gx_glthread.cpp does on the Vita.)
  pthread
  SceRtc_stub
  ScePower_stub
  SceNet_stub
  SceNetCtl_stub
  SceAppUtil_stub
  SceSysmodule_stub
  SceKernelDmacMgr_stub
  m)

if(COMMAND vita_create_self)
  # Extended memory (ATTRIBUTE2=12): more RAM for the game and, later, the GPU.
  set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d PARENTAL_LEVEL=1 -d ATTRIBUTE2=12")
  # The program is built in port/ (sms-port's own CMake); VitaSDK's helpers
  # look for it here, beside them, so it is written here instead.
  set_target_properties(sms PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
  vita_create_self(eboot.bin ${CMAKE_BINARY_DIR}/sms UNSAFE)
  # The ELF comes from another directory's target: build it first.
  add_dependencies(sms-velf sms)
  # The home screen's pictures: your own in livearea/ (vita/livearea/make.py)
  # or the default ones in vita/livearea/ (original pictures, no game artwork).
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/livearea/icon0.png")
    set(SMS_VITA_LIVEAREA "${CMAKE_CURRENT_SOURCE_DIR}/livearea")
  else()
    set(SMS_VITA_LIVEAREA "${SMS_VITA_DIR}/livearea")
  endif()
  vita_create_vpk(sms.vpk ${SMS_VITA_TITLEID} eboot.bin
    VERSION 01.20
    NAME "Super Mario Sunshine"
    FILE ${SMS_VITA_LIVEAREA}/icon0.png sce_sys/icon0.png
         ${SMS_VITA_LIVEAREA}/bg.png sce_sys/livearea/contents/bg.png
         ${SMS_VITA_LIVEAREA}/startup.png sce_sys/livearea/contents/startup.png
         ${SMS_VITA_LIVEAREA}/template.xml sce_sys/livearea/contents/template.xml)
endif()
