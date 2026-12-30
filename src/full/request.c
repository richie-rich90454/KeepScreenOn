static BOOL RefreshACStatus(void) {
    SYSTEM_POWER_STATUS power;
    if (pGetSystemPowerStatus == NULL || !pGetSystemPowerStatus(&power)) {
        g_ac_status_known = FALSE;
        g_on_ac_power = FALSE;
        return FALSE;
    }
    g_ac_status_known = power.ACLineStatus != 255;
    g_on_ac_power = power.ACLineStatus == 1;
    return g_ac_status_known;
}

static DWORD RemainingMilliseconds(void) {
    DWORD now;
    DWORD remaining;
    if (!g_has_deadline) return INFINITE;
    now = GetTickCount();
    remaining = g_deadline_tick - now;
    if ((LONG)remaining <= 0) return 0;
    return remaining;
}

static void UpdateStatusText(void) {
    char text[160];
    DWORD remaining;
    if (!g_request_active) {
        if (g_remote_request_active) {
            SetStatus("Status: On (another instance)");
            if (g_action_button != NULL) SetWindowTextA(g_action_button, "Turn Off");
            EnableConfigurationControls(FALSE);
        } else if (g_legacy_original_saved && g_gui_request_mutex != NULL) {
            SetStatus("Status: Restore pending; select Turn Off to retry");
            if (g_action_button != NULL) SetWindowTextA(g_action_button, "Turn Off");
            EnableConfigurationControls(FALSE);
        } else {
            SetStatus("Status: Off");
            if (g_action_button != NULL) SetWindowTextA(g_action_button, "Turn On");
            EnableConfigurationControls(TRUE);
        }
        UpdateTrayIcon();
        return;
    }
    text[0] = '\0';
    if (g_ac_only && (!g_ac_status_known || !g_on_ac_power)) {
        CopyText(text, sizeof(text), g_ac_status_known ? "Status: Paused; on AC power" : "Status: Paused; AC state unknown");
    } else if (pSetThreadExecutionState == NULL) {
        CopyText(text, sizeof(text), "Status: Saver off only");
    } else if (g_mode == MODE_SYSTEM_ONLY) {
        CopyText(text, sizeof(text), "Status: System awake; display may sleep");
    } else {
        CopyText(text, sizeof(text), "Status: Display and system awake");
    }
    if (g_has_deadline) {
        remaining = RemainingMilliseconds();
        AppendText(text, sizeof(text), " | ");
        AppendNumber(text, sizeof(text), (remaining + 59999) / 60000);
        AppendText(text, sizeof(text), " min left");
    }
    if (g_action_button != NULL) SetWindowTextA(g_action_button, "Turn Off");
    SetStatus(text);
    EnableConfigurationControls(FALSE);
    UpdateTrayIcon();
}

static void CloseProcessHandles(void) {
    DWORD i;
    for (i = 0; i < g_process_count; ++i) {
        if (g_process_handles[i] != NULL) CloseHandle(g_process_handles[i]);
        g_process_handles[i] = NULL;
    }
    g_process_count = 0;
}

static void RemoveProcessHandle(DWORD index) {
    DWORD i;
    if (index >= g_process_count) return;
    CloseHandle(g_process_handles[index]);
    for (i = index + 1; i < g_process_count; ++i) g_process_handles[i - 1] = g_process_handles[i];
    --g_process_count;
    g_process_handles[g_process_count] = NULL;
}

static BOOL ProcessHandleMatchesName(HANDLE process, const char *expected_name) {
    char image[MAX_PATH];
    DWORD length;
    char *name;
    char *slash;
    if (pQueryFullProcessImageNameA != NULL) {
        length = sizeof(image);
        if (!pQueryFullProcessImageNameA(process, 0, image, &length)) return FALSE;
        if (length >= sizeof(image)) length = sizeof(image) - 1;
        image[length] = '\0';
        name = image;
        for (slash = image; *slash != '\0'; ++slash) {
            if (*slash == '\\' || *slash == '/') name = slash + 1;
        }
    } else if (pGetModuleBaseNameA != NULL) {
        length = pGetModuleBaseNameA(process, NULL, image, sizeof(image));
        if (length == 0) return FALSE;
        if (length >= sizeof(image)) length = sizeof(image) - 1;
        image[length] = '\0';
        name = image;
    } else {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }
    if (lstrcmpiA(name, expected_name) != 0) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    return TRUE;
}

