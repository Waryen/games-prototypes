cmake_minimum_required(VERSION 3.18)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 14.0 CACHE STRING "Oldest supported iOS version")
endif()
project(games_prototypes LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Static MSVC runtime so the Windows exe does not need the VC redistributable.
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# iPhone and iPad: cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
    message(FATAL_ERROR "The iOS application needs the Xcode generator: add -G Xcode")
  endif()
  enable_language(OBJC)
endif()

option(PROJECT_TESTS "Register the end-to-end tests" ON)

include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(RAYLIB_SOURCES_ONLY)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")  # raylib has no iOS platform: only its sources are used, see 3d-engine/platform/ios
  set(RAYLIB_SOURCES_ONLY SOURCE_SUBDIR not-used)
endif()
FetchContent_Declare(
  raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 6.2
  GIT_SHALLOW TRUE
  ${RAYLIB_SOURCES_ONLY}
)
FetchContent_MakeAvailable(raylib)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  add_subdirectory(3d-engine/platform/ios)
endif()

add_subdirectory(3d-engine)
add_subdirectory(games/tactical-agent)

if(PROJECT_TESTS)
  enable_testing()
  add_subdirectory(games/tactical-agent/e2e)
endif()
