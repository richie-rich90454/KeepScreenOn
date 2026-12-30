#include <windows.h>

void __stdcall KeepScreenOnTestTargetStartup(void) {
    const char *text = GetCommandLineA();
    DWORD delay_ms = 3000;
    while (*text != '\0') {
        if (text[0] == '-' && text[1] == '-' && text[2] == 'd' && text[3] == 'e' &&
            text[4] == 'l' && text[5] == 'a' && text[6] == 'y' && text[7] == '=') {
            DWORD parsed = 0;
            text += 8;
            while (*text >= '0' && *text <= '9') {
                parsed = parsed * 10 + (DWORD)(*text - '0');
                ++text;
            }
            if (parsed != 0) delay_ms = parsed;
            break;
        }
        ++text;
    }
    Sleep(delay_ms);
    ExitProcess(0);
}
