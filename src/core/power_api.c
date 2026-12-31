static BOOL ResolveFunction(HMODULE module, const char *name, FARPROC *result) {
    if (module == NULL) return FALSE;
    *result = GetProcAddress(module, name);
    return *result != NULL;
}

static void ResolveOptionalAPIs(void) {
    HMODULE kernel32 = GetModuleHandleA("kernel32.dll");
    FARPROC address = NULL;
    if (ResolveFunction(kernel32, "SetThreadExecutionState", &address)) {
        union { FARPROC generic; PSetThreadExecutionState typed; } convert;
        convert.generic = address;
        pSetThreadExecutionState = convert.typed;
    }
#if KEEPSCREENON_LITE && KEEPSCREENON_TRIM_WORKING_SET
    address = NULL;
    if (ResolveFunction(kernel32, "SetProcessWorkingSetSize", &address)) {
        union { FARPROC generic; PSetProcessWorkingSetSize typed; } convert;
        convert.generic = address;
        pSetProcessWorkingSetSize = convert.typed;
    }
#elif KEEPSCREENON_FULL
    address = NULL;
    if (ResolveFunction(kernel32, "GetSystemPowerStatus", &address)) {
        union { FARPROC generic; PGetSystemPowerStatus typed; } convert;
        convert.generic = address;
        pGetSystemPowerStatus = convert.typed;
    }
    address = NULL;
    if (ResolveFunction(kernel32, "CreateToolhelp32Snapshot", &address)) {
        union { FARPROC generic; PCreateToolhelp32Snapshot typed; } convert;
        convert.generic = address;
        pCreateToolhelp32Snapshot = convert.typed;
    }
    address = NULL;
    if (ResolveFunction(kernel32, "Process32First", &address)) {
        union { FARPROC generic; PProcess32FirstA typed; } convert;
        convert.generic = address;
        pProcess32FirstA = convert.typed;
    }
    address = NULL;
    if (ResolveFunction(kernel32, "Process32Next", &address)) {
        union { FARPROC generic; PProcess32NextA typed; } convert;
        convert.generic = address;
        pProcess32NextA = convert.typed;
    }
    address = NULL;
    if (ResolveFunction(kernel32, "AttachConsole", &address)) {
        union { FARPROC generic; PAttachConsole typed; } convert;
        convert.generic = address;
        pAttachConsole = convert.typed;
    }
    address = NULL;
    if (ResolveFunction(kernel32, "AllocConsole", &address)) {
        union { FARPROC generic; PAllocConsole typed; } convert;
        convert.generic = address;
        pAllocConsole = convert.typed;
    }
    address = NULL;
    if (ResolveFunction(kernel32, "QueryFullProcessImageNameA", &address)) {
        union { FARPROC generic; PQueryFullProcessImageNameA typed; } convert;
        convert.generic = address;
        pQueryFullProcessImageNameA = convert.typed;
    }
    if (pQueryFullProcessImageNameA == NULL) {
        HMODULE psapi = LoadLibraryA("psapi.dll");
        address = NULL;
        if (ResolveFunction(psapi, "GetModuleBaseNameA", &address)) {
            union { FARPROC generic; PGetModuleBaseNameA typed; } convert;
            convert.generic = address;
            pGetModuleBaseNameA = convert.typed;
        }
    }
#endif
}

#if KEEPSCREENON_FULL
static void ResolveTrayAPI(void) {
#if !KEEPSCREENON_TEST_NO_TRAY
    HMODULE shell32 = LoadLibraryA("shell32.dll");
    FARPROC address = NULL;
    if (ResolveFunction(shell32, "Shell_NotifyIconA", &address)) {
        union { FARPROC generic; PShellNotifyIconA typed; } convert;
        convert.generic = address;
        pShellNotifyIconA = convert.typed;
    }
    g_taskbar_created_message = RegisterWindowMessageA("TaskbarCreated");
#endif
}
#endif

static BOOL ApplyAwakeRequest(BOOL enable, DWORD mode, BOOL ac_only) {
    if (pSetThreadExecutionState != NULL) {
        DWORD flags = ES_CONTINUOUS;
        BOOL should_hold = enable;
        BOOL state_set;
#if KEEPSCREENON_FULL
        if (ac_only && (!g_ac_status_known || !g_on_ac_power)) should_hold = FALSE;
#else
        if (ac_only) should_hold = FALSE;
#endif
        if (should_hold) {
            flags |= ES_SYSTEM_REQUIRED;
            if (mode == MODE_DISPLAY_AND_SYSTEM) flags |= ES_DISPLAY_REQUIRED;
        }
#if KEEPSCREENON_FULL && KEEPSCREENON_TEST_RESTORE_FAILURES
        if (flags == ES_CONTINUOUS && g_test_restore_failures != 0) {
            --g_test_restore_failures;
            SetLastError(ERROR_GEN_FAILURE);
            state_set = FALSE;
        } else
#endif
        {
            state_set = pSetThreadExecutionState(flags) != 0;
        }
        if (!state_set) {
            DWORD error = GetLastError();
            SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
            return FALSE;
        }
        return TRUE;
    }

    if (mode != MODE_DISPLAY_AND_SYSTEM || ac_only) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
    if (enable) {
        BOOL old_state = TRUE;
        if (!g_legacy_original_saved) {
            if (!SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &old_state, 0)) return FALSE;
            g_legacy_original_screensaver_active = old_state;
            g_legacy_original_saved = TRUE;
        }
        if (!SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, NULL, 0)) {
            if (SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, g_legacy_original_screensaver_active, NULL, 0)) {
                g_legacy_original_saved = FALSE;
            }
            return FALSE;
        }
        return TRUE;
    }
    if (!g_legacy_original_saved) return TRUE;
    if (!SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, g_legacy_original_screensaver_active, NULL, 0)) return FALSE;
    g_legacy_original_saved = FALSE;
    return TRUE;
}

