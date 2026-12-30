cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Watch)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Apply after toolchain initialization so CubeMX regeneration cannot undo
# the project policy. Replace per-config flags instead of appending -O levels.
foreach(lang IN ITEMS C CXX ASM)
    set(CMAKE_${lang}_FLAGS_DEBUG "-Og -g3")
    set(CMAKE_${lang}_FLAGS_DEBUGFULL "-O0 -g3")
endforeach()
# Preserve the existing Release assembler macro without CMake's default -O3.
set(CMAKE_ASM_FLAGS_RELEASE "-Os -g0 -DNDEBUG")

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME}
    BSP/OLED/OLED.h)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)
target_compile_definitions(stm32cubemx INTERFACE $<$<CONFIG:DebugFull>:DEBUG>)

option(WATCH_RELEASE_LTO "Enable link-time optimization for Release firmware" ON)
if(WATCH_RELEASE_LTO)
    foreach(target IN ITEMS ${CMAKE_PROJECT_NAME} STM32_Drivers FreeRTOS)
        target_compile_options(${target} PRIVATE
            $<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:C>>:-flto>)
    endforeach()
    # Keep the debugger breakpoints on the two application hooks callable.
    set_property(SOURCE Core/Src/freertos.c APPEND PROPERTY COMPILE_OPTIONS
        $<$<CONFIG:Release>:-fno-lto>)
    # The Cortex-M3 port references these symbols directly from inline assembly.
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:-flto>
        $<$<CONFIG:Release>:LINKER:--undefined=vTaskSwitchContext>
        $<$<CONFIG:Release>:LINKER:--undefined=pxCurrentTCB>)
endif()

# WatchRTC owns the backup domain. CubeMX may regenerate hal_conf without RTC.
file(STRINGS Core/Inc/stm32f1xx_hal_conf.h rtc_enabled
    REGEX "^[ \t]*#define[ \t]+HAL_RTC_MODULE_ENABLED")
if(NOT rtc_enabled)
    target_compile_definitions(stm32cubemx INTERFACE HAL_RTC_MODULE_ENABLED)
endif()
get_target_property(driver_sources STM32_Drivers SOURCES)
foreach(driver IN ITEMS stm32f1xx_hal_rtc.c stm32f1xx_hal_rtc_ex.c)
    set(matches "${driver_sources}")
    list(FILTER matches INCLUDE REGEX "(^|/)${driver}$")
    if(NOT matches)
        target_sources(${CMAKE_PROJECT_NAME} PRIVATE Drivers/STM32F1xx_HAL_Driver/Src/${driver})
    endif()
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    Core/Inc/stm32f1xx_hal_conf.h Core/Src/main.c)
file(STRINGS Core/Src/main.c rtc_setup REGEX "MX_RTC_Init|RCC_PERIPHCLK_RTC|HAL_RTC_Set(Time|Date)")
if(rtc_setup)
    message(FATAL_ERROR "Generated RTC setup conflicts with WatchRTC backup domain ownership")
endif()

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    App/WatchApp.c
    App/SystemMetrics.c
    App/Pages/UISystem.c
    App/ScreenIdle.c
    App/KeyInput.c
    App/FlashProbe.c
    App/Pages/WatchPages.c
    App/Pages/GalleryDemo.c
    BSP/W25QXX/W25QXX.c
    Components/Resource/ImageStore.c
    Components/Resource/CRC32.c
    Components/Resource/SettingsStore.c
    Components/PageManager/PageManager.c
    Components/MenuModel/MenuModel.c
    Components/ValueEditor/ValueEditor.c
    App/Pages/UIEvent.c
    App/Pages/UIWidgets.c
    App/Pages/UIBrightness.c
    App/Pages/UIScreenOff.c
    App/Pages/DateTimeEditor.c
    App/Pages/UIDateTime.c
    App/Pages/UIIcons.c
    App/Pages/UIMainMenu.c
    Components/Button/Button.c
    BSP/Key/BSP_Key.c
    BSP/OLED/OLED.c
    BSP/OLED/OLED_Timing.c
    Components/Motion/Motion.c
    App/Pages/UIList.c
    App/Pages/UIPageSlide.c
    BSP/OLED/OLED_Pixels.c
    BSP/OLED/OLED_GFX.c
    BSP/OLED/OLED_Text.c
    BSP/RTC/WatchRTC.c
    Components/WatchCalendar/WatchCalendar.c
    Components/WatchFace/WatchFace.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    App
    App/Pages
    Components/Resource
    Components/PageManager
    Components/MenuModel
    Components/ValueEditor
    Components/Button
    BSP/Key
    BSP/W25QXX
    BSP/OLED
    Components/Motion
    BSP/RTC
    Components/WatchCalendar
    Components/WatchFace
    "${CMAKE_CURRENT_BINARY_DIR}"
)

set(watch_version_header "${CMAKE_CURRENT_BINARY_DIR}/WatchVersion.h")
add_custom_target(watch_version
    COMMAND "${CMAKE_COMMAND}" "-Droot=${CMAKE_CURRENT_SOURCE_DIR}"
        "-Doutput=${watch_version_header}" "-Dbuild=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WatchVersion.cmake"
    BYPRODUCTS "${watch_version_header}"
    VERBATIM)
add_dependencies(${CMAKE_PROJECT_NAME} watch_version)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

option(WATCH_GALLERY_DEMO "Build the debugger-armed Gallery sample installer" OFF)
option(WATCH_UI_TIMING "Record menu drawing, OLED transfers and page switch timings" ON)
if(WATCH_UI_TIMING)
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE WATCH_UI_TIMING=1)
endif()
if(WATCH_GALLERY_DEMO)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(gallery_header "${CMAKE_CURRENT_BINARY_DIR}/gallery_picture.h")
    add_custom_command(OUTPUT "${gallery_header}"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_gallery_picture.py"
            --header "${gallery_header}"
        DEPENDS tools/make_gallery_picture.py
        VERBATIM)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE "${gallery_header}")
    target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE WATCH_GALLERY_DEMO=1)
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
