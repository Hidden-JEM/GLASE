/* 
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#include <logger.h>

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

static const char *logger_level_string(LogLevel level)
{
    switch (level)
    {
        case LOG_LEVEL_INFO:
            return "INFO";

        case LOG_LEVEL_WARNING:
            return "WARNING";

        case LOG_LEVEL_ERROR:
            return "ERROR";

        case LOG_LEVEL_CRITICAL:
            return "CRITICAL";

        default:
            return "UNKNOWN";
    }
}

void logger_log(
        LogLevel level,
        const char *file,
        int line,
        const char *format,
        ...
        )
{
    time_t now = time(NULL);
    struct tm *local_time = localtime(&now);

    char timestamp[20];

    if (local_time != NULL)
    {
        strftime(
                timestamp,
                sizeof(timestamp),
                "%Y-%m-%d %H:%M:%S",
                local_time
                );
    }
    else
    {
        snprintf(
                timestamp,
                sizeof(timestamp),
                "unknown-time"
                );
    }

    FILE *stream =
        level >= LOG_LEVEL_ERROR
            ? stderr
            : stdout;

    fprintf(
            stream,
            "[%s] [%s] [%s:%d] ",
            timestamp,
            logger_level_string(level),
            file,
            line
           );

    va_list args;
    va_start(args, format);

    vfprintf(
            stream,
            format,
            args
            );

    va_end(args);

    fputc('\n', stream);
}
    
