# An Android-local FindFFMPEG module for the vcpkg binary set.
# Works without pkg-config and keeps the existing hw_ffmpeg CMake integration.
# Intentionally not used on Windows/Linux/macOS.
if(NOT ANDROID)
  message(FATAL_ERROR "Hiigara's Android FindFFMPEG must not be used for desktop builds")
endif()

if(NOT DEFINED HIIGARA_ANDROID_VCPKG_PREFIX OR NOT IS_DIRECTORY "${HIIGARA_ANDROID_VCPKG_PREFIX}")
  message(FATAL_ERROR "HIIGARA_ANDROID_VCPKG_PREFIX is not configured. Run :app:installAndroidDependencies first.")
endif()

find_path(FFMPEG_INCLUDE_DIRS NAMES libavcodec/avcodec.h
  PATHS "${HIIGARA_ANDROID_VCPKG_PREFIX}/include" NO_DEFAULT_PATH)
set(FFMPEG_LIBRARY_DIRS "${HIIGARA_ANDROID_VCPKG_PREFIX}/lib")

foreach(_component IN ITEMS avformat avcodec avutil swscale swresample)
  string(TOUPPER "${_component}" _upper)
  find_library(FFMPEG_${_upper}_LIBRARY NAMES ${_component}
    PATHS "${HIIGARA_ANDROID_VCPKG_PREFIX}/lib" NO_DEFAULT_PATH)
  list(APPEND _hiigara_required FFMPEG_${_upper}_LIBRARY)
  if(FFMPEG_${_upper}_LIBRARY)
    if(NOT FFMPEG_${_upper}_LIBRARY MATCHES "\\.so($|\\.)")
      message(FATAL_ERROR "Hiigara Android requires shared ${_component}; got ${FFMPEG_${_upper}_LIBRARY}")
    endif()
    if(NOT TARGET FFMPEG::${_component})
      add_library(FFMPEG::${_component} SHARED IMPORTED GLOBAL)
      set_target_properties(FFMPEG::${_component} PROPERTIES
        IMPORTED_LOCATION "${FFMPEG_${_upper}_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_INCLUDE_DIRS}")
    endif()
    list(APPEND FFMPEG_LIBRARIES "${FFMPEG_${_upper}_LIBRARY}")
    set(FFMPEG_${_component}_FOUND TRUE)
  endif()
endforeach()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(FFMPEG REQUIRED_VARS
  FFMPEG_INCLUDE_DIRS ${_hiigara_required})
set(FFMPEG_FOUND ${FFMPEG_FOUND})
mark_as_advanced(FFMPEG_INCLUDE_DIRS ${_hiigara_required})
