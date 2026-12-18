cmake_minimum_required(VERSION 3.22)
project(PulseStudio VERSION 0.29.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
# Prerelease label ("rc1"), empty for a final release. The app reports PROJECT_VERSION-label,
# the online updater compares against it, and a release tag must be v<that string>.
set(PULSE_PRERELEASE "rc2" CACHE STRING "Prerelease label; empty for a final release")
if(PULSE_PRERELEASE)
 set(PULSE_VERSION_STRING "${PROJECT_VERSION}-${PULSE_PRERELEASE}")
else()
 set(PULSE_VERSION_STRING "${PROJECT_VERSION}")
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.11 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_gui_app(PulseStudio PRODUCT_NAME "Pulse Studio")
target_sources(PulseStudio PRIVATE Source/Main.cpp Source/Platform.cpp)
target_compile_definitions(PulseStudio PRIVATE JUCE_WEB_BROWSER=0 JUCE_PLUGINHOST_VST3=1 PULSE_VERSION="${PULSE_VERSION_STRING}")
# Build identification (Source/BuildInfo.h): the executable reports the exact commit,
# branch and build time it came from. Regenerated before every build, so a rebuild after
# a checkout or commit never keeps a stale revision; only this small file recompiles.
find_package(Git QUIET)
set(PULSE_BUILD_INFO_CPP "${CMAKE_BINARY_DIR}/generated/PulseBuildInfo.cpp")
set(PULSE_BUILD_INFO_ARGS -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -DOUTPUT=${PULSE_BUILD_INFO_CPP} -DGIT_EXECUTABLE=${GIT_EXECUTABLE})
execute_process(COMMAND "${CMAKE_COMMAND}" ${PULSE_BUILD_INFO_ARGS} -P "${CMAKE_SOURCE_DIR}/cmake/PulseBuildInfo.cmake")
add_custom_target(PulseBuildInfo
 COMMAND "${CMAKE_COMMAND}" ${PULSE_BUILD_INFO_ARGS} -P "${CMAKE_SOURCE_DIR}/cmake/PulseBuildInfo.cmake"
 BYPRODUCTS "${PULSE_BUILD_INFO_CPP}"
 COMMENT "Recording source revision for Pulse Studio"
 VERBATIM)
target_sources(PulseStudio PRIVATE "${PULSE_BUILD_INFO_CPP}")
add_dependencies(PulseStudio PulseBuildInfo)
# Online update needs HTTPS. Windows and macOS use the system stack; on Linux JUCE uses libcurl,
# loaded at run time (libcurl4), so the app still starts on systems without it (no updates then).
if(UNIX AND NOT APPLE)
 target_compile_definitions(PulseStudio PRIVATE JUCE_USE_CURL=1 JUCE_LOAD_CURL_SYMBOLS_LAZILY=1)
else()
 target_compile_definitions(PulseStudio PRIVATE JUCE_USE_CURL=0)
endif()
if(APPLE)
 target_compile_definitions(PulseStudio PRIVATE JUCE_PLUGINHOST_AU=1)
endif()
# JUCE 8.0.11 provides the ASIO headers; no manual SDK installation is needed.
if(WIN32)
 target_compile_definitions(PulseStudio PRIVATE JUCE_ASIO=1)
 if(DEFINED ASIO_SDK_DIR)
  if(NOT EXISTS "${ASIO_SDK_DIR}/common/iasiodrv.h")
   message(FATAL_ERROR "Invalid ASIO_SDK_DIR: common/iasiodrv.h is missing")
  endif()
  target_compile_definitions(PulseStudio PRIVATE JUCE_ASIO_USE_EXTERNAL_SDK=1)
  target_include_directories(PulseStudio PRIVATE "${ASIO_SDK_DIR}/common" "${ASIO_SDK_DIR}/host" "${ASIO_SDK_DIR}/host/pc")
 endif()
 message(STATUS "Pulse Studio Windows: ASIO driver backend ENABLED")
endif()
# Bundled UI fonts (Inter 3.19 as released, JetBrains Mono subsets; SIL OFL 1.1, licences in Resources/Fonts).
juce_add_binary_data(PulseFonts SOURCES
 Resources/Fonts/Inter-Regular.otf
 Resources/Fonts/Inter-SemiBold.otf
 Resources/Fonts/JetBrainsMono-Medium-subset.ttf
 Resources/Fonts/JetBrainsMono-Bold-subset.ttf)
target_link_libraries(PulseStudio PRIVATE PulseFonts juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_cryptography juce::juce_gui_extra juce::juce_recommended_config_flags)
include(CTest)
if(BUILD_TESTING)
 add_executable(pulse_dsp_tests tests/dsp.cpp)
 target_include_directories(pulse_dsp_tests PRIVATE Source)
 add_test(NAME pulse_dsp_tests COMMAND pulse_dsp_tests)
endif()
