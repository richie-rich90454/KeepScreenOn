static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    switch (message) {
    case WM_CREATE: {
        HINSTANCE instance = ((LPCREATESTRUCTA)l_param)->hInstance;
        g_main_window = window;
        g_action_button = CreateWindowExA(0, "BUTTON", "Turn On", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                           40, 48, 320, 40, window, (HMENU)IDC_ACTION, instance, NULL);
#if KEEPSCREENON_LITE
        g_status_text = CreateWindowExA(0, "STATIC", "Status: Off", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE,
#else
        g_status_text = CreateWindowExA(0, "STATIC", "Status: Off", WS_CHILD | WS_VISIBLE | SS_LEFT,
#endif
                                        40, 100, 320, 28, window, (HMENU)IDC_STATUS, instance, NULL);
#if KEEPSCREENON_LITE
        g_credit_text = CreateWindowExA(0, "STATIC", "KeepScreenOn by richie-rich90454 written in 2026",
                                        WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, 40, 136, 320, 22,
                                        window, (HMENU)IDC_CREDIT, instance, NULL);
        if (g_action_button == NULL || g_status_text == NULL || g_credit_text == NULL) return -1;
#else
        if (g_action_button == NULL || g_status_text == NULL) return -1;
#endif
#if KEEPSCREENON_FULL
        CreateWindowExA(0, "STATIC", "Mode", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 0, 0, window, (HMENU)20, instance, NULL);
        CreateWindowExA(0, "STATIC", "Duration", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 0, 0, window, (HMENU)21, instance, NULL);
        CreateWindowExA(0, "STATIC", "Process", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 0, 0, window, (HMENU)22, instance, NULL);
        g_process_note = CreateWindowExA(0, "STATIC", "Process names bind current matches; later launches are not added.", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                         0, 0, 0, 0, window, (HMENU)23, instance, NULL);
        CreateFullControls(window, instance);
        if (g_mode_combo == NULL || g_duration_combo == NULL || g_custom_minutes_edit == NULL ||
            g_target_kind_combo == NULL || g_target_value_edit == NULL || g_ac_checkbox == NULL || g_tray_checkbox == NULL || g_process_note == NULL) return -1;
#endif
        break;
    }
    case WM_SIZE:
#if KEEPSCREENON_FULL
        LayoutFullControls(window);
#else
        MoveWindow(g_action_button, 32, 42, (int)LOWORD(l_param) - 64, 42, TRUE);
        MoveWindow(g_status_text, 32, 94, (int)LOWORD(l_param) - 64, 28, TRUE);
        MoveWindow(g_credit_text, 32, 136, (int)LOWORD(l_param) - 64, 22, TRUE);
#endif
        break;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *info = (MINMAXINFO *)l_param;
#if KEEPSCREENON_FULL
        info->ptMinTrackSize.x = 500;
        info->ptMinTrackSize.y = 350;
#else
        info->ptMinTrackSize.x = 380;
        info->ptMinTrackSize.y = 205;
#endif
        break;
    }
    case WM_COMMAND:
        if (LOWORD(w_param) == IDC_ACTION && HIWORD(w_param) == BN_CLICKED) {
            ToggleGuiRequest();
        }
#if KEEPSCREENON_FULL
        else if (LOWORD(w_param) == IDC_TRAY && HIWORD(w_param) == BN_CLICKED) {
            SetTrayVisible(SendMessageA(g_tray_checkbox, BM_GETCHECK, 0, 0) == BST_CHECKED);
        }
#endif
        return 0;
    case WM_KSO_GUI_SYNC:
        if (w_param == GUI_SYNC_QUERY) {
            if (g_gui_request_mutex != NULL) BroadcastGuiStatus(TRUE);
        } else if (g_gui_request_mutex == NULL) {
            g_remote_request_active = w_param == GUI_STATE_ON;
            UpdateGuiStatus();
        }
        return 0;
    case WM_KSO_GUI_TOGGLE:
        if (g_gui_request_mutex != NULL) ToggleGuiRequest();
        return 0;
#if KEEPSCREENON_FULL
    case WM_POWERBROADCAST:
        if (w_param == PBT_APMPOWERSTATUSCHANGE) {
            RefreshRequestForPowerSource();
            return TRUE;
        }
        return TRUE;
    case WM_TRAY_CALLBACK:
        if (l_param == WM_RBUTTONUP || l_param == WM_CONTEXTMENU) ShowTrayMenu();
        else if (l_param == WM_LBUTTONDBLCLK) SendMessageA(window, WM_COMMAND, MAKEWPARAM(IDC_ACTION, BN_CLICKED), 0);
        return 0;
#endif
    case WM_CLOSE:
#if KEEPSCREENON_FULL
        if ((g_request_active || g_legacy_original_saved) && !StopRequest()) return 0;
#else
        if (g_request_active || g_legacy_original_saved) {
            ToggleLiteRequest();
            if (g_request_active || g_legacy_original_saved) return 0;
        }
#endif
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
#if KEEPSCREENON_FULL
        SetTrayVisible(FALSE);
#endif
        if (g_request_active || g_legacy_original_saved) {
#if KEEPSCREENON_FULL
            StopRequest();
#else
            ToggleLiteRequest();
#endif
        }
        g_main_window = NULL;
        PostQuitMessage(0);
        return 0;
    default:
#if KEEPSCREENON_FULL
        if (g_taskbar_created_message != 0 && message == g_taskbar_created_message) {
            g_tray_added = FALSE;
            UpdateTrayIcon();
            return 0;
        }
#endif
        return DefWindowProcA(window, message, w_param, l_param);
    }
    return 0;
}

static BOOL CreateMainWindow(void) {
    WNDCLASSA window_class;
    DWORD style;
    int width;
    int height;
    window_class.style = 0;
    window_class.lpfnWndProc = WindowProcedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = g_instance;
#if KEEPSCREENON_FULL
    window_class.hIcon = LoadIconA(g_instance, MAKEINTRESOURCEA(IDI_KEEP_SCREEN_ON));
#else
    window_class.hIcon = NULL;
#endif
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = WINDOW_CLASS_NAME;
    if (!RegisterClassA(&window_class)) return FALSE;
#if KEEPSCREENON_FULL
    style = WS_OVERLAPPEDWINDOW;
    width = 620;
    height = 365;
#else
    style = WS_OVERLAPPEDWINDOW;
    width = 440;
    height = 205;
#endif
    g_main_window = CreateWindowExA(0, WINDOW_CLASS_NAME,
#if KEEPSCREENON_FULL
                                    "KeepScreenOn Full",
#else
                                    "KeepScreenOn Lite",
#endif
                                    style, CW_USEDEFAULT, CW_USEDEFAULT, width, height,
                                    NULL, NULL, g_instance, NULL);
    if (g_main_window == NULL) return FALSE;
    ShowWindow(g_main_window, SW_SHOWDEFAULT);
    UpdateWindow(g_main_window);
#if KEEPSCREENON_LITE
    InvalidateRect(g_credit_text, NULL, FALSE);
    UpdateWindow(g_credit_text);
#endif
    return TRUE;
}

