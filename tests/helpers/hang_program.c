#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

int main(void) {
    printf("Hang program starting\n");
    fflush(stdout);
    while (1) {
        Sleep(1000);
    }
    return 0;
}
