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
  src/touch_ui.cpp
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

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  file(STRINGS VERSION GAME_VERSION LIMIT_COUNT 1)
  set(TEAM "" CACHE STRING "Apple developer team used to sign the application")
  set(BUNDLE_ID "com.waryen.tactical-agent" CACHE STRING "Application identifier, unique per signing team")
  configure_file(ios/Info.plist.in ${CMAKE_CURRENT_BINARY_DIR}/Info.plist @ONLY)
  target_sources(tactical-agent PRIVATE ios/Assets.xcassets)
  set_source_files_properties(ios/Assets.xcassets PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  # Same rounding as on a PC: the scripted missions play out identically.
  target_compile_options(engine3d PRIVATE -ffp-contract=off)
  target_compile_options(tactical-agent PRIVATE -ffp-contract=off)
  set_target_properties(tactical-agent PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_BINARY_DIR}/Info.plist
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${BUNDLE_ID}
    XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
    XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${TEAM}"
    XCODE_GENERATE_SCHEME ON)
endif()
