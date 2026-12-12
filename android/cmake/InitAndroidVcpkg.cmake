# Injected by Gradle at project() via CMAKE_PROJECT_INCLUDE.
# Uses the NDK toolchain AGP already supplies. Do NOT replace that toolchain
# with scripts/buildsystems/vcpkg.cmake after Gradle initializes CMake.
if(NOT ANDROID OR NOT PROJECT_IS_TOP_LEVEL)
  return()
endif()

if(NOT DEFINED HIIGARA_ANDROID_VCPKG_INSTALL_ROOT)
  message(FATAL_ERROR "Gradle must set HIIGARA_ANDROID_VCPKG_INSTALL_ROOT")
endif()
if(ANDROID_ABI STREQUAL "arm64-v8a")
  set(_hiigara_triplet arm64-hiigara-android)
elseif(ANDROID_ABI STREQUAL "x86_64")
  set(_hiigara_triplet x64-hiigara-android)
else()
  message(FATAL_ERROR "Unsupported Hiigara Android ABI: ${ANDROID_ABI}")
endif()
# Match EnsureAndroidVcpkg.cmake's per-ABI manifest installation roots.
# Shared vcpkg manifest roots cause the second ABI restore to remove the first.
set(HIIGARA_ANDROID_VCPKG_PREFIX
  "${HIIGARA_ANDROID_VCPKG_INSTALL_ROOT}/targets/${_hiigara_triplet}/${_hiigara_triplet}")

# Android Studio's IDE sync configures CMake before Gradle can execute its
# dependency tasks. Restore the missing ABI here as well: Build remains one-click
# and opening the project for the first time no longer fails during sync.
set(_hiigara_missing_android_dependencies FALSE)
foreach(_hiigara_required IN ITEMS include/SDL3/SDL.h include/libavcodec/avcodec.h)
  if(NOT EXISTS "${HIIGARA_ANDROID_VCPKG_PREFIX}/${_hiigara_required}")
    set(_hiigara_missing_android_dependencies TRUE)
  endif()
endforeach()
foreach(_hiigara_lib IN ITEMS libSDL3.so libopenal.so libavformat.so
    libavcodec.so libavutil.so libswscale.so libswresample.so)
  if(NOT EXISTS "${HIIGARA_ANDROID_VCPKG_PREFIX}/lib/${_hiigara_lib}" AND
     NOT EXISTS "${HIIGARA_ANDROID_VCPKG_PREFIX}/bin/${_hiigara_lib}")
    set(_hiigara_missing_android_dependencies TRUE)
  endif()
endforeach()
if(HW_NETWORK AND NOT EXISTS "${HIIGARA_ANDROID_VCPKG_PREFIX}/lib/libSDL3_net.so" AND
    NOT EXISTS "${HIIGARA_ANDROID_VCPKG_PREFIX}/bin/libSDL3_net.so")
  set(_hiigara_missing_android_dependencies TRUE)
endif()
if(_hiigara_missing_android_dependencies)
  set(HIIGARA_ANDROID_VCPKG_TRIPLET "${_hiigara_triplet}")
  include("${CMAKE_CURRENT_LIST_DIR}/EnsureAndroidVcpkg.cmake")
endif()

# NDK toolchains set FIND_ROOT_PATH_MODE_PACKAGE=ONLY. Both prefixes are
# needed to allow built-in find_library and find_package CONFIG to succeed.
list(PREPEND CMAKE_PREFIX_PATH "${HIIGARA_ANDROID_VCPKG_PREFIX}")
list(PREPEND CMAKE_FIND_ROOT_PATH "${HIIGARA_ANDROID_VCPKG_PREFIX}")
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")

find_package(SDL3 CONFIG REQUIRED)
find_package(OpenAL REQUIRED)
find_package(FFMPEG MODULE REQUIRED)
find_package(SDL3_net CONFIG QUIET)

# Apply as a deferred operation so we never assume the name/order of the
# native game target. Keeps the desktop CMakeLists.txt unchanged.
function(_hiigara_android_vcpkg_link)
  foreach(_target IN ITEMS hiigara homeworld)
    if(TARGET ${_target})
      target_link_libraries(${_target} PRIVATE SDL3::SDL3 OpenAL::OpenAL
        FFMPEG::avformat FFMPEG::avcodec FFMPEG::avutil
        FFMPEG::swscale FFMPEG::swresample)
      target_compile_definitions(${_target} PRIVATE HW_ENABLE_MOVIES)
      if(HW_NETWORK)
        if(NOT TARGET SDL3_net::SDL3_net)
          message(FATAL_ERROR "HW_NETWORK=ON requires SDL3_net::SDL3_net")
        endif()
        target_link_libraries(${_target} PRIVATE SDL3_net::SDL3_net)
      endif()
      message(STATUS "Hiigara Android vcpkg libraries attached to ${_target}")
    endif()
  endforeach()
endfunction()
cmake_language(DEFER CALL _hiigara_android_vcpkg_link)
