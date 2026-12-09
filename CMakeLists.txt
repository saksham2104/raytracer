cmake_minimum_required(VERSION 3.10)
project(DistributedRayTracer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Ray tracing is slow without optimisation, so default to Release.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)
find_package(Threads REQUIRED)   # std::thread

# Dear ImGui 1.78 (third party), used for the control panel of the viewer.
add_library(imgui STATIC
  external/imgui/imgui.cpp
  external/imgui/imgui_draw.cpp
  external/imgui/imgui_widgets.cpp
  external/imgui/imgui_impl_glfw.cpp
  external/imgui/imgui_impl_opengl3.cpp
)
target_include_directories(imgui SYSTEM PUBLIC external/imgui)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLEW)
target_link_libraries(imgui PUBLIC glfw GLEW::GLEW OpenGL::GL)
# Third-party code: do not show its compiler warnings.
if(MSVC)
  target_compile_options(imgui PRIVATE /w)
else()
  target_compile_options(imgui PRIVATE -w)
endif()

add_executable(drt
  src/main.cpp
  src/scene.cpp
  src/tracer.cpp
  src/renderer.cpp
  src/image.cpp
  src/viewer.cpp
  src/experiment.cpp
)
target_include_directories(drt SYSTEM PRIVATE external)  # stb_image_write.h
target_link_libraries(drt PRIVATE imgui Threads::Threads)

if(APPLE)
  # macOS marks OpenGL as deprecated; it still works, so hide those warnings.
  target_compile_definitions(imgui PUBLIC GL_SILENCE_DEPRECATION)
endif()
if(MSVC)
  target_compile_options(drt PRIVATE /W4)
  target_compile_definitions(drt PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(drt PRIVATE -Wall -Wextra)
endif()
