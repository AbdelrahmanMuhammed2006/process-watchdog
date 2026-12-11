#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>
#include "logger.h"
#include "pipe_server.h"

static FILE *g_log_file = NULL;
static char g_log_path[MAX_PATH];
static CRITICAL_SECTION g_log_cs;
static int g_initialized = 0;

int logger_init(const char *filepath) {
    if (g_initialized) {
        return 0;
    }
    InitializeCriticalSection(&g_log_cs);
    g_log_file = fopen(filepath, "a");
    if (!g_log_file) {
        DeleteCriticalSection(&g_log_cs);
        return -1;
    }
    if (strlen(filepath) >= sizeof(g_log_path)) {
        fclose(g_log_file);
        g_log_file = NULL;
        DeleteCriticalSection(&g_log_cs);
        return -1;
    }
    strcpy(g_log_path, filepath);
    g_initialized = 1;
    return 0;
}

int logger_clear(void) {
    if (!g_initialized) return -1;
    EnterCriticalSection(&g_log_cs);
    if (g_log_file) {
        fflush(g_log_file);
        fclose(g_log_file);
        g_log_file = NULL;
    }
    g_log_file = fopen(g_log_path, "w");
    if (!g_log_file) {
        g_log_file = fopen(g_log_path, "a");
        LeaveCriticalSection(&g_log_cs);
        return -1;
    }
    pipe_server_clear_replay();
    LeaveCriticalSection(&g_log_cs);
    return 0;
}

void logger_log(LogLevel level, const char *fmt, ...) {
    if (!g_initialized || !g_log_file) {
        return;
    }

    const char *level_str;
    switch (level) {
        case LOG_INFO:  level_str = "INFO";  break;
        case LOG_WARN:  level_str = "WARN";  break;
        case LOG_ERROR: level_str = "ERROR"; break;
        default:        level_str = "UNKNOWN"; break;
    }

    SYSTEMTIME st;
    GetLocalTime(&st);

    char timestamp[64];
    _snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02d %02d:%02d:%02d",
              st.wYear, st.wMonth, st.wDay,
              st.wHour, st.wMinute, st.wSecond);

    char message[4096];
    va_list args;
    va_start(args, fmt);
    _vsnprintf(message, sizeof(message) - 1, fmt, args);
    message[sizeof(message) - 1] = '\0';
    va_end(args);

    EnterCriticalSection(&g_log_cs);

    fprintf(g_log_file, "[%s] [%s] %s\n", timestamp, level_str, message);
    fflush(g_log_file);
    {
        char line[PIPE_LOG_LINE_SIZE];
        _snprintf(line, sizeof(line), "[%s] [%s] %s", timestamp, level_str, message);
        line[sizeof(line) - 1] = '\0';
        pipe_server_record_log(line);
    }

    printf("[%s] [%s] %s\n", timestamp, level_str, message);

    LeaveCriticalSection(&g_log_cs);
}

void logger_close(void) {
    if (!g_initialized) {
        return;
    }
    EnterCriticalSection(&g_log_cs);
    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = NULL;
    }
    LeaveCriticalSection(&g_log_cs);
    DeleteCriticalSection(&g_log_cs);
    g_initialized = 0;
}
