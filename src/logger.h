#ifndef LOGGER_H
#define LOGGER_H

#include <stdarg.h>

typedef enum { LOG_INFO, LOG_WARN, LOG_ERROR } LogLevel;

int logger_init(const char *filepath);
int logger_clear(void);
void logger_log(LogLevel level, const char *fmt, ...);
void logger_close(void);

#endif
