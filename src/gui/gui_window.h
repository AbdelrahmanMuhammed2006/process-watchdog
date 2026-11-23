#ifndef GUI_WINDOW_H
#define GUI_WINDOW_H

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define IDC_BTN_START     1001
#define IDC_BTN_STOP      1002
#define IDC_BTN_RESTART   1003
#define IDC_EDIT_CMD      1004
#define IDC_EDIT_CONFIG   1005
#define IDC_STATIC_STATUS 1006
#define IDC_LIST_LOG      1007
#define IDC_STATIC_PID    1008
#define IDC_STATIC_RESTARTS  1009
#define IDC_STATIC_EXITCODE  1010
#define IDC_STATIC_CPU    1011
#define IDC_STATIC_MEM    1012
#define IDC_TIMER_REFRESH 1

int gui_create_window(HINSTANCE hInstance);
int gui_run_message_loop(void);

#endif
