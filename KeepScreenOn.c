/*
    KeepScreenOn - one native Win32 application with compile-time editions.

    The x86 target is built for PE subsystem 4.0 and i386 instructions. Those
    image settings do not establish Windows 95 runtime compatibility.
*/

#include <windows.h>

#ifndef KEEPSCREENON_LITE
#define KEEPSCREENON_LITE 0
#endif
#ifndef KEEPSCREENON_FULL
#define KEEPSCREENON_FULL 0
#endif
#if (KEEPSCREENON_LITE + KEEPSCREENON_FULL) != 1
#error Define exactly one of KEEPSCREENON_LITE=1 or KEEPSCREENON_FULL=1.
#endif
#ifndef KEEPSCREENON_TRIM_WORKING_SET
#define KEEPSCREENON_TRIM_WORKING_SET 1
#endif
#ifndef KEEPSCREENON_TEST_RESTORE_FAILURES
#define KEEPSCREENON_TEST_RESTORE_FAILURES 0
#endif

#if KEEPSCREENON_FULL
#include <shellapi.h>
#define KSO_TH32CS_SNAPPROCESS 0x00000002
typedef struct KSO_PROCESSENTRY32A {
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
    ULONG_PTR th32DefaultHeapID;
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    CHAR szExeFile[MAX_PATH];
} KSO_PROCESSENTRY32A;

/* Small compiler-emitted memory helpers keep the standalone image CRT-free. */
void *__cdecl memset(void *destination, int value, size_t count) {
    volatile unsigned char *bytes = (volatile unsigned char *)destination;
    while (count != 0) {
        *bytes++ = (unsigned char)value;
        --count;
    }
    return destination;
}

void *__cdecl memcpy(void *destination, const void *source, size_t count) {
    volatile unsigned char *output = (volatile unsigned char *)destination;
    const volatile unsigned char *input = (const volatile unsigned char *)source;
    while (count != 0) {
        *output++ = *input++;
        --count;
    }
    return destination;
}
#endif

#define IDC_ACTION 1
#define IDC_STATUS 2
#define IDC_CREDIT 3
#define IDI_KEEP_SCREEN_ON 101
#define WINDOW_CLASS_NAME "KeepScreenOnWindow"
#define LEGACY_WINDOW_CLASS_NAME "KeepScreenOnPowerHook"
#define GUI_REQUEST_MUTEX_NAME "Local\\KeepScreenOn.Gui.Request"
enum { WM_KSO_GUI_TOGGLE = WM_APP + 18, WM_KSO_GUI_SYNC = WM_APP + 19 };
enum { GUI_STATE_OFF = 0, GUI_STATE_ON = 1, GUI_SYNC_QUERY = 2 };
enum { MODE_DISPLAY_AND_SYSTEM = 0, MODE_SYSTEM_ONLY = 1 };

#if KEEPSCREENON_FULL
static void ClearBytes(void *memory, size_t count) {
    volatile unsigned char *bytes = (volatile unsigned char *)memory;
    while (count != 0) {
        *bytes++ = 0;
        --count;
    }
}
#endif

typedef DWORD (WINAPI *PSetThreadExecutionState)(DWORD);
#if KEEPSCREENON_LITE && KEEPSCREENON_TRIM_WORKING_SET
typedef BOOL (WINAPI *PSetProcessWorkingSetSize)(HANDLE, SIZE_T, SIZE_T);
#endif
static PSetThreadExecutionState pSetThreadExecutionState = NULL;
#if KEEPSCREENON_LITE && KEEPSCREENON_TRIM_WORKING_SET
static PSetProcessWorkingSetSize pSetProcessWorkingSetSize = NULL;
#endif
static BOOL g_legacy_original_saved = FALSE;
static BOOL g_legacy_original_screensaver_active = TRUE;
static BOOL g_request_active = FALSE;
static BOOL g_remote_request_active = FALSE;
static HANDLE g_gui_request_mutex = NULL;
static HWND g_main_window = NULL;
static HWND g_action_button = NULL;
static HWND g_status_text = NULL;
#if KEEPSCREENON_LITE
static HWND g_credit_text = NULL;
#endif
static HINSTANCE g_instance = NULL;

#if KEEPSCREENON_FULL
#define MAX_TARGET_PROCESSES 63
#define MAX_WAIT_HANDLES 63
#define CLI_OWNER_NAME "KeepScreenOn.Full.CLI.Owner"
#define CLI_CANCEL_NAME "KeepScreenOn.Full.CLI.Cancel"

