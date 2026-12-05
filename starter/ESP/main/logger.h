#ifndef LOGGER_H
#define LOGGER_H

#include <stdbool.h>

typedef enum {
    MAIN,
    BITSTREAM,
    SPI,
    LEDS,
    TEMP_SENSOR,
    QMA6100P,
    TOUCH_SENSOR,
    SUBSYSTEM_COUNT
} subsystem_t;

void set_logging_enabled(bool enabled);
void set_logging_subsystem_enabled(subsystem_t subsystem, bool enabled);
void logger_log(subsystem_t subsystem, const char* format, ...)
    __attribute__((format(printf, 2, 3)));

#endif // LOGGER_H