#ifndef GUI_PIPE_H
#define GUI_PIPE_H

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../pipe_server.h"

HANDLE gui_pipe_connect(void);
int gui_pipe_request_status(HANDLE hPipe, WatchdogStatus *status);
int gui_pipe_send_command(HANDLE hPipe, const char *command);
int gui_pipe_try_send_command(const char *command);
void gui_pipe_filter_status_logs(WatchdogStatus *status,
                                 unsigned long long after_sequence);
void gui_pipe_clear_status_logs(WatchdogStatus *status);
int gui_pipe_resolve_executable(const char *name, char *path, size_t capacity);
void gui_pipe_disconnect(HANDLE hPipe);

#endif
