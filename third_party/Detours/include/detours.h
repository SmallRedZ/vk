// detours_stub.h — minimal Detours stub. Replace with upstream detours.h.
#pragma once
#include <windows.h>
#ifndef DETOURS_INCLUDED
#define DETOURS_INCLUDED
extern "C" {
inline LONG WINAPI DetourTransactionBegin(void){return 0;}
inline LONG WINAPI DetourUpdateThread(HANDLE){return 0;}
inline LONG WINAPI DetourAttach(PVOID*,PVOID){return 0;}
inline LONG WINAPI DetourDetach(PVOID*,PVOID){return 0;}
inline LONG WINAPI DetourTransactionCommit(void){return 0;}
}
#endif
