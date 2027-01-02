# The level is embedded in the executable as a byte array.
set(LEVEL ${CMAKE_CURRENT_SOURCE_DIR}/levels/factory.lvl)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${LEVEL})
file(READ ${LEVEL} LEVEL_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "'\\\\x\\1'," LEVEL_BYTES "${LEVEL_HEX}")
string(REGEX REPLACE "((........){24})" "\\1\n" LEVEL_BYTES "${LEVEL_BYTES}")
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/level_data.cpp
  CONTENT "#include \"level_data.hpp\"\nstatic const char kBytes[] = {\n${LEVEL_BYTES}0};\nextern const char* const kFactoryLevel = kBytes;\n" @ONLY)

add_executable(tactical-agent
  src/assets.cpp
  src/draw.cpp
  src/game.cpp
  src/guards.cpp
  src/hud.cpp
  src/main.cpp
  src/player.cpp
  src/portraits.cpp
  src/script.cpp
  src/sounds.cpp
  src/test_runner.cpp
  src/world.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/level_data.cpp
)
target_include_directories(tactical-agent PRIVATE src)
find_package(Threads REQUIRED)
target_link_libraries(tactical-agent PRIVATE engine3d Threads::Threads)

if(MSVC)
  # GUI subsystem (no console on double-click) while keeping a portable main().
  target_link_options(tactical-agent PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
else()
  target_compile_options(tactical-agent PRIVATE -Wall -Wextra)
  if(WIN32)
    target_link_options(tactical-agent PRIVATE -static -mwindows)
  endif()
endif()
set_target_properties(tactical-agent PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
  RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/bin
  RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_BINARY_DIR}/bin)
