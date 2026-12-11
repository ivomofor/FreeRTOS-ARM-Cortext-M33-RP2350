#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>

#include "pico/stdlib.h"

#include "FreeRTOS.h"
#include "portable.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "event_groups.h"
#include "timers.h"

/*-----------------------------------------------------------
 * Application configuration
 *-----------------------------------------------------------*/

#define LED_GPIO                    15U

#define SENSOR_QUEUE_LENGTH         5U
#define MAX_PENDING_EVENTS          5U

#define SENSOR_INTERVAL_MS          1000U
#define EVENT_HANDLER_DELAY_MS      1500U
#define PROCESSING_DELAY_MS         500U

#define TASK_STACK_WORDS            768U
#define LED_STACK_WORDS             512U

#define TASK_PRIORITY               (tskIDLE_PRIORITY + 1U)

#define ALARM_TEMPERATURE           27.5f

/*-----------------------------------------------------------
 * Static task memory
 *-----------------------------------------------------------*/

/*
 * The Monitor task uses application-provided memory.
 * Its TCB and stack are not allocated from the FreeRTOS heap.
 */
static StaticTask_t monitor_task_tcb;
static StackType_t monitor_task_stack[TASK_STACK_WORDS];

/*-----------------------------------------------------------
 * Startup event bits
 *-----------------------------------------------------------*/

#define APP_UART_READY_BIT          (1U << 0)
#define APP_SPI_READY_BIT           (1U << 1)
#define APP_I2C_READY_BIT           (1U << 2)

#define APP_ALL_PERIPHERALS_READY (APP_UART_READY_BIT | APP_SPI_READY_BIT | APP_I2C_READY_BIT)

/*-----------------------------------------------------------
 * Data structures
 *-----------------------------------------------------------*/

typedef struct
{
    uint32_t sequence;
    float temperature;
    bool alarm;
} sensor_reading_t;

typedef struct
{
    uint32_t readings_processed;
    uint32_t alarms_detected;
    float latest_temperature;
} application_stats_t;

/*-----------------------------------------------------------
 * FreeRTOS object handles
 *-----------------------------------------------------------*/

static QueueHandle_t sensor_queue = NULL;

static SemaphoreHandle_t alarm_semaphore = NULL;
static SemaphoreHandle_t event_semaphore = NULL;
static SemaphoreHandle_t stats_mutex = NULL;
static SemaphoreHandle_t logging_mutex = NULL;

static EventGroupHandle_t startup_events = NULL;

/*
 * Retain the handles of application tasks so the Monitor
 * task can inspect their stack high-water marks.
 */
static TaskHandle_t monitor_task_handle = NULL;

static TaskHandle_t processing_task_handle = NULL;
static TaskHandle_t sensor_task_handle = NULL;
static TaskHandle_t alarm_task_handle = NULL;
static TaskHandle_t event_task_handle = NULL;
static TaskHandle_t led_task_handle = NULL;

/*-----------------------------------------------------------
 * Shared application statistics
 *-----------------------------------------------------------*/

static application_stats_t application_stats = {0};

/*-----------------------------------------------------------
 * Static memory callbacks
 *-----------------------------------------------------------*/

void vApplicationGetIdleTaskMemory(
    StaticTask_t **ppxIdleTaskTCBBuffer,
    StackType_t **ppxIdleTaskStackBuffer,
    configSTACK_DEPTH_TYPE *puxIdleTaskStackSize)
{
    static StaticTask_t idle_task_tcb;

    static StackType_t idle_task_stack[
        configMINIMAL_STACK_SIZE
    ];

    *ppxIdleTaskTCBBuffer = &idle_task_tcb;
    *ppxIdleTaskStackBuffer = idle_task_stack;
    *puxIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

void vApplicationGetTimerTaskMemory(
    StaticTask_t **ppxTimerTaskTCBBuffer,
    StackType_t **ppxTimerTaskStackBuffer,
    configSTACK_DEPTH_TYPE *puxTimerTaskStackSize)
{
    static StaticTask_t timer_task_tcb;

    static StackType_t timer_task_stack[
        configTIMER_TASK_STACK_DEPTH
    ];

    *ppxTimerTaskTCBBuffer = &timer_task_tcb;
    *ppxTimerTaskStackBuffer = timer_task_stack;
    *puxTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}

/*-----------------------------------------------------------
 * Logging functions
 *-----------------------------------------------------------*/

static void log_printf(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);

    if (xSemaphoreTakeRecursive(logging_mutex,
                                 portMAX_DELAY) == pdPASS)
    {
        vprintf(format, arguments);
        stdio_flush();

        xSemaphoreGiveRecursive(logging_mutex);
    }

    va_end(arguments);
}

