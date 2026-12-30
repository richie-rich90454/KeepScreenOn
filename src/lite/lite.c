#if KEEPSCREENON_LITE
static void UpdateLiteStatus(void) {
    if (g_request_active) {
        SetWindowTextA(g_action_button, "Turn Off");
        SetStatus(pSetThreadExecutionState != NULL ? "Status: On" : "Status: Saver off only");
    } else if (g_remote_request_active) {
        SetWindowTextA(g_action_button, "Turn Off");
        SetStatus("Status: On (another instance)");
    } else if (g_legacy_original_saved && g_gui_request_mutex != NULL) {
        SetWindowTextA(g_action_button, "Turn Off");
        SetStatus("Status: Restore pending; select Turn Off to retry");
    } else {
        SetWindowTextA(g_action_button, "Turn On");
        SetStatus("Status: Off");
    }
}

static void ToggleLiteRequest(void) {
    if (g_request_active || g_legacy_original_saved) {
        if (!ApplyAwakeRequest(FALSE, MODE_DISPLAY_AND_SYSTEM, FALSE)) {
            SetWindowTextA(g_action_button, "Turn Off");
            SetStatus("Status: Restore failed; select Turn Off to retry");
            BroadcastGuiStatus(TRUE);
            return;
        }
        g_request_active = FALSE;
        BroadcastGuiStatus(FALSE);
        ReleaseGuiRequest();
    } else {
        if (!ApplyAwakeRequest(TRUE, MODE_DISPLAY_AND_SYSTEM, FALSE)) {
            if (g_legacy_original_saved && !ApplyAwakeRequest(FALSE, MODE_DISPLAY_AND_SYSTEM, FALSE)) {
                SetWindowTextA(g_action_button, "Turn Off");
                SetStatus("Status: Restore failed; select Turn Off to retry");
                BroadcastGuiStatus(TRUE);
            } else {
                SetStatus("Status: Request failed");
            }
            return;
        }
        g_request_active = TRUE;
        BroadcastGuiStatus(TRUE);
    }
    UpdateLiteStatus();
}
#endif