static BOOL AddProcessHandle(DWORD process_id, BOOL ignore_vanished, const char *expected_name) {
    HANDLE process;
    DWORD error;
    DWORD limit = g_cli_mode ? MAX_WAIT_HANDLES - 1 : MAX_TARGET_PROCESSES;
    DWORD access = SYNCHRONIZE;
    if (expected_name != NULL) {
        if (pQueryFullProcessImageNameA != NULL) access |= 0x1000;
        else if (pGetModuleBaseNameA != NULL) access |= PROCESS_QUERY_INFORMATION | PROCESS_VM_READ;
        else {
            SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
            return FALSE;
        }
    }
    if (g_process_count >= limit) {
        SetLastError(ERROR_TOO_MANY_OPEN_FILES);
        return FALSE;
    }
    process = OpenProcess(access, FALSE, process_id);
    if (process == NULL) {
        error = GetLastError();
        if (ignore_vanished && error == ERROR_INVALID_PARAMETER) return TRUE;
        SetLastError(error);
        return FALSE;
    }
    if (expected_name != NULL && !ProcessHandleMatchesName(process, expected_name)) {
        error = GetLastError();
        if (ignore_vanished && WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
            CloseHandle(process);
            return TRUE;
        }
        CloseHandle(process);
        SetLastError(error);
        return FALSE;
    }
    g_process_handles[g_process_count++] = process;
    return TRUE;
}

