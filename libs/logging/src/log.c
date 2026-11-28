#include "logging/log.h"

#include <stdarg.h>
#include <stdio.h>

void log_message(const char *level, const char *function, int line, const char *format, ...)
{
    printf("%s %s:%d ", level, function, line);
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
}
