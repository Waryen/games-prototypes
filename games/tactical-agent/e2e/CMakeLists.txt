set(GAME_EXE $<TARGET_FILE:tactical-agent>)
set(E2E_DIR ${CMAKE_CURRENT_SOURCE_DIR})
set(E2E_OUT ${CMAKE_BINARY_DIR}/e2e-out)

function(add_game_e2e name script)
  add_test(NAME e2e_${name}
    COMMAND ${CMAKE_COMMAND}
      -DGAME_EXE=${GAME_EXE}
      -DSCRIPT=${E2E_DIR}/${script}
      -DOUTDIR=${E2E_OUT}/${name}
      -P ${E2E_DIR}/run_one.cmake)
  set_tests_properties(e2e_${name} PROPERTIES TIMEOUT 60)
endfunction()

add_game_e2e(boot boot.txt)
add_game_e2e(briefing briefing.txt)
add_game_e2e(move move.txt)
add_game_e2e(detect detect.txt)
add_game_e2e(shoot shoot.txt)
add_game_e2e(alert_evasion alert_evasion.txt)
add_game_e2e(disarm disarm.txt)
add_game_e2e(gameover gameover.txt)
