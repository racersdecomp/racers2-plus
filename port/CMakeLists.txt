# Portable build: the game exe with clang (llvm-mingw), i686, x87. The only build
# Driven by tools/port.py; see PORTING.md. Also the native Linux build (x86_64; tools/linux.py, LINUX.md): what differs is
# under WIN32 / LINUX_BUILD.
cmake_minimum_required(VERSION 3.25)
project(lr2port LANGUAGES C CXX)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
# SDL3, for platform/: a static library that tools/port.py builds from the pinned source, once for all builds.
set(SDL3_LIB "" CACHE PATH "SDL3 install directory")
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static PATHS "${SDL3_LIB}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Floating point: strict SSE2 (-ffp-contract=off, no fast-math, bundled CORE-MATH), the same on every platform.
# -DLR2_X87=ON: the original's x87 arithmetic, so that a difference from it is a porting bug and not SSE rounding.
# -fms-extensions -fasm-blocks: __asm blocks, anonymous structs, __declspec.
# -fno-strict-aliasing -fwrapv: Visual C++ 6.0 assumes neither rule. No exceptions / RTTI, as in the original (no /GX, /GR).
option(LR2_X87 "x87 floating point, bit-exact with the original" OFF)
# x86_64 (tools/port.py --x64): SSE2 only, the SDL GPU backend only (64-bit Windows has no Direct3D 8), no harness.
set(X64 OFF)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(X64 ON)
endif()
if(X64)
  set(FP_FLAGS -march=x86-64 -msse2 -mfpmath=sse)
elseif(LR2_X87)
  set(FP_FLAGS -march=pentium3 -mfpmath=387 -mno-sse)
else()
  set(FP_FLAGS -march=pentium4 -msse2 -mfpmath=sse)
endif()
set(LINUX_BUILD OFF)
set(SYSTEM_FLAGS "")
set(UNWIND_FLAGS -fno-asynchronous-unwind-tables)
if(X64) # Win64 unwinds by table alone: without one a stack walk or exception dispatch through the game reads garbage
  set(UNWIND_FLAGS -fasynchronous-unwind-tables)
endif()
if(NOT WIN32)
  set(LINUX_BUILD ON)
  # -fshort-wchar: the game's text and its files are UTF-16. -fno-builtin-wcslen: clang turns the game's own length loops
  # into calls of the C library's wcslen, which counts 4-byte characters.
  # The unwind tables: for the crash log (linux/linux_compat.cpp).
  set(SYSTEM_FLAGS -fshort-wchar -fno-builtin-wcslen)
  set(UNWIND_FLAGS -fasynchronous-unwind-tables)
endif()
set(PORT_FLAGS ${FP_FLAGS} ${SYSTEM_FLAGS} -ffp-contract=off -mno-mmx -fms-extensions -fasm-blocks -fno-strict-aliasing -fwrapv
  -ferror-limit=0 -Wno-address-of-temporary -fno-delete-null-pointer-checks -fno-exceptions -fno-math-errno -fno-threadsafe-statics $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti> ${UNWIND_FLAGS} -w)
set(CMAKE_C_FLAGS_RELEASE "-O2 -g -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g -DNDEBUG")

# The units in the original's link order: the static initialisers run in that order.
include("${ROOT}/cmake/lr2_sources.cmake")
lr2_glob_sources("${ROOT}/src" SOURCES)
list(REMOVE_ITEM SOURCES "${ROOT}/src/stubs_auto.cpp")
if(LINUX_BUILD) # no network play: web_network.cpp stands for the two DirectPlay units
  list(REMOVE_ITEM SOURCES "${ROOT}/src/Engine/Networking/Network.cpp" "${ROOT}/src/Engine/Networking/PC Network.cpp")
endif()
lr2_order_sources("${ROOT}/src" SOURCES)

if(LR2_X87)
  add_compile_definitions(LR2_X87)
