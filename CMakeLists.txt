cmake_minimum_required (VERSION 4.2.0 FATAL_ERROR)

# The sources compile inside the tool, with its flags: add_subdirectory (ultra-tiny), then link one of the two targets PRIVATE

# Neither target sets UNICODE, WIN32_LEAN_AND_MEAN or NOMINMAX: those are the tool's choice, and these sources call
# the wide Windows functions by name

# The updater alone, for a tool that keeps the C runtime
add_library (ultra-tiny-updater INTERFACE)

target_sources (ultra-tiny-updater INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Updater.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Updater.h)

target_include_directories (ultra-tiny-updater INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_link_libraries (ultra-tiny-updater INTERFACE kernel32 advapi32 user32 winhttp)

# Shared base of the tiny Win32 tools: no C runtime, own entry point (the tool defines appMain, see NoCrt.h)
add_library (ultra-tiny INTERFACE)

target_sources (ultra-tiny INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Autostart.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Autostart.h
	${CMAKE_CURRENT_SOURCE_DIR}/Source/NoCrt.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/Source/NoCrt.h
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Text.h)

# Nothing that needs runtime support: exceptions, security cookies, thread-safe statics
target_compile_definitions (ultra-tiny INTERFACE _HAS_EXCEPTIONS=0)
target_compile_options (ultra-tiny INTERFACE /EHs-c- /GS- /Zc:threadSafeInit-)
target_link_options (ultra-tiny INTERFACE /NODEFAULTLIB /ENTRY:entry)
target_link_libraries (ultra-tiny INTERFACE ultra-tiny-updater)
