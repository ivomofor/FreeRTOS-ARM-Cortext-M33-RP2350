#include <stdio.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define LED_GPIO 15

#define TASK_STACK_SIZE 512
#define TASK_PRIORITY 1

#define MAX_SEMAPHORE_COUNT 5
#define INITIAL_SEMAPHORE_COUNT 0

static SemaphoreHandle_t event_semaphore;

/*
 * Event Task
 *
 * Simulates an event every second.
 * Increments the counting semaphore.
 */
static void event_task(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        vTaskDelay(pdMS_TO_TICKS(1000));

        printf("Event Task: Event detected.\n");

        if (xSemaphoreGive(event_semaphore) == pdPASS) {

            printf("Event Task: Semaphore given.\n");

        } else {

            printf("Event Task: Semaphore reached maximum count.\n");
        }

        stdio_flush();
    }
}

/*
 * Handler Task
 *
 * Waits for an available semaphore count.
 * Processes one event every two seconds.
 */
static void handler_task(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        if (xSemaphoreTake(
                event_semaphore,
                portMAX_DELAY
            ) == pdPASS) {

            printf("Handler Task: Semaphore taken.\n");
            printf("Handler Task: Processing event...\n");

            stdio_flush();

            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }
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

    printf("FreeRTOS counting semaphore demonstration.\n");
    stdio_flush();

    /*
     * Create a counting semaphore.
     *
     * Maximum count: 5
     * Initial count: 0
     */
    event_semaphore = xSemaphoreCreateCounting(
        MAX_SEMAPHORE_COUNT,
        INITIAL_SEMAPHORE_COUNT
    );

    if (event_semaphore == NULL) {

        printf("ERROR: Counting semaphore creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("Counting semaphore created successfully.\n");
    printf("Maximum count: %d\n", MAX_SEMAPHORE_COUNT);
    stdio_flush();

    /*
     * Create Event Task.
     */
    BaseType_t event_result = xTaskCreate(
        event_task,
        "Event Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create Handler Task.
     */
    BaseType_t handler_result = xTaskCreate(
        handler_task,
        "Handler Task",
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

    if ((event_result != pdPASS) ||
        (handler_result != pdPASS) ||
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