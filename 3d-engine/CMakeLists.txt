add_library(engine3d STATIC
  src/audio.cpp
  src/camera.cpp
  src/character.cpp
  src/collision.cpp
  src/input.cpp
  src/level.cpp
  src/mesh.cpp
  src/nav.cpp
  src/renderer.cpp
  src/scene.cpp
  src/text.cpp
  src/texture.cpp
  src/touch.cpp
)
target_include_directories(engine3d PUBLIC include)
target_include_directories(engine3d SYSTEM PUBLIC ${raylib_SOURCE_DIR}/src)
target_link_libraries(engine3d PUBLIC raylib)
if(MSVC)
  target_compile_options(engine3d PUBLIC /W3 /utf-8 /wd4244 /wd4305)
  target_compile_definitions(engine3d PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  target_compile_options(engine3d PRIVATE -Wall -Wextra)
endif()
