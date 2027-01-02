add_library(engine3d STATIC
  src/mesh.cpp
  src/texture.cpp
  src/collision.cpp
  src/nav.cpp
  src/renderer.cpp
  src/anim.cpp
  src/audio.cpp
  src/input.cpp
  src/hud.cpp
  src/scene.cpp
  src/camera.cpp
  src/level.cpp
)

target_include_directories(engine3d PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(engine3d PUBLIC raylib)

if(MSVC)
  target_compile_options(engine3d PRIVATE /W3 /utf-8)
else()
  target_compile_options(engine3d PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
