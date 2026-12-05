#include "logger.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdarg.h>

#include "esp_timer.h"

bool logging_enabled = true;
bool subsystems[SUBSYSTEM_COUNT] = {
    [MAIN] = true,
    [BITSTREAM] = true,
    [SPI] = true,
    [LEDS] = true,
    [TEMP_SENSOR] = true,
    [TOUCH_SENSOR] = true,
    [QMA6100P] = true
};

void set_logging_enabled(bool enabled){
    logging_enabled = enabled;
}

void set_logging_subsystem_enabled(subsystem_t subsystem, bool enabled){
    if ((unsigned)subsystem < SUBSYSTEM_COUNT) {
        subsystems[subsystem] = enabled;
    }
}

void logger_log(subsystem_t subsystem, const char* format, ...){
    if(!logging_enabled || ((unsigned)subsystem < SUBSYSTEM_COUNT && !subsystems[subsystem])){
        return;
    }

    printf("[%" PRId64 "] [", esp_timer_get_time() / 1000);
    switch(subsystem){
        case MAIN:
            printf("MAIN");
            break;
        case BITSTREAM:
            printf("BITSTREAM");
            break;
        case SPI:
            printf("SPI");
            break;
        case LEDS:
            printf("LEDS");
            break;
        case TEMP_SENSOR:
            printf("TEMP_SENSOR");
            break;
        case TOUCH_SENSOR:
            printf("TOUCH_SENSOR");
            break;
        case QMA6100P:
            printf("QMA6100P");
            break;
        default:
            printf("UNKNOWN");
            break;
    }
    printf("] ");
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
}
