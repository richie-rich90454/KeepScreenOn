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
