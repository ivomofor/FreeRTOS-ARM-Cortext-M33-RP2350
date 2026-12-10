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
 * Function C
 *
 * Acquires the recursive mutex for the third time.
 */
static void function_c(void)
{
    if (xSemaphoreTakeRecursive(
            output_mutex,
            portMAX_DELAY
        ) == pdPASS) {

        printf("Function C: Recursive mutex acquired.\n");
        printf("Function C: Recursion level = 3.\n");

        stdio_flush();

        printf("Function C: Releasing mutex.\n");
        stdio_flush();

        xSemaphoreGiveRecursive(output_mutex);
    }
}

/*
 * Function B
 *
 * Acquires the recursive mutex for the second time.
 * Calls Function C.
 */
static void function_b(void)
{
    if (xSemaphoreTakeRecursive(
            output_mutex,
            portMAX_DELAY
        ) == pdPASS) {

        printf("Function B: Recursive mutex acquired.\n");
        printf("Function B: Recursion level = 2.\n");

        stdio_flush();

        function_c();

        printf("Function B: Releasing mutex.\n");
        stdio_flush();

        xSemaphoreGiveRecursive(output_mutex);
    }
}

/*
 * Task A
 *
 * Acquires the recursive mutex for the first time.
 * Calls the nested functions.
 */
static void task_a(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        if (xSemaphoreTakeRecursive(
                output_mutex,
                portMAX_DELAY
            ) == pdPASS) {

            printf("\n[TASK A] Starting nested operation.\n");
            printf("[TASK A] Recursion level = 1.\n");

            stdio_flush();

            function_b();

            printf("[TASK A] Releasing mutex.\n");
            stdio_flush();

            xSemaphoreGiveRecursive(output_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(1500));
    }
}

/*
 * Task B
 *
 * Competes with Task A for the shared output.
 */
static void task_b(void *pvParameters)
{
    (void)pvParameters;

    while (true) {

        if (xSemaphoreTakeRecursive(
                output_mutex,
                portMAX_DELAY
            ) == pdPASS) {

            printf("\n[TASK B] Acquired recursive mutex.\n");
            printf("[TASK B] Accessing shared output.\n");

            stdio_flush();

            xSemaphoreGiveRecursive(output_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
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

    printf("FreeRTOS recursive mutex demonstration.\n");
    stdio_flush();

    /*
     * Create a recursive mutex.
     */
    output_mutex = xSemaphoreCreateRecursiveMutex();

    if (output_mutex == NULL) {

        printf("ERROR: Recursive mutex creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("Recursive mutex created successfully.\n");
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