static void log_nested_inner(void)
{
    if (xSemaphoreTakeRecursive(logging_mutex,
                                portMAX_DELAY) == pdPASS)
    {
        printf("  Nested logger: recursive acquisition successful.\n");
        stdio_flush();

        xSemaphoreGiveRecursive(logging_mutex);
    }
}

static void demonstrate_nested_logging(void)
{
    if (xSemaphoreTakeRecursive(logging_mutex,
                                portMAX_DELAY) == pdPASS)
    {
        printf("Logging: entering outer logging function.\n");
        stdio_flush();

        log_nested_inner();

        printf("Logging: returned to outer logging function.\n");
        stdio_flush();

        xSemaphoreGiveRecursive(logging_mutex);
    }
}

/*-----------------------------------------------------------
 * Peripheral initialization task
 *
 * UART, SPI and I2C initialization are simulated.
 * No physical peripheral devices are connected.
 *-----------------------------------------------------------*/

static void peripheral_init_task(void *parameters)
{
    (void) parameters;

    vTaskDelay(pdMS_TO_TICKS(500U));

    log_printf("Initialization: simulated UART ready.\n");
    xEventGroupSetBits(startup_events, APP_UART_READY_BIT);

    vTaskDelay(pdMS_TO_TICKS(500U));

    log_printf("Initialization: simulated SPI ready.\n");
    xEventGroupSetBits(startup_events, APP_SPI_READY_BIT);

    vTaskDelay(pdMS_TO_TICKS(500U));

    log_printf("Initialization: simulated I2C ready.\n");
    xEventGroupSetBits(startup_events, APP_I2C_READY_BIT);

    log_printf("Initialization: all simulated peripherals initialized.\n");

    /*
     * This task deletes itself. Its handle is not retained
     * because it is not monitored after initialization.
     */
    vTaskDelete(NULL);
}

/*-----------------------------------------------------------
 * Sensor task
 *-----------------------------------------------------------*/

static void sensor_task(void *parameters)
{
    (void) parameters;

    uint32_t sequence = 0U;

    EventBits_t ready_bits;

    ready_bits = xEventGroupWaitBits(
        startup_events,
        APP_ALL_PERIPHERALS_READY,
        pdFALSE,
        pdTRUE,
        portMAX_DELAY
    );

    if ((ready_bits & APP_ALL_PERIPHERALS_READY) != APP_ALL_PERIPHERALS_READY)
    {
        log_printf("Sensor Task: startup synchronization failed.\n");
        vTaskDelete(NULL);
    }

    log_printf("Sensor Task: startup conditions satisfied.\n");

    for (;;)
    {
        sensor_reading_t reading;

        sequence++;

        reading.sequence = sequence;

        reading.temperature =
            24.0f + ((float)(sequence % 8U) * 0.75f);

        reading.alarm =
            (reading.temperature >= ALARM_TEMPERATURE);

        if (xQueueSend(sensor_queue,
                       &reading,
                       pdMS_TO_TICKS(100U)) == pdPASS)
        {
            log_printf(
                "Sensor Task: reading %lu, temperature %.2f C.\n",
                (unsigned long) reading.sequence,
                (double) reading.temperature
            );

            if (xSemaphoreGive(event_semaphore) != pdPASS)
            {
                log_printf(
                    "Sensor Task: counting semaphore is full.\n"
                );
            }

            if (reading.alarm)
            {
                if (xSemaphoreGive(alarm_semaphore) != pdPASS)
                {
                    log_printf(
                        "Sensor Task: alarm already pending.\n"
                    );
                }
            }
        }
        else
        {
            log_printf("Sensor Task: queue full; reading dropped.\n");
        }

        vTaskDelay(pdMS_TO_TICKS(SENSOR_INTERVAL_MS));
    }
}

/*-----------------------------------------------------------
 * Processing task
 *-----------------------------------------------------------*/

