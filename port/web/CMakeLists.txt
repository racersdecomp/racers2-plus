# Browser build: the game as WebAssembly (Emscripten, SDL GPU on WebGPU). Driven by tools/web.py; see WEB.md.
cmake_minimum_required(VERSION 3.25)
project(lr2web LANGUAGES C CXX)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(SDL3_LIB "" CACHE PATH "SDL3 install directory")
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static PATHS "${SDL3_LIB}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")

# As port/CMakeLists.txt's default (strict IEEE) build. wasm has no x87: nothing else to choose.
# -fshort-wchar: the game's text and its localisation files are UTF-16 (port/web/include/web_compat.h).
# -mnontrapping-fptoint: a float out of an int's range must not trap (x86 gives 0x80000000; this saturates).
# -msimd128: every browser with WebGPU has it. The mixer's sums are the ones that gain.
set(FP_FLAGS -ffp-contract=off -fno-math-errno -mnontrapping-fptoint -msimd128)
# -fno-builtin-wcslen: clang turns the game's own length loops into calls of the C library's wcslen, which counts
# 4-byte characters here.
set(PORT_FLAGS ${FP_FLAGS} -fshort-wchar -fno-builtin-wcslen -fms-extensions -fno-strict-aliasing -fwrapv -ferror-limit=0 -Wno-address-of-temporary -Wno-c++11-narrowing
  -fno-delete-null-pointer-checks -fno-exceptions -fno-threadsafe-statics $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti> -w)

include("${ROOT}/cmake/lr2_sources.cmake")
lr2_glob_sources("${ROOT}/src" SOURCES)
# No network play: web_network.cpp stands for the two DirectPlay units.
list(REMOVE_ITEM SOURCES "${ROOT}/src/stubs_auto.cpp" "${ROOT}/src/Engine/Networking/Network.cpp"
  "${ROOT}/src/Engine/Networking/PC Network.cpp")
lr2_order_sources("${ROOT}/src" SOURCES)

set(M "${ROOT}/third_party/core-math")
add_library(coremath STATIC "${M}/sin.c" "${M}/cos.c" "${M}/tan.c" "${M}/acos.c" "${M}/atan.c" "${M}/atan2.c" "${M}/pow.c" ../roundeven.c)
set_target_properties(coremath PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
target_compile_options(coremath PRIVATE ${FP_FLAGS} -w)
# wasm has no floating point exception flags: their names are missing from <fenv.h>.
target_compile_definitions(coremath PRIVATE FE_INVALID=0 FE_DIVBYZERO=0 FE_OVERFLOW=0 FE_UNDERFLOW=0 FE_INEXACT=0)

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

add_library(plmpeg STATIC "${ROOT}/third_party/pl_mpeg/pl_mpeg.c")
target_include_directories(plmpeg PRIVATE $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_options(plmpeg PRIVATE ${FP_FLAGS} -w)

# Everything but the link options, once; the two programs differ only in how they suspend.
add_library(game OBJECT ${SOURCES} "${ROOT}/platform/PlatformSDL.cpp" "${ROOT}/platform/SoundSDL.cpp"
  "${ROOT}/platform/Movie.cpp" "${ROOT}/platform/Replay.cpp" ../replay_state.cpp ../input.cpp ../touch.cpp ../name_tags.cpp ../orbit.cpp ../cockpit.cpp ../dents.cpp ../glyphs.cpp ../sub_frame.cpp ../limits.cpp ../netplay.cpp ../netplay_room.cpp ../netplay_history.cpp
  ../netplay_screen.cpp ../tour_shop.cpp ../netplay_socket.cpp ../netplay_rtc.cpp ../lobby.cpp web_online.cpp "${ROOT}/gfx/Select.cpp"
  "${ROOT}/gfx/DeviceSDL.cpp" "${ROOT}/gfx/Pixels.cpp" "${ROOT}/gfx/Vr.cpp" ../port_stubs.cpp web_compat.cpp web_sound.cpp web_network.cpp)
target_include_directories(game PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" "${ROOT}" "${ROOT}/src"
  "${CMAKE_BINARY_DIR}") # there: netplay_build.h
target_compile_options(game PRIVATE ${PORT_FLAGS} $<$<COMPILE_LANGUAGE:CXX>:-fno-sized-deallocation> "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/include/web_compat.h"
  "SHELL:-include ${ROOT}/port/include/port_compat.h")
target_compile_definitions(game PRIVATE WIN32 _WINDOWS)
target_link_libraries(game PUBLIC SDL3::SDL3-static plmpeg xiph coremath)
set_property(SOURCE "${ROOT}/platform/PlatformSDL.cpp" "${ROOT}/platform/SoundSDL.cpp" "${ROOT}/platform/Movie.cpp"
  "${ROOT}/platform/Replay.cpp" "${ROOT}/gfx/DeviceSDL.cpp" "${ROOT}/gfx/Pixels.cpp" "${ROOT}/gfx/Vr.cpp" web_compat.cpp
  APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17)

# Two programs: lr2-jspi suspends with JSPI (small, fast), lr2 with Asyncify (any browser with WebGPU). shell.html picks.
foreach(mode asyncify jspi)
  if(mode STREQUAL jspi)
    set(name lr2-jspi)
    set(suspend -sJSPI)
  else()
    set(name lr2)
    set(suspend -sASYNCIFY -sASYNCIFY_STACK_SIZE=1048576)
  endif()
  add_executable(${name} $<TARGET_OBJECTS:game>)
  target_link_libraries(${name} PRIVATE game)
  target_link_options(${name} PRIVATE ${suspend} -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=268435456 -sSTACK_SIZE=8388608
    -sFORCE_FILESYSTEM -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,ENV,callMain,addRunDependency,removeRunDependency
    -sINVOKE_RUN=0 -sEXIT_RUNTIME=0 -lidbfs.js
    "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/web_sound.js" "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/web_card.js"
    "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/web_perf.js"
    --profiling-funcs "-Wl,-Map=${CMAKE_BINARY_DIR}/${name}.map")
  set_property(TARGET ${name} APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web_sound.js" "${CMAKE_CURRENT_SOURCE_DIR}/web_card.js" "${CMAKE_CURRENT_SOURCE_DIR}/web_perf.js")
endforeach()
configure_file(shell.html "${CMAKE_BINARY_DIR}/index.html" COPYONLY)