enum { TARGET_NONE = 0, TARGET_PID = 1, TARGET_NAME = 2 };

static const DWORD FULL_DURATION_MINUTES[] = { 15, 30, 60, 120, 240, 480 };
static const char FULL_DURATION_LABELS[][16] = {
    "15 minutes", "30 minutes", "1 hour", "2 hours", "4 hours", "8 hours"
};
static const char FULL_MODE_LABELS[][32] = {
    "Display and system", "System only"
};

typedef BOOL (WINAPI *PGetSystemPowerStatus)(LPSYSTEM_POWER_STATUS);
typedef HANDLE (WINAPI *PCreateToolhelp32Snapshot)(DWORD, DWORD);
typedef BOOL (WINAPI *PProcess32FirstA)(HANDLE, KSO_PROCESSENTRY32A *);
typedef BOOL (WINAPI *PProcess32NextA)(HANDLE, KSO_PROCESSENTRY32A *);
typedef BOOL (WINAPI *PShellNotifyIconA)(DWORD, PNOTIFYICONDATAA);
typedef BOOL (WINAPI *PAttachConsole)(DWORD);
typedef BOOL (WINAPI *PAllocConsole)(void);
typedef BOOL (WINAPI *PQueryFullProcessImageNameA)(HANDLE, DWORD, LPSTR, PDWORD);
typedef DWORD (WINAPI *PGetModuleBaseNameA)(HANDLE, HMODULE, LPSTR, DWORD);

static PGetSystemPowerStatus pGetSystemPowerStatus = NULL;
static PCreateToolhelp32Snapshot pCreateToolhelp32Snapshot = NULL;
static PProcess32FirstA pProcess32FirstA = NULL;
static PProcess32NextA pProcess32NextA = NULL;
static PShellNotifyIconA pShellNotifyIconA = NULL;
static PAttachConsole pAttachConsole = NULL;
static PAllocConsole pAllocConsole = NULL;
static PQueryFullProcessImageNameA pQueryFullProcessImageNameA = NULL;
static PGetModuleBaseNameA pGetModuleBaseNameA = NULL;
static UINT g_taskbar_created_message = 0;
static HANDLE g_process_handles[MAX_TARGET_PROCESSES];
static DWORD g_process_count = 0;
static DWORD g_mode = MODE_DISPLAY_AND_SYSTEM;
static BOOL g_ac_only = FALSE;
static BOOL g_on_ac_power = FALSE;
static BOOL g_ac_status_known = FALSE;
static BOOL g_has_deadline = FALSE;
static DWORD g_deadline_tick = 0;
static BOOL g_cli_mode = FALSE;
static BOOL g_cli_power_failed = FALSE;
static HANDLE g_cli_owner_mutex = NULL;
static HANDLE g_cli_cancel_event = NULL;
#if KEEPSCREENON_TEST_RESTORE_FAILURES
static DWORD g_test_restore_failures = 0;
#endif
static HWND g_power_hook_window = NULL;
static BOOL g_tray_visible = FALSE;
static BOOL g_tray_added = FALSE;
static void WriteCLIText(const char *text);
static BOOL StopRequest(void);
static void EnableConfigurationControls(BOOL enable);

enum {
    IDC_MODE = 10,
    IDC_DURATION = 11,
    IDC_CUSTOM_MINUTES = 12,
    IDC_TARGET_KIND = 13,
    IDC_TARGET_VALUE = 14,
    IDC_AC_ONLY = 15,
    IDC_TRAY = 16,
    IDM_TOGGLE = 100,
    IDM_MODE_DISPLAY = 101,
    IDM_MODE_SYSTEM = 102,
    IDM_DURATION_INDEFINITE = 110,
    IDM_DURATION_FIRST = 111,
    IDM_DURATION_CUSTOM = 117,
    IDM_EXIT = 120,
    WM_TRAY_CALLBACK = WM_APP + 17
};

static HWND g_mode_combo = NULL;
static HWND g_duration_combo = NULL;
static HWND g_custom_minutes_edit = NULL;
static HWND g_target_kind_combo = NULL;
static HWND g_target_value_edit = NULL;
static HWND g_ac_checkbox = NULL;
static HWND g_tray_checkbox = NULL;
static HWND g_process_note = NULL;
static void UpdateTrayIcon(void);

typedef struct CliOptions {
    int action;
    DWORD mode;
    DWORD minutes;
    DWORD pid;
    BOOL has_duration;
    BOOL ac_only;
    BOOL has_pid;
    BOOL has_name;
#if KEEPSCREENON_TEST_RESTORE_FAILURES
    DWORD test_restore_failures;
#endif
    char process_name[MAX_PATH];
} CliOptions;

