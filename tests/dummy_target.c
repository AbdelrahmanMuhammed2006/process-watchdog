#include <windows.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    int exit_code = 1, delay_ms = 0, i;
    for (i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--exit-code") == 0) exit_code = atoi(argv[++i]);
        else if (strcmp(argv[i], "--sleep") == 0) delay_ms = atoi(argv[++i]);
    }
    if (delay_ms > 0) Sleep((DWORD)delay_ms);
    return exit_code;
}
