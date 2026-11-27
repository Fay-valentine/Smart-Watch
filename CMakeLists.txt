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
set(CMAKE_PROJECT_NAME 10_Watch)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

set(BSP_SOURCES
        BSP/IIC/iic_hal.c
        BSP/KEY/key.c
        BSP/LCD/lcd.c
        BSP/LCD/lcd_init.c
        BSP/TOUCH/CST816.c
        BSP/Bluetooth/Bluetooth.c
        BSP/DHT20/dht20.c
        BSP/W25Q64/W25Q64.c
        BSP/Serial/Serial.c
        BSP/MPU6050/mpu6050.c
        BSP/MPU6050/eMPL/inv_mpu.c
        BSP/MPU6050/eMPL/inv_mpu_dmp_motion_driver.c
)

set(SYSTEM_SOURCES
        System/delay.c
)

set(LVGL_PORT_SOURCES
        Middlewares/Third_Party/LVGL/Port/lv_port_disp.c
        Middlewares/Third_Party/LVGL/Port/lv_port_indev.c
)

set(LVGL_SRC_DIRS
        Middlewares/Third_Party/LVGL/src
)

set(LVGL_SRC_SOURCES "")
foreach(_d ${LVGL_SRC_DIRS})
    file(GLOB_RECURSE _tmp CONFIGURE_DEPENDS
            ${CMAKE_CURRENT_SOURCE_DIR}/${_d}/*.c)
    list(APPEND LVGL_SRC_SOURCES ${_tmp})
endforeach()

set(GUI_SRC_DIRS
        APP/GUI/ui_set
)



set(GUI_SOURCES "")
foreach(_d ${GUI_SRC_DIRS})
    file(GLOB_RECURSE _tmp CONFIGURE_DEPENDS
            ${CMAKE_CURRENT_SOURCE_DIR}/${_d}/*.c)
    list(APPEND GUI_SOURCES ${_tmp})
endforeach()



set(TASKS_SOURCES
        APP/Tasks/Src/HardwareInitTask.c
        APP/Tasks/Src/LVGLTask.c
        APP/Tasks/Src/Key_Task.c
        APP/Tasks/Src/SerialTask.c
        APP/Tasks/Src/PageBack_Task.c
        APP/Tasks/Src/Message_Inbox_Task.c
        APP/Tasks/Src/IdleMeasure_Task.c
        APP/Tasks/Src/Sleep_Task.c
        APP/Tasks/Src/SensorTask.c
        APP/Tasks/Src/W25Q64_Task.c
)

set(MID_FUNCTION_SOURCES
    Mid_Function/HardWare_DataAccess.c
    Mid_Function/PageManager.c
    Mid_Function/Pages.c
)

set(UI_FUNCTION_SOURCES
        APP/GUI/UI_Function/Src/HomePage_RTC.c
        APP/GUI/UI_Function/Src/HomePage_Events.c
        APP/GUI/UI_Function/Src/MenuPage_Event.c
        APP/GUI/UI_Function/Src/SettingsPage_Event.c
        APP/GUI/UI_Function/Src/ControlCenterPage_Event.c
        APP/GUI/UI_Function/Src/StopwatchPage_Event.c
        APP/GUI/UI_Function/Src/SetDatePage_Event.c
        APP/GUI/UI_Function/Src/SetTimePage_Event.c
        APP/GUI/UI_Function/Src/MessagePage_Event.c
        APP/GUI/UI_Function/Src/ScreenOffPage_Event.c
        APP/GUI/UI_Function/Src/EnvironmentPage_Event.c
        APP/GUI/UI_Function/Src/StepsCountPage_Event.c
)

set(APP_SERVICES_SOURCES
        APP/Services/Message_Inbox/Message_Inbox.c
        APP/Services/Flash_Store/Flash_Store.c
        APP/Services/Serial_Command/Serial_Command.c
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
        ${BSP_SOURCES}
        ${SYSTEM_SOURCES}
        ${GUI_SOURCES}
        ${TASKS_SOURCES}
        ${APP_SERVICES_SOURCES}
        ${LVGL_PORT_SOURCES}
        ${LVGL_SRC_SOURCES}
        ${MID_FUNCTION_SOURCES}
        ${UI_FUNCTION_SOURCES}
)

set_source_files_properties(${LVGL_SRC_SOURCES} PROPERTIES COMPILE_OPTIONS "-Os")
set_source_files_properties(${GUI_SOURCES}       PROPERTIES COMPILE_OPTIONS "-Os")

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
        BSP/IIC
        BSP/KEY
        BSP/LCD
        BSP/TOUCH
        BSP/Bluetooth
        BSP/DHT20
        BSP/W25Q64
        BSP/Serial
        BSP/MPU6050
        BSP/MPU6050/eMPL
        System
        APP/Tasks/Inc
        APP/Services/Message_Inbox
        APP/Services/Flash_Store
        APP/Services/Serial_Command
        APP/GUI/UI_Function/Inc
        APP/GUI/ui_set
        Mid_Function
        Middlewares/Third_Party/LVGL
        Middlewares/Third_Party/LVGL/Port
        Middlewares/Third_Party/LVGL/src
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# ---------------------------------------------------------------------------
# 编译（链接）完成后自动生成 .bin 裸镜像，输出在 elf 所在目录
# ---------------------------------------------------------------------------
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary
        $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
        $<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/${CMAKE_PROJECT_NAME}.bin
        COMMENT "Generating ${CMAKE_PROJECT_NAME}.bin"
)

set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
        LINK_DEPENDS "${CMAKE_SOURCE_DIR}/STM32F411XX_FLASH.ld")

# ui_set 的源文件已通过 GUI_SOURCES 直接编入可执行目标，不使用 SquareLine 自带的子工程 CMake