static void processing_task(void *parameters)
{
    (void) parameters;

    sensor_reading_t reading;

    for (;;)
    {
        if (xQueueReceive(sensor_queue,
                          &reading,
                          portMAX_DELAY) == pdPASS)
        {
            if (xSemaphoreTake(stats_mutex,
                               portMAX_DELAY) == pdPASS)
            {
                application_stats.readings_processed++;

                application_stats.latest_temperature =
                    reading.temperature;

                if (reading.alarm)
                {
                    application_stats.alarms_detected++;
                }

                xSemaphoreGive(stats_mutex);
            }

            log_printf(
                "Processing Task: processed reading %lu.\n",
                (unsigned long) reading.sequence
            );

            if (reading.sequence == 1U)
            {
                demonstrate_nested_logging();
            }

            xTaskNotifyGive(monitor_task_handle);

            vTaskDelay(pdMS_TO_TICKS(PROCESSING_DELAY_MS));
        }
    }
}

/*-----------------------------------------------------------
 * Alarm handler task
 *-----------------------------------------------------------*/

static void alarm_handler_task(void *parameters)
{
    (void) parameters;

    for (;;)
    {
        if (xSemaphoreTake(alarm_semaphore,
                           portMAX_DELAY) == pdPASS)
        {
            log_printf(
                "Alarm Handler: temperature alarm received!\n"
            );
        }
    }
}

/*-----------------------------------------------------------
 * Event handler task
 *-----------------------------------------------------------*/

static void event_handler_task(void *parameters)
{
    (void) parameters;

    for (;;)
    {
        if (xSemaphoreTake(event_semaphore,
                           portMAX_DELAY) == pdPASS)
        {
            log_printf(
                "Event Handler: processing one pending work event.\n"
            );

            vTaskDelay(pdMS_TO_TICKS(EVENT_HANDLER_DELAY_MS));
        }
    }
}

/*-----------------------------------------------------------
 * Stack monitoring
 *-----------------------------------------------------------*/

/*
 * Reports the minimum-ever unused stack space for a task.
 *
 * uxTaskGetStackHighWaterMark() returns StackType_t words,
 * not bytes.
 */
static void report_task_stack(
    const char *task_name,
    TaskHandle_t task_handle)
{
    UBaseType_t high_water_mark;

    size_t unused_bytes;

    if (task_handle == NULL)
    {
        log_printf(
            "Stack: %-14s task handle unavailable.\n",
            task_name
        );

        return;
    }

    high_water_mark =
        uxTaskGetStackHighWaterMark(task_handle);

    unused_bytes =
        (size_t) high_water_mark * sizeof(StackType_t);

    log_printf(
        "Stack: %-14s minimum-free=%lu words (%lu bytes).\n",
        task_name,
        (unsigned long) high_water_mark,
        (unsigned long) unused_bytes
    );
}

/*-----------------------------------------------------------
 * Monitor task
 *
 * Monitors application statistics, heap usage and stack
 * high-water marks.
 *-----------------------------------------------------------*/

static void monitor_task(void *parameters)
{
    (void) parameters;

    for (;;)
    {
        uint32_t notification_count;

        application_stats_t snapshot = {0};

        size_t free_heap;
        size_t minimum_free_heap;

        notification_count =
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        if (xSemaphoreTake(stats_mutex,
                           portMAX_DELAY) == pdPASS)
        {
            snapshot = application_stats;

            xSemaphoreGive(stats_mutex);
        }

        /*
         * Read current and minimum-ever-free heap.
         */
        free_heap = xPortGetFreeHeapSize();

        minimum_free_heap =
            xPortGetMinimumEverFreeHeapSize();

        log_printf(
            "Monitor: received %lu notification(s).\n",
            (unsigned long) notification_count
        );

        log_printf(
            "Monitor: processed=%lu, alarms=%lu, latest=%.2f C.\n",
            (unsigned long) snapshot.readings_processed,
            (unsigned long) snapshot.alarms_detected,
            (double) snapshot.latest_temperature
        );

        log_printf(
            "Heap: free=%lu bytes, minimum-ever-free=%lu bytes.\n",
            (unsigned long) free_heap,
            (unsigned long) minimum_free_heap
        );

        /*
         * Report stack high-water marks for all
         * long-running application tasks.
         *
         * PeripheralInit is excluded because it deletes
         * itself after initialization.
         */

        log_printf("========== TASK STACK USAGE ==========\n");

        report_task_stack("Monitor", monitor_task_handle);
        report_task_stack("Processing", processing_task_handle);
        report_task_stack("Sensor", sensor_task_handle);
        report_task_stack("Alarm", alarm_task_handle);
        report_task_stack("Event", event_task_handle);
        report_task_stack("LED", led_task_handle);

        log_printf("======================================\n");
    }
}

/*-----------------------------------------------------------
 * LED task
 *-----------------------------------------------------------*/