enum { CLI_NONE = 0, CLI_HELP = 1, CLI_ON = 2, CLI_OFF = 3, CLI_STATUS = 4 };
#endif

#if KEEPSCREENON_FULL
static void CopyText(char *destination, DWORD capacity, const char *source) {
    DWORD i = 0;
    if (capacity == 0) return;
    while (source[i] != '\0' && i + 1 < capacity) {
        destination[i] = source[i];
        ++i;
    }
    destination[i] = '\0';
}

static void AppendText(char *destination, DWORD capacity, const char *source) {
    DWORD length = 0;
    while (length < capacity && destination[length] != '\0') ++length;
    if (length < capacity) CopyText(destination + length, capacity - length, source);
}

static void AppendNumber(char *destination, DWORD capacity, DWORD value) {
    char reversed[16];
    DWORD count = 0;
    DWORD i;
    do {
        reversed[count++] = (char)('0' + (value % 10));
        value /= 10;
    } while (value != 0 && count < sizeof(reversed));
    for (i = 0; i < count; ++i) {
        char one[2];
        one[0] = reversed[count - i - 1];
        one[1] = '\0';
        AppendText(destination, capacity, one);
    }
}
#endif

static void SetStatus(const char *text) {
    if (g_status_text != NULL) SetWindowTextA(g_status_text, text);
}

static void PostGuiMessageToWindows(UINT message, WPARAM value) {
    HWND after = NULL;
    HWND window;
    while ((window = FindWindowExA(NULL, after, WINDOW_CLASS_NAME, NULL)) != NULL) {
        after = window;
        if (window != g_main_window) PostMessageA(window, message, value, 0);
    }
}

static void BroadcastGuiStatus(BOOL active) {
    if (g_gui_request_mutex != NULL) {
        PostGuiMessageToWindows(WM_KSO_GUI_SYNC, active ? GUI_STATE_ON : GUI_STATE_OFF);
    }
}

static void ReleaseGuiRequest(void) {
    HANDLE mutex = g_gui_request_mutex;
    if (mutex == NULL) return;
    g_gui_request_mutex = NULL;
    ReleaseMutex(mutex);
    CloseHandle(mutex);
}

static BOOL TryAcquireGuiRequest(void) {
    HANDLE mutex = CreateMutexA(NULL, FALSE, GUI_REQUEST_MUTEX_NAME);
    DWORD result;
    if (mutex == NULL) return FALSE;
    result = WaitForSingleObject(mutex, 0);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) {
        g_gui_request_mutex = mutex;
        return TRUE;
    }
    CloseHandle(mutex);
    return FALSE;
}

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
    HMODULE shell32 = LoadLibraryA("shell32.dll");
    FARPROC address = NULL;
    if (ResolveFunction(shell32, "Shell_NotifyIconA", &address)) {
        union { FARPROC generic; PShellNotifyIconA typed; } convert;
        convert.generic = address;
        pShellNotifyIconA = convert.typed;
    }
    g_taskbar_created_message = RegisterWindowMessageA("TaskbarCreated");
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

#if KEEPSCREENON_FULL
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

