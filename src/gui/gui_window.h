#ifndef GUI_WINDOW_H
#define GUI_WINDOW_H

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define IDC_BTN_START         1001
#define IDC_BTN_STOP          1002
#define IDC_BTN_RESTART       1003
#define IDC_BTN_BROWSE        1007
#define IDC_CHECK_RESTART     1015
#define IDC_BTN_KILL_CHILD    1016
#define IDC_BTN_DEMO_CRASH    1101
#define IDC_BTN_DEMO_NORMAL   1102
#define IDC_BTN_DEMO_CIRCUIT  1103
#define IDC_BTN_DEMO_MEMORY   1104
#define IDC_BTN_DEMO_WINDOW   1105
#define IDC_BTN_HELP          1201
#define IDC_BTN_CLEAR_LOGS    1202
#define IDC_BTN_SAVE_REPORT   1203

#define IDC_EDIT_CMD          1010
#define IDC_EDIT_ARGS         1011
#define IDC_EDIT_RESTARTS     1012
#define IDC_EDIT_DELAY        1013

#define IDC_LIST_LOG          1020
#define IDC_TIMER_REFRESH     1
#define IDC_MIN_WIDTH         920
#define IDC_MIN_HEIGHT        620

int gui_create_window(HINSTANCE hInstance);
int gui_run_message_loop(void);

#endif
