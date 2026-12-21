# The game's source tree, used by port/CMakeLists.txt.
#   src/Game Code/<folder>/   the objects the original linked from the command line (folders: notes/workers/op319.md)
#   src/Engine/<folder>/      the objects of the original's engine library
#   src/stubs_auto.cpp        generated (tools/autostub.py)
# Headers are included by their path below src/: #include "Game Code/Overlay/Font.h". Only src/ itself is on the include
# path: a folder there would let Engine/Core/Memory.h shadow the CRT's <memory.h>, and CMake writes include directories
# with a space as 8.3 short names (GAMECO~1), which would end up in the debug information.
set(LR2_SRC_ROOTS "Game Code" "Engine")

# lr2_glob_sources(<src dir> <out>): every game unit (not src/xiphgap/)
macro(lr2_glob_sources src out)
  file(GLOB ${out} CONFIGURE_DEPENDS "${src}/*.cpp" "${src}/*.c")
  foreach(d ${LR2_SRC_ROOTS})
    file(GLOB_RECURSE lr2_glob_part CONFIGURE_DEPENDS "${src}/${d}/*.cpp" "${src}/${d}/*.c")
    list(APPEND ${out} ${lr2_glob_part})
  endforeach()
endmacro()

# lr2_order_sources(<src dir> <var>): put the units in the original's link order (tools/link_order.txt), others last. The
# order of the objects is the order of the static initialisers, so it must not depend on the file names.
macro(lr2_order_sources src var)
  get_filename_component(lr2_order_src "${src}" ABSOLUTE)
  file(STRINGS "${lr2_order_src}/../tools/link_order.txt" lr2_order_lines REGEX "^[^#]")
  set(lr2_ordered "")
  foreach(l ${lr2_order_lines})
    string(STRIP "${l}" l)
    list(FIND ${var} "${lr2_order_src}/${l}" i)
    if(NOT i EQUAL -1)
      list(APPEND lr2_ordered "${lr2_order_src}/${l}")
      list(REMOVE_AT ${var} ${i})
    endif()
  endforeach()
  set(${var} ${lr2_ordered} ${${var}})
endmacro()
