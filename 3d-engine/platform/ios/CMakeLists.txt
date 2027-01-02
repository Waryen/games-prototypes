# raylib for iOS: its unmodified sources plus the platform layer of this folder.
set(R ${raylib_SOURCE_DIR}/src)
add_library(raylib STATIC
  rcore_ios.c
  raudio_ios.m
  ios_app.m
  ios_app.h
  ${R}/rshapes.c
  ${R}/rtextures.c
  ${R}/rtext.c
  ${R}/rmodels.c
)
target_include_directories(raylib PUBLIC ${R} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} gl)
target_compile_definitions(raylib
  PUBLIC ENG_PLATFORM_IOS GRAPHICS_API_OPENGL_ES3
  PRIVATE GLES_SILENCE_DEPRECATION)
target_compile_options(raylib PRIVATE -w)
set_source_files_properties(ios_app.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-Wall")
foreach(f UIKit CoreGraphics QuartzCore OpenGLES GameController AVFoundation AudioToolbox CoreAudio CoreFoundation Foundation)
  target_link_libraries(raylib PUBLIC "-framework ${f}")
endforeach()
