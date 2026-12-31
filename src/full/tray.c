static void UpdateTrayIcon(void) {
    NOTIFYICONDATAA data;
    if (!g_tray_visible || pShellNotifyIconA == NULL || g_main_window == NULL) return;
    ClearBytes(&data, sizeof(data));
    data.cbSize = NOTIFYICONDATAA_V1_SIZE;
    data.hWnd = g_main_window;
    data.uID = 1;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_TRAY_CALLBACK;
    data.hIcon = LoadIconA(g_instance, MAKEINTRESOURCEA(IDI_KEEP_SCREEN_ON));
    CopyText(data.szTip, sizeof(data.szTip), (g_request_active || g_remote_request_active) ? "KeepScreenOn: active" : "KeepScreenOn: off");
    if (g_tray_added) pShellNotifyIconA(NIM_MODIFY, &data);
    else if (pShellNotifyIconA(NIM_ADD, &data)) g_tray_added = TRUE;
}

static BOOL TrayRequestActive(void) {
    return g_request_active || g_remote_request_active;
}

static BOOL TrayConfigurationEnabled(void) {
    return g_request_active || !g_remote_request_active;
}

static const char *TrayToggleLabel(void) {
    return TrayRequestActive() ? "Turn Off" : "Turn On";
}

static void FormatTrayRequestState(char *buffer, DWORD capacity) {
    if (g_request_active) {
        FormatRemaining(buffer, capacity);
        AppendText(buffer, capacity, " active");
    } else {
        CopyText(buffer, capacity, g_remote_request_active ? "On (another instance)" : "Off");
    }
}

static void SetTrayVisible(BOOL visible) {
    NOTIFYICONDATAA data;
    if (pShellNotifyIconA == NULL || g_main_window == NULL) {
        if (visible) {
            if (g_tray_checkbox != NULL) SendMessageA(g_tray_checkbox, BM_SETCHECK, BST_UNCHECKED, 0);
            SetStatus("The system tray is unavailable.");
        }
        return;
    }
    g_tray_visible = visible;
    if (visible) {
        UpdateTrayIcon();
        if (!g_tray_added) {
            g_tray_visible = FALSE;
            SendMessageA(g_tray_checkbox, BM_SETCHECK, BST_UNCHECKED, 0);
            SetStatus("The system tray rejected the icon.");
        }
    } else if (g_tray_added) {
        ClearBytes(&data, sizeof(data));
        data.cbSize = NOTIFYICONDATAA_V1_SIZE;
        data.hWnd = g_main_window;
        data.uID = 1;
        pShellNotifyIconA(NIM_DELETE, &data);
        g_tray_added = FALSE;
    }
}

static void SetModeFromTray(DWORD mode) {
    DWORD previous = g_mode;
    g_mode = mode;
    if (g_request_active && !ApplyAwakeRequest(TRUE, g_mode, g_ac_only)) {
        g_mode = previous;
        SetStatus("Power mode change failed.");
        SendMessageA(g_mode_combo, CB_SETCURSEL, previous, 0);
    } else {
        UpdateStatusText();
        SendMessageA(g_mode_combo, CB_SETCURSEL, mode, 0);
    }
    UpdateTrayIcon();
}

static void SetDurationFromTray(DWORD minutes, BOOL has_duration) {
    DWORD selection = 0;
    DWORD i;
    g_has_deadline = has_duration;
    if (has_duration) g_deadline_tick = GetTickCount() + minutes * 60000;
    if (has_duration) {
        for (i = 0; i < 6; ++i) {
            if (FULL_DURATION_MINUTES[i] == minutes) selection = i + 1;
        }
    }
    SendMessageA(g_duration_combo, CB_SETCURSEL, selection, 0);
    UpdateStatusText();
    UpdateTrayIcon();
}

static void ShowTrayMenu(void) {
    HMENU menu = CreatePopupMenu();
    HMENU mode_menu = CreatePopupMenu();
    HMENU duration_menu = CreatePopupMenu();
    POINT point;
    char remaining[64];
    char duration_item[96];
    UINT command;
    DWORD i;
    if (menu == NULL || mode_menu == NULL || duration_menu == NULL) {
        if (menu != NULL) DestroyMenu(menu);
        if (mode_menu != NULL) DestroyMenu(mode_menu);
        if (duration_menu != NULL) DestroyMenu(duration_menu);
        return;
    }
    FormatTrayRequestState(remaining, sizeof(remaining));
    AppendMenuA(menu, MF_STRING | MF_GRAYED, 0, remaining);
    AppendMenuA(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuA(menu, MF_STRING, IDM_TOGGLE, TrayToggleLabel());
    AppendMenuA(mode_menu, MF_STRING | (g_mode == MODE_DISPLAY_AND_SYSTEM ? MF_CHECKED : 0), IDM_MODE_DISPLAY, "Display and system");
    AppendMenuA(mode_menu, MF_STRING | (g_mode == MODE_SYSTEM_ONLY ? MF_CHECKED : 0), IDM_MODE_SYSTEM, "System only");
    AppendMenuA(menu, MF_POPUP | (TrayConfigurationEnabled() ? 0 : MF_GRAYED), (UINT_PTR)mode_menu, "Mode");
    AppendMenuA(duration_menu, MF_STRING | (!g_has_deadline ? MF_CHECKED : 0), IDM_DURATION_INDEFINITE, "Indefinite");
    for (i = 0; i < 6; ++i) AppendMenuA(duration_menu, MF_STRING, IDM_DURATION_FIRST + i, FULL_DURATION_LABELS[i]);
    if (g_has_deadline) {
        FormatRemaining(remaining, sizeof(remaining));
        CopyText(duration_item, sizeof(duration_item), "Current: ");
        AppendText(duration_item, sizeof(duration_item), remaining);
        AppendMenuA(duration_menu, MF_STRING | MF_GRAYED, 0, duration_item);
    }
    AppendMenuA(menu, MF_POPUP | (TrayConfigurationEnabled() ? 0 : MF_GRAYED), (UINT_PTR)duration_menu, "Duration");
    AppendMenuA(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuA(menu, MF_STRING, IDM_EXIT, "Exit");
    GetCursorPos(&point);
    SetForegroundWindow(g_main_window);
    command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, g_main_window, NULL);
    DestroyMenu(menu);
    if (command == IDM_TOGGLE) {
        SendMessageA(g_main_window, WM_COMMAND, MAKEWPARAM(IDC_ACTION, BN_CLICKED), 0);
    } else if (command == IDM_MODE_DISPLAY) {
        SetModeFromTray(MODE_DISPLAY_AND_SYSTEM);
    } else if (command == IDM_MODE_SYSTEM) {
        SetModeFromTray(MODE_SYSTEM_ONLY);
    } else if (command == IDM_DURATION_INDEFINITE) {
        SetDurationFromTray(0, FALSE);
    } else if (command >= IDM_DURATION_FIRST && command <= IDM_DURATION_FIRST + 5) {
        SetDurationFromTray(FULL_DURATION_MINUTES[command - IDM_DURATION_FIRST], TRUE);
    } else if (command == IDM_EXIT) {
        SendMessageA(g_main_window, WM_CLOSE, 0, 0);
    }
}

static BOOL CreatePowerHookWindow(void);
