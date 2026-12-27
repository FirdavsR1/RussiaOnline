#include "app.h"

HINSTANCE g_hInst = NULL;
HWND g_hwnd = NULL;
Config g_config = {0};
int g_reportMode = 0;
int g_reportManualClosed = 0;
int g_chatMode = 0;
int g_cursorFree = 0;
int g_captureActive = 0;
int g_captureTarget = 0;

static void make_dpi_aware(void) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        typedef BOOL (WINAPI *SetDpiAwareFn)(void);
        SetDpiAwareFn set_aware = (SetDpiAwareFn)GetProcAddress(user32, "SetProcessDPIAware");
        if (set_aware) set_aware();
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    HANDLE mutex;
    MSG msg;
    INITCOMMONCONTROLSEX icc;
    (void)hPrevInstance;
    (void)lpCmdLine;

    g_hInst = hInstance;
    make_dpi_aware();
    mutex = CreateMutexW(NULL, TRUE, L"Local\\RussiaOnlineBinderSingleInstance");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"RussiaOnlineBinderWindow", NULL);
        if (existing) {
            wchar_t title[128];
            GetWindowTextW(existing, title, 128);
            if (wcscmp(title, L"Russia Online Binder v" APP_VERSION) == 0) {
                PostMessageW(existing, WM_APP_SHOW, 0, 0);
                CloseHandle(mutex);
                return 0;
            }
            /* Пользователь запустил новую сборку: не показываем ему старое
               окно. Вежливо просим прежний экземпляр завершиться, затем при
               необходимости завершаем его принудительно. */
            {
                DWORD pid = 0;
                HANDLE process = NULL;
                GetWindowThreadProcessId(existing, &pid);
                if (pid) process = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid);
                PostMessageW(existing, WM_COMMAND, IDC_TRAY_EXIT, 0); /* tray: exit */
                if (process) {
                    if (WaitForSingleObject(process, 2000) == WAIT_TIMEOUT) {
                        TerminateProcess(process, 0);
                        WaitForSingleObject(process, 1000);
                    }
                    CloseHandle(process);
                } else {
                    Sleep(500);
                }
            }
        }
        CloseHandle(mutex);
        /* Продолжаем запуск новой версии вместо старого процесса и снова
           удерживаем именованный mutex, чтобы не появлялось двух копий. */
        mutex = CreateMutexW(NULL, TRUE, L"Local\\RussiaOnlineBinderSingleInstance");
        if (!mutex) return 1;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(mutex);
            return 0;
        }
    }

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);
    config_load();
    stats_init();
    if (!ui_init(nCmdShow)) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
        return 1;
    }
    input_init();
    scanner_init();
    report_watcher_init();
    /* Показываем панель сразу: первый запуск не должен выглядеть так,
       будто программа не запустилась. В игре панель станет overlay, на
       рабочем столе останется обычным окном настроек. */
    if (g_config.start_minimized) ui_hide();
    else ui_show();
    {
        wchar_t tip[256];
        wchar_t *hotkey = utf8_to_wide(g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
        _snwprintf(tip, 256, L"Запущен. %ls — открыть/скрыть панель. Значок доступен в трее.", hotkey);
        free(hotkey);
        ui_tray_balloon(L"Russia Online Binder v" APP_VERSION, tip);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    stats_shutdown();
    config_free();
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return (int)msg.wParam;
}