static void SetTrayVisible(BOOL visible) {
    NOTIFYICONDATAA data;
    if (pShellNotifyIconA == NULL || g_main_window == NULL) {
        if (visible) SetStatus("The system tray is unavailable.");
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
    FormatRemaining(remaining, sizeof(remaining));
    AppendText(remaining, sizeof(remaining), " active");
    AppendMenuA(menu, MF_STRING | MF_GRAYED, 0, g_request_active ? remaining : "Off");
    AppendMenuA(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuA(menu, MF_STRING, IDM_TOGGLE, g_request_active ? "Turn Off" : "Turn On");
    AppendMenuA(mode_menu, MF_STRING | (g_mode == MODE_DISPLAY_AND_SYSTEM ? MF_CHECKED : 0), IDM_MODE_DISPLAY, "Display and system");
    AppendMenuA(mode_menu, MF_STRING | (g_mode == MODE_SYSTEM_ONLY ? MF_CHECKED : 0), IDM_MODE_SYSTEM, "System only");
    AppendMenuA(menu, MF_POPUP, (UINT_PTR)mode_menu, "Mode");
    AppendMenuA(duration_menu, MF_STRING | (!g_has_deadline ? MF_CHECKED : 0), IDM_DURATION_INDEFINITE, "Indefinite");
    for (i = 0; i < 6; ++i) AppendMenuA(duration_menu, MF_STRING, IDM_DURATION_FIRST + i, FULL_DURATION_LABELS[i]);
    if (g_has_deadline) {
        FormatRemaining(remaining, sizeof(remaining));
        CopyText(duration_item, sizeof(duration_item), "Current: ");
        AppendText(duration_item, sizeof(duration_item), remaining);
        AppendMenuA(duration_menu, MF_STRING | MF_GRAYED, 0, duration_item);
    }
    AppendMenuA(menu, MF_POPUP, (UINT_PTR)duration_menu, "Duration");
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

static LRESULT CALLBACK PowerHookProcedure(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    (void)l_param;
    if (message == WM_POWERBROADCAST && w_param == PBT_APMPOWERSTATUSCHANGE) {
        RefreshRequestForPowerSource();
        return TRUE;
    }
    return DefWindowProcA(window, message, w_param, l_param);
}

static BOOL CreatePowerHookWindow(void) {
    WNDCLASSA window_class;
    ClearBytes(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = PowerHookProcedure;
    window_class.hInstance = g_instance;
    window_class.lpszClassName = LEGACY_WINDOW_CLASS_NAME;
    if (!RegisterClassA(&window_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;
    g_power_hook_window = CreateWindowExA(0, LEGACY_WINDOW_CLASS_NAME, "", WS_POPUP,
                                          0, 0, 0, 0, NULL, NULL, g_instance, NULL);
    return g_power_hook_window != NULL;
}

static void PumpActiveRequest(void) {
    while (g_request_active) {
        HANDLE waits[MAX_WAIT_HANDLES];
        DWORD i;
        DWORD count = g_process_count;
        DWORD timeout = g_has_deadline ? RemainingMilliseconds() : INFINITE;
        DWORD result;
        if (timeout == 0) {
            StopRequest();
            break;
        }
        for (i = 0; i < count; ++i) waits[i] = g_process_handles[i];
        result = MsgWaitForMultipleObjects(count, count != 0 ? waits : NULL, FALSE, timeout, QS_ALLINPUT);
        if (result == WAIT_TIMEOUT) {
            StopRequest();
        } else if (result == WAIT_OBJECT_0 + count) {
            MSG message;
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) {
                    if (g_request_active) StopRequest();
                    PostQuitMessage((int)message.wParam);
                    return;
                }
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
        } else if (result >= WAIT_OBJECT_0 && result < WAIT_OBJECT_0 + count) {
            RemoveProcessHandle(result - WAIT_OBJECT_0);
            if (g_process_count == 0) StopRequest();
            else UpdateStatusText();
        } else {
            SetStatus("Status: Process wait failed");
            StopRequest();
        }
    }
}

static void ToggleRequest(void) {
    DWORD mode;
    DWORD minutes;
    BOOL has_duration;
    BOOL ac_only;
    DWORD target_kind;
    DWORD pid;
    char process_name[MAX_PATH];
    if (g_request_active || (g_gui_request_mutex != NULL && g_legacy_original_saved)) {
        StopRequest();
        return;
    }
    if (!ReadGuiOptions(&mode, &minutes, &has_duration, &ac_only, &target_kind, &pid,
                        process_name, sizeof(process_name))) return;
    if (!StartRequest(mode, has_duration, minutes, ac_only, target_kind, pid, process_name)) return;
    PumpActiveRequest();
}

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
#endif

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

static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    switch (message) {
    case WM_CREATE: {
        HINSTANCE instance = ((LPCREATESTRUCTA)l_param)->hInstance;
        g_main_window = window;
        g_action_button = CreateWindowExA(0, "BUTTON", "Turn On", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                           40, 48, 320, 40, window, (HMENU)IDC_ACTION, instance, NULL);
#if KEEPSCREENON_LITE
        g_status_text = CreateWindowExA(0, "STATIC", "Status: Off", WS_CHILD | WS_VISIBLE | SS_CENTER,
#else
        g_status_text = CreateWindowExA(0, "STATIC", "Status: Off", WS_CHILD | WS_VISIBLE | SS_LEFT,
#endif
                                        40, 100, 320, 28, window, (HMENU)IDC_STATUS, instance, NULL);
#if KEEPSCREENON_LITE
        g_credit_text = CreateWindowExA(0, "STATIC", "KeepScreenOn by richie-rich90454 written in 2026",
                                        WS_CHILD | WS_VISIBLE | SS_CENTER, 40, 136, 320, 22,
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
    return TRUE;
}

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
