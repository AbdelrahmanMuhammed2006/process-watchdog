#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int duration = 2;
    if (argc > 1) {
        duration = atoi(argv[1]);
    }
    printf("Normal program starting\n");
    fflush(stdout);
    Sleep((DWORD)(duration * 1000));
    printf("Normal program exiting cleanly\n");
    fflush(stdout);
    return 0;
}
