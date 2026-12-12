if(CMAKE_CROSSCOMPILING)
  include(ExternalProject)
  set(_host_dir "${PROJECT_BINARY_DIR}/host-tools")
  if(CMAKE_HOST_WIN32)
    set(_host_exe "${_host_dir}/bin/kas2c.exe")
  else()
    set(_host_exe "${_host_dir}/bin/kas2c")
  endif()
  if(ANDROID AND CMAKE_HOST_WIN32)
    # The SDK CMake may predate the host's installed Visual Studio generator.
    find_program(HW_HOST_CMAKE NAMES cmake NO_CMAKE_FIND_ROOT_PATH)
  endif()
  if(NOT HW_HOST_CMAKE)
    set(HW_HOST_CMAKE "${CMAKE_COMMAND}")
  endif()
  ExternalProject_Add(hw_host_kas
    SOURCE_DIR "${PROJECT_SOURCE_DIR}/tools/kas2c"
    BINARY_DIR "${_host_dir}"
    CONFIGURE_COMMAND "${HW_HOST_CMAKE}" -S <SOURCE_DIR> -B <BINARY_DIR> -DCMAKE_BUILD_TYPE=Release
    BUILD_COMMAND "${HW_HOST_CMAKE}" --build <BINARY_DIR> --config Release
    INSTALL_COMMAND ""
    BUILD_ALWAYS ON
    BUILD_BYPRODUCTS "${_host_exe}")
  add_executable(kas2c IMPORTED GLOBAL)
  set_target_properties(kas2c PROPERTIES IMPORTED_LOCATION "${_host_exe}")
else()
  add_executable(kas2c tools/kas2c/kas2c.c tools/kas2c/parser.c tools/kas2c/lexer.c)
  target_compile_definitions(kas2c PRIVATE $<$<PLATFORM_ID:Windows>:YY_NO_UNISTD_H> _CRT_SECURE_NO_WARNINGS)
  target_include_directories(kas2c PRIVATE tools/kas2c)
endif()
