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
# ON builds the explanation film (example/film.c example/tape.c), recorded with docs/film.py.
option(PDUI_FILM "Build the film instead of the demo" OFF)
# ON adds the Simulator frame dump (example/dump.c) for docs/sim_capture.py.
option(PDUI_DUMP "Dump frames to the Data folder in the Simulator" OFF)
if (PDUI_DUMP)
	add_compile_definitions(PDUI_DUMP)
endif()
if (PDUI_CATALOG)
	set(PLAYDATE_GAME_NAME pdui_catalog)
elseif (PDUI_FILM)
	set(PLAYDATE_GAME_NAME pdui_film)
else()
	set(PLAYDATE_GAME_NAME pdui_demo)
endif()
set(PLAYDATE_GAME_DEVICE ${PLAYDATE_GAME_NAME}_DEVICE)

project(${PLAYDATE_GAME_NAME} C ASM)

include_directories(src/pdui)
file(GLOB PDUI_SOURCES CONFIGURE_DEPENDS src/pdui/*.c example/*.c)
if (PDUI_CATALOG)
	list(FILTER PDUI_SOURCES EXCLUDE REGEX "example/(main|film|page_.*)\\.c$")
elseif (PDUI_FILM)
	list(FILTER PDUI_SOURCES EXCLUDE REGEX "example/")
	list(APPEND PDUI_SOURCES example/film.c example/tape.c example/dump.c)
else()
	list(FILTER PDUI_SOURCES EXCLUDE REGEX "example/(catalog|film|sounds|tape|dump)\\.c$")
endif()

if (TOOLCHAIN STREQUAL "armgcc")
	add_executable(${PLAYDATE_GAME_DEVICE} ${PDUI_SOURCES})
else()
	add_library(${PLAYDATE_GAME_NAME} SHARED ${PDUI_SOURCES})
endif()

include(${SDK}/C_API/buildsupport/playdate_game.cmake)
