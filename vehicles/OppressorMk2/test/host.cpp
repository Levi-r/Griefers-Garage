#include <windows.h>
#include <cstdio>
#include <cstdlib>
int main(int, char** v) {
    HMODULE h = LoadLibraryA("ViceHook.dll");
    auto run = reinterpret_cast<int (*)(const char*, const char*, unsigned long long)>(GetProcAddress(h, "simRun"));
    int n = run ? run("OppressorMk2.asi", v[1], _strtoui64(v[2], nullptr, 16)) : 98;
    printf("%s: %d problem(s)\n", v[1], n);
    fflush(stdout);
    ExitProcess(n);
}
