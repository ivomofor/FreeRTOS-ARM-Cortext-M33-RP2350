#include <stdio.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define LED_GPIO 15

#define TASK_STACK_SIZE 512
#define TASK_PRIORITY 1

static SemaphoreHandle_t output_mutex;

/*
 * Task A
 *
 * Acquires the mutex before accessing
 * the shared USB serial output.
 */
static void task_a(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        if (xSemaphoreTake(
                output_mutex,
                portMAX_DELAY
            ) == pdPASS) {

            printf("[TASK A] Starting message.\n");
            printf("[TASK A] Sending data...\n");
            printf("[TASK A] Message complete.\n");

            stdio_flush();

            xSemaphoreGive(output_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/*
 * Task B
 *
 * Uses the same mutex as Task A.
 */
static void task_b(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        if (xSemaphoreTake(
                output_mutex,
                portMAX_DELAY
            ) == pdPASS) {

            printf("[TASK B] Starting message.\n");
            printf("[TASK B] Sending data...\n");
            printf("[TASK B] Message complete.\n");

            stdio_flush();

            xSemaphoreGive(output_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(700));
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

    printf("FreeRTOS mutex demonstration.\n");
    stdio_flush();

    /*
     * Create a mutex.
     *
     * A newly created mutex is available.
     */
    output_mutex = xSemaphoreCreateMutex();

    if (output_mutex == NULL) {

        printf("ERROR: Mutex creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("Output mutex created successfully.\n");
    stdio_flush();

    /*
     * Create Task A.
     */
    BaseType_t task_a_result = xTaskCreate(
        task_a,
        "Task A",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create Task B.
     */
    BaseType_t task_b_result = xTaskCreate(
        task_b,
        "Task B",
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

    if ((task_a_result != pdPASS) ||
        (task_b_result != pdPASS) ||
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