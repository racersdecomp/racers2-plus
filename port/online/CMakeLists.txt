# lr2online.dll / liblr2online.so: online.h with libdatachannel and Mbed TLS. Driven by tools/online.py, which puts the
# sources together (SOURCES). With C++ exceptions, RTTI and a C++ library of its own, unlike the game.
cmake_minimum_required(VERSION 3.25)
project(lr2online LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
add_compile_options(-w "-ffile-prefix-map=${SOURCES}=online")

set(ENABLE_PROGRAMS OFF)
set(ENABLE_TESTING OFF)
set(BUILD_SHARED_LIBS OFF)
set(USE_MBEDTLS ON)
set(NO_MEDIA ON)
set(NO_TESTS ON)
set(NO_EXAMPLES ON)
add_compile_definitions(MBEDTLS_SSL_DTLS_SRTP) # libdatachannel names it, media or not
if(WIN32) # libdatachannel turns the macros off for all, usrsctp wants them
  add_compile_options("$<$<COMPILE_LANGUAGE:C>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/minmax.h>")
endif()
add_subdirectory("${SOURCES}/mbedtls" mbedtls EXCLUDE_FROM_ALL)
if(NOT TARGET MbedTLS::MbedTLS)
  add_library(MbedTLS::MbedTLS INTERFACE IMPORTED GLOBAL)
  target_link_libraries(MbedTLS::MbedTLS INTERFACE mbedtls mbedx509 mbedcrypto)
endif()
set(MbedTLS_FOUND ON)
add_subdirectory("${SOURCES}/libdatachannel" libdatachannel EXCLUDE_FROM_ALL)

add_library(lr2online SHARED online.cpp)
target_link_libraries(lr2online PRIVATE datachannel-static)
if(WIN32)
  set_target_properties(lr2online PROPERTIES PREFIX "")
  target_link_options(lr2online PRIVATE -static)
else()
  # Bound to itself: nothing of the program's or the graphics driver's gets in, nor out.
  target_link_options(lr2online PRIVATE -static-libstdc++ -static-libgcc -Wl,-Bsymbolic -Wl,--exclude-libs,ALL -Wl,--as-needed
    -Wl,--no-undefined -Wl,--build-id)
endif()
