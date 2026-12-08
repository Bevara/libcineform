cmake_minimum_required(VERSION 3.7)
project(Filters)

include(filters.cmake)

add_definitions(-fpic)

SET(LIBCINEFORM_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/dec_cfhd.c
        ${CMAKE_CURRENT_SOURCE_DIR}/cfhd_decode.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/cfhd_stubs.c
)

# libCFHDDecoderStatic.a is the decoder half of GoPro's CineForm SDK, built
# with cineform.patch (third_parties/build_thirdparties.sh): its thread pools
# run on the caller's thread, and its SSE2 on emscripten's emulation.
SET(LIBCINEFORM_LIBS
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libCFHDDecoderStatic.a
)

SET(LIBCINEFORM_INC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/cineform
)

add_filter(libcineform
        "${LIBCINEFORM_SRC}"
        "${LIBCINEFORM_LIBS}"
        []
        ""
        "${LIBCINEFORM_INC}"
        ""
        "1")
