#include <stdio.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "task.h"

#define LED_GPIO 15
#define TASK_STACK_SIZE 512
#define TASK_PRIORITY 1

static void led_task(void *pvParameters)
{
    (void)pvParameters;

    while (true) {
        gpio_put(LED_GPIO, 1);
        printf("LED ON\n");
        stdio_flush();

        vTaskDelay(pdMS_TO_TICKS(500));

        gpio_put(LED_GPIO, 0);
        printf("LED OFF\n");
        stdio_flush();

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

int main(void)
{
    stdio_init_all();

    gpio_init(LED_GPIO);
    gpio_set_dir(LED_GPIO, GPIO_OUT);
    gpio_put(LED_GPIO, 0);

    printf("FreeRTOS Pico 2 W application starting...\n");
    stdio_flush();

    BaseType_t result = xTaskCreate(
        led_task,
        "LED Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    if (result != pdPASS) {
        printf("ERROR: Failed to create LED task.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("LED task created. Starting scheduler...\n");
    stdio_flush();

    vTaskStartScheduler();

    printf("ERROR: Scheduler returned unexpectedly.\n");
    stdio_flush();

    while (true) {
        tight_loop_contents();
    }
}