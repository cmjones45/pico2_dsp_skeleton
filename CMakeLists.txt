# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
cmake_minimum_required(VERSION 3.13)

# Default to Pico 2 (rp2350 platform) if not specified via command line
if(NOT PICO_BOARD)
    set(PICO_BOARD pico2 CACHE STRING "Board type")
endif()
if(NOT PICO_PLATFORM)
    set(PICO_PLATFORM rp2350 CACHE STRING "Target hardware platform")
endif()

include(pico_sdk_import.cmake)

project(pico2_dsp_skeleton C CXX ASM)

pico_sdk_init()

add_executable(pico2_dsp_skeleton
    #main.c
    main2.cpp
    #controller.cpp
    audio_effects.cpp
    encoders.c
    bypass.c
    display.c
    ssd1306.c
    control_queue.c
    menu.cpp
)

pico_generate_pio_header(pico2_dsp_skeleton ${CMAKE_CURRENT_LIST_DIR}/i2s.pio)

set(CMSISCORE ${PICO_SDK_PATH}/src/rp2_common/cmsis/stub/CMSIS/Core CACHE PATH "CMSIS Core Include Path")
add_subdirectory("../CMSIS-DSP" CMSIS-DSP)

target_link_libraries(pico2_dsp_skeleton
    pico_stdlib
    hardware_pio
    hardware_dma
    hardware_clocks
    CMSISDSP

    hardware_i2c        # I2C peripheral hardware access
    pico_i2c_slave      # The specific library for i2c_slave_init and handlers
    pico_multicore
)


pico_add_extra_outputs(pico2_dsp_skeleton)

# Enable USB stdio, disable UART stdio
pico_enable_stdio_usb(pico2_dsp_skeleton 1)
pico_enable_stdio_uart(pico2_dsp_skeleton 0)
