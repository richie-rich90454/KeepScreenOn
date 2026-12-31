void __stdcall WinMainCRTStartup(void) {
    MSG message;
    int result;
    g_instance = GetModuleHandleA(NULL);
    ResolveOptionalAPIs();
#if KEEPSCREENON_FULL
    {
        CliOptions options;
        char error[160];
        const char *raw = GetCommandLineA();
        char executable[256];
        const char *after_executable = raw;
        ParseNextArgument(&after_executable, executable, sizeof(executable));
        while (*after_executable == ' ' || *after_executable == '\t') ++after_executable;
#if KEEPSCREENON_TEST_TRAY_MENU_STATE
        if (*after_executable != '\0') {
            const char *test_arguments = after_executable;
            char test_case[32];
            char status_label[64];
            const char *expected;
            const char *expected_status;
            BOOL is_tray_test = TRUE;
            ParseNextArgument(&test_arguments, test_case, sizeof(test_case));
            if (lstrcmpiA(test_case, "off") == 0) {
                g_request_active = FALSE;
                g_remote_request_active = FALSE;
                expected = "Turn On";
                expected_status = "Off";
            } else if (lstrcmpiA(test_case, "local") == 0) {
                g_request_active = TRUE;
                g_remote_request_active = FALSE;
                expected = "Turn Off";
                expected_status = "Indefinite active";
            } else if (lstrcmpiA(test_case, "remote") == 0) {
                g_request_active = FALSE;
                g_remote_request_active = TRUE;
                expected = "Turn Off";
                expected_status = "On (another instance)";
            } else {
                is_tray_test = FALSE;
            }
            if (is_tray_test) {
                while (*test_arguments == ' ' || *test_arguments == '\t') ++test_arguments;
                if (*test_arguments != '\0') ExitProcess(2);
                FormatTrayRequestState(status_label, sizeof(status_label));
                if (lstrcmpA(TrayToggleLabel(), expected) != 0 ||
                    lstrcmpA(status_label, expected_status) != 0 ||
                    TrayConfigurationEnabled() != (lstrcmpiA(test_case, "remote") != 0)) {
                    ExitProcess(1);
                }
                ExitProcess(0);
            }
        }
#endif
        if (*after_executable != '\0') {
            PrepareCLIOutput();
            if (!ParseCLI(&options, error, sizeof(error))) {
                WriteCLIText(error);
                ExitProcess(2);
            }
            g_cli_mode = TRUE;
            ExitProcess((UINT)RunCLI(&options));
        }
    }
#endif
#if KEEPSCREENON_FULL
    ResolveTrayAPI();
#endif
    if (!CreateMainWindow()) ExitProcess(1);
    PostGuiMessageToWindows(WM_KSO_GUI_SYNC, GUI_SYNC_QUERY);
#if KEEPSCREENON_LITE && KEEPSCREENON_TRIM_WORKING_SET
    if (pSetProcessWorkingSetSize != NULL) {
        pSetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    }
#endif
    while ((result = GetMessageA(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(result < 0 ? 1 : (UINT)message.wParam);
}
