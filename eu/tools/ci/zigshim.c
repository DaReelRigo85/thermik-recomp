/* Probe: stands in for clang-cl, lld-link and llvm-lib and runs Zig's copies of them. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
static wchar_t command[65536];
int wmain(void) {
    wchar_t self[4096], *name, *slash, *rest = GetCommandLineW();
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION child;
    DWORD code = 1;
    if (!GetModuleFileNameW(NULL, self, 4096)) return 1;
    slash = wcsrchr(self, L'\\'); *slash = 0; name = slash + 1;     /* ...\tools\llvm\bin */
    slash = wcsrchr(self, L'\\'); *slash = 0;                       /* ...\tools\llvm */
    slash = wcsrchr(self, L'\\'); *slash = 0;                       /* ...\tools */
    if (*rest == L'"') rest = wcschr(rest + 1, L'"') + 1;
    else while (*rest && *rest != L' ' && *rest != L'\t') rest++;
    if (_wcsicmp(name, L"clang-cl.exe") == 0)
        _snwprintf_s(command, 65536, _TRUNCATE, L"\"%s\\zig\\zig.exe\" clang --driver-mode=cl -resource-dir \"%s\\zig\\lib\" %s", self, self, rest);
    else
        _snwprintf_s(command, 65536, _TRUNCATE, L"\"%s\\zig\\zig.exe\" %s %s", self,
                     _wcsicmp(name, L"lld-link.exe") == 0 ? L"lld-link" : L"lib", rest);
    if (!CreateProcessW(NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &child)) return 1;
    WaitForSingleObject(child.hProcess, INFINITE);
    GetExitCodeProcess(child.hProcess, &code);
    return (int)code;
}
