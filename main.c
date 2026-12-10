#include <stdio.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"

#define LED_GPIO 15

#define TASK_STACK_SIZE 512
#define TASK_PRIORITY 1

/*
 * Event bit definitions.
 */
#define UART_READY_BIT (1U << 0)
#define SPI_READY_BIT  (1U << 1)
#define I2C_READY_BIT  (1U << 2)

#define ALL_PERIPHERALS_READY (UART_READY_BIT | SPI_READY_BIT | I2C_READY_BIT)

static EventGroupHandle_t system_events;

/*
 * UART Initialization Task
 *
 * Simulates UART initialization.
 * Sets the UART_READY_BIT when complete.
 */
static void uart_task(void *pvParameters)
{
    (void)pvParameters;

    printf("UART Task: Initializing UART...\n");
    stdio_flush();

    vTaskDelay(pdMS_TO_TICKS(1000));

    printf("UART Task: UART initialization complete.\n");

    xEventGroupSetBits(
        system_events,
        UART_READY_BIT
    );

    printf("UART Task: UART_READY_BIT set.\n");
    stdio_flush();

    vTaskDelete(NULL);
}

/*
 * SPI Initialization Task
 *
 * Simulates SPI initialization.
 * Sets the SPI_READY_BIT when complete.
 */
static void spi_task(void *pvParameters)
{
    (void)pvParameters;

    printf("SPI Task: Initializing SPI...\n");
    stdio_flush();

    vTaskDelay(pdMS_TO_TICKS(2000));

    printf("SPI Task: SPI initialization complete.\n");

    xEventGroupSetBits(
        system_events,
        SPI_READY_BIT
    );

    printf("SPI Task: SPI_READY_BIT set.\n");
    stdio_flush();

    vTaskDelete(NULL);
}

/*
 * I2C Initialization Task
 *
 * Simulates I2C initialization.
 * Sets the I2C_READY_BIT when complete.
 */
static void i2c_task(void *pvParameters)
{
    (void)pvParameters;

    printf("I2C Task: Initializing I2C...\n");
    stdio_flush();

    vTaskDelay(pdMS_TO_TICKS(3000));

    printf("I2C Task: I2C initialization complete.\n");

    xEventGroupSetBits(
        system_events,
        I2C_READY_BIT
    );

    printf("I2C Task: I2C_READY_BIT set.\n");
    stdio_flush();

    vTaskDelete(NULL);
}

/*
 * Application Task
 *
 * Waits until ALL three peripherals are ready.
 */
static void application_task(void *pvParameters)
{
    (void)pvParameters;

    printf("Application Task: Waiting for peripherals...\n");
    stdio_flush();

    EventBits_t event_bits = xEventGroupWaitBits(
        system_events,
        ALL_PERIPHERALS_READY,
        pdFALSE,
        pdTRUE,
        portMAX_DELAY
    );

    if ((event_bits & ALL_PERIPHERALS_READY) ==
        ALL_PERIPHERALS_READY) {

        printf("\nApplication Task: All peripherals are ready!\n");
        printf("Application Task: Starting application.\n");
        stdio_flush();

        while (true) {

            printf("Application Task: Running normally.\n");
            stdio_flush();

            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }

    vTaskDelete(NULL);
}

/*
 * LED Task
 *
 * Blinks GPIO15 independently.
 */
static void led_task(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        gpio_put(LED_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(500));

        gpio_put(LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

int main(void)
{
    stdio_init_all();

    gpio_init(LED_GPIO);
    gpio_set_dir(LED_GPIO, GPIO_OUT);
    gpio_put(LED_GPIO, 0);

    printf("FreeRTOS event-group demonstration.\n");
    stdio_flush();

    /*
     * Create the event group.
     */
    system_events = xEventGroupCreate();

    if (system_events == NULL) {

        printf("ERROR: Event group creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("System event group created successfully.\n");
    stdio_flush();

    /*
     * Create UART initialization task.
     */
    BaseType_t uart_result = xTaskCreate(
        uart_task,
        "UART Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create SPI initialization task.
     */
    BaseType_t spi_result = xTaskCreate(
        spi_task,
        "SPI Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create I2C initialization task.
     */
    BaseType_t i2c_result = xTaskCreate(
        i2c_task,
        "I2C Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create Application Task.
     */
    BaseType_t application_result = xTaskCreate(
        application_task,
        "Application Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create LED Task.
     */
    BaseType_t led_result = xTaskCreate(
        led_task,
        "LED Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    if ((uart_result != pdPASS) ||
        (spi_result != pdPASS) ||
        (i2c_result != pdPASS) ||
        (application_result != pdPASS) ||
        (led_result != pdPASS)) {

        printf("ERROR: Task creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("All tasks created successfully.\n");
    printf("Starting FreeRTOS scheduler...\n");
    stdio_flush();

    vTaskStartScheduler();

    printf("ERROR: Scheduler returned unexpectedly.\n");
    stdio_flush();

    while (true) {
        tight_loop_contents();
    }
}