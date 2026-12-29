# Configure with [fxsdk build-cg], which provides the toolchain file and
# module path of the fxSDK for the Casio fx-CG50.
cmake_minimum_required(VERSION 3.15)
project(ARNOTES C)

include(GenerateG3A)
find_package(Gint 2.9 REQUIRED)

set(SOURCES
    src/main.c
    src/utf8.c
    src/arabic.c
    src/render.c
    src/fs.c
    src/search.c
    src/viewer.c
    src/calc_launcher.c
)

add_executable(arnotes ${SOURCES})

target_include_directories(arnotes PRIVATE src)
target_compile_options(arnotes PRIVATE -std=c11 -Wall -Wextra -Os -Wstack-usage=512 -Werror -fstack-usage)
target_link_libraries(arnotes Gint::Gint)

if("${FXSDK_PLATFORM_LONG}" STREQUAL "fxCG50")
    generate_g3a(
        TARGET arnotes
        OUTPUT "ARNOTES.g3a"
        NAME "ARNOTES"
        ICONS assets-cg/icon-uns.png assets-cg/icon-sel.png
    )
else()
    message(FATAL_ERROR "This project targets fx-CG50. Build with: fxsdk build-cg")
endif()
