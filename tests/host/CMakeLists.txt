cmake_minimum_required(VERSION 3.22)
project(WatchHostTests LANGUAGES C)
if(CMAKE_CROSSCOMPILING OR CMAKE_C_COMPILER MATCHES "arm-none-eabi")
    message(FATAL_ERROR "Host tests require a native C compiler")
endif()
enable_testing()
add_executable(test_value_editor test_value_editor.c ../../Components/ValueEditor/ValueEditor.c)
target_include_directories(test_value_editor PRIVATE ../../Components/ValueEditor)
set_target_properties(test_value_editor PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
add_test(NAME ValueEditor COMMAND test_value_editor)
add_executable(test_screen_idle test_screen_idle.c ../../App/ScreenIdle.c)
target_include_directories(test_screen_idle PRIVATE ../../App)
add_test(NAME ScreenIdle COMMAND test_screen_idle)
set(button_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Components/Button")
set(flash_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../BSP/W25QXX")
set(resource_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Components/Resource")
set(page_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Components/PageManager")
add_executable(test_button test_button.c "${button_dir}/Button.c")
add_executable(test_layout test_layout.c)
target_include_directories(test_button PRIVATE "${button_dir}")
target_include_directories(test_layout PRIVATE "${button_dir}" ../../App)
add_executable(test_bsp_key test_bsp_key.c ../../BSP/Key/BSP_Key.c ../../Core/Src/gpio.c)
target_include_directories(test_bsp_key PRIVATE mock ../../Core/Inc ../../BSP/Key)
add_executable(test_input test_input.c ../../App/KeyInput.c ../../App/WatchApp.c ../../App/ScreenIdle.c
               ../../App/Pages/UIEvent.c
               ../../BSP/Key/BSP_Key.c "${button_dir}/Button.c" ../../App/Pages/WatchPages.c
               "${page_dir}/PageManager.c" "${resource_dir}/ImageStore.c"
               "${resource_dir}/CRC32.c" "${resource_dir}/SettingsStore.c"
               "${flash_dir}/W25QXX.c" mock/nor.c)
target_include_directories(test_input PRIVATE mock ../../App ../../Core/Inc ../../BSP/Key
                           ../../BSP/RTC ../../BSP/OLED ../../Components/WatchFace "${button_dir}"
                           ../../App/Pages "${page_dir}" "${resource_dir}" "${flash_dir}")
add_executable(test_flash test_w25qxx.c "${flash_dir}/W25QXX.c")
target_include_directories(test_flash PRIVATE mock ../../Core/Inc "${flash_dir}")
add_executable(test_image test_image_store.c mock/nor.c "${flash_dir}/W25QXX.c"
               "${resource_dir}/ImageStore.c" "${resource_dir}/CRC32.c")
target_include_directories(test_image PRIVATE mock ../../Core/Inc "${flash_dir}" "${resource_dir}")
add_executable(test_settings test_settings_store.c mock/nor.c "${flash_dir}/W25QXX.c"
               "${resource_dir}/ImageStore.c" "${resource_dir}/CRC32.c" "${resource_dir}/SettingsStore.c")
target_include_directories(test_settings PRIVATE mock ../../Core/Inc "${flash_dir}" "${resource_dir}")
add_executable(test_page test_page_manager.c "${page_dir}/PageManager.c")
target_include_directories(test_page PRIVATE "${page_dir}")
set(menu_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Components/MenuModel")
add_executable(test_ui test_ui.c ../../App/Pages/UIEvent.c "${menu_dir}/MenuModel.c"
               "${page_dir}/PageManager.c" "${button_dir}/Button.c")
target_include_directories(test_ui PRIVATE ../../App ../../App/Pages ../../BSP/Key
                           "${menu_dir}" "${page_dir}" "${button_dir}")
set(oled_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../BSP/OLED")
set(calendar_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Components/WatchCalendar")
set(date_editor ../../App/Pages/DateTimeEditor.c ../../Components/ValueEditor/ValueEditor.c)
add_executable(test_calendar test_calendar.c "${calendar_dir}/WatchCalendar.c" ${date_editor})
target_include_directories(test_calendar PRIVATE "${calendar_dir}" ../../App/Pages ../../Components/ValueEditor)
add_test(NAME WatchCalendar COMMAND test_calendar)
add_executable(test_watch_rtc test_watch_rtc.c ../../BSP/RTC/WatchRTC.c "${calendar_dir}/WatchCalendar.c")
target_include_directories(test_watch_rtc PRIVATE mock/rtc ../../BSP/RTC "${calendar_dir}")
add_test(NAME WatchRtcCounter COMMAND test_watch_rtc)
set(render_sources "${oled_dir}/OLED_Pixels.c" "${oled_dir}/OLED_GFX.c"
                   "${oled_dir}/OLED_Text.c" ../../App/Pages/UIWidgets.c ../../App/Pages/UIBrightness.c
                   ../../App/Pages/UIScreenOff.c)
add_executable(test_render test_render.c ${render_sources})
add_executable(render_preview render_preview.c ${render_sources})
set(motion_dir ../../Components/Motion)
set(main_menu_sources ../../App/Pages/UIIcons.c ../../App/Pages/UIMainMenu.c
                      ../../App/Pages/UIList.c ../../App/Pages/UIPageSlide.c
                      "${menu_dir}/MenuModel.c" "${motion_dir}/Motion.c")
target_sources(test_input PRIVATE ${main_menu_sources} "${oled_dir}/OLED_GFX.c" ../../App/Pages/UIWidgets.c
               ../../App/Pages/UIBrightness.c ../../App/Pages/UIScreenOff.c ../../App/Pages/UIDateTime.c
               "${calendar_dir}/WatchCalendar.c" ${date_editor})
target_sources(test_input PRIVATE ../../App/Pages/UISystem.c)
target_include_directories(test_input PRIVATE ../../Components/ValueEditor)
target_compile_definitions(test_input PRIVATE WATCH_UI_TIMING=1)
target_sources(test_input PRIVATE "${oled_dir}/OLED_Timing.c")
target_include_directories(test_input PRIVATE "${menu_dir}" "${motion_dir}")
target_sources(render_preview PRIVATE ${main_menu_sources} ../../App/Pages/UIDateTime.c)
target_sources(render_preview PRIVATE ../../Components/WatchFace/WatchFace.c)
target_include_directories(render_preview PRIVATE ../../Components/WatchFace ../../BSP/RTC ../../Core/Inc mock)
target_sources(render_preview PRIVATE ../../App/Pages/UISystem.c)
add_executable(test_ui_gallery test_ui_gallery.c ${render_sources} ${main_menu_sources}
               ../../App/Pages/UISystem.c)
add_executable(test_motion test_motion.c ../../Components/Motion/Motion.c)
target_include_directories(test_motion PRIVATE ../../Components/Motion)
foreach(target IN ITEMS test_ui_gallery render_preview)
    target_include_directories(${target} PRIVATE "${oled_dir}" "${menu_dir}" "${motion_dir}" ../../App/Pages)
    target_compile_definitions(${target} PRIVATE WATCH_UI_LAYOUT_PREVIEW=1)
endforeach()
target_compile_definitions(test_ui_gallery PRIVATE WATCH_RENDER_TEST=1)
add_executable(test_oled_transport test_oled_transport.c "${oled_dir}/OLED.c"
               ../../Components/WatchFace/WatchFace.c ${render_sources})
target_sources(test_oled_transport PRIVATE "${oled_dir}/OLED_Timing.c")
target_compile_definitions(test_oled_transport PRIVATE WATCH_UI_TIMING=1)
target_include_directories(test_oled_transport PRIVATE mock ../../Core/Inc "${oled_dir}"
                           ../../BSP/RTC ../../Components/WatchFace "${menu_dir}" ../../App/Pages)
foreach(target IN ITEMS test_render test_oled_transport)
    target_sources(${target} PRIVATE "${motion_dir}/Motion.c")
    target_include_directories(${target} PRIVATE "${motion_dir}")
endforeach()
target_include_directories(test_render PRIVATE "${oled_dir}" "${menu_dir}" ../../App/Pages)
target_compile_definitions(test_render PRIVATE WATCH_RENDER_TEST=1)
target_compile_definitions(render_preview PRIVATE _CRT_SECURE_NO_WARNINGS)
foreach(target IN ITEMS test_input test_oled_transport render_preview)
    target_include_directories(${target} PRIVATE "${calendar_dir}")
endforeach()
foreach(target IN ITEMS test_watch_rtc test_calendar test_screen_idle test_button test_layout test_bsp_key test_input test_flash test_image test_settings test_page
                        test_ui test_render render_preview test_oled_transport test_ui_gallery test_motion)
    set_target_properties(${target} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()

function(register_cases prefix target count)
    foreach(id RANGE 1 ${count})
        string(LENGTH "00${id}" length)
        math(EXPR start "${length} - 3")
        string(SUBSTRING "00${id}" ${start} 3 number)
        add_test(NAME "${prefix}-${number}" COMMAND ${target} "${id}")
    endforeach()
endfunction()

register_cases(BTN test_button 34)
add_test(NAME ButtonLayout COMMAND test_layout)
register_cases(BSP test_bsp_key 11)
register_cases(INPUT test_input 64)
register_cases(FLASH test_flash 35)
register_cases(IMAGE test_image 15)
register_cases(SETTINGS test_settings 18)
register_cases(PAGE test_page 4)
register_cases(UI test_ui 22)
register_cases(RENDER test_render 16)
register_cases(OLED test_oled_transport 2)
register_cases(UI2B test_ui_gallery 14)
register_cases(MOTION test_motion 10)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(golden_names menu-b-01-Watch menu-b-02-Gallery menu-b-03-Games
                 menu-b-04-Tools menu-b-05-Settings menu-b-06-System)
foreach(name IN LISTS golden_names)
    add_test(NAME "GOLDEN-${name}" COMMAND Python3::Interpreter -B
             "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/check_ui_golden.py"
             "$<TARGET_FILE:render_preview>"
             "${CMAKE_CURRENT_SOURCE_DIR}/golden/pixelsoft-v1/${name}.sh1106"
             "${CMAKE_CURRENT_BINARY_DIR}/golden-results/${name}")
    add_test(NAME "MOTION-GOLDEN-${name}" COMMAND Python3::Interpreter -B
             "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/check_ui_golden.py"
             "$<TARGET_FILE:render_preview>"
             "${CMAKE_CURRENT_SOURCE_DIR}/golden/pixelsoft-v1/${name}.sh1106"
             "${CMAKE_CURRENT_BINARY_DIR}/motion-golden-results/${name}" --motion)
endforeach()
set_tests_properties(INPUT-012 PROPERTIES TIMEOUT 5)
