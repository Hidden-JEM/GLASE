/* 
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#ifndef LOGGER_H_
#define LOGGER_H_

typedef enum
{
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARNING,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_CRITICAL
} LogLevel;

/**
 * Write a formatted message to the application log.
 *
 * @param level     Severity level of the message.
 * @param file      Source file generating the message.
 * @param line      Source line generating the message.
 * @param format    printf-style format string.
 */
void logger_log(
        LogLevel level,
        const char *file,
        int line,
        const char *format,
        ...
        );

#define LOG_INFO(...) \
    logger_log(LOG_LEVEL_INFO, __FILE__, __LINE__, __VA_ARGS__)


#define LOG_WARNING(...) \
    logger_log(LOG_LEVEL_WARNING, __FILE__, __LINE__, __VA_ARGS__)

#define LOG_ERROR(...) \
    logger_log(LOG_LEVEL_ERROR, __FILE__, __LINE__, __VA_ARGS__)

#define LOG_CRITICAL(...) \
    logger_log(LOG_LEVEL_CRITICAL, __FILE__, __LINE__, __VA_ARGS__)

#endif //LOGGER_H_
