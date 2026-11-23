#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int exit_code = 1;
    if (argc > 1) {
        exit_code = atoi(argv[1]);
    }
    printf("Crash program starting\n");
    fflush(stdout);
    Sleep(500);
    ExitProcess((UINT)exit_code);
    return exit_code;
}
