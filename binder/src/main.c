#include "app.h"

HINSTANCE g_hInst = NULL;
HWND g_hwnd = NULL;
Config g_config = {0};
int g_reportMode = 0;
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
        if (existing) PostMessageW(existing, WM_APP_SHOW, 0, 0);
        CloseHandle(mutex);
        return 0;
    }

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);
    config_load();
    if (!ui_init(nCmdShow)) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
        return 1;
    }
    input_init();
    scanner_init();
    if (input_is_game_active()) {
        ui_show();
    } else {
        ShowWindow(g_hwnd, SW_HIDE);
    }
    {
        wchar_t tip[256];
        _snwprintf(tip, 256, L"Запущен. %S — открыть/скрыть окно. Значок доступен в трее.", g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
        ui_tray_balloon(L"Russia Online Binder v" APP_VERSION, tip);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    config_free();
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return (int)msg.wParam;
}
