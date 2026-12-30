static void CreateFullControls(HWND window, HINSTANCE instance) {
    g_mode_combo = CreateWindowExA(WS_EX_CLIENTEDGE, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                    160, 54, 330, 160, window, (HMENU)IDC_MODE, instance, NULL);
    g_duration_combo = CreateWindowExA(WS_EX_CLIENTEDGE, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                        160, 96, 220, 180, window, (HMENU)IDC_DURATION, instance, NULL);
    g_custom_minutes_edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "60", WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_AUTOHSCROLL,
                                             400, 96, 90, 24, window, (HMENU)IDC_CUSTOM_MINUTES, instance, NULL);
    g_target_kind_combo = CreateWindowExA(WS_EX_CLIENTEDGE, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                           160, 138, 180, 140, window, (HMENU)IDC_TARGET_KIND, instance, NULL);
    g_target_value_edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                           360, 138, 210, 24, window, (HMENU)IDC_TARGET_VALUE, instance, NULL);
    g_ac_checkbox = CreateWindowExA(0, "BUTTON", "Only while on AC power", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                    160, 178, 250, 24, window, (HMENU)IDC_AC_ONLY, instance, NULL);
    g_tray_checkbox = CreateWindowExA(0, "BUTTON", "Show in notification area", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                      160, 206, 250, 24, window, (HMENU)IDC_TRAY, instance, NULL);
    SendMessageA(g_mode_combo, CB_ADDSTRING, 0, (LPARAM)FULL_MODE_LABELS[0]);
    SendMessageA(g_mode_combo, CB_ADDSTRING, 0, (LPARAM)FULL_MODE_LABELS[1]);
    SendMessageA(g_mode_combo, CB_SETCURSEL, 0, 0);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)"Indefinite");
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)FULL_DURATION_LABELS[0]);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)FULL_DURATION_LABELS[1]);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)FULL_DURATION_LABELS[2]);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)FULL_DURATION_LABELS[3]);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)FULL_DURATION_LABELS[4]);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)FULL_DURATION_LABELS[5]);
    SendMessageA(g_duration_combo, CB_ADDSTRING, 0, (LPARAM)"Custom minutes");
    SendMessageA(g_duration_combo, CB_SETCURSEL, 0, 0);
    SendMessageA(g_target_kind_combo, CB_ADDSTRING, 0, (LPARAM)"No process");
    SendMessageA(g_target_kind_combo, CB_ADDSTRING, 0, (LPARAM)"Process ID");
    SendMessageA(g_target_kind_combo, CB_ADDSTRING, 0, (LPARAM)"Process name");
    SendMessageA(g_target_kind_combo, CB_SETCURSEL, 0, 0);
}

static void LayoutFullControls(HWND window) {
    RECT client;
    int width;
    int pad = 28;
    int label_width = 118;
    int available;
    GetClientRect(window, &client);
    width = client.right - client.left;
    available = width - pad * 2 - label_width;
    if (available < 240) available = 240;
    MoveWindow(g_action_button, pad, 18, width - 2 * pad, 34, TRUE);
    MoveWindow(g_status_text, pad, 60, width - 2 * pad, 26, TRUE);
    MoveWindow(GetDlgItem(window, 20), pad, 102, label_width, 22, TRUE);
    MoveWindow(g_mode_combo, pad + label_width, 98, available, 180, TRUE);
    MoveWindow(GetDlgItem(window, 21), pad, 142, label_width, 22, TRUE);
    MoveWindow(g_duration_combo, pad + label_width, 138, available - 115, 180, TRUE);
    MoveWindow(g_custom_minutes_edit, pad + label_width + available - 105, 138, 105, 24, TRUE);
    MoveWindow(GetDlgItem(window, 22), pad, 182, label_width, 22, TRUE);
    MoveWindow(g_target_kind_combo, pad + label_width, 178, (available - 10) / 2, 150, TRUE);
    MoveWindow(g_target_value_edit, pad + label_width + (available + 10) / 2, 178, (available - 10) / 2, 24, TRUE);
    MoveWindow(g_ac_checkbox, pad + label_width, 220, available, 24, TRUE);
    MoveWindow(g_tray_checkbox, pad + label_width, 250, available, 24, TRUE);
    MoveWindow(g_process_note, pad, 282, width - 2 * pad, 22, TRUE);
}
