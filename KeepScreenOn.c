/*
    Run build.ps1 to create the current CRT-free x86 and x64 builds.
    The x86 build targets PE subsystem 4.0 and i386 instructions, but
    Windows 95 runtime compatibility has not been verified.
*/
// richie‑rich90454 2026

#include <windows.h>
static BOOL screen_is_on=FALSE;
static HWND button_handle=NULL;
static HWND status_handle=NULL;
static HWND credit_handle=NULL;
static const char WINDOW_CLASS_NAME[]="ScreenAwakeClass";
typedef DWORD (WINAPI *PSetThreadExecutionState)(DWORD);
typedef BOOL (WINAPI *PSetProcessWorkingSetSize)(HANDLE, SIZE_T, SIZE_T);
static PSetThreadExecutionState pSetThreadExecutionState=NULL;
static PSetProcessWorkingSetSize pSetProcessWorkingSetSize=NULL;
static BOOL legacy_original_screensaver_active=TRUE;
static BOOL ApplyAwakeRequest(BOOL enable){
    if (pSetThreadExecutionState){
        return pSetThreadExecutionState(enable?(ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED|ES_CONTINUOUS):ES_CONTINUOUS)!=0;
    }
    if (enable){
        if (!SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &legacy_original_screensaver_active, 0)) return FALSE;
        return SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, NULL, 0);
    }
    return SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, legacy_original_screensaver_active, NULL, 0);
}
void ToggleScreenOn(void){
    if (screen_is_on){
        if (!ApplyAwakeRequest(FALSE)){
            SetWindowText(status_handle, "Status: Restore failed");
            return;
        }
        screen_is_on=FALSE;
        SetWindowText(button_handle, "Turn On");
        SetWindowText(status_handle, "Status: Off");
    }
    else{
        if (!ApplyAwakeRequest(TRUE)){
            SetWindowText(status_handle, "Status: Request failed");
            return;
        }
        screen_is_on=TRUE;
        SetWindowText(button_handle, "Turn Off");
        SetWindowText(status_handle, pSetThreadExecutionState?"Status: On":"Status: Saver off only");
    }
}
LRESULT CALLBACK WindowProcedure(HWND window_handle, UINT message, WPARAM w_param, LPARAM l_param){
    switch (message){
    case WM_CREATE:{
        HINSTANCE instance=((LPCREATESTRUCT)l_param)->hInstance;
        button_handle=CreateWindow(
            "BUTTON",
            "Turn On",
            WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
            50, 50, 200, 40,
            window_handle,
            (HMENU)1,
            instance,
            NULL);
        status_handle=CreateWindow(
            "STATIC",
            "Status: Off",
            WS_CHILD|WS_VISIBLE|SS_CENTER,
            50, 100, 200, 30,
            window_handle,
            (HMENU)2,
            instance,
            NULL);
        credit_handle=CreateWindow(
            "STATIC",
            "KeepScreenOn by richie-rich90454 written in 2026",
            WS_CHILD|WS_VISIBLE|SS_LEFT,
            50, 140, 400, 25,
            window_handle,
            (HMENU)3,
            instance,
            NULL);
        if (button_handle==NULL||status_handle==NULL||credit_handle==NULL) return -1;
        break;
    }
    case WM_SIZE:{
        int client_width=LOWORD(l_param);
        int pad_x=50;
        int button_width=client_width-2*pad_x;
        if (button_width<100) button_width=100;
        int button_height=40;
        int status_width=client_width-2*pad_x;
        if (status_width<100) status_width=100;
        int status_height=30;
        int credit_width=client_width-2*pad_x;
        if (credit_width<100) credit_width=100;
        int credit_height=25;
        MoveWindow(button_handle, pad_x, 50, button_width, button_height, TRUE);
        MoveWindow(status_handle, pad_x, 100, status_width, status_height, TRUE);
        MoveWindow(credit_handle, pad_x, 140, credit_width, credit_height, TRUE);
        InvalidateRect(button_handle, NULL, TRUE);
        InvalidateRect(status_handle, NULL, TRUE);
        InvalidateRect(credit_handle, NULL, TRUE);
        break;
    }
    case WM_GETMINMAXINFO:{
        MINMAXINFO* mmi=(MINMAXINFO*)l_param;
        mmi->ptMinTrackSize.x=450;
        mmi->ptMinTrackSize.y=220;
        break;
    }
    case WM_COMMAND:
        if (LOWORD(w_param)==1&&HIWORD(w_param)==BN_CLICKED){
            ToggleScreenOn();
        }
        break;
    case WM_DESTROY:
        if (screen_is_on){
            ApplyAwakeRequest(FALSE);
        }
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(window_handle, message, w_param, l_param);
    }
    return 0;
}
void __stdcall WinMainCRTStartup(void){
    HMODULE kernel32=GetModuleHandleA("kernel32.dll");
    if (kernel32){
        union {
            FARPROC generic;
            PSetThreadExecutionState typed;
        } execution_state_proc;
        union {
            FARPROC generic;
            PSetProcessWorkingSetSize typed;
        } working_set_proc;
        execution_state_proc.generic=GetProcAddress(kernel32, "SetThreadExecutionState");
        pSetThreadExecutionState=execution_state_proc.typed;
        working_set_proc.generic=GetProcAddress(kernel32, "SetProcessWorkingSetSize");
        pSetProcessWorkingSetSize=working_set_proc.typed;
    }
    HINSTANCE current_instance=GetModuleHandleA(NULL);
    WNDCLASS window_class;
    window_class.style=0;
    window_class.lpfnWndProc=WindowProcedure;
    window_class.cbClsExtra=0;
    window_class.cbWndExtra=0;
    window_class.hInstance=current_instance;
    window_class.hIcon=NULL;
    window_class.hCursor=LoadCursor(NULL, IDC_ARROW);
    window_class.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    window_class.lpszMenuName=NULL;
    window_class.lpszClassName=WINDOW_CLASS_NAME;
    if (!RegisterClass(&window_class)) ExitProcess(1);
    HWND main_window=CreateWindowEx(
        0,
        WINDOW_CLASS_NAME,
        "KeepScreenOn",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 500, 250,
        NULL,
        NULL,
        current_instance,
        NULL);
    if (main_window==NULL){
        ExitProcess(1);
    }
    ShowWindow(main_window, SW_SHOWDEFAULT);
    UpdateWindow(main_window);
    if (pSetProcessWorkingSetSize){
        pSetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    }
    MSG message;
    int message_result;
    while ((message_result=GetMessage(&message, NULL, 0, 0))>0){
        TranslateMessage(&message);
        DispatchMessage(&message);
    }
    ExitProcess(message_result<0?1:(UINT)message.wParam);
}
