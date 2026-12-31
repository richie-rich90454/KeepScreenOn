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
#ifndef KEEPSCREENON_TEST_NO_TRAY
#define KEEPSCREENON_TEST_NO_TRAY 0
#endif
#ifndef KEEPSCREENON_TEST_TRAY_MENU_STATE
#define KEEPSCREENON_TEST_TRAY_MENU_STATE 0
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

