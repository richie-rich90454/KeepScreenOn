static void SetStatus(const char *text) {
    if (g_status_text != NULL) SetWindowTextA(g_status_text, text);
}

static void PostGuiMessageToWindows(UINT message, WPARAM value) {
    HWND after = NULL;
    HWND window;
    while ((window = FindWindowExA(NULL, after, WINDOW_CLASS_NAME, NULL)) != NULL) {
        after = window;
        if (window != g_main_window) PostMessageA(window, message, value, 0);
    }
}

static void BroadcastGuiStatus(BOOL active) {
    if (g_gui_request_mutex != NULL) {
        PostGuiMessageToWindows(WM_KSO_GUI_SYNC, active ? GUI_STATE_ON : GUI_STATE_OFF);
    }
}

static void ReleaseGuiRequest(void) {
    HANDLE mutex = g_gui_request_mutex;
    if (mutex == NULL) return;
    g_gui_request_mutex = NULL;
    ReleaseMutex(mutex);
    CloseHandle(mutex);
}

static BOOL TryAcquireGuiRequest(void) {
    HANDLE mutex = CreateMutexA(NULL, FALSE, GUI_REQUEST_MUTEX_NAME);
    DWORD result;
    if (mutex == NULL) return FALSE;
    result = WaitForSingleObject(mutex, 0);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) {
        g_gui_request_mutex = mutex;
        return TRUE;
    }
    CloseHandle(mutex);
    return FALSE;
}

