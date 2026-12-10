#include <stdio.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#define LED_GPIO 15

#define TASK_STACK_SIZE 512
#define TASK_PRIORITY 1

#define QUEUE_LENGTH 5

static QueueHandle_t temperature_queue;

/*
 * Producer Task
 *
 * Generates simulated temperature readings
 * and sends them to the queue.
 */
static void producer_task(void *pvParameters)
{
    (void)pvParameters;

    float temperature = 25.0f;

    while (true) {

        if (xQueueSend(
                temperature_queue,
                &temperature,
                pdMS_TO_TICKS(100)
            ) == pdPASS) {

            temperature += 0.5f;

            if (temperature > 30.0f) {
                temperature = 25.0f;
            }

        } else {
            printf("Producer: Queue is full!\n");
            stdio_flush();
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/*
 * Consumer Task
 *
 * Receives temperature readings
 * and prints them over USB serial.
 */
static void consumer_task(void *pvParameters)
{
    (void)pvParameters;

    float received_temperature;

    while (true) {

        if (xQueueReceive(
                temperature_queue,
                &received_temperature,
                portMAX_DELAY
            ) == pdPASS) {

            printf("Received temperature: %.2f C\n",
                   received_temperature);

            stdio_flush();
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

    printf("FreeRTOS queue communication starting...\n");
    stdio_flush();

    /*
     * Create a queue containing five float values.
     */
    temperature_queue = xQueueCreate(
        QUEUE_LENGTH,
        sizeof(float)
    );

    if (temperature_queue == NULL) {

        printf("ERROR: Queue creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    printf("Temperature queue created successfully.\n");
    stdio_flush();

    /*
     * Create Producer Task.
     */
    BaseType_t producer_result = xTaskCreate(
        producer_task,
        "Producer",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create Consumer Task.
     */
    BaseType_t consumer_result = xTaskCreate(
        consumer_task,
        "Consumer",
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

    if ((producer_result != pdPASS) ||
        (consumer_result != pdPASS) ||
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