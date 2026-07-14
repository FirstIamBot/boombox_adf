# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

# Add boombox_board path as extra component directory before including ADF
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/components/boombox_board")

# Fallback to default Espressif tools path when ADF_PATH is missing or invalid.
if(NOT DEFINED ENV{ADF_PATH} OR "$ENV{ADF_PATH}" STREQUAL "" OR NOT EXISTS "$ENV{ADF_PATH}/CMakeLists.txt")
	set(_adf_candidate "$ENV{HOME}/.espressif/tools/esp-adf")
	if(EXISTS "${_adf_candidate}/CMakeLists.txt")
		set(ENV{ADF_PATH} "${_adf_candidate}")
	endif()
endif()

if(NOT EXISTS "$ENV{ADF_PATH}/components/audio_hal")
	message(FATAL_ERROR "Required ESP-ADF component 'audio_hal' was not found. Use ADF release/v2.x and set ADF_PATH to that checkout.")
endif()

include($ENV{ADF_PATH}/CMakeLists.txt)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(boombox)
