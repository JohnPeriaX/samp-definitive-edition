; Export stubs of the version.dll proxy. Each one jumps through g_version_procs,
; which proxy_version.cpp fills from the real system version.dll, so arguments
; and return values pass through untouched.

EXTERN g_version_procs:QWORD

.code

proxy_GetFileVersionInfoA PROC
    jmp qword ptr [g_version_procs + 0 * 8]
proxy_GetFileVersionInfoA ENDP

proxy_GetFileVersionInfoByHandle PROC
    jmp qword ptr [g_version_procs + 1 * 8]
proxy_GetFileVersionInfoByHandle ENDP

proxy_GetFileVersionInfoExA PROC
    jmp qword ptr [g_version_procs + 2 * 8]
proxy_GetFileVersionInfoExA ENDP

proxy_GetFileVersionInfoExW PROC
    jmp qword ptr [g_version_procs + 3 * 8]
proxy_GetFileVersionInfoExW ENDP

proxy_GetFileVersionInfoSizeA PROC
    jmp qword ptr [g_version_procs + 4 * 8]
proxy_GetFileVersionInfoSizeA ENDP

proxy_GetFileVersionInfoSizeExA PROC
    jmp qword ptr [g_version_procs + 5 * 8]
proxy_GetFileVersionInfoSizeExA ENDP

proxy_GetFileVersionInfoSizeExW PROC
    jmp qword ptr [g_version_procs + 6 * 8]
proxy_GetFileVersionInfoSizeExW ENDP

proxy_GetFileVersionInfoSizeW PROC
    jmp qword ptr [g_version_procs + 7 * 8]
proxy_GetFileVersionInfoSizeW ENDP

proxy_GetFileVersionInfoW PROC
    jmp qword ptr [g_version_procs + 8 * 8]
proxy_GetFileVersionInfoW ENDP

proxy_VerFindFileA PROC
    jmp qword ptr [g_version_procs + 9 * 8]
proxy_VerFindFileA ENDP

proxy_VerFindFileW PROC
    jmp qword ptr [g_version_procs + 10 * 8]
proxy_VerFindFileW ENDP

proxy_VerInstallFileA PROC
    jmp qword ptr [g_version_procs + 11 * 8]
proxy_VerInstallFileA ENDP

proxy_VerInstallFileW PROC
    jmp qword ptr [g_version_procs + 12 * 8]
proxy_VerInstallFileW ENDP

proxy_VerQueryValueA PROC
    jmp qword ptr [g_version_procs + 13 * 8]
proxy_VerQueryValueA ENDP

proxy_VerQueryValueW PROC
    jmp qword ptr [g_version_procs + 14 * 8]
proxy_VerQueryValueW ENDP

END
