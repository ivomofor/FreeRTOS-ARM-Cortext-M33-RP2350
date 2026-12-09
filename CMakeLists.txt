cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(freertos_pico2 C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Initialize the Raspberry Pi Pico SDK.
pico_sdk_init()

# Import the FreeRTOS kernel and RP2350 port.
include(FreeRTOS_Kernel_import.cmake)

add_executable(freertos_pico2
    main.c
)

target_include_directories(freertos_pico2 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(freertos_pico2 PRIVATE
    pico_stdlib
    FreeRTOS-Kernel-Heap4
)

# USB serial output enabled; UART serial output disabled.
pico_enable_stdio_usb(freertos_pico2 1)
pico_enable_stdio_uart(freertos_pico2 0)

# Generate UF2 and other output formats.
pico_add_extra_outputs(freertos_pico2)

# This project uses one core with the RP2350 SMP port.
target_compile_definitions(freertos_pico2 PRIVATE
    configNUMBER_OF_CORES=1
)
