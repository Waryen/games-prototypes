if(NOT GAME_EXE OR NOT SCRIPT OR NOT OUTDIR)
  message(FATAL_ERROR "GAME_EXE, SCRIPT and OUTDIR are required")
endif()

file(MAKE_DIRECTORY ${OUTDIR})
set(STATE ${OUTDIR}/state.txt)
set(SHOT ${OUTDIR}/shot.png)

execute_process(
  COMMAND ${GAME_EXE} --test-script ${SCRIPT} --dump-state ${STATE} --screenshot ${SHOT} --width 960 --height 720
  RESULT_VARIABLE rc
  OUTPUT_VARIABLE out
  ERROR_VARIABLE err
)
message("${out}")
message("${err}")
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "game exited with ${rc}")
endif()
if(NOT EXISTS ${STATE})
  message(FATAL_ERROR "missing state dump ${STATE}")
endif()
if(NOT EXISTS ${SHOT})
  message(FATAL_ERROR "missing screenshot ${SHOT}")
endif()
file(SIZE ${SHOT} shot_size)
if(shot_size LESS 800)
  message(FATAL_ERROR "screenshot too small: ${shot_size}")
endif()