static BOOL FindProcessesByName(const char *name) {
    HANDLE snapshot;
    KSO_PROCESSENTRY32A entry;
    BOOL found = FALSE;
    BOOL matched = FALSE;
    DWORD error = ERROR_SUCCESS;
    if (pCreateToolhelp32Snapshot == NULL || pProcess32FirstA == NULL || pProcess32NextA == NULL) {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }
    snapshot = pCreateToolhelp32Snapshot(KSO_TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return FALSE;
    entry.dwSize = sizeof(entry);
    SetLastError(ERROR_SUCCESS);
    if (pProcess32FirstA(snapshot, &entry)) {
        for (;;) {
            if (lstrcmpiA(entry.szExeFile, name) == 0) {
                DWORD previous_count = g_process_count;
                matched = TRUE;
                if (!AddProcessHandle(entry.th32ProcessID, TRUE, name)) {
                    error = GetLastError();
                    break;
                }
                if (g_process_count > previous_count) found = TRUE;
            }
            entry.dwSize = sizeof(entry);
            SetLastError(ERROR_SUCCESS);
            if (!pProcess32NextA(snapshot, &entry)) {
                error = GetLastError();
                if (error == ERROR_NO_MORE_FILES || error == ERROR_SUCCESS) error = ERROR_SUCCESS;
                break;
            }
        }
    } else {
        error = GetLastError();
    }
    CloseHandle(snapshot);
    if (error != ERROR_SUCCESS) {
        CloseProcessHandles();
        SetLastError(error);
        return FALSE;
    }
    if (!matched || !found) {
        CloseProcessHandles();
        SetLastError(ERROR_NOT_FOUND);
        return FALSE;
    }
    return TRUE;
}

static BOOL BuildTargetHandles(DWORD target_kind, DWORD pid, const char *name) {
    CloseProcessHandles();
    if (target_kind == TARGET_NONE) return TRUE;
    if (target_kind == TARGET_PID) return AddProcessHandle(pid, FALSE, NULL);
    if (target_kind == TARGET_NAME) return FindProcessesByName(name);
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

static void EnableConfigurationControls(BOOL enable) {
    if (g_mode_combo != NULL) EnableWindow(g_mode_combo, enable);
    if (g_duration_combo != NULL) EnableWindow(g_duration_combo, enable);
    if (g_custom_minutes_edit != NULL) EnableWindow(g_custom_minutes_edit, enable);
    if (g_target_kind_combo != NULL) EnableWindow(g_target_kind_combo, enable);
    if (g_target_value_edit != NULL) EnableWindow(g_target_value_edit, enable);
    if (g_ac_checkbox != NULL) EnableWindow(g_ac_checkbox, enable);
}

static BOOL ParseUnsigned(const char *text, DWORD *value, DWORD maximum) {
    DWORD result = 0;
    DWORD i = 0;
    if (text[0] == '\0') return FALSE;
    while (text[i] != '\0') {
        DWORD digit;
        if (text[i] < '0' || text[i] > '9') return FALSE;
        digit = (DWORD)(text[i] - '0');
        if (result > (maximum - digit) / 10) return FALSE;
        result = result * 10 + digit;
        ++i;
    }
    if (result == 0 || result > maximum) return FALSE;
    *value = result;
    return TRUE;
}

static BOOL ReadGuiOptions(DWORD *mode, DWORD *minutes, BOOL *has_duration,
                           BOOL *ac_only, DWORD *target_kind, DWORD *pid,
                           char *process_name, DWORD process_name_capacity) {
    int selection;
    char value[MAX_PATH];
    *mode = (DWORD)SendMessageA(g_mode_combo, CB_GETCURSEL, 0, 0);
    if (*mode < MODE_DISPLAY_AND_SYSTEM || *mode > MODE_SYSTEM_ONLY) *mode = MODE_DISPLAY_AND_SYSTEM;
    selection = (int)SendMessageA(g_duration_combo, CB_GETCURSEL, 0, 0);
    *has_duration = FALSE;
    *minutes = 0;
    if (selection >= 1 && selection <= 6) {
        *minutes = FULL_DURATION_MINUTES[selection - 1];
        *has_duration = TRUE;
    } else if (selection == 7) {
        GetWindowTextA(g_custom_minutes_edit, value, sizeof(value));
        if (!ParseUnsigned(value, minutes, 10080)) {
            SetStatus("Enter custom minutes from 1 to 10080.");
            return FALSE;
        }
        *has_duration = TRUE;
    }
    *target_kind = (DWORD)SendMessageA(g_target_kind_combo, CB_GETCURSEL, 0, 0);
    *pid = 0;
    process_name[0] = '\0';
    if (*target_kind == TARGET_PID) {
        GetWindowTextA(g_target_value_edit, value, sizeof(value));
        if (!ParseUnsigned(value, pid, 0xFFFFFFFF)) {
            SetStatus("Enter a valid process ID.");
            return FALSE;
        }
    } else if (*target_kind == TARGET_NAME) {
        GetWindowTextA(g_target_value_edit, value, sizeof(value));
        if (value[0] == '\0') {
            SetStatus("Enter a process executable name.");
            return FALSE;
        }
        CopyText(process_name, process_name_capacity, value);
    } else {
        *target_kind = TARGET_NONE;
    }
    *ac_only = SendMessageA(g_ac_checkbox, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return TRUE;
}

static void RefreshRequestForPowerSource(void) {
    if (!g_request_active || !g_ac_only) return;
    RefreshACStatus();
    if (!ApplyAwakeRequest(TRUE, g_mode, TRUE)) {
        if (g_cli_mode) {
            g_cli_power_failed = TRUE;
            WriteCLIText("AC-aware power request failed after a power-source change.");
        } else {
            SetStatus("Status: Power request failed after source change; canceling request.");
            StopRequest();
        }
        return;
    }
    UpdateStatusText();
}

static BOOL StartRequest(DWORD mode, BOOL has_duration, DWORD minutes,
                         BOOL ac_only, DWORD target_kind, DWORD pid,
                         const char *process_name) {
    if (g_request_active) return TRUE;
    if (g_legacy_original_saved && !ApplyAwakeRequest(FALSE, g_mode, g_ac_only)) {
        SetStatus("Status: Restore failed; retry before starting another request.");
        return FALSE;
    }
    g_mode = mode;
    g_ac_only = ac_only;
    g_has_deadline = has_duration;
    if (has_duration) g_deadline_tick = GetTickCount() + minutes * 60000;
    if (ac_only) {
        if (pGetSystemPowerStatus == NULL || pSetThreadExecutionState == NULL) {
            SetLastError(ERROR_NOT_SUPPORTED);
            SetStatus("AC-aware mode is unavailable on this system.");
            return FALSE;
        }
        RefreshACStatus();
    }
    if (!BuildTargetHandles(target_kind, pid, process_name)) {
        DWORD error = GetLastError();
        SetStatus(error == ERROR_TOO_MANY_OPEN_FILES ? "Too many matching processes to monitor." :
                  error == ERROR_ACCESS_DENIED ? "Access denied while opening the target process." :
                  error == ERROR_NOT_FOUND ? "No matching process is running." :
                  error == ERROR_CALL_NOT_IMPLEMENTED ? "Process-name monitoring is unavailable on this system." :
                  error == ERROR_INVALID_DATA ? "A process changed during lookup. Try again." :
                  "Could not monitor that process. Check the ID, name, and access.");
        return FALSE;
    }
    if (!ApplyAwakeRequest(TRUE, g_mode, g_ac_only)) {
        if (g_legacy_original_saved) ApplyAwakeRequest(FALSE, g_mode, g_ac_only);
        CloseProcessHandles();
        SetStatus(pSetThreadExecutionState == NULL ?
            "This power mode is unavailable on this system." : "Power request failed.");
        return FALSE;
    }
    g_request_active = TRUE;
    UpdateStatusText();
    BroadcastGuiStatus(TRUE);
    return TRUE;
}

static BOOL StopRequest(void) {
    BOOL restored = ApplyAwakeRequest(FALSE, g_mode, g_ac_only);
    if (!restored) {
        g_has_deadline = FALSE;
        CloseProcessHandles();
        if (g_gui_request_mutex != NULL && g_action_button != NULL) {
            SetWindowTextA(g_action_button, "Turn Off");
        }
        if (g_request_active) {
            EnableConfigurationControls(FALSE);
            if (g_action_button != NULL) SetWindowTextA(g_action_button, "Turn Off");
            SetStatus("Status: Restore failed; request remains active. Turn Off or close to retry.");
        } else {
            SetStatus("Status: Restore failed; retry before closing.");
        }
        UpdateTrayIcon();
        return FALSE;
    }
    g_request_active = FALSE;
    g_has_deadline = FALSE;
    CloseProcessHandles();
    BroadcastGuiStatus(FALSE);
    ReleaseGuiRequest();
    UpdateStatusText();
    return TRUE;
}

static void RetryRestoreUntilSuccess(const char *message) {
    BOOL reported = FALSE;
    for (;;) {
        if (StopRequest()) return;
        if (!reported) {
            WriteCLIText(message);
            reported = TRUE;
        }
        if (g_cli_cancel_event != NULL) {
            if (WaitForSingleObject(g_cli_cancel_event, 1000) != WAIT_TIMEOUT) Sleep(1000);
        } else {
            Sleep(1000);
        }
    }
}

static void FormatRemaining(char *buffer, DWORD capacity) {
    DWORD remaining = RemainingMilliseconds();
    DWORD minutes = (remaining + 59999) / 60000;
    buffer[0] = '\0';
    if (remaining == INFINITE) {
        CopyText(buffer, capacity, "Indefinite");
    } else {
        AppendNumber(buffer, capacity, minutes);
        AppendText(buffer, capacity, minutes == 1 ? " minute remaining" : " minutes remaining");
    }
}

