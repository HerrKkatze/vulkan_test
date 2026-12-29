cmake_minimum_required(VERSION 3.20)

project(vulkan_test LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Vulkan SDK (uses the VULKAN_SDK environment variable)
find_package(Vulkan REQUIRED)

# GLFW: bundled MinGW static build on Windows, system package on Linux
if(WIN32)
    if(MSVC)
        message(FATAL_ERROR "The bundled GLFW library is built for MinGW. Use a MinGW generator/toolchain, e.g. -G \"MinGW Makefiles\".")
    endif()

    add_library(glfw3 STATIC IMPORTED)
    set_target_properties(glfw3 PROPERTIES
        IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/lib-mingw-w64/libglfw3.a"
        INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
else()
    find_package(glfw3 QUIET)
    if(TARGET glfw)
        add_library(glfw3 ALIAS glfw)
    elseif(NOT TARGET glfw3)
        find_library(GLFW_LIBRARY NAMES glfw glfw3 REQUIRED)
        add_library(glfw3 UNKNOWN IMPORTED)
        set_target_properties(glfw3 PROPERTIES
            IMPORTED_LOCATION "${GLFW_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
        )
    endif()
endif()

add_executable(vulkan_test
    katzef_game.cpp
    Start.cpp
    Start.h
)

target_include_directories(vulkan_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(WIN32)
    target_link_libraries(vulkan_test PRIVATE
        glfw3
        Vulkan::Vulkan
        gdi32
        opengl32
    )
else()
    target_link_libraries(vulkan_test PRIVATE
        glfw3
        Vulkan::Vulkan
        GL
        X11
        pthread
        dl
    )
endif()

if(WIN32)
    target_compile_definitions(vulkan_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# Compile shaders into the build directory if glslc is available
find_program(GLSLC_EXECUTABLE
    NAMES glslc glslc.exe
    HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
)

set(SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/Shaders")

if(GLSLC_EXECUTABLE)
    set(SHADER_OUTPUTS
        "${SHADER_OUTPUT_DIR}/Vertex.spv"
        "${SHADER_OUTPUT_DIR}/Fragment.spv"
    )
    add_custom_command(
        OUTPUT ${SHADER_OUTPUTS}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_OUTPUT_DIR}"
        COMMAND "${GLSLC_EXECUTABLE}" "${SHADER_SOURCE_DIR}/Vertex.vert" -o "${SHADER_OUTPUT_DIR}/Vertex.spv"
        COMMAND "${GLSLC_EXECUTABLE}" "${SHADER_SOURCE_DIR}/Fragment.frag" -o "${SHADER_OUTPUT_DIR}/Fragment.spv"
        DEPENDS
            "${SHADER_SOURCE_DIR}/Vertex.vert"
            "${SHADER_SOURCE_DIR}/Fragment.frag"
        COMMENT "Compiling shaders with glslc"
        VERBATIM
    )
    add_custom_target(shaders ALL DEPENDS ${SHADER_OUTPUTS})
    add_dependencies(vulkan_test shaders)
    set(SHADER_FILES_TO_COPY ${SHADER_OUTPUTS})
else()
    message(STATUS "glslc not found - using precompiled shaders from Shaders/")
    set(SHADER_FILES_TO_COPY
        "${SHADER_SOURCE_DIR}/Vertex.spv"
        "${SHADER_SOURCE_DIR}/Fragment.spv"
    )
endif()

# Copy runtime assets next to the executable so it can be run from the build dir
add_custom_command(TARGET vulkan_test POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:vulkan_test>/Shaders"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:vulkan_test>/textures"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${SHADER_FILES_TO_COPY} "$<TARGET_FILE_DIR:vulkan_test>/Shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/textures/image.png" "$<TARGET_FILE_DIR:vulkan_test>/textures"
    COMMENT "Copying shaders and textures"
    VERBATIM
)

# Copy local 3D models next to the executable (model/ is not stored in git)
file(GLOB MODEL_OBJ_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/model/*.obj")
if(MODEL_OBJ_FILES)
    add_custom_command(TARGET vulkan_test POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:vulkan_test>/model"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${MODEL_OBJ_FILES} "$<TARGET_FILE_DIR:vulkan_test>/model"
        COMMENT "Copying 3D models"
        VERBATIM
    )
endif()