else()
  # Correctly rounded double transcendentals (MIT).
  set(M "${ROOT}/third_party/core-math")
  add_library(coremath STATIC "${M}/sin.c" "${M}/cos.c" "${M}/tan.c" "${M}/acos.c" "${M}/atan.c" "${M}/atan2.c" "${M}/pow.c" roundeven.c)
  set_target_properties(coremath PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
  target_compile_options(coremath PRIVATE ${FP_FLAGS} -ffp-contract=off -fno-math-errno -w
    -include "${CMAKE_CURRENT_SOURCE_DIR}/include/port_crt53.h")
endif()

add_library(xiph STATIC)
set(X "${ROOT}/third_party/xiph")
foreach(f vorbis/lib/block vorbis/lib/info ogg/src/framing vorbis/lib/synthesis ogg/src/bitwise vorbis/lib/envelope
    vorbis/lib/registry vorbis/lib/bitbuffer vorbis/lib/sharedbook vorbis/lib/window vorbis/lib/mdct vorbis/lib/lpc
    vorbis/lib/psy vorbis/lib/analysis vorbis/lib/codebook vorbis/lib/mapping0 vorbis/lib/res0 vorbis/lib/floor1
    vorbis/lib/floor0 vorbis/lib/time0 vorbis/lib/smallft vorbis/lib/lsp)
  target_sources(xiph PRIVATE "${X}/${f}.c")
endforeach()
target_include_directories(xiph PUBLIC "${X}/vorbis/include" "${X}/ogg/include" PRIVATE "${X}/vorbis/lib")
target_compile_options(xiph PRIVATE ${PORT_FLAGS})

# pl_mpeg (MIT), the movie decoder behind platform/Movie.h.
add_library(plmpeg STATIC "${ROOT}/third_party/pl_mpeg/pl_mpeg.c")
target_include_directories(plmpeg PRIVATE $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_options(plmpeg PRIVATE ${FP_FLAGS} -w)

if(X64)
  set(D3D8_SOURCES "")
  set(D3D8_LIBS "")
else()
  set(D3D8_SOURCES "${ROOT}/gfx/DeviceD3D8.cpp" d3dx_port.cpp)
  set(D3D8_LIBS d3d8)
endif()
if(LINUX_BUILD) # its static constructors run in link order by themselves
  set(SYSTEM_SOURCES web/web_compat.cpp web/web_network.cpp linux/linux_compat.cpp)
  set(SYSTEM_LIBS m dl pthread)
else()
  set(SYSTEM_SOURCES static_order.cpp)
  set(SYSTEM_LIBS dxguid winmm ole32 oleaut32 uuid user32 gdi32 advapi32 shfolder ws2_32)
endif()
add_executable(lr2 WIN32 ${SOURCES} "${ROOT}/platform/PlatformSDL.cpp" "${ROOT}/platform/SoundSDL.cpp" "${ROOT}/platform/Movie.cpp" "${ROOT}/platform/Replay.cpp" replay_state.cpp sub_frame.cpp limits.cpp netplay.cpp netplay_room.cpp netplay_history.cpp netplay_screen.cpp netplay_socket.cpp tour_shop.cpp netplay_rtc.cpp online/load.cpp lobby.cpp input.cpp touch.cpp name_tags.cpp orbit.cpp cockpit.cpp dents.cpp glyphs.cpp setup.cpp "${ROOT}/platform/GameFiles.cpp" "${ROOT}/platform/Cabinet.cpp" "${ROOT}/gfx/Select.cpp" "${ROOT}/gfx/DeviceSDL.cpp" "${ROOT}/gfx/Vr.cpp" "${ROOT}/gfx/Pixels.cpp" ${D3D8_SOURCES} port_stubs.cpp ${SYSTEM_SOURCES})
set_target_properties(lr2 PROPERTIES OUTPUT_NAME LEGORacers2)
if(LR2_XR_INCLUDE) # OpenXR's headers, as SDL's source has them (gfx/Vr.cpp)
  target_include_directories(lr2 PRIVATE "${LR2_XR_INCLUDE}")
endif()
# The original's icons and dialog, which tools/port_resources.py takes from your copy of the game
if(EXISTS "${CMAKE_BINARY_DIR}/lr2.res")
  target_link_libraries(lr2 PRIVATE "${CMAKE_BINARY_DIR}/lr2.res")
  set_property(TARGET lr2 APPEND PROPERTY LINK_DEPENDS "${CMAKE_BINARY_DIR}/lr2.res")
endif()
target_include_directories(lr2 PRIVATE "${ROOT}" "${ROOT}/src" "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_BINARY_DIR}") # there: netplay_build.h
if(LINUX_BUILD)
  target_include_directories(lr2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/web/include")
  target_compile_options(lr2 PRIVATE "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/linux/include/linux_compat.h")
endif()
target_compile_options(lr2 PRIVATE ${PORT_FLAGS} -include "${CMAKE_CURRENT_SOURCE_DIR}/include/port_compat.h")
target_compile_definitions(lr2 PRIVATE WIN32 _WINDOWS)
target_link_libraries(lr2 PRIVATE SDL3::SDL3-static plmpeg xiph ${D3D8_LIBS} ${SYSTEM_LIBS})
# netplay (netplay.cpp) reads where the units' .data and .bss are: tools/port.py turns this map into netplay_ranges.txt
if(NOT LINUX_BUILD)
  target_link_options(lr2 PRIVATE "-Wl,--Xlink=-lldmap:${CMAKE_BINARY_DIR}/LEGORacers2.lldmap")
endif()
if(NOT LR2_X87)
  target_link_libraries(lr2 PRIVATE coremath)
endif()
# Subsystem 4.0 like the original: with a later one Windows gives the window wider frames, and the client area (the back
# buffer in a window) comes out 10 pixels smaller.
# Fixed base 0x400000 like the original (state traces read absolute addresses); static C++ runtime; an MSVC-style map.
if(LINUX_BUILD)
  # The C++ library goes in: a system's may be older. Nothing is exported: the program's own operator new is the game's
  # heap, which the graphics driver's C++ in this process must not get.
  target_link_options(lr2 PRIVATE -static-libstdc++ -static-libgcc -Wl,--no-export-dynamic -Wl,--as-needed -Wl,--build-id
    "-Wl,-Map=${CMAKE_BINARY_DIR}/LEGORacers2.map")
elseif(X64)
  target_link_options(lr2 PRIVATE -static "-Wl,--Xlink=-map:${CMAKE_BINARY_DIR}/LEGORacers2.map")
else()
  # PLUS: 4 GB of addresses instead of 2: netplay's snapshots (170 MB) and the SDL backend's buffers did not fit on some tracks
  target_link_options(lr2 PRIVATE -static -Wl,--large-address-aware -Wl,--image-base,0x400000 -Wl,--disable-dynamicbase -Wl,--subsystem,windows:4.0
    -Wl,--major-os-version,4 -Wl,--minor-os-version,0
    "-Wl,--Xlink=-map:${CMAKE_BINARY_DIR}/LEGORacers2.map")
endif()

# The address sanitizer (tools/port_asan.py, with X64): the game's code, the platform layer and the graphics backend, with
# the game's heap replaced by malloc, so that a block's end is a block's end.
option(LR2_ASAN "address sanitizer" OFF)
if(LR2_ASAN)
  target_compile_definitions(lr2 PRIVATE LR2_ASAN)
  # and what x86, ARM and WebAssembly answer differently: a float too large for its integer, a shift by the width or more
  set(SANITIZE -fsanitize=address,bounds,float-cast-overflow,shift-exponent,integer-divide-by-zero)
  target_compile_options(lr2 PRIVATE ${SANITIZE} -fsanitize-recover=all -fno-omit-frame-pointer)
  target_link_options(lr2 PRIVATE ${SANITIZE})
endif()

# The rollback experiment (NETWORKING.md "Rollback", tools/rollback.py): off, nothing of it is compiled.
option(LR2_ROLLBACK "snapshot / restore / re-run test of the simulation" OFF)
if(LR2_ROLLBACK)
  target_sources(lr2 PRIVATE rollback_test.cpp)
  target_compile_definitions(lr2 PRIVATE LR2_ROLLBACK_TEST)
  target_include_directories(lr2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_options(lr2 PRIVATE "-Wl,--wrap=rand") # the CRT's seed goes in the snapshot (rollback_test.cpp)
endif()

# The harness replaces the platform layer's clock, timers and window state at their entry points: nothing may inline them.
# (C++17 for SDL's headers, in the mixer too.)
set_property(SOURCE "${ROOT}/platform/PlatformSDL.cpp" APPEND PROPERTY COMPILE_OPTIONS -fno-inline -std=gnu++17)
set_property(SOURCE "${ROOT}/platform/SoundSDL.cpp" "${ROOT}/platform/Movie.cpp" "${ROOT}/platform/Replay.cpp" "${ROOT}/gfx/DeviceSDL.cpp"
  "${ROOT}/gfx/Pixels.cpp" "${ROOT}/gfx/Vr.cpp" "${ROOT}/platform/GameFiles.cpp" "${ROOT}/platform/Cabinet.cpp" setup.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17)

# The platform layer's input against injected events and a virtual gamepad, its files, and the mixer against what was
# measured from DirectSound (tools/port.py gate).
add_executable(lr2platformtest platform_test.cpp "${ROOT}/platform/PlatformSDL.cpp" "${ROOT}/platform/SoundSDL.cpp"
  "${ROOT}/platform/Movie.cpp" "${ROOT}/platform/Replay.cpp")
set_property(SOURCE platform_test.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17)
target_include_directories(lr2platformtest PRIVATE "${ROOT}")
if(LINUX_BUILD)
  target_sources(lr2platformtest PRIVATE web/web_compat.cpp linux/linux_compat.cpp)
  target_include_directories(lr2platformtest PRIVATE web/include)
  target_compile_options(lr2platformtest PRIVATE ${SYSTEM_FLAGS} -fms-extensions -w
    "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/linux/include/linux_compat.h")
  target_link_libraries(lr2platformtest PRIVATE SDL3::SDL3-static plmpeg)
  target_link_options(lr2platformtest PRIVATE -static-libstdc++ -static-libgcc)
  add_executable(lr2cabinet cabinet_test.cpp "${ROOT}/platform/Cabinet.cpp") # tools/setup_test.py
  set_property(SOURCE cabinet_test.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17)
  target_include_directories(lr2cabinet PRIVATE "${ROOT}")
  target_link_libraries(lr2cabinet PRIVATE SDL3::SDL3-static)
  target_link_options(lr2cabinet PRIVATE -static-libstdc++ -static-libgcc)
  return() # what follows is Windows'
endif()
target_link_libraries(lr2platformtest PRIVATE SDL3::SDL3-static plmpeg dxguid)
target_link_options(lr2platformtest PRIVATE -static)
if(LR2_ASAN) # with the movie decoder
  foreach(target lr2platformtest plmpeg)
    target_compile_options(${target} PRIVATE ${SANITIZE} -fsanitize-recover=all -fno-omit-frame-pointer)
  endforeach()
  set_property(TARGET lr2platformtest PROPERTY LINK_OPTIONS ${SANITIZE})
endif()

# By hand, not in the gate: the same calls to DirectSound (captured from Windows) and to the mixer, side by side.
add_executable(lr2soundprobe EXCLUDE_FROM_ALL sound_probe.cpp "${ROOT}/platform/SoundSDL.cpp")
set_property(SOURCE sound_probe.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17)
target_include_directories(lr2soundprobe PRIVATE "${ROOT}")
target_link_libraries(lr2soundprobe PRIVATE SDL3::SDL3-static dsound dxguid winmm ole32 uuid)
target_link_options(lr2soundprobe PRIVATE -static)

if(X64)
  return() # the harness below is 32-bit
endif()

# Test harness (tools/port.py): lr2tap.dll (scripted input, fixed clock, null Direct3D, state trace; no game code) and the
# launcher that loads it into the game process.
add_library(lr2tap SHARED "${ROOT}/hook/hookmain.cpp")
target_compile_definitions(lr2tap PRIVATE LR2_TAPONLY WIN32 _WINDOWS)
target_compile_options(lr2tap PRIVATE ${PORT_FLAGS})
set_target_properties(lr2tap PROPERTIES PREFIX "")
target_link_libraries(lr2tap PRIVATE user32 gdi32 advapi32)
target_link_options(lr2tap PRIVATE -static -Wl,-e,_HookEntry@12)
add_executable(lr2launch "${ROOT}/hook/launcher.cpp")
target_compile_options(lr2launch PRIVATE ${PORT_FLAGS})
target_link_libraries(lr2launch PRIVATE user32 gdi32)
target_link_options(lr2launch PRIVATE -static)
