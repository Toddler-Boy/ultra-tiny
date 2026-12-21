cmake_minimum_required (VERSION 4.2.0 FATAL_ERROR)

# Shared base of the tiny Win32 tools: no C runtime, own entry point (the tool defines appMain, see NoCrt.h).
# The sources compile inside the tool, with its flags:
#   add_subdirectory (ultra-tiny)
#   target_link_libraries (<tool> PRIVATE ultra-tiny)
add_library (ultra-tiny INTERFACE)

target_sources (ultra-tiny INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Autostart.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Autostart.h
	${CMAKE_CURRENT_SOURCE_DIR}/Source/NoCrt.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/Source/NoCrt.h
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Text.h
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Updater.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/Source/Updater.h)

target_include_directories (ultra-tiny INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

# Nothing that needs runtime support: exceptions, security cookies, thread-safe statics
target_compile_definitions (ultra-tiny INTERFACE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _HAS_EXCEPTIONS=0)
target_compile_options (ultra-tiny INTERFACE /EHs-c- /GS- /Zc:threadSafeInit-)
target_link_options (ultra-tiny INTERFACE /NODEFAULTLIB /ENTRY:entry)
target_link_libraries (ultra-tiny INTERFACE kernel32 advapi32 user32 winhttp)