static void led_task(void *parameters)
{
    (void) parameters;

    for (;;)
    {
        gpio_put(LED_GPIO, 1U);
        vTaskDelay(pdMS_TO_TICKS(500U));

        gpio_put(LED_GPIO, 0U);
        vTaskDelay(pdMS_TO_TICKS(500U));
    }
}

/*-----------------------------------------------------------
 * Main
 *-----------------------------------------------------------*/

int main(void)
{
    stdio_init_all();

    gpio_init(LED_GPIO);
    gpio_set_dir(LED_GPIO, GPIO_OUT);
    gpio_put(LED_GPIO, 0U);

    /*
     * Create all communication and synchronization objects.
     */

    sensor_queue = xQueueCreate(
        SENSOR_QUEUE_LENGTH,
        sizeof(sensor_reading_t)
    );

    alarm_semaphore = xSemaphoreCreateBinary();

    event_semaphore = xSemaphoreCreateCounting(
        MAX_PENDING_EVENTS,
        0U
    );

    stats_mutex = xSemaphoreCreateMutex();

    logging_mutex = xSemaphoreCreateRecursiveMutex();

    startup_events = xEventGroupCreate();

    if ((sensor_queue == NULL) ||
        (alarm_semaphore == NULL) ||
        (event_semaphore == NULL) ||
        (stats_mutex == NULL) ||
        (logging_mutex == NULL) ||
        (startup_events == NULL))
    {
        printf("ERROR: Failed to create FreeRTOS objects.\n");
        stdio_flush();

        for (;;)
        {
            tight_loop_contents();
        }
    }

    /*
     * Create the Monitor task using application-provided
     * static memory.
     */
    monitor_task_handle = xTaskCreateStatic(
        monitor_task,
        "Monitor",
        TASK_STACK_WORDS,
        NULL,
        TASK_PRIORITY,
        monitor_task_stack,
        &monitor_task_tcb
    );

    if (monitor_task_handle == NULL)
    {
        printf("ERROR: Failed to create Monitor task.\n");
        stdio_flush();

        for (;;)
        {
            tight_loop_contents();
        }
    }

    /*
     * Create the remaining application tasks dynamically.
     * Retain their handles for stack monitoring.
     */

    if ((xTaskCreate(
             processing_task,
             "Processing",
             TASK_STACK_WORDS,
             NULL,
             TASK_PRIORITY,
             &processing_task_handle
         ) != pdPASS) ||

        (xTaskCreate(
             sensor_task,
             "Sensor",
             TASK_STACK_WORDS,
             NULL,
             TASK_PRIORITY,
             &sensor_task_handle
         ) != pdPASS) ||

        (xTaskCreate(
             alarm_handler_task,
             "Alarm",
             TASK_STACK_WORDS,
             NULL,
             TASK_PRIORITY,
             &alarm_task_handle
         ) != pdPASS) ||

        (xTaskCreate(
             event_handler_task,
             "Event",
             TASK_STACK_WORDS,
             NULL,
             TASK_PRIORITY,
             &event_task_handle
         ) != pdPASS) ||

        (xTaskCreate(
             peripheral_init_task,
             "PeripheralInit",
             TASK_STACK_WORDS,
             NULL,
             TASK_PRIORITY,
             NULL
         ) != pdPASS) ||

        (xTaskCreate(
             led_task,
             "LED",
             LED_STACK_WORDS,
             NULL,
             TASK_PRIORITY,
             &led_task_handle
         ) != pdPASS))
    {
        printf("ERROR: Failed to create an application task.\n");
        stdio_flush();

        for (;;)
        {
            tight_loop_contents();
        }
    }

    printf("FreeRTOS Chapter 45 Lesson 5: Stack Overflow Detection.\n");
    stdio_flush();

    vTaskStartScheduler();

    /*
     * The scheduler should not return.
     */
    for (;;)
    {
        tight_loop_contents();
    }
}

/*-----------------------------------------------------------
 * Stack overflow hook
 *
 * FreeRTOS calls this function if it detects a task
 * stack overflow.
 *-----------------------------------------------------------*/

void vApplicationStackOverflowHook(
    TaskHandle_t xTask,
    char *pcTaskName)
{
    (void) xTask;

    printf("\nERROR: Stack overflow detected in task: %s\n",
           pcTaskName);

    stdio_flush();

    taskDISABLE_INTERRUPTS();

    for (;;)
    {
        tight_loop_contents();
    }
}