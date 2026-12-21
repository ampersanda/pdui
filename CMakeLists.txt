cmake_minimum_required(VERSION 3.14)
set(CMAKE_C_STANDARD 11)

set(ENVSDK $ENV{PLAYDATE_SDK_PATH})

if (NOT ${ENVSDK} STREQUAL "")
	# Convert path from Windows
	file(TO_CMAKE_PATH ${ENVSDK} SDK)
else()
	execute_process(
			COMMAND bash -c "egrep '^\\s*SDKRoot' $HOME/.Playdate/config"
			COMMAND head -n 1
			COMMAND cut -c9-
			OUTPUT_VARIABLE SDK
			OUTPUT_STRIP_TRAILING_WHITESPACE
	)
endif()

if (NOT EXISTS ${SDK})
	message(FATAL_ERROR "SDK Path not found; set ENV value PLAYDATE_SDK_PATH")
	return()
endif()

set(CMAKE_CONFIGURATION_TYPES "Debug;Release")
set(CMAKE_XCODE_GENERATE_SCHEME TRUE)

# ON builds the widget catalog (example/catalog.c), for the docs screenshots.
option(PDUI_CATALOG "Build the widget catalog instead of the demo" OFF)
if (PDUI_CATALOG)
	set(PLAYDATE_GAME_NAME pdui_catalog)
else()
	set(PLAYDATE_GAME_NAME pdui_demo)
endif()
set(PLAYDATE_GAME_DEVICE ${PLAYDATE_GAME_NAME}_DEVICE)

project(${PLAYDATE_GAME_NAME} C ASM)

include_directories(src/pdui)
file(GLOB PDUI_SOURCES CONFIGURE_DEPENDS src/pdui/*.c example/*.c)
if (PDUI_CATALOG)
	list(FILTER PDUI_SOURCES EXCLUDE REGEX "example/(main|page_.*)\\.c$")
else()
	list(FILTER PDUI_SOURCES EXCLUDE REGEX "example/(catalog|sounds)\\.c$")
endif()

if (TOOLCHAIN STREQUAL "armgcc")
	add_executable(${PLAYDATE_GAME_DEVICE} ${PDUI_SOURCES})
else()
	add_library(${PLAYDATE_GAME_NAME} SHARED ${PDUI_SOURCES})
endif()

include(${SDK}/C_API/buildsupport/playdate_game.cmake)
