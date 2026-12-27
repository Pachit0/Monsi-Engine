cmake_minimum_required(VERSION 4.4)

# GLFW
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

add_subdirectory(glfw)

# Glad
add_library(glad STATIC glad/src/glad.c)
target_include_directories(glad PUBLIC glad/include)

# ImGui
file(GLOB IMGUI_SRC
    imgui-docking/imgui.cpp
    imgui-docking/imgui_draw.cpp
    imgui-docking/imgui_widgets.cpp
    imgui-docking/imgui_tables.cpp
    imgui-docking/imgui_demo.cpp
    imgui-docking/backends/imgui_impl_glfw.cpp
    imgui-docking/backends/imgui_impl_opengl3.cpp
)
add_library(imgui STATIC ${IMGUI_SRC})
target_include_directories(imgui PUBLIC imgui-docking imgui-docking/backends)
target_link_libraries(imgui PUBLIC glfw glad)

# GLM as interface
add_library(glm INTERFACE)
target_include_directories(glm INTERFACE glm)

# spdlog
add_subdirectory(spdlog)

# stb_image - single header
add_library(stb_image INTERFACE)
target_include_directories(stb_image INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/stb_image
)

# entt - single header
add_library(entt INTERFACE)
target_include_directories(entt INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/entt
)

# assimp
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INJECT_DEBUG_POSTFIX OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(assimp)

# ImPlot
file(GLOB IMPLOT_SRC
    implot/implot.cpp
    implot/implot_demo.cpp
    implot/implot_items.cpp
)
add_library(implot STATIC ${IMPLOT_SRC})
target_include_directories(implot PUBLIC implot)
target_link_libraries(implot PUBLIC imgui)

# yaml-cpp
set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(YAML_MSVC_SHARED_RT ON CACHE BOOL "" FORCE)
add_subdirectory(yaml-cpp)

# ImGuizmo
add_library(ImGuizmo STATIC ImGuizmo/src/ImGuizmo.cpp)
target_include_directories(ImGuizmo PUBLIC ImGuizmo/src)
target_link_libraries(ImGuizmo PUBLIC imgui)
add_subdirectory(ImGuizmo)

# Jolt Physics
set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(USE_STATIC_C_RUNTIME OFF CACHE BOOL "" FORCE)

set(USE_AVX2 ON CACHE BOOL "" FORCE)
set(USE_SSE4_2 ON CACHE BOOL "" FORCE)

add_subdirectory(JoltPhysics/Build)

# SoLoud
add_subdirectory(SoLoud)

if(MSVC)
    set_target_properties(Jolt PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
    )
endif()