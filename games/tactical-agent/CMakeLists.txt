add_executable(tactical-agent
  src/main.cpp
  src/game.cpp
  src/factory.cpp
  src/portraits.cpp
  src/test_harness.cpp
)

target_include_directories(tactical-agent PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(tactical-agent PRIVATE engine3d)

if(WIN32)
  target_compile_definitions(tactical-agent PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  if(MSVC)
    target_compile_options(tactical-agent PRIVATE /W3 /utf-8)
    set_target_properties(tactical-agent PROPERTIES WIN32_EXECUTABLE TRUE)
  else()
    target_compile_options(tactical-agent PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # GUI subsystem + fully static runtime so double-click works with no extra DLLs.
    target_link_options(tactical-agent PRIVATE
      -static
      -static-libgcc
      -static-libstdc++
      -mwindows
    )
  endif()
else()
  target_compile_options(tactical-agent PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

set_target_properties(tactical-agent PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
  RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/bin
  RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_BINARY_DIR}/bin
)
