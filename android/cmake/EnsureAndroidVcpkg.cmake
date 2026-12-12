# Restore Hiigara's Android vcpkg packages from CMake's configure step.
#
# Why: Android Studio invokes externalNativeBuild's CMake configure during IDE
# sync, BEFORE Gradle runs preBuild/prepareAndroidVcpkg/install* tasks. A
# Gradle dependsOn on those tasks alone cannot satisfy project sync.
#
# This file is included only when an ABI's vcpkg installation is absent.
# No changes to the NDK toolchain are made. The NDK remains the CMake toolchain
# passed by Android Gradle Plugin; vcpkg supplies ONLY native packages.

if(NOT DEFINED HIIGARA_ANDROID_VCPKG_TOOL_ROOT OR
   "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}" STREQUAL "")
  message(FATAL_ERROR "Gradle must pass HIIGARA_ANDROID_VCPKG_TOOL_ROOT")
endif()
if(NOT DEFINED HIIGARA_ANDROID_VCPKG_INSTALL_ROOT OR
   "${HIIGARA_ANDROID_VCPKG_INSTALL_ROOT}" STREQUAL "")
  message(FATAL_ERROR "Gradle must pass HIIGARA_ANDROID_VCPKG_INSTALL_ROOT")
endif()
if(NOT DEFINED HIIGARA_ANDROID_VCPKG_TRIPLET OR
   "${HIIGARA_ANDROID_VCPKG_TRIPLET}" STREQUAL "")
  message(FATAL_ERROR "Gradle must pass HIIGARA_ANDROID_VCPKG_TRIPLET")
endif()
if(NOT DEFINED HIIGARA_ANDROID_VCPKG_MANIFEST_DIR OR
   "${HIIGARA_ANDROID_VCPKG_MANIFEST_DIR}" STREQUAL "")
  message(FATAL_ERROR "Gradle must pass HIIGARA_ANDROID_VCPKG_MANIFEST_DIR")
endif()
if(NOT DEFINED HIIGARA_ANDROID_VCPKG_OVERLAY_DIR OR
   "${HIIGARA_ANDROID_VCPKG_OVERLAY_DIR}" STREQUAL "")
  message(FATAL_ERROR "Gradle must pass HIIGARA_ANDROID_VCPKG_OVERLAY_DIR")
endif()

# These values are literal paths supplied by Gradle. Do not accept a guessed
# host triplet; a Windows vcpkg installation is not an Android library set.
if(NOT EXISTS "${HIIGARA_ANDROID_VCPKG_MANIFEST_DIR}/vcpkg.json")
  message(FATAL_ERROR "Missing Android vcpkg manifest: ${HIIGARA_ANDROID_VCPKG_MANIFEST_DIR}/vcpkg.json")
endif()
if(NOT EXISTS "${HIIGARA_ANDROID_VCPKG_OVERLAY_DIR}/${HIIGARA_ANDROID_VCPKG_TRIPLET}.cmake")
  message(FATAL_ERROR "Missing Android vcpkg triplet: ${HIIGARA_ANDROID_VCPKG_TRIPLET}")
endif()

# Manifest-mode `vcpkg install` treats --x-install-root as the desired state
# for ONE triplet. Pointing arm64 and x64 at the same install root makes the
# second restore mark the first one's packages `purge ok not-installed`.
# Give every ABI an independent manifest status database and package prefix.
set(_h_triplet_install_root
    "${HIIGARA_ANDROID_VCPKG_INSTALL_ROOT}/targets/${HIIGARA_ANDROID_VCPKG_TRIPLET}")
set(_h_prefix "${_h_triplet_install_root}/${HIIGARA_ANDROID_VCPKG_TRIPLET}")
set(_h_vcpkg "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}/vcpkg")
if(CMAKE_HOST_WIN32)
  set(_h_vcpkg "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}/vcpkg.exe")
endif()

# Prevent two simultaneously configured ABIs from cloning into the same tree
# or running separate vcpkg installs concurrently. File lock is released when
# this *CMake* configure exits, including on errors.
file(MAKE_DIRECTORY "${HIIGARA_ANDROID_VCPKG_INSTALL_ROOT}")
file(LOCK "${HIIGARA_ANDROID_VCPKG_INSTALL_ROOT}/.hiigara-configure.lock"
  GUARD PROCESS TIMEOUT 3600 RESULT_VARIABLE _h_lock_result)
if(NOT "${_h_lock_result}" STREQUAL "0")
  message(FATAL_ERROR "Could not acquire Android vcpkg restore lock: ${_h_lock_result}")
endif()

# Another configuration process may have installed the libraries while we
# waited for the lock.
set(_h_required_headers include/SDL3/SDL.h include/libavcodec/avcodec.h)
set(_h_required_shared libSDL3.so libopenal.so
    libavformat.so libavcodec.so libavutil.so
    libswscale.so libswresample.so)
if(HW_NETWORK OR HIIGARA_ANDROID_REQUIRE_SDL3_NET)
  list(APPEND _h_required_shared libSDL3_net.so)
