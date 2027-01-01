# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The PC version : source/shared/runtime, with SDL 3.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       A file in source/ here is used instead of the one with its name there, or as well.
#
cmake_minimum_required(VERSION 3.13)
project(runtime C)
set(WINDOW_TITLE "Oberon")
if (NOT EXISTS ${ROOTDIR}/shared/environment/parts.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${ROOTDIR}/..)
endif()
include(${ROOTDIR}/shared/runtime/runtime.cmake)
#
#       The ROM and the disk are part of the program.
#
set(OBERON_ROM_FILE ${LIBDIR}/oberon/system/prom.mem)
set(OBERON_DISK_FILE ${LIBDIR}/oberon/system/Oberon-2020-08-18.dsk)
set_source_files_properties(${LIBDIR}/oberon/src/oberon_rom.c PROPERTIES COMPILE_DEFINITIONS "OBERON_ROM_FILE=\"${OBERON_ROM_FILE}\";OBERON_DISK_FILE=\"${OBERON_DISK_FILE}\""
    OBJECT_DEPENDS "${OBERON_ROM_FILE};${OBERON_DISK_FILE}")
