static void UpdateGuiStatus(void) {
#if KEEPSCREENON_FULL
    UpdateStatusText();
#else
    UpdateLiteStatus();
#endif
}

static void ToggleLocalGuiRequest(void) {
#if KEEPSCREENON_FULL
    ToggleRequest();
#else
    ToggleLiteRequest();
#endif
}

static void ToggleGuiRequest(void) {
    if (g_gui_request_mutex != NULL) {
        ToggleLocalGuiRequest();
        return;
    }
    if (TryAcquireGuiRequest()) {
        g_remote_request_active = FALSE;
        ToggleLocalGuiRequest();
        if (g_gui_request_mutex != NULL) {
            if (g_legacy_original_saved) {
                UpdateGuiStatus();
                BroadcastGuiStatus(TRUE);
            }
            else if (!g_request_active) ReleaseGuiRequest();
        }
        return;
    }
    PostGuiMessageToWindows(WM_KSO_GUI_TOGGLE, 0);
    g_remote_request_active = TRUE;
    UpdateGuiStatus();
}
