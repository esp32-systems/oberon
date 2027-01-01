# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The library, as an ESP-IDF component. Its parts are in parts.cmake.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
set(LIBDIR ${CMAKE_CURRENT_LIST_DIR})
if (NOT EXISTS ${LIBDIR}/../shared/environment/library.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${LIBDIR}/../..)
endif()
set(LIBRARY_REQUIRES pthread esp_timer esp_driver_usb_serial_jtag esp_driver_i2c esp_driver_gpio esp_lcd esp_hw_support esp_mm heap usb
    esp_driver_gptimer fatfs sdmmc esp_driver_sdmmc esp_driver_ppa)
include(${LIBDIR}/../shared/environment/library.cmake)
if (CMAKE_BUILD_EARLY_EXPANSION)
    return()                                                                        # (ESP-IDF was only asking what it needs.)
endif()
#
#       The ROM and the disk are part of the program.
#
set(OBERON_ROM_FILE ${CMAKE_CURRENT_LIST_DIR}/oberon/system/prom.mem)
set(OBERON_DISK_FILE ${CMAKE_CURRENT_LIST_DIR}/oberon/system/Oberon-2020-08-18.dsk)
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/oberon/src/oberon_rom.c PROPERTIES COMPILE_DEFINITIONS "OBERON_ROM_FILE=\"${OBERON_ROM_FILE}\";OBERON_DISK_FILE=\"${OBERON_DISK_FILE}\""
    OBJECT_DEPENDS "${OBERON_ROM_FILE};${OBERON_DISK_FILE}")
#
#       Display lines in each waiting row : fewer than the usual 8 take less internal RAM.
#
target_compile_definitions(${COMPONENT_LIB} PRIVATE ROW_LINES=3)
