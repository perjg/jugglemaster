# jmlib for the native ports: add_subdirectory(path/to/src/jmlib), then link jmcore and/or jmlib.
# The web build (src/jmwasm/Makefile) and the Apple apps (src/jmapple) build the same sources their own way.
cmake_minimum_required(VERSION 3.16)
project(jmlib CXX)

# The apps' shared logic (jm_core.h): no GL and no engine
file(GLOB JMCORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/core/*.cpp)
add_library(jmcore STATIC ${JMCORE_SOURCES})
target_include_directories(jmcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core/include)
target_compile_features(jmcore PUBLIC cxx_std_17)

# The engine and its C API (jm_capi.h) with the shader renderer: OpenGL ES 3 (Android, ANGLE on Windows,
# Linux), or desktop OpenGL with JMLIB_GLES off. JMLIB_GL_CORE runs the OpenGL ES 3 renderer in a desktop
# core-profile context (3.3 or later; GTK on macOS), with GLSL 3.30 shaders. The caller makes the GL context
# and links GL; in a core-profile context the caller also keeps a vertex array object bound.
option(JMLIB_GLES "Render with OpenGL ES 3" ON)
option(JMLIB_GL_CORE "Render the OpenGL ES 3 path in a desktop core-profile context" OFF)
add_library(jmlib STATIC
  jm_capi.cpp
  diagram.cpp
  generator.cpp
  passing_check.cpp
  passing_grid.cpp
  jmlib.cpp
  jmlib_wrapper.cpp
  render_jm_flat.cpp
  util.cpp
  validator.cpp
  prefs.cpp
  jugglesaver/engine.cpp
  jugglesaver/shader_manager.cpp
  jugglesaver/jmlib_jsaver.cpp
  jugglesaver/js_validator.cpp
  jugglesaver/js_passing.cpp
  jugglesaver/routine.cpp
  jugglesaver/formation.cpp
  jugglesaver/render_shader.cpp
  jugglesaver/render_common.cpp
  jugglesaver/gltrackball.cpp
  jugglesaver/trackball.cpp
)
target_include_directories(jmlib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(jmlib PUBLIC JUGGLESAVER_SUPPORT USE_SHADER_RENDERING
  $<$<OR:$<BOOL:${JMLIB_GLES}>,$<BOOL:${JMLIB_GL_CORE}>>:USE_OPENGL_ES>
  $<$<BOOL:${JMLIB_GL_CORE}>:JMLIB_GL_CORE>)
target_compile_features(jmlib PUBLIC cxx_std_17)

# The engine reads its pattern and style tables as signed bytes
foreach(target jmcore jmlib)
  if(NOT MSVC)
    target_compile_options(${target} PRIVATE -fsigned-char)
  endif()
endforeach()
