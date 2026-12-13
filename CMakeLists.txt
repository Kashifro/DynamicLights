cmake_minimum_required(VERSION 3.20)
project(DynamicLights C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)

FetchContent_Declare(gamepwnage
    GIT_REPOSITORY https://github.com/bitwaree/gamepwnage.git
    GIT_TAG de5f3a9e6d887fc849b15ddd75c29745cf327227
)
FetchContent_MakeAvailable(gamepwnage)
configure_file(
    "${gamepwnage_SOURCE_DIR}/LICENSE"
    "${CMAKE_BINARY_DIR}/gamepwnage-LICENSE.txt"
    COPYONLY
)

find_program(XXD_EXECUTABLE xxd REQUIRED)
file(GLOB SHADER_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.glsl")

set(EMBEDDED_SHADERS)
foreach(SHADER IN LISTS SHADER_FILES)
    get_filename_component(SHADER_NAME "${SHADER}" NAME_WE)
    set(HEADER "${CMAKE_CURRENT_BINARY_DIR}/dl_${SHADER_NAME}.h")
    execute_process(
        COMMAND "${XXD_EXECUTABLE}" -i -n "dl_${SHADER_NAME}" "${SHADER}"
        OUTPUT_FILE "${HEADER}"
        RESULT_VARIABLE XXD_RESULT
    )
    if(NOT "${XXD_RESULT}" STREQUAL "0")
        message(FATAL_ERROR "Failed to embed ${SHADER}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SHADER}")
    list(APPEND EMBEDDED_SHADERS "${HEADER}")
endforeach()

add_library(mcpelauncherdynlights SHARED
    src/main.c
    src/lights/held.c
    src/mc/actor.c
    src/render/render.c
    src/render/rewrite.c
    src/settings/config.c
    src/ui/menu.c
    src/util/sigscan.c
    ${EMBEDDED_SHADERS}
)

target_include_directories(mcpelauncherdynlights PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_options(mcpelauncherdynlights PRIVATE
    -Os
    -fvisibility=hidden
    -ffunction-sections
    -fdata-sections
    -Wall
    -Wextra
    -pthread
)
target_link_libraries(mcpelauncherdynlights PRIVATE gamepwnage EGL GLESv2 dl m)
target_link_options(mcpelauncherdynlights PRIVATE
    -pthread
    -Wl,--gc-sections
    -Wl,-z,nodelete
    -Wl,--as-needed
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/linker.ld
    -Wl,--strip-all
)
set_target_properties(mcpelauncherdynlights PROPERTIES
    OUTPUT_NAME dynlights
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
