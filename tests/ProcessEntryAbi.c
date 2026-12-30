#include <windows.h>
#include <tlhelp32.h>
#include <stddef.h>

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

_Static_assert(sizeof(KSO_PROCESSENTRY32A) == sizeof(PROCESSENTRY32), "PROCESSENTRY32 ANSI size mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, dwSize) == offsetof(PROCESSENTRY32, dwSize), "size field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, cntUsage) == offsetof(PROCESSENTRY32, cntUsage), "usage field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, th32ProcessID) == offsetof(PROCESSENTRY32, th32ProcessID), "PID field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, th32DefaultHeapID) == offsetof(PROCESSENTRY32, th32DefaultHeapID), "heap field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, th32ModuleID) == offsetof(PROCESSENTRY32, th32ModuleID), "module field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, cntThreads) == offsetof(PROCESSENTRY32, cntThreads), "thread count field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, th32ParentProcessID) == offsetof(PROCESSENTRY32, th32ParentProcessID), "parent PID field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, pcPriClassBase) == offsetof(PROCESSENTRY32, pcPriClassBase), "priority field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, dwFlags) == offsetof(PROCESSENTRY32, dwFlags), "flags field offset mismatch");
_Static_assert(offsetof(KSO_PROCESSENTRY32A, szExeFile) == offsetof(PROCESSENTRY32, szExeFile), "ANSI executable-name offset mismatch");
_Static_assert(sizeof(((KSO_PROCESSENTRY32A *)0)->szExeFile) == sizeof(((PROCESSENTRY32 *)0)->szExeFile), "ANSI executable-name capacity mismatch");

typedef BOOL (WINAPI *KSO_PROCESS32A)(HANDLE, KSO_PROCESSENTRY32A *);

int keepscreenon_processentry_abi_check;
