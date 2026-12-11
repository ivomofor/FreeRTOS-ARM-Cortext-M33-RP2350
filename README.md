FreeRTOS on Raspberry Pi Pico 2 W
A hands on embedded firmware project using the Raspberry Pi Pico 2 W (RP2350) and FreeRTOS. The project demonstrates task based application design, communication between tasks, synchronization, and basic runtime memory and stack monitoring.
Hardware and software

Hardware
- Raspberry Pi Pico 2 W (RP2350, ARM Cortex-M33)
- Breadboard and jumper wires
- External LED
- 330 current limiting resistor
The external LED is connected to GPIO15 (physical pin 20) through the 330 resistor to GND.

Development environment
- Ubuntu 24.04 LTS
- Raspberry Pi Pico SDK 2.3.1
- FreeRTOS Kernel
- ARM GNU Toolchain
- CMake and GNU Make
- Python 3 with pyserial for USB serial monitoring
  
Current project features
The current application is an integrated FreeRTOS demonstration containing:
- Multiple FreeRTOS tasks with different responsibilities.
- Queue based communication using structured simulated sensor readings.
- Binary and counting semaphore examples.
- Mutex and recursive mutex examples for shared resource protection.
- Event group signaling for simulated peripheral readiness.
- Direct task notifications.
- A GPIO task that controls the external LED.
- USB CDC serial messages for application status and diagnostics.
- FreeRTOS heap monitoring using current and minimum ever free heap measurements.
- Task stack high water mark monitoring.
- Stack overflow detection configuration and an application hook.
The sensor readings and UART/SPI/I2C readiness demonstrations are simulated in software. They do not represent communication with physical sensors or external UART, SPI, or I2C devices.

Build
Set the paths to your local SDK and FreeRTOS Kernel checkout. For example:
export PICO_SDK_PATH="$HOME/project/pico-sdk"
export FREERTOS_KERNEL_PATH="$HOME/project/FreeRTOS-Kernel"

Configure the project:
cd ~/project/freertos-pico2
cmake -S . -B build
Build:
cmake --build build -j"$(nproc)"

The UF2 firmware is generated in the build directory:
build/freertos_pico2.uf2
Flash the Pico 2 W
1. Disconnect the Pico 2 W from USB.
2. Hold the BOOTSEL button while connecting it to the computer.
3. Release BOOTSEL after the RP2350 drive appears.
4. Copy the firmware:
cp build/freertos_pico2.uf2 /media/$USER/RP2350/
The board reboots and runs the firmware.
View USB serial output
Install pyserial if it is not already installed:
python3 -m pip install pyserial
Open the serial monitor:
python3 -m serial.tools.miniterm /dev/ttyACM0 115200
Exit the monitor with Ctrl+].

The firmware may print startup messages before the serial monitor is opened. Periodic task messages should continue to appear while the application runs.

Learning progress
This repository records practical work with FreeRTOS on the Pico 2 W, including:
- RTOS task creation and scheduling.
- Task communication and synchronization.
- Static and dynamic task allocation.
- Heap usage monitoring.
- Stack overflow detection.
  
The next planned work is to prepare and build a final embedded application:
- A push button to control application events.
- An external LED to indicate system states.
- FreeRTOS tasks for different responsibilities.
- USB serial output for system status and diagnostics.
- Timers for periodic operations.
- Queues and synchronization for communication between tasks.
- Error handling for unexpected conditions.
  
These are planned final-project requirements, not a claim that every item is already implemented in the current demonstration.
- The project is intended for learning and demonstrating embedded firmware development.
- Physical hardware verification should be distinguished from build only or software simulation results.
- No additional sensors are required for the planned final project.
