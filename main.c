
#include <stdio.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "task.h"

#define LED_GPIO 15

#define TASK_STACK_SIZE 512
#define TASK_PRIORITY 1

#define PRODUCER_INTERVAL_MS 1000
#define CONSUMER_PROCESSING_MS 2000

/*
 * Handle used by the Producer Task to notify the Consumer Task.
 */
static TaskHandle_t consumer_task_handle = NULL;

/*
 * Producer Task
 *
 * Generates an event every second.
 * Sends a direct notification to the Consumer Task.
 */
static void producer_task(void *pvParameters)
{
    (void)pvParameters;

    uint32_t event_number = 0;

    while (true) {

        vTaskDelay(pdMS_TO_TICKS(PRODUCER_INTERVAL_MS));

        event_number++;

        printf("Producer: Event %lu detected.\n",
               (unsigned long)event_number);

        BaseType_t result = xTaskNotifyGive(consumer_task_handle);

        if (result == pdPASS) {

            printf("Producer: Notification sent.\n");

        } else {

            printf("Producer: Notification failed.\n");
        }

        stdio_flush();
    }
}

/*
 * Consumer Task
 *
 * Waits for direct task notifications.
 * Processes one event at a time.
 */
static void consumer_task(void *pvParameters)
{
    (void)pvParameters;

    uint32_t processed_events = 0;

    while (true) {

        /*
         * Block until a notification arrives.
         *
         * pdFALSE:
         * Decrement notification count by one.
         *
         * portMAX_DELAY:
         * Wait indefinitely.
         */
        uint32_t notification_count =
            ulTaskNotifyTake(pdFALSE, portMAX_DELAY);

        if (notification_count > 0) {

            processed_events++;

            printf("\nConsumer: Notification received.\n");
            printf("Consumer: Pending notifications before processing: %lu\n",
                   (unsigned long)notification_count);

            printf("Consumer: Processing event %lu...\n",
                   (unsigned long)processed_events);

            stdio_flush();

            /*
             * Simulate slow event processing.
             */
            vTaskDelay(pdMS_TO_TICKS(CONSUMER_PROCESSING_MS));

            printf("Consumer: Event %lu processed.\n\n",
                   (unsigned long)processed_events);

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

    printf("FreeRTOS direct task notification demonstration.\n");
    stdio_flush();

    /*
     * Create the Consumer Task first.
     *
     * Save its handle so the Producer can notify it.
     */
    BaseType_t consumer_result = xTaskCreate(
        consumer_task,
        "Consumer Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        &consumer_task_handle
    );

    if (consumer_result != pdPASS) {

        printf("ERROR: Consumer Task creation failed.\n");
        stdio_flush();

        while (true) {
            tight_loop_contents();
        }
    }

    /*
     * Create the Producer Task.
     */
    BaseType_t producer_result = xTaskCreate(
        producer_task,
        "Producer Task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL
    );

    /*
     * Create the LED Task.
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
