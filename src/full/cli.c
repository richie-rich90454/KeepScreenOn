static BOOL ParseNextArgument(const char **cursor, char *output, DWORD capacity) {
    const char *source = *cursor;
    DWORD used = 0;
    BOOL quoted = FALSE;
    while (*source == ' ' || *source == '\t') ++source;
    if (*source == '\0') {
        *cursor = source;
        return FALSE;
    }
    while (*source != '\0') {
        DWORD slashes = 0;
        while (*source == '\\') { ++slashes; ++source; }
        if (*source == '"') {
            DWORD i;
            for (i = 0; i < slashes / 2; ++i) if (used + 1 < capacity) output[used++] = '\\';
            if ((slashes & 1) != 0) {
                if (used + 1 < capacity) output[used++] = '"';
                ++source;
            } else {
                quoted = !quoted;
                ++source;
            }
            continue;
        }
        while (slashes-- != 0) if (used + 1 < capacity) output[used++] = '\\';
        if (*source == '\0') break;
        if (!quoted && (*source == ' ' || *source == '\t')) break;
        if (used + 1 < capacity) output[used++] = *source;
        ++source;
    }
    output[used] = '\0';
    while (*source == ' ' || *source == '\t') ++source;
    *cursor = source;
    return TRUE;
}

static BOOL ParseCLI(CliOptions *options, char *error, DWORD error_capacity) {
    const char *cursor = GetCommandLineA();
    char token[256];
    char value[256];
    ClearBytes(options, sizeof(*options));
    options->mode = MODE_DISPLAY_AND_SYSTEM;
    ParseNextArgument(&cursor, token, sizeof(token));
    while (ParseNextArgument(&cursor, token, sizeof(token))) {
        if (lstrcmpiA(token, "--help") == 0 || lstrcmpiA(token, "-h") == 0) options->action = CLI_HELP;
        else if (lstrcmpiA(token, "--on") == 0) options->action = CLI_ON;
        else if (lstrcmpiA(token, "--off") == 0) options->action = CLI_OFF;
        else if (lstrcmpiA(token, "--status") == 0) options->action = CLI_STATUS;
        else if (lstrcmpiA(token, "--display") == 0) options->mode = MODE_DISPLAY_AND_SYSTEM;
        else if (lstrcmpiA(token, "--system-only") == 0) options->mode = MODE_SYSTEM_ONLY;
        else if (lstrcmpiA(token, "--ac") == 0) options->ac_only = TRUE;
        else if (lstrcmpiA(token, "--minutes") == 0) {
            if (!ParseNextArgument(&cursor, value, sizeof(value)) || !ParseUnsigned(value, &options->minutes, 10080)) {
                CopyText(error, error_capacity, "--minutes requires an integer from 1 to 10080.");
                return FALSE;
            }
            options->has_duration = TRUE;
        } else if (lstrcmpiA(token, "--pid") == 0) {
            if (!ParseNextArgument(&cursor, value, sizeof(value)) || !ParseUnsigned(value, &options->pid, 0xFFFFFFFF)) {
                CopyText(error, error_capacity, "--pid requires a positive process ID.");
                return FALSE;
            }
            options->has_pid = TRUE;
        } else if (lstrcmpiA(token, "--process-name") == 0) {
            if (!ParseNextArgument(&cursor, value, sizeof(value)) || value[0] == '\0') {
                CopyText(error, error_capacity, "--process-name requires an executable name.");
                return FALSE;
            }
            CopyText(options->process_name, sizeof(options->process_name), value);
            options->has_name = TRUE;
#if KEEPSCREENON_TEST_RESTORE_FAILURES
        } else if (lstrcmpiA(token, "--test-restore-failures") == 0) {
            if (!ParseNextArgument(&cursor, value, sizeof(value)) || !ParseUnsigned(value, &options->test_restore_failures, 20)) {
                CopyText(error, error_capacity, "--test-restore-failures requires an integer from 0 to 20.");
                return FALSE;
            }
#endif
        } else {
            CopyText(error, error_capacity, "Unknown option. Run with --help for usage.");
            return FALSE;
        }
    }
    if (options->action == CLI_NONE) {
        CopyText(error, error_capacity, "Choose --on, --off, --status, or --help.");
        return FALSE;
    }
    if ((options->action != CLI_ON) && (options->has_duration || options->has_pid || options->has_name || options->ac_only
#if KEEPSCREENON_TEST_RESTORE_FAILURES
        || options->test_restore_failures != 0
#endif
        )) {
        CopyText(error, error_capacity, "Power options can only be used with --on.");
        return FALSE;
    }
    if (options->has_pid && options->has_name) {
        CopyText(error, error_capacity, "Choose either --pid or --process-name.");
        return FALSE;
    }
    return TRUE;
}

