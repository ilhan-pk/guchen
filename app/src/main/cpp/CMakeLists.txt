cmake_minimum_required(VERSION 3.22.1)
project(guchen LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT ANDROID_NDK AND CMAKE_ANDROID_NDK)
    set(ANDROID_NDK "${CMAKE_ANDROID_NDK}")
endif()

set(GUCHEN_CPP_DIR ${CMAKE_CURRENT_SOURCE_DIR})
set(GUCHEN_REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(GUCHEN_SCRIPT ${GUCHEN_REPO_ROOT}/scripts/embed_spirv.py)
set(GUCHEN_SHADER_DIR ${GUCHEN_CPP_DIR}/shaders)
set(GUCHEN_GENERATED_HEADER ${CMAKE_CURRENT_BINARY_DIR}/shaders_generated.h)

# ---------------------------------------------------------------------------------------------
# Locate a GLSL -> SPIR-V compiler. The NDK ships glslc in shader-tools on most releases; CI also
# installs glslang-tools, and a user-provided path can be passed via -DGUCHEN_GLSL_COMPILER=...
# ---------------------------------------------------------------------------------------------
set(GUCHEN_GLSL_COMPILER "" CACHE FILEPATH "Path to glslc or glslangValidator")

if(NOT GUCHEN_GLSL_COMPILER)
    if(CMAKE_HOST_WIN32)
        set(GUCHEN_HOST_TAG "windows-x86_64")
    elseif(CMAKE_HOST_APPLE)
        set(GUCHEN_HOST_TAG "darwin-x86_64")
    else()
        set(GUCHEN_HOST_TAG "linux-x86_64")
    endif()

    set(GUCHEN_COMPILER_HINTS
        "$ENV{ANDROID_NDK}/shader-tools/${GUCHEN_HOST_TAG}"
        "$ENV{ANDROID_NDK}/toolchains/llvm/prebuilt/${GUCHEN_HOST_TAG}/bin"
        "$ENV{ANDROID_NDK_HOME}/shader-tools/${GUCHEN_HOST_TAG}"
        "${ANDROID_NDK}/shader-tools/${GUCHEN_HOST_TAG}"
        "${ANDROID_NDK}/toolchains/llvm/prebuilt/${GUCHEN_HOST_TAG}/bin"
    )

    find_program(GUCHEN_GLSLC glslc HINTS ${GUCHEN_COMPILER_HINTS})
    find_program(GUCHEN_GLSLANG glslangValidator HINTS ${GUCHEN_COMPILER_HINTS})

    if(GUCHEN_GLSLC)
        set(GUCHEN_GLSL_COMPILER "${GUCHEN_GLSLC}" CACHE FILEPATH "Path to glslc" FORCE)
    elseif(GUCHEN_GLSLANG)
        set(GUCHEN_GLSL_COMPILER "${GUCHEN_GLSLANG}" CACHE FILEPATH "Path to glslangValidator" FORCE)
    else()
        message(FATAL_ERROR
            "No GLSL->SPIR-V compiler found. Install glslang-tools (glslangValidator) or pass "
            "-DGUCHEN_GLSL_COMPILER=/path/to/glslc or glslangValidator.")
    endif()
endif()
message(STATUS "GUCHEN shader compiler: ${GUCHEN_GLSL_COMPILER}")

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    set(GUCHEN_PYTHON "${Python3_EXECUTABLE}")
else()
    find_program(GUCHEN_PYTHON python3 REQUIRED)
endif()

set(GUCHEN_SHADER_FILES
    ${GUCHEN_SHADER_DIR}/world.vert
    ${GUCHEN_SHADER_DIR}/world.frag
    ${GUCHEN_SHADER_DIR}/sky.vert
    ${GUCHEN_SHADER_DIR}/sky.frag
    ${GUCHEN_SHADER_DIR}/post.vert
    ${GUCHEN_SHADER_DIR}/post.frag
    ${GUCHEN_SHADER_DIR}/ui.vert
    ${GUCHEN_SHADER_DIR}/ui.frag
)

add_custom_command(
    OUTPUT ${GUCHEN_GENERATED_HEADER}
    COMMAND "${GUCHEN_PYTHON}" "${GUCHEN_SCRIPT}" "${GUCHEN_GLSL_COMPILER}" "${GUCHEN_SHADER_DIR}" "${GUCHEN_GENERATED_HEADER}"
    DEPENDS ${GUCHEN_SHADER_FILES} ${GUCHEN_SCRIPT}
    COMMENT "Compiling GUCHEN GLSL shaders to embedded SPIR-V"
    VERBATIM
)

# ---------------------------------------------------------------------------------------------
# android_native_app_glue (from the NDK)
# ---------------------------------------------------------------------------------------------
add_library(native_app_glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)
target_include_directories(native_app_glue PUBLIC
    ${ANDROID_NDK}/sources/android/native_app_glue
)
target_link_libraries(native_app_glue PUBLIC android log)

# ---------------------------------------------------------------------------------------------
# Native Vulkan game library -> libguchen.so
# ---------------------------------------------------------------------------------------------
add_library(guchen SHARED
    main.cpp
    game.cpp
    game_ui.cpp
    game_ui_screens.cpp
    game_visuals.cpp
    world.cpp
    world_landmarks.cpp
    world_scenery.cpp
    ui.cpp
    audio.cpp
    renderer.cpp
    renderer_core.cpp
    renderer_resources.cpp
    renderer_pipelines.cpp
    ${GUCHEN_GENERATED_HEADER}
)

target_include_directories(guchen PRIVATE
    ${GUCHEN_CPP_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_compile_options(guchen PRIVATE
    -O2
    -fno-exceptions
    -fno-rtti
    -Wall
    -Wextra
    -Wno-unused-parameter
)
target_compile_definitions(guchen PRIVATE VK_USE_PLATFORM_ANDROID_KHR=1)

# libvulkan.so is an NDK platform library (API 24+), linked like android/log.
target_link_libraries(guchen PRIVATE
    native_app_glue
    vulkan
    android
    log
    m
    OpenSLES
)

# android_native_app_glue exports ANativeActivity_onCreate from this shared library.
target_link_options(guchen PRIVATE "-u" "ANativeActivity_onCreate")

set_target_properties(guchen PROPERTIES
    OUTPUT_NAME "guchen"
    PREFIX "lib"
)
