set(HW_PREPROCESS_TARGET "")
if(CMAKE_C_COMPILER_TARGET)
  set(HW_PREPROCESS_TARGET "${CMAKE_C_COMPILER_TARGET}")
endif()
set(HW_GENERATED)
set(_kas2c_dep kas2c)
if(TARGET hw_host_kas)
  list(APPEND _kas2c_dep hw_host_kas)
endif()
file(GLOB mission_scripts CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/Missions/SinglePlayer/*.kas"
  "${PROJECT_SOURCE_DIR}/src/Missions/Tutorials/*.kas")
foreach(script IN LISTS mission_scripts)
  get_filename_component(name "${script}" NAME_WE)
  set(base "${PROJECT_BINARY_DIR}/generated/${name}")
  add_custom_command(OUTPUT "${base}.kp"
    COMMAND ${CMAKE_COMMAND} -DCOMPILER=${CMAKE_C_COMPILER} -DMSVC_MODE=${MSVC} -DTARGET_TRIPLE=${HW_PREPROCESS_TARGET}
      -DINPUT=${script} -DOUTPUT=${base}.kp -P "${PROJECT_SOURCE_DIR}/cmake/Preprocess.cmake"
    DEPENDS "${script}" VERBATIM)
  add_custom_command(OUTPUT "${base}.c" "${base}.h" "${base}.func.c"
    COMMAND $<TARGET_FILE:kas2c> "${base}.kp" "${base}.c" "${base}.h" "${base}.func.c"
    DEPENDS ${_kas2c_dep} "${base}.kp" VERBATIM)
  list(APPEND HW_GENERATED "${base}.c" "${base}.h" "${base}.func.c")
endforeach()
add_custom_command(OUTPUT "${PROJECT_BINARY_DIR}/generated/wrapped_functions.h"
  COMMAND ${CMAKE_COMMAND} -DCOMPILER=${CMAKE_C_COMPILER} -DMSVC_MODE=${MSVC} -DTARGET_TRIPLE=${HW_PREPROCESS_TARGET}
    -DINPUT=${PROJECT_SOURCE_DIR}/src/Game/functions.h
    -DOUTPUT=${PROJECT_BINARY_DIR}/generated/wrapped_functions.h
    -P "${PROJECT_SOURCE_DIR}/cmake/Preprocess.cmake"
  DEPENDS src/Game/functions.h src/Game/wrap.h src/Game/wrap_types.h VERBATIM)
list(APPEND HW_GENERATED "${PROJECT_BINARY_DIR}/generated/wrapped_functions.h")
