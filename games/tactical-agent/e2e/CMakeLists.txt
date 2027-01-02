# End-to-end tests: every script drives the real executable and checks its state.
# On Linux every test gets its own virtual X server by default. To run them in parallel,
# configure with -DE2E_XVFB=OFF and start one server for all: xvfb-run -a ctest -j4
option(E2E_XVFB "Wrap each end-to-end test in xvfb-run" ON)
file(GLOB SCRIPTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.txt)
list(FILTER SCRIPTS EXCLUDE REGEX "CMakeLists\\.txt$")
list(SORT SCRIPTS)

set(LAUNCHER)
if(UNIX AND NOT APPLE AND E2E_XVFB)
  find_program(XVFB_RUN xvfb-run)
  if(XVFB_RUN)
    set(LAUNCHER ${XVFB_RUN} -a -s "-screen 0 1280x960x24")
  endif()
endif()

foreach(script ${SCRIPTS})
  get_filename_component(name ${script} NAME_WE)
  set(out ${CMAKE_BINARY_DIR}/e2e/${name})
  file(MAKE_DIRECTORY ${out})
  add_test(NAME e2e.${name}
    COMMAND ${LAUNCHER} $<TARGET_FILE:tactical-agent> --no-audio --test-script ${script} --out ${out})
  set_tests_properties(e2e.${name} PROPERTIES TIMEOUT 240 LABELS e2e)
  if(LAUNCHER)  # concurrent xvfb-run instances can trip over each other
    set_tests_properties(e2e.${name} PROPERTIES RESOURCE_LOCK xvfb)
  endif()
endforeach()
