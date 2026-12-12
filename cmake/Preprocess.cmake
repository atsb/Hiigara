if(MSVC_MODE)
  execute_process(COMMAND "${COMPILER}" /nologo /EP /TC "${INPUT}"
    OUTPUT_FILE "${OUTPUT}" COMMAND_ERROR_IS_FATAL ANY)
else()
  if(TARGET_TRIPLE)
    set(target_arg "--target=${TARGET_TRIPLE}")
  endif()
  execute_process(COMMAND "${COMPILER}" ${target_arg} -E -x c "${INPUT}"
    OUTPUT_FILE "${OUTPUT}" COMMAND_ERROR_IS_FATAL ANY)
endif()
