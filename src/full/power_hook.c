static LRESULT CALLBACK PowerHookProcedure(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    (void)l_param;
    if (message == WM_POWERBROADCAST && w_param == PBT_APMPOWERSTATUSCHANGE) {
        RefreshRequestForPowerSource();
        return TRUE;
    }
    return DefWindowProcA(window, message, w_param, l_param);
}

static BOOL CreatePowerHookWindow(void) {
    WNDCLASSA window_class;
    ClearBytes(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = PowerHookProcedure;
    window_class.hInstance = g_instance;
    window_class.lpszClassName = LEGACY_WINDOW_CLASS_NAME;
    if (!RegisterClassA(&window_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;
    g_power_hook_window = CreateWindowExA(0, LEGACY_WINDOW_CLASS_NAME, "", WS_POPUP,
                                          0, 0, 0, 0, NULL, NULL, g_instance, NULL);
    return g_power_hook_window != NULL;
}

static void PumpActiveRequest(void) {
    while (g_request_active) {
        HANDLE waits[MAX_WAIT_HANDLES];
        DWORD i;
        DWORD count = g_process_count;
        DWORD timeout = g_has_deadline ? RemainingMilliseconds() : INFINITE;
        DWORD result;
        if (timeout == 0) {
            StopRequest();
            break;
        }
        for (i = 0; i < count; ++i) waits[i] = g_process_handles[i];
        result = MsgWaitForMultipleObjects(count, count != 0 ? waits : NULL, FALSE, timeout, QS_ALLINPUT);
        if (result == WAIT_TIMEOUT) {
            StopRequest();
        } else if (result == WAIT_OBJECT_0 + count) {
            MSG message;
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) {
                    if (g_request_active) StopRequest();
                    PostQuitMessage((int)message.wParam);
                    return;
                }
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
        } else if (result >= WAIT_OBJECT_0 && result < WAIT_OBJECT_0 + count) {
            RemoveProcessHandle(result - WAIT_OBJECT_0);
            if (g_process_count == 0) StopRequest();
            else UpdateStatusText();
        } else {
            SetStatus("Status: Process wait failed");
            StopRequest();
        }
    }
}

static void ToggleRequest(void) {
    DWORD mode;
    DWORD minutes;
    BOOL has_duration;
    BOOL ac_only;
    DWORD target_kind;
    DWORD pid;
    char process_name[MAX_PATH];
    if (g_request_active || (g_gui_request_mutex != NULL && g_legacy_original_saved)) {
        StopRequest();
        return;
    }
    if (!ReadGuiOptions(&mode, &minutes, &has_duration, &ac_only, &target_kind, &pid,
                        process_name, sizeof(process_name))) return;
    if (!StartRequest(mode, has_duration, minutes, ac_only, target_kind, pid, process_name)) return;
    PumpActiveRequest();
}