static void WriteCLIText(const char *text) {
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written;
    DWORD length = lstrlenA(text);
    if (output != NULL && output != INVALID_HANDLE_VALUE && WriteFile(output, text, length, &written, NULL)) {
        WriteFile(output, "\r\n", 2, &written, NULL);
    } else {
        MessageBoxA(NULL, text, "KeepScreenOn", MB_OK | MB_ICONINFORMATION);
    }
}

static void PrepareCLIOutput(void) {
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output != NULL && output != INVALID_HANDLE_VALUE) return;
    if (pAttachConsole != NULL) pAttachConsole(0xFFFFFFFF);
    output = GetStdHandle(STD_OUTPUT_HANDLE);
    if ((output == NULL || output == INVALID_HANDLE_VALUE) && pAllocConsole != NULL) {
        pAllocConsole();
    }
}

static int RunCLI(const CliOptions *options) {
    DWORD target_kind = TARGET_NONE;
    DWORD wait_count;
    HANDLE waits[MAX_WAIT_HANDLES];
    DWORD i;
#if KEEPSCREENON_TEST_RESTORE_FAILURES
    g_test_restore_failures = options->test_restore_failures;
#endif
    if (options->action == CLI_HELP) {
        WriteCLIText("KeepScreenOn Full: --on [--display|--system-only] [--minutes N] [--ac] [--pid ID|--process-name EXE]");
        WriteCLIText("KeepScreenOn Full: --off cancels the active CLI request; --status reports that request.");
        WriteCLIText("Process names bind all matches in one startup snapshot; later launches are not added.");
        return 0;
    }
    if (options->action == CLI_STATUS) {
        HANDLE owner = OpenMutexA(SYNCHRONIZE, FALSE, CLI_OWNER_NAME);
        WriteCLIText(owner != NULL ? "A Full CLI request is active." : "No Full CLI request is active.");
        if (owner != NULL) CloseHandle(owner);
        return 0;
    }
    if (options->action == CLI_OFF) {
        HANDLE cancel = OpenEventA(EVENT_MODIFY_STATE, FALSE, CLI_CANCEL_NAME);
        if (cancel == NULL) {
            WriteCLIText("No Full CLI request is active.");
            return 3;
        }
        SetEvent(cancel);
        CloseHandle(cancel);
        WriteCLIText("Cancellation requested. If Windows rejects restoration, the request keeps retrying.");
        return 0;
    }

    if (options->has_pid) target_kind = TARGET_PID;
    else if (options->has_name) target_kind = TARGET_NAME;
    g_cli_owner_mutex = CreateMutexA(NULL, FALSE, CLI_OWNER_NAME);
    if (g_cli_owner_mutex == NULL) {
        WriteCLIText("Could not create the CLI owner lock.");
        return 3;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(g_cli_owner_mutex);
        g_cli_owner_mutex = NULL;
        WriteCLIText("Another Full CLI request is already active.");
        return 4;
    }
    g_cli_cancel_event = CreateEventA(NULL, TRUE, FALSE, CLI_CANCEL_NAME);
    if (g_cli_cancel_event == NULL) {
        WriteCLIText("Could not create the CLI cancellation event.");
        CloseHandle(g_cli_owner_mutex);
        return 3;
    }
    if (!BuildTargetHandles(target_kind, options->pid, options->process_name)) {
        DWORD error = GetLastError();
        WriteCLIText(error == ERROR_TOO_MANY_OPEN_FILES ? "Too many matching processes to monitor." :
                     error == ERROR_ACCESS_DENIED ? "Access denied while opening the target process." :
                     error == ERROR_NOT_FOUND ? "No matching process is running." :
                     error == ERROR_CALL_NOT_IMPLEMENTED ? "Process-name monitoring is unavailable on this system." :
                     error == ERROR_INVALID_DATA ? "A process changed during lookup. Retry the request." :
                     "Could not monitor the requested process. Check the ID, name, and access.");
        CloseHandle(g_cli_cancel_event);
        CloseHandle(g_cli_owner_mutex);
        return 5;
    }
    g_mode = options->mode;
    g_ac_only = options->ac_only;
    g_has_deadline = options->has_duration;
    if (g_has_deadline) g_deadline_tick = GetTickCount() + options->minutes * 60000;
    if (g_ac_only) {
        if (pGetSystemPowerStatus == NULL || pSetThreadExecutionState == NULL) {
            WriteCLIText("AC-aware mode is unavailable or the AC state is unknown.");
            CloseProcessHandles();
            CloseHandle(g_cli_cancel_event);
            CloseHandle(g_cli_owner_mutex);
            return 3;
        }
        if (!CreatePowerHookWindow()) {
            WriteCLIText("Could not monitor power-source changes.");
            CloseProcessHandles();
            CloseHandle(g_cli_cancel_event);
            CloseHandle(g_cli_owner_mutex);
            return 3;
        }
        if (!RefreshACStatus()) {
            WriteCLIText("AC-aware mode is unavailable or the AC state is unknown.");
            DestroyWindow(g_power_hook_window);
            g_power_hook_window = NULL;
            CloseProcessHandles();
            CloseHandle(g_cli_cancel_event);
            CloseHandle(g_cli_owner_mutex);
            return 3;
        }
    }
    if (!ApplyAwakeRequest(TRUE, g_mode, g_ac_only)) {
        WriteCLIText("The requested power mode is not available on this system.");
        if (g_legacy_original_saved && !StopRequest()) {
            RetryRestoreUntilSuccess("Legacy power-setting restoration is still failing; retrying once per second.");
        }
        if (g_power_hook_window != NULL) DestroyWindow(g_power_hook_window);
        CloseProcessHandles();
        CloseHandle(g_cli_cancel_event);
        CloseHandle(g_cli_owner_mutex);
        return 3;
    }
    g_request_active = TRUE;
    WriteCLIText("KeepScreenOn Full request active. Use --off to cancel it.");
    wait_count = g_process_count;
    for (i = 0; i < wait_count; ++i) waits[i] = g_process_handles[i];
    waits[wait_count] = g_cli_cancel_event;
    for (;;) {
        DWORD timeout = g_has_deadline ? RemainingMilliseconds() : INFINITE;
        DWORD count = g_process_count + 1;
        DWORD result;
        for (i = 0; i < g_process_count; ++i) waits[i] = g_process_handles[i];
        waits[g_process_count] = g_cli_cancel_event;
        if (timeout == 0) break;
        result = MsgWaitForMultipleObjects(count, waits, FALSE, timeout, QS_ALLINPUT);
        if (result == WAIT_TIMEOUT) break;
        if (result == WAIT_OBJECT_0 + count) {
            MSG message;
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) {
                    g_request_active = FALSE;
                    break;
                }
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
            if (!g_request_active || g_cli_power_failed) break;
        } else if (result >= WAIT_OBJECT_0 && result < WAIT_OBJECT_0 + g_process_count) {
            RemoveProcessHandle(result - WAIT_OBJECT_0);
            if (g_process_count == 0) break;
        } else if (result == WAIT_OBJECT_0 + g_process_count) {
            break;
        } else {
            WriteCLIText("The CLI wait loop failed.");
            if (!StopRequest()) {
                RetryRestoreUntilSuccess("Power-request restoration is still failing; retrying once per second.");
            }
            if (g_power_hook_window != NULL) DestroyWindow(g_power_hook_window);
            CloseHandle(g_cli_cancel_event);
            CloseHandle(g_cli_owner_mutex);
            return 6;
        }
    }
    if (!StopRequest()) {
        RetryRestoreUntilSuccess("Warning: power-request restoration failed; retrying once per second.");
        if (g_power_hook_window != NULL) DestroyWindow(g_power_hook_window);
        CloseHandle(g_cli_cancel_event);
        CloseHandle(g_cli_owner_mutex);
        return 0;
    }
    if (g_power_hook_window != NULL) DestroyWindow(g_power_hook_window);
    CloseHandle(g_cli_cancel_event);
    CloseHandle(g_cli_owner_mutex);
    WriteCLIText(g_cli_power_failed ?
        "KeepScreenOn Full request ended after a power-source error." :
        "KeepScreenOn Full request ended.");
    return g_cli_power_failed ? 7 : 0;
}

