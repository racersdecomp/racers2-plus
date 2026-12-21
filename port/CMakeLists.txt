# Portable build: the game exe with clang (llvm-mingw), i686, x87. Separate from the matching build in ../CMakeLists.txt
# (Visual C++ 6.0), which does not include this directory. Driven by tools/port.py; see PORTING.md.
cmake_minimum_required(VERSION 3.25)
project(lr2port LANGUAGES C CXX)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(DX8SDK_DIR "${ROOT}/tools/dx8sdk" CACHE PATH "DirectX 8.0 SDK root (DirectShow base classes)")
if(NOT EXISTS "${DX8SDK_DIR}/samples/multimedia/directshow/baseclasses/streams.h")
  message(FATAL_ERROR "No DirectX 8 SDK in ${DX8SDK_DIR}: python tools/fetch_toolchain.py --parts dx8sdk")
endif()
set(BASECLASSES "${DX8SDK_DIR}/samples/multimedia/directshow/baseclasses")

set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# -mfpmath=387 -mno-sse: the original's x87 arithmetic, so a difference is a porting bug and not SSE rounding.
# -fms-extensions -fasm-blocks: __asm blocks, anonymous structs, __declspec.
# -fno-strict-aliasing -fwrapv: Visual C++ 6.0 assumes neither rule. No exceptions / RTTI, as in the original (no /GX, /GR).
set(PORT_FLAGS -march=pentium3 -mfpmath=387 -mno-sse -mno-mmx -fms-extensions -fasm-blocks -fno-strict-aliasing -fwrapv
  -ferror-limit=0 -Wno-address-of-temporary -fno-delete-null-pointer-checks -fno-exceptions -fno-math-errno -fno-threadsafe-statics $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti> -fno-asynchronous-unwind-tables -w)
set(CMAKE_C_FLAGS_RELEASE "-O2 -g -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g -DNDEBUG")

# The units in the original's link order: the static initialisers run in that order.
include("${ROOT}/cmake/lr2_sources.cmake")
lr2_glob_sources("${ROOT}/src" SOURCES)
list(REMOVE_ITEM SOURCES "${ROOT}/src/stubs_auto.cpp")
lr2_order_sources("${ROOT}/src" SOURCES)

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

# DirectShow base classes, compiled from the local SDK copy (never stored in the repository).
add_library(strmbase STATIC)
# strmbase_edited/ holds copies with local edits: the game's own (tools/sdkpatch.py) and one header fix.
set(EDITED "${CMAKE_BINARY_DIR}/strmbase_edited")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
foreach(f renbase amfilter combase wxutil ctlutil wxlist mtype)
  execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${ROOT}/tools/sdkpatch.py" "${BASECLASSES}/${f}.cpp" "${EDITED}/${f}.cpp"
    COMMAND_ERROR_IS_FATAL ANY)
  target_sources(strmbase PRIVATE "${EDITED}/${f}.cpp")
endforeach()
file(READ "${BASECLASSES}/ctlutil.h" h)
string(REPLACE "    operator=(LONG);" "    void operator=(LONG);" h "${h}") # implicit int
file(WRITE "${EDITED}/ctlutil.h.new" "${h}")
file(COPY_FILE "${EDITED}/ctlutil.h.new" "${EDITED}/ctlutil.h" ONLY_IF_DIFFERENT)
target_include_directories(strmbase SYSTEM BEFORE PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" "${EDITED}" "${BASECLASSES}")
target_compile_options(strmbase PRIVATE -include "${CMAKE_CURRENT_SOURCE_DIR}/include/port_compat.h")
target_compile_definitions(strmbase PUBLIC AM_NOVTABLE= _WIN32_DCOM)
target_compile_options(strmbase PRIVATE ${PORT_FLAGS})

add_executable(lr2 WIN32 ${SOURCES} d3dx_port.cpp port_stubs.cpp)
set_target_properties(lr2 PROPERTIES OUTPUT_NAME LEGORacers2)
target_include_directories(lr2 PRIVATE "${ROOT}/src" "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(lr2 PRIVATE ${PORT_FLAGS} -include "${CMAKE_CURRENT_SOURCE_DIR}/include/port_compat.h")
target_compile_definitions(lr2 PRIVATE WIN32 _WINDOWS)
target_link_libraries(lr2 PRIVATE strmbase xiph d3d8 dinput8 dsound dxguid strmiids winmm ole32 oleaut32 uuid
  user32 gdi32 advapi32 shfolder)
# Fixed base 0x400000 like the original (state traces read absolute addresses); static C++ runtime; an MSVC-style map.
target_link_options(lr2 PRIVATE -static -Wl,--image-base,0x400000 -Wl,--disable-dynamicbase
  "-Wl,--Xlink=-map:${CMAKE_BINARY_DIR}/LEGORacers2.map")

# The harness replaces the clock and movie functions at their entry points: nothing may inline them.
set_property(SOURCE "${ROOT}/src/Engine/Core/Timing.cpp" APPEND PROPERTY COMPILE_OPTIONS -fno-inline)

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
