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

set(PLAYDATE_GAME_NAME pui_demo)
set(PLAYDATE_GAME_DEVICE pui_demo_DEVICE)

project(${PLAYDATE_GAME_NAME} C ASM)

set(PUI_SOURCES
	src/pui/pui_core.c
	src/pui/pui_boxes.c
	src/pui/pui_flex.c
	src/pui/pui_text.c
	src/pui/pui_stack.c
	src/pui/pui_scroll.c
	src/pui/pui_input.c
	src/pui/pui_keyboard.c
	src/pui/pui_media.c
	src/pui/pui_system.c
	src/pui/pui_qr.c
	example/p3d.c
	example/netimg.c
	example/main.c
)

if (TOOLCHAIN STREQUAL "armgcc")
	add_executable(${PLAYDATE_GAME_DEVICE} ${PUI_SOURCES})
	target_include_directories(${PLAYDATE_GAME_DEVICE} PRIVATE src/pui)
else()
	add_library(${PLAYDATE_GAME_NAME} SHARED ${PUI_SOURCES})
	target_include_directories(${PLAYDATE_GAME_NAME} PRIVATE src/pui)
endif()

include(${SDK}/C_API/buildsupport/playdate_game.cmake)
