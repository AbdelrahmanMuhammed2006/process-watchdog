#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <math.h>

int main(void) {
    DWORD start = GetTickCount();
    double result = 0.0;
    printf("CPU hog starting, running for 30 seconds\n");
    fflush(stdout);
    while (GetTickCount() - start < 30000) {
        int i;
        for (i = 0; i < 1000000; i++) {
            result += sin((double)i) * cos((double)i);
        }
    }
    printf("CPU hog finished, result=%f\n", result);
    fflush(stdout);
    return 0;
}
