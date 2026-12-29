/* CYD Studio launcher. SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
#include <wchar.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)instance; (void)previous; (void)args; (void)show;
    int ru=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_RUSSIAN;
    wchar_t path[32768];
    DWORD len=GetModuleFileNameW(NULL,path,32768);
    if (!len || len>32720) return 1;
    wchar_t *name=wcsrchr(path,L'\\')+1;
    wcscpy(name,L"_internal\\python312.dll");
    HMODULE python=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    int (*main_py)(int,wchar_t**)=python ? (void*)GetProcAddress(python,"Py_Main") : NULL;
    if (!main_py) {
        MessageBoxW(NULL,ru?L"Распакуйте весь архив вместе с _internal.":L"Extract the entire archive, including _internal.",L"CYD Studio",MB_ICONERROR);
        return 1;
    }
    int count;
    wchar_t **incoming=CommandLineToArgvW(GetCommandLineW(),&count);
    wchar_t **argv=LocalAlloc(LPTR,(count+7)*sizeof(*argv));
    if (!incoming || !argv) return 1;
    wcscpy(name,L"_internal\\studio.py");
    argv[0]=incoming[0]; argv[1]=L"-I"; argv[2]=L"-B"; argv[3]=L"-X"; argv[4]=L"utf8"; argv[5]=path;
    for (int i=1;i<count;++i) argv[i+5]=incoming[i];
    int rc=main_py(count+5,argv);
    if (rc) MessageBoxW(NULL,ru?L"Ошибка запуска. Проверьте файлы и параметры запуска.":L"Startup failed. Check the installation and launch arguments.",L"CYD Studio",MB_ICONERROR);
    LocalFree(argv); LocalFree(incoming);
    return rc;
}
