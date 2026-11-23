#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int seconds = 10;
    int i;
    if (argc > 1) {
        seconds = atoi(argv[1]);
    }
    printf("Slow program starting, running for %d seconds\n", seconds);
    fflush(stdout);
    for (i = 0; i < seconds; i++) {
        printf("Progress: %d/%d seconds\n", i + 1, seconds);
        fflush(stdout);
        Sleep(1000);
    }
    printf("Slow program finished\n");
    fflush(stdout);
    return 0;
}