endif()
function(_hiigara_android_is_restored out)
  set(_complete TRUE)
  foreach(_file IN LISTS _h_required_headers)
    if(NOT EXISTS "${_h_prefix}/${_file}")
      set(_complete FALSE)
    endif()
  endforeach()
  foreach(_name IN LISTS _h_required_shared)
    if(NOT EXISTS "${_h_prefix}/lib/${_name}" AND
       NOT EXISTS "${_h_prefix}/bin/${_name}")
      set(_complete FALSE)
    endif()
  endforeach()
  set(${out} "${_complete}" PARENT_SCOPE)
endfunction()
_hiigara_android_is_restored(_h_complete)
set(_h_missing TRUE)
if(_h_complete)
  set(_h_missing FALSE)
endif()
if(NOT _h_missing)
  message(STATUS "Hiigara Android vcpkg ${HIIGARA_ANDROID_VCPKG_TRIPLET}: already installed")
  return()
endif()

if(NOT EXISTS "${_h_vcpkg}")
  if(NOT EXISTS "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}/bootstrap-vcpkg.bat" AND
     NOT EXISTS "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}/bootstrap-vcpkg.sh")
    if(EXISTS "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}")
      message(FATAL_ERROR
        "vcpkg directory exists without bootstrap-vcpkg: ${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}")
    endif()
    find_program(_h_git NAMES git REQUIRED)
    get_filename_component(_h_tool_parent "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}" DIRECTORY)
    file(MAKE_DIRECTORY "${_h_tool_parent}")
    message(STATUS "Hiigara Android: cloning pinned vcpkg into ${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}")
    execute_process(COMMAND "${_h_git}" clone --depth 1 --branch 2026.10.16
      https://github.com/microsoft/vcpkg.git "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}"
      RESULT_VARIABLE _h_res OUTPUT_VARIABLE _h_out ERROR_VARIABLE _h_err)
    if(NOT _h_res EQUAL 0)
      message(FATAL_ERROR "Automatic vcpkg checkout failed (${_h_res}):\n${_h_out}\n${_h_err}")
    endif()
  endif()
  message(STATUS "Hiigara Android: bootstrapping vcpkg")
  if(CMAKE_HOST_WIN32)
    set(_h_bootstrap cmd /c "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}/bootstrap-vcpkg.bat" -disableMetrics)
  else()
    set(_h_bootstrap sh "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}/bootstrap-vcpkg.sh" -disableMetrics)
  endif()
  execute_process(COMMAND ${_h_bootstrap}
    WORKING_DIRECTORY "${HIIGARA_ANDROID_VCPKG_TOOL_ROOT}"
    RESULT_VARIABLE _h_res OUTPUT_VARIABLE _h_out ERROR_VARIABLE _h_err)
  if(NOT _h_res EQUAL 0 OR NOT EXISTS "${_h_vcpkg}")
    message(FATAL_ERROR "Automatic vcpkg bootstrap failed (${_h_res}):\n${_h_out}\n${_h_err}")
  endif()
endif()

# The Gradle-invoked dependency tasks set this environment variable explicitly;
# for Android Studio CMake sync it needs to be set here too.
set(_h_ndk "${CMAKE_ANDROID_NDK}")
if(NOT _h_ndk OR NOT IS_DIRECTORY "${_h_ndk}")
  set(_h_ndk "${ANDROID_NDK}")
endif()
if(NOT _h_ndk OR NOT IS_DIRECTORY "${_h_ndk}")
  message(FATAL_ERROR "Android NDK path not supplied by Gradle/CMake")
endif()

message(STATUS "Hiigara Android: restoring ${HIIGARA_ANDROID_VCPKG_TRIPLET} to isolated root ${_h_triplet_install_root}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env
    "ANDROID_NDK_HOME=${_h_ndk}" "ANDROID_NDK_ROOT=${_h_ndk}"
    "${_h_vcpkg}" install
    "--triplet=${HIIGARA_ANDROID_VCPKG_TRIPLET}"
    "--overlay-triplets=${HIIGARA_ANDROID_VCPKG_OVERLAY_DIR}"
    "--x-manifest-root=${HIIGARA_ANDROID_VCPKG_MANIFEST_DIR}"
    "--x-install-root=${_h_triplet_install_root}"
  WORKING_DIRECTORY "${HIIGARA_ANDROID_VCPKG_MANIFEST_DIR}"
  RESULT_VARIABLE _h_res OUTPUT_VARIABLE _h_out ERROR_VARIABLE _h_err)
if(NOT _h_res EQUAL 0)
  message(FATAL_ERROR "Android vcpkg restore failed for ${HIIGARA_ANDROID_VCPKG_TRIPLET} "
    "(${_h_res}):\n${_h_out}\n${_h_err}")
endif()
_hiigara_android_is_restored(_h_complete)
if(NOT _h_complete)
  message(FATAL_ERROR
    "vcpkg returned success but Android shared libraries are still incomplete "
    "for ${HIIGARA_ANDROID_VCPKG_TRIPLET}. Expected release .so files in "
    "${_h_prefix}/lib (or bin), plus SDL3 and FFmpeg headers. "
    "Check the vcpkg output below for unsupported ports, triplets, or static-only builds:\n${_h_out}\n${_h_err}")
endif()
message(STATUS "Hiigara Android: ${HIIGARA_ANDROID_VCPKG_TRIPLET} restored")
