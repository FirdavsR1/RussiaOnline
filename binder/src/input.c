#include "app.h"
#include <ctype.h>

typedef struct {
    int bind_index;
    int erase_chars;
    int force_enter;
} ExecuteMessage;

typedef struct {
    Bind bind;
    int erase_chars;
    int from_trigger;
    int force_enter;
    int restore_clipboard;
} ExecWorker;

static HHOOK g_hook = NULL;
static HHOOK g_mouseHook = NULL;
static HANDLE g_execMutex = NULL;
static void reset_modes(void);
static HWND g_lastGameHwnd = NULL;
static HWND g_knownGameHwnd = NULL;
static DWORD g_lastGameCheck = 0;
static BOOL g_lastGameResult = FALSE;
static wchar_t g_typed[256];
static int g_typedLen = 0;
static int g_keyDown[256];
static int g_adminPendingBind = -1;
static int g_adminPendingErase = 0;

static void cancel_admin_trigger(void) {
    g_adminPendingBind = -1;
    g_adminPendingErase = 0;
    if (g_hwnd) KillTimer(g_hwnd, 3);
}

static int parse_hotkey(const char *text, UINT *modifiers, UINT *vk);

static void post_ui_notification(const wchar_t *status, const wchar_t *title, const wchar_t *text) {
    UiNotification *note;
    if (!g_hwnd) return;
    note = (UiNotification *)xmalloc(sizeof(UiNotification));
    wcsncpy(note->status, status, 255);
    note->status[255] = 0;
    wcsncpy(note->title, title, 63);
    note->title[63] = 0;
    wcsncpy(note->text, text, 255);
    note->text[255] = 0;
    if (!PostMessageW(g_hwnd, WM_APP_NOTIFY, 0, (LPARAM)note)) free(note);
}

static void post_execute_message(int index, int erase_chars, int from_trigger, int force_enter) {
    ExecuteMessage *msg = (ExecuteMessage *)xmalloc(sizeof(ExecuteMessage));
    msg->bind_index = index;
    msg->erase_chars = erase_chars;
    msg->force_enter = force_enter;
    PostMessageW(g_hwnd, WM_APP_EXECUTE, (WPARAM)msg, from_trigger ? 1 : 0);
}

static int ascii_ieq(const char *a, const char *b) {
    return _stricmp(a, b) == 0;
}

static int contains_ci(const char *text, const char *needle) {
    size_t n = strlen(needle);
    size_t len = strlen(text);
    size_t i, j;
    for (i = 0; i + n <= len; i++) {
        for (j = 0; j < n; j++) {
            if (tolower((unsigned char)text[i + j]) != tolower((unsigned char)needle[j])) break;
        }
        if (j == n) return 1;
    }
    return 0;
}

static int is_game_window(HWND hwnd) {
    wchar_t cls[128];
    DWORD pid = 0;
    HANDLE process;
    wchar_t path[MAX_PATH];
    DWORD size = MAX_PATH;
    char *utf8;

    if (!hwnd) return 0;
    GetClassNameW(hwnd, cls, 128);
    if (_wcsicmp(cls, L"grcWindow") == 0) return 1;

    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return 0;
    process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return 0;
    path[0] = 0;
    if (!QueryFullProcessImageNameW(process, 0, path, &size)) {
        CloseHandle(process);
        return 0;
    }
    CloseHandle(process);
    utf8 = wide_to_utf8(path);
    {
        int ok = contains_ci(utf8, "gta5.exe")
            || contains_ci(utf8, "gta5_enhanced.exe")
            || contains_ci(utf8, "playgtav.exe")
            || contains_ci(utf8, "ragemp_v.exe")
            || contains_ci(utf8, "ragemp.exe")
            || contains_ci(utf8, "gta_sa.exe")
            || contains_ci(utf8, "gta-mta.exe")
            || contains_ci(utf8, "gta_mta.exe")
            || contains_ci(utf8, "multi theft auto.exe");
        free(utf8);
        return ok;
    }
}

HWND input_game_window(void) {
    if (g_knownGameHwnd && IsWindow(g_knownGameHwnd) && is_game_window(g_knownGameHwnd)) return g_knownGameHwnd;
    g_knownGameHwnd = NULL;
    if (g_lastGameHwnd && IsWindow(g_lastGameHwnd) && is_game_window(g_lastGameHwnd)) return g_lastGameHwnd;
    {
        HWND hwnd = GetForegroundWindow();
        if (is_game_window(hwnd)) {
            g_knownGameHwnd = hwnd;
            return hwnd;
        }
    }
    return NULL;
}

int input_is_game_active(void) {
    HWND hwnd = GetForegroundWindow();
    DWORD now = GetTickCount();
    if (hwnd && hwnd == g_lastGameHwnd && now - g_lastGameCheck < 400) {
        return g_lastGameResult;
    }
    g_lastGameHwnd = hwnd;
    g_lastGameCheck = now;
    g_lastGameResult = is_game_window(hwnd);
    if (g_lastGameResult) g_knownGameHwnd = hwnd;
    return g_lastGameResult;
}

const wchar_t *input_game_mode(void) {
    if (!input_is_game_active()) {
        if (g_reportMode || g_chatMode || g_cursorFree || g_typedLen) reset_modes();
        return L"ВНЕ ИГРЫ";
    }
    if (g_reportMode) return L"ОБРАЩЕНИЯ";
    if (g_chatMode) return L"ЧАТ";
    if (g_cursorFree) return L"ИГРА · КУРСОР";
    return L"ИГРА";
}

static void clear_typed(void) {
    g_typedLen = 0;
    g_typed[0] = 0;
    cancel_admin_trigger();
}

static void reset_modes(void) {
    g_reportMode = 0;
    g_chatMode = 0;
    g_cursorFree = 0;
    clear_typed();
}

static void push_typed(const wchar_t *chars, int count) {
    int i;
    for (i = 0; i < count; i++) {
        if (g_typedLen >= 250) {
            memmove(g_typed, g_typed + 64, (g_typedLen - 64) * sizeof(wchar_t));
            g_typedLen -= 64;
        }
        g_typed[g_typedLen++] = chars[i];
    }
    g_typed[g_typedLen] = 0;
}

static wchar_t fold_char(wchar_t c) {
    if (c >= L'A' && c <= L'Z') return c + 32;
    if (c >= 0x0410 && c <= 0x042F) return c + 32;
    if (c == 0x0401) return 0x0451;
    return c;
}

static int is_word_char(wchar_t ch) {
    WORD type = 0;
    if (ch == L'_' || ch == L'-' || ch == L'\'' || ch == 0x2019) return 1;
    if ((ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z')) return 1;
    if ((ch >= 0x0400 && ch <= 0x052F) || (ch >= 0x1C80 && ch <= 0x1C8F)) return 1;
    if (GetStringTypeW(CT_CTYPE1, &ch, 1, &type) && (type & (C1_ALPHA | C1_DIGIT))) return 1;
    return 0;
}

static int trigger_boundary_ok(int start) {
    if (start <= 0) return 1;
    if (is_word_char(g_typed[start - 1])) return 0;
    return 1;
}

static int context_matches_value(int context) {
    if (context == 1) return g_reportMode && !g_chatMode;
    if (context == 2) return g_chatMode;
    if (context == 3) return !g_reportMode && !g_chatMode;
    return 1;
}

static int context_matches(const Bind *b) {
    return context_matches_value(b->context);
}

int input_can_execute_bind(int index) {
    Bind *b = config_bind_at(index);
    if (!b || !b->enabled) return 0;
    if (!input_is_game_active()) return 0;
    return context_matches_value(b->context);
}

static void check_triggers(void) {
    int i, j;
    if (!g_typedLen) return;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!b->enabled || (b->type != ACTION_TEXT && b->type != ACTION_ADMIN_STATIC)) continue;
        if (!context_matches(b)) continue;
        for (j = 0; j < b->trigger_count; j++) {
            wchar_t *trigger = utf8_to_wide(b->triggers[j]);
            int len = (int)wcslen(trigger);
            if (len > 0 && (trigger[len - 1] == L' ' || trigger[len - 1] == L'\t') && len <= g_typedLen) {
                int start = g_typedLen - len;
                int match = 1;
                int ti;
                for (ti = 0; ti < len; ti++) {
                    if (fold_char(g_typed[start + ti]) != fold_char(trigger[ti])) {
                        match = 0;
                        break;
                    }
                }
                if (match && trigger_boundary_ok(start)) {
                    clear_typed();
                    post_execute_message(i, len, 1, 0);
                    free(trigger);
                    return;
                }
            }
            free(trigger);
        }
    }
}

static int admin_trigger_on_enter(int *erase_chars) {
    int i, j;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!b->enabled || b->type != ACTION_ADMIN_STATIC || !context_matches(b)) continue;
        for (j = 0; j < b->trigger_count; j++) {
            wchar_t *trigger = utf8_to_wide(b->triggers[j]);
            int len = (int)wcslen(trigger);
            int match = 1;
            int k;
            while (len > 0 && (trigger[len - 1] == L' ' || trigger[len - 1] == L'\t')) len--;
            if (len <= 0 || len != g_typedLen) {
                free(trigger);
                continue;
            }
            for (k = 0; k < len; k++) {
                if (fold_char(g_typed[k]) != fold_char(trigger[k])) {
                    match = 0;
                    break;
                }
            }
            free(trigger);
            if (match) {
                *erase_chars = len;
                return i;
            }
        }
    }
    return -1;
}

static void check_admin_exact_trigger(void) {
    int i, j;
    if (!g_typedLen) return;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!b->enabled || b->type != ACTION_ADMIN_STATIC || !context_matches(b)) continue;
        for (j = 0; j < b->trigger_count; j++) {
            wchar_t *trigger = utf8_to_wide(b->triggers[j]);
            int len = (int)wcslen(trigger);
            int k;
            int match = 1;
            while (len > 0 && (trigger[len - 1] == L' ' || trigger[len - 1] == L'\t')) len--;
            if (len <= 0 || len != g_typedLen) {
                free(trigger);
                continue;
            }
            for (k = 0; k < len; k++) {
                if (fold_char(g_typed[k]) != fold_char(trigger[k])) {
                    match = 0;
                    break;
                }
            }
            free(trigger);
            if (match) {
                g_adminPendingBind = i;
                g_adminPendingErase = len;
                /* Небольшая пауза отличает !dm от !dm60: следующий символ отменяет замену. */
                if (g_hwnd) SetTimer(g_hwnd, 3, 220, NULL);
                return;
            }
        }
    }
}

void input_admin_trigger_timer(void) {
    int index = g_adminPendingBind;
    int erase = g_adminPendingErase;
    g_adminPendingBind = -1;
    g_adminPendingErase = 0;
    if (index < 0 || index >= g_config.bind_count) return;
    if (!input_is_game_active()) return;
    if (!input_can_execute_bind(index)) return;
    clear_typed();
    post_execute_message(index, erase, 1, 0);
}

static int key_is_down_once(DWORD vk) {
    int down;
    if (vk >= 256) return 0;
    down = g_keyDown[vk];
    g_keyDown[vk] = 1;
    return !down;
}

static void handle_text_input(const KBDLLHOOKSTRUCT *k) {
    BYTE state[256];
    wchar_t chars[8];
    int count;
    HKL layout;
    DWORD thread;

    cancel_admin_trigger();
    if (k->vkCode == VK_BACK) {
        if (g_typedLen > 0) g_typed[--g_typedLen] = 0;
        return;
    }
    if (k->vkCode == VK_RETURN) {
        clear_typed();
        return;
    }
    if (k->vkCode == VK_SPACE || k->vkCode == VK_TAB) {
        push_typed(k->vkCode == VK_SPACE ? L" " : L"\t", 1);
        check_triggers();
        return;
    }
    if (k->vkCode == VK_ESCAPE) {
        clear_typed();
        return;
    }
    if ((k->vkCode >= VK_SHIFT && k->vkCode <= VK_MENU) ||
        k->vkCode == VK_LSHIFT || k->vkCode == VK_RSHIFT ||
        k->vkCode == VK_LCONTROL || k->vkCode == VK_RCONTROL ||
        k->vkCode == VK_LMENU || k->vkCode == VK_RMENU ||
        k->vkCode == VK_CAPITAL || k->vkCode == VK_LWIN || k->vkCode == VK_RWIN) {
        return;
    }
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) return;

    GetKeyboardState(state);
    thread = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
    layout = GetKeyboardLayout(thread);
    count = ToUnicodeEx(k->vkCode, k->scanCode, state, chars, 8, 0, layout);
    if (count > 0) {
        push_typed(chars, count);
        check_admin_exact_trigger();
    }
}

static void capture_key(const KBDLLHOOKSTRUCT *k) {
    char key[32];
    char combo[128] = "";
    wchar_t *wcombo;
    int target = g_captureTarget;
    if (k->vkCode == VK_ESCAPE) {
        g_captureActive = 0;
        g_captureTarget = 0;
        input_register_hotkeys();
        PostMessageW(g_hwnd, WM_APP_HOTKEY_CAPTURED, 0, 0);
        return;
    }
    if (k->vkCode == VK_SHIFT || k->vkCode == VK_LSHIFT || k->vkCode == VK_RSHIFT ||
        k->vkCode == VK_CONTROL || k->vkCode == VK_LCONTROL || k->vkCode == VK_RCONTROL ||
        k->vkCode == VK_MENU || k->vkCode == VK_LMENU || k->vkCode == VK_RMENU ||
        k->vkCode == VK_LWIN || k->vkCode == VK_RWIN) {
        return;
    }

    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) strcat(combo, "Ctrl+");
    if (GetAsyncKeyState(VK_MENU) & 0x8000) strcat(combo, "Alt+");
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) strcat(combo, "Shift+");
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) strcat(combo, "Win+");

    if (k->vkCode >= 'A' && k->vkCode <= 'Z') {
        sprintf(key, "%c", (int)k->vkCode);
    } else if (k->vkCode >= '0' && k->vkCode <= '9') {
        sprintf(key, "%c", (int)k->vkCode);
    } else if (k->vkCode >= VK_NUMPAD0 && k->vkCode <= VK_NUMPAD9) {
        sprintf(key, "Numpad%d", (int)(k->vkCode - VK_NUMPAD0));
    } else if (k->vkCode >= VK_F1 && k->vkCode <= VK_F24) {
        sprintf(key, "F%d", (int)(k->vkCode - VK_F1 + 1));
    } else {
        switch (k->vkCode) {
            case VK_RETURN: strcpy(key, "Enter"); break;
            case VK_ESCAPE: strcpy(key, "Esc"); break;
            case VK_SPACE: strcpy(key, "Space"); break;
            case VK_TAB: strcpy(key, "Tab"); break;
            case VK_BACK: strcpy(key, "Backspace"); break;
            case VK_INSERT: strcpy(key, "Insert"); break;
            case VK_DELETE: strcpy(key, "Delete"); break;
            case VK_HOME: strcpy(key, "Home"); break;
            case VK_END: strcpy(key, "End"); break;
            case VK_PRIOR: strcpy(key, "PageUp"); break;
            case VK_NEXT: strcpy(key, "PageDown"); break;
            case VK_LEFT: strcpy(key, "Left"); break;
            case VK_RIGHT: strcpy(key, "Right"); break;
            case VK_UP: strcpy(key, "Up"); break;
            case VK_DOWN: strcpy(key, "Down"); break;
            default: {
                wchar_t w[2] = {(wchar_t)k->vkCode, 0};
                char *u = wide_to_utf8(w);
                if (u && u[0]) {
                    strncpy(key, u, sizeof(key) - 1);
                    key[sizeof(key) - 1] = 0;
                } else {
                    sprintf(key, "VK%u", (unsigned)k->vkCode);
                }
                free(u);
            }
        }
    }
    strcat(combo, key);
    wcombo = utf8_to_wide(combo);
    g_captureActive = 0;
    g_captureTarget = 0;
    input_register_hotkeys();
    PostMessageW(g_hwnd, WM_APP_HOTKEY_CAPTURED, (WPARAM)wcombo, (LPARAM)target);
}

static int hotkey_modifiers_match(UINT mods) {
    int ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    int alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    int shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    int win = ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0) || ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0);
    if (((mods & MOD_CONTROL) != 0) != ctrl) return 0;
    if (((mods & MOD_ALT) != 0) != alt) return 0;
    if (((mods & MOD_SHIFT) != 0) != shift) return 0;
    if (((mods & MOD_WIN) != 0) != win) return 0;
    return 1;
}

/* Numpad scan codes do not depend on NumLock. RegisterHotKey cannot distinguish
   NumLock-off Numpad from navigation keys, so Numpad binds are handled here. */
static int numpad_bind_from_key(const KBDLLHOOKSTRUCT *k) {
    static const BYTE scans[10] = {0x52, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49};
    int i;
    if (k->flags & LLKHF_EXTENDED) return -1;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        UINT mods = 0, vk = 0;
        if (!b->enabled || !b->hotkey || !*b->hotkey) continue;
        if (!parse_hotkey(b->hotkey, &mods, &vk)) continue;
        if (vk < VK_NUMPAD0 || vk > VK_NUMPAD9) continue;
        if (scans[vk - VK_NUMPAD0] != (BYTE)k->scanCode) continue;
        if (!hotkey_modifiers_match(mods)) continue;
        return i;
    }
    return -1;
}

static LRESULT CALLBACK mouse_proc(int code, WPARAM wParam, LPARAM lParam) {
    MSLLHOOKSTRUCT *m = (MSLLHOOKSTRUCT *)lParam;
    if (code == HC_ACTION && m && !(m->flags & LLMHF_INJECTED)) {
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN) {
            if (input_is_game_active()) clear_typed();
        }
    }
    return CallNextHookEx(g_mouseHook, code, wParam, lParam);
}

static LRESULT CALLBACK keyboard_proc(int code, WPARAM wParam, LPARAM lParam) {
    KBDLLHOOKSTRUCT *k = (KBDLLHOOKSTRUCT *)lParam;
    int down;

    if (code != HC_ACTION || !k) return CallNextHookEx(g_hook, code, wParam, lParam);
    if (k->flags & LLKHF_INJECTED) return CallNextHookEx(g_hook, code, wParam, lParam);

    if (g_captureActive && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
        capture_key(k);
        return 1;
    }

    /* Резервное открытие: игра и некоторые оверлеи перехватывают RegisterHotKey.
       Низкоуровневый hook видит физическую клавишу даже в полноэкранной GTA. */
    down = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    if (down) {
        UINT toggleMods = 0, toggleVk = 0;
        if (parse_hotkey(g_config.toggle_hotkey, &toggleMods, &toggleVk)
            && k->vkCode == toggleVk && hotkey_modifiers_match(toggleMods)) {
            if (key_is_down_once(k->vkCode)) PostMessageW(g_hwnd, WM_APP_TOGGLE, 0, 0);
            return 1;
        }
    }

    if (!input_is_game_active()) {
        if (g_reportMode || g_chatMode || g_cursorFree || g_typedLen) reset_modes();
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (!down) {
        if (k->vkCode < 256) g_keyDown[k->vkCode] = 0;
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    {
        int numpad_bind = numpad_bind_from_key(k);
        if (numpad_bind >= 0) {
            if (key_is_down_once(k->vkCode)) {
                if (input_can_execute_bind(numpad_bind)) {
                    post_execute_message(numpad_bind, 0, 0, 0);
                } else {
                    ui_set_status(L"Бинд заблокирован: GTA не активно или не подходит контекст.");
                }
            }
            return 1;
        }
    }

    if (k->vkCode == VK_ESCAPE) {
        if (key_is_down_once(k->vkCode)) reset_modes();
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (k->scanCode == 0x29 && !g_chatMode && !g_reportMode) { /* physical key under Esc: ё / ` / ~ */
        if (key_is_down_once(k->vkCode)) {
            g_cursorFree = !g_cursorFree;
            g_reportMode = 0;
            clear_typed();
        }
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (g_chatMode) {
        if (k->vkCode == VK_RETURN || k->vkCode == VK_ESCAPE) {
            if (key_is_down_once(k->vkCode)) {
                cancel_admin_trigger();
                if (k->vkCode == VK_RETURN) {
                    int erase_chars = 0;
                    int trigger_index = admin_trigger_on_enter(&erase_chars);
                    if (trigger_index >= 0) {
                        clear_typed();
                        post_execute_message(trigger_index, erase_chars, 1, 1);
                        return 1;
                    }
                }
                g_chatMode = 0;
                clear_typed();
            }
            return CallNextHookEx(g_hook, code, wParam, lParam);
        }
        handle_text_input(k);
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (g_reportMode) {
        /* В открытом обращении все символы, включая 4, идут в текст. */
        handle_text_input(k);
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (k->scanCode == 0x05) { /* 4 */
        if (key_is_down_once(k->vkCode)) {
            if (g_cursorFree) {
                clear_typed();
            } else {
                g_reportMode = 1;
                g_chatMode = 0;
                clear_typed();
            }
        }
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (k->scanCode == 0x14) { /* physical T, also Russian Е */
        if (key_is_down_once(k->vkCode)) {
            g_chatMode = 1;
            g_reportMode = 0;
            clear_typed();
        }
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    return CallNextHookEx(g_hook, code, wParam, lParam);
}

static int parse_key_name(const char *token) {
    int n;
    if (!token || !*token) return 0;
    if (ascii_ieq(token, "Esc") || ascii_ieq(token, "Escape")) return VK_ESCAPE;
    if (ascii_ieq(token, "Enter") || ascii_ieq(token, "Return")) return VK_RETURN;
    if (ascii_ieq(token, "Space")) return VK_SPACE;
    if (ascii_ieq(token, "Tab")) return VK_TAB;
    if (ascii_ieq(token, "Backspace") || ascii_ieq(token, "BS")) return VK_BACK;
    if (ascii_ieq(token, "Insert") || ascii_ieq(token, "Ins")) return VK_INSERT;
    if (ascii_ieq(token, "Delete") || ascii_ieq(token, "Del")) return VK_DELETE;
    if (ascii_ieq(token, "Home")) return VK_HOME;
    if (ascii_ieq(token, "End")) return VK_END;
    if (ascii_ieq(token, "PageUp") || ascii_ieq(token, "PgUp")) return VK_PRIOR;
    if (ascii_ieq(token, "PageDown") || ascii_ieq(token, "PgDn")) return VK_NEXT;
    if (ascii_ieq(token, "Left")) return VK_LEFT;
    if (ascii_ieq(token, "Right")) return VK_RIGHT;
    if (ascii_ieq(token, "Up")) return VK_UP;
    if (ascii_ieq(token, "Down")) return VK_DOWN;
    if (ascii_ieq(token, "PrintScreen")) return VK_SNAPSHOT;
    if (ascii_ieq(token, "Pause")) return VK_PAUSE;
    if (_strnicmp(token, "Numpad", 6) == 0 && token[6] >= '0' && token[6] <= '9' && token[7] == 0) {
        return VK_NUMPAD0 + (token[6] - '0');
    }
    if (_strnicmp(token, "Num", 3) == 0 && token[3] >= '0' && token[3] <= '9' && token[4] == 0) {
        return VK_NUMPAD0 + (token[3] - '0');
    }
    if (token[0] == 'F' || token[0] == 'f') {
        if (sscanf(token + 1, "%d", &n) == 1 && n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (strlen(token) == 1) {
        wchar_t *w = utf8_to_wide(token);
        SHORT vk = VkKeyScanW(w[0]);
        free(w);
        if (vk != -1) return LOBYTE(vk);
    }
    return 0;
}

static int parse_hotkey(const char *text, UINT *modifiers, UINT *vk) {
    char copy[128];
    char *cursor;
    int key = 0;
    UINT mods = 0;

    if (!text || !*text) return 0;
    strncpy(copy, text, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = 0;
    cursor = copy;
    while (*cursor) {
        char *token = cursor;
        char *next = strchr(cursor, '+');
        if (next) *next = 0;
        while (*token == ' ' || *token == '\t') token++;
        {
            char *end = token + strlen(token);
            while (end > token && (end[-1] == ' ' || end[-1] == '\t')) *--end = 0;
        }
        if (ascii_ieq(token, "Ctrl") || ascii_ieq(token, "Control")) mods |= MOD_CONTROL;
        else if (ascii_ieq(token, "Alt")) mods |= MOD_ALT;
        else if (ascii_ieq(token, "Shift")) mods |= MOD_SHIFT;
        else if (ascii_ieq(token, "Win") || ascii_ieq(token, "Windows")) mods |= MOD_WIN;
        else key = parse_key_name(token);
        if (!next) break;
        cursor = next + 1;
    }
    if (!key) return 0;
    *modifiers = mods;
    *vk = (UINT)key;
    return 1;
}

static void input_message_utf8(wchar_t *out, size_t cap, const wchar_t *fmt, const char *arg1, const char *arg2) {
    wchar_t *a = utf8_to_wide(arg1 ? arg1 : "");
    wchar_t *b = utf8_to_wide(arg2 ? arg2 : "");
    _snwprintf(out, cap, fmt, a, b);
    free(a);
    free(b);
}

int input_validate_hotkey(const char *text) {
    UINT mods = 0, vk = 0;
    return parse_hotkey(text, &mods, &vk);
}

int input_hotkey_is_down(const char *text) {
    UINT mods = 0, vk = 0;
    if (!parse_hotkey(text, &mods, &vk)) return 0;
    if (!hotkey_modifiers_match(mods)) return 0;
    return (GetAsyncKeyState((int)vk) & 0x8000) != 0;
}

void input_unregister_hotkeys(void) {
    int i;
    UnregisterHotKey(g_hwnd, HOTKEY_TOGGLE_ID);
    UnregisterHotKey(g_hwnd, HOTKEY_SCAN_ID);
    for (i = 0; i < MAX_BINDS + 8; i++) {
        UnregisterHotKey(g_hwnd, HOTKEY_BIND_BASE + i);
    }
}

void input_register_hotkeys(void) {
    UINT mods, vk;
    int i;
    int failed = 0;
    wchar_t warning[256];
    if (!g_hwnd) return;
    input_unregister_hotkeys();
    if (parse_hotkey(g_config.toggle_hotkey, &mods, &vk)) {
        /* Даже если Windows не даёт зарегистрировать клавишу, её обрабатывают
           низкоуровневый hook и независимый опрос GetAsyncKeyState. */
        RegisterHotKey(g_hwnd, HOTKEY_TOGGLE_ID, mods | MOD_NOREPEAT, vk);
    }
    if (parse_hotkey(g_config.scanner.hotkey, &mods, &vk)) {
        if (!RegisterHotKey(g_hwnd, HOTKEY_SCAN_ID, mods | MOD_NOREPEAT, vk)) {
            if (!failed) input_message_utf8(warning, 256, L"Клавиша сканера %ls занята другой программой", g_config.scanner.hotkey, NULL);
            failed = 1;
        }
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!b->enabled || !b->hotkey || !*b->hotkey) continue;
        if (parse_hotkey(b->hotkey, &mods, &vk)) {
            if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) continue; /* handled by the low-level hook */
            if (!RegisterHotKey(g_hwnd, HOTKEY_BIND_BASE + i, mods | MOD_NOREPEAT, vk)) {
                if (!failed) {
                    input_message_utf8(warning, 256, L"Клавиша %ls («%ls») занята или конфликтует", b->hotkey, b->name ? b->name : "бинд");
                }
                failed = 1;
            }
        }
    }
    if (failed) ui_set_status(warning);
}

void input_capture_hotkey(int target) {
    input_unregister_hotkeys();
    g_captureTarget = target;
    g_captureActive = 1;
}

static int send_paste(void) {
    INPUT in[4];
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_CONTROL;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = 'V';
    in[2].type = INPUT_KEYBOARD;
    in[2].ki.wVk = 'V';
    in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].type = INPUT_KEYBOARD;
    in[3].ki.wVk = VK_CONTROL;
    in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    return SendInput(4, in, sizeof(INPUT)) == 4;
}

static int send_backspaces(int count) {
    INPUT *in;
    int i, sent;
    if (count <= 0) return 1;
    if (count > 200) count = 200;
    in = (INPUT *)xmalloc(sizeof(INPUT) * count * 2);
    memset(in, 0, sizeof(INPUT) * count * 2);
    for (i = 0; i < count; i++) {
        in[i * 2].type = INPUT_KEYBOARD;
        in[i * 2].ki.wVk = VK_BACK;
        in[i * 2 + 1].type = INPUT_KEYBOARD;
        in[i * 2 + 1].ki.wVk = VK_BACK;
        in[i * 2 + 1].ki.dwFlags = KEYEVENTF_KEYUP;
    }
    sent = (int)SendInput(count * 2, in, sizeof(INPUT));
    free(in);
    return sent == count * 2;
}

static int send_vk(WORD vk) {
    INPUT in[2];
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = vk;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = vk;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    return SendInput(2, in, sizeof(INPUT)) == 2;
}

static int send_key_combo(const char *text) {
    UINT mods = 0, vk = 0;
    INPUT in[16];
    int n = 0;
    if (!parse_hotkey(text, &mods, &vk)) return 0;
    memset(in, 0, sizeof(in));
#define ADD_KEY(v, flags) do { in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = (v); in[n].ki.dwFlags = (flags); n++; } while (0)
    if (mods & MOD_CONTROL) ADD_KEY(VK_CONTROL, 0);
    if (mods & MOD_ALT) ADD_KEY(VK_MENU, 0);
    if (mods & MOD_SHIFT) ADD_KEY(VK_SHIFT, 0);
    if (mods & MOD_WIN) ADD_KEY(VK_LWIN, 0);
    ADD_KEY((WORD)vk, 0);
    ADD_KEY((WORD)vk, KEYEVENTF_KEYUP);
    if (mods & MOD_WIN) ADD_KEY(VK_LWIN, KEYEVENTF_KEYUP);
    if (mods & MOD_SHIFT) ADD_KEY(VK_SHIFT, KEYEVENTF_KEYUP);
    if (mods & MOD_ALT) ADD_KEY(VK_MENU, KEYEVENTF_KEYUP);
    if (mods & MOD_CONTROL) ADD_KEY(VK_CONTROL, KEYEVENTF_KEYUP);
#undef ADD_KEY
    return SendInput(n, in, sizeof(INPUT)) == (UINT)n;
}

typedef struct {
    UINT format;
    SIZE_T size;
    unsigned char *data;
} ClipItem;

typedef struct {
    ClipItem *items;
    int count;
    int had_formats;
    int opened;
} ClipboardBackup;

static int clipboard_format_is_gdi(UINT format) {
    if (format == CF_BITMAP || format == CF_METAFILEPICT || format == CF_PALETTE || format == CF_ENHMETAFILE) return 1;
    if (format == CF_DSPBITMAP || format == CF_DSPMETAFILEPICT || format == CF_DSPENHMETAFILE) return 1;
    if (format == CF_OWNERDISPLAY) return 1;
    if (format >= CF_PRIVATEFIRST && format <= CF_PRIVATELAST) return 1;
    if (format >= CF_GDIOBJFIRST && format <= CF_GDIOBJLAST) return 1;
    return 0;
}

static void clipboard_backup_init(ClipboardBackup *backup) {
    memset(backup, 0, sizeof(*backup));
}

static void clipboard_backup_free(ClipboardBackup *backup) {
    int i;
    for (i = 0; i < backup->count; i++) free(backup->items[i].data);
    free(backup->items);
    clipboard_backup_init(backup);
}

static void clipboard_backup_save(ClipboardBackup *backup) {
    UINT format = 0;
    int i;
    for (i = 0; i < 5; i++) {
        if (OpenClipboard(NULL)) break;
        Sleep(20);
    }
    if (i == 5) return;
    backup->opened = 1;
    while ((format = EnumClipboardFormats(format)) != 0) {
        HANDLE h;
        SIZE_T size;
        unsigned char *src;
        backup->had_formats = 1;
        if (clipboard_format_is_gdi(format)) continue;
        h = GetClipboardData(format);
        if (!h) continue;
        size = GlobalSize(h);
        if (!size) continue;
        src = (unsigned char *)GlobalLock(h);
        if (!src) continue;
        backup->items = (ClipItem *)xrealloc(backup->items, sizeof(ClipItem) * (backup->count + 1));
        backup->items[backup->count].format = format;
        backup->items[backup->count].size = size;
        backup->items[backup->count].data = (unsigned char *)xmalloc(size);
        memcpy(backup->items[backup->count].data, src, size);
        backup->count++;
        GlobalUnlock(h);
    }
    CloseClipboard();
}

static void clipboard_backup_restore(ClipboardBackup *backup) {
    int i;
    if (!backup->opened) return;
    if (backup->had_formats && backup->count == 0) return;
    for (i = 0; i < 5; i++) {
        if (OpenClipboard(NULL)) break;
        Sleep(20);
    }
    if (i == 5) return;
    EmptyClipboard();
    for (i = 0; i < backup->count; i++) {
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, backup->items[i].size);
        if (h) {
            void *dst = GlobalLock(h);
            if (dst) {
                memcpy(dst, backup->items[i].data, backup->items[i].size);
                GlobalUnlock(h);
                if (!SetClipboardData(backup->items[i].format, h)) GlobalFree(h);
            } else {
                GlobalFree(h);
            }
        }
    }
    CloseClipboard();
}

static int clipboard_set_text(const wchar_t *text) {
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL h;
    wchar_t *dst;
    int i;
    for (i = 0; i < 5; i++) {
        if (OpenClipboard(NULL)) break;
        Sleep(20);
    }
    if (i == 5) return 0;
    EmptyClipboard();
    h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!h) {
        CloseClipboard();
        return 0;
    }
    dst = (wchar_t *)GlobalLock(h);
    memcpy(dst, text, bytes);
    GlobalUnlock(h);
    if (!SetClipboardData(CF_UNICODETEXT, h)) {
        GlobalFree(h);
        CloseClipboard();
        return 0;
    }
    CloseClipboard();
    return 1;
}

static int clipboard_get_utf8(char **out) {
    wchar_t *text = NULL;
    HANDLE h;
    int i;
    *out = NULL;
    for (i = 0; i < 5; i++) {
        if (OpenClipboard(NULL)) break;
        Sleep(15);
    }
    if (i == 5) return 0;
    h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        wchar_t *src = (wchar_t *)GlobalLock(h);
        if (src) {
            size_t n = wcslen(src) + 1;
            text = (wchar_t *)xmalloc(n * sizeof(wchar_t));
            memcpy(text, src, n * sizeof(wchar_t));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    if (!text) return 0;
    *out = wide_to_utf8(text);
    free(text);
    return 1;
}

static void append_part(char **buffer, size_t *len, size_t *cap, const char *part) {
    size_t n = strlen(part);
    if (*len + n + 1 > *cap) {
        while (*len + n + 1 > *cap) *cap = *cap ? *cap * 2 : 256;
        *buffer = (char *)xrealloc(*buffer, *cap);
    }
    memcpy(*buffer + *len, part, n);
    *len += n;
    (*buffer)[*len] = 0;
}

static int token_is(const char *token, size_t len, const char *name) {
    size_t i;
    if (strlen(name) != len) return 0;
    for (i = 0; i < len; i++) {
        if (tolower((unsigned char)token[i]) != tolower((unsigned char)name[i])) return 0;
    }
    return 1;
}

static char *expand_placeholders(const char *value, int *missing_static) {
    size_t cap = strlen(value) + 128;
    size_t len = 0;
    char *out = (char *)xmalloc(cap);
    const char *p = value;
    out[0] = 0;
    *missing_static = 0;
    while (*p) {
        if (*p == '{') {
            const char *end = strchr(p + 1, '}');
            if (end) {
                size_t n = (size_t)(end - p - 1);
                char replacement[256];
                replacement[0] = 0;
                if (token_is(p + 1, n, "static") || token_is(p + 1, n, "static_id") || token_is(p + 1, n, "id")) {
                    char sid[64];
                    int conf = 0;
                    if (!scanner_get_last_id(sid, sizeof(sid), &conf) || !*sid) {
                        *missing_static = 1;
                        free(out);
                        return NULL;
                    }
                    strncpy(replacement, sid, sizeof(replacement) - 1);
                    replacement[sizeof(replacement) - 1] = 0;
                } else if (token_is(p + 1, n, "clipboard")) {
                    char *clip = NULL;
                    if (clipboard_get_utf8(&clip) && clip) {
                        append_part(&out, &len, &cap, clip);
                        free(clip);
                    }
                    p = end + 1;
                    continue;
                } else if (token_is(p + 1, n, "time") || token_is(p + 1, n, "date")) {
                    SYSTEMTIME st;
                    GetLocalTime(&st);
                    if (token_is(p + 1, n, "time")) {
                        _snprintf(replacement, sizeof(replacement), "%02d:%02d", st.wHour, st.wMinute);
                    } else {
                        _snprintf(replacement, sizeof(replacement), "%02d.%02d.%04d", st.wDay, st.wMonth, st.wYear);
                    }
                } else {
                    append_part(&out, &len, &cap, "{");
                    append_part(&out, &len, &cap, p + 1);
                    append_part(&out, &len, &cap, "}");
                    p = end + 1;
                    continue;
                }
                append_part(&out, &len, &cap, replacement);
                p = end + 1;
                continue;
            }
        }
        {
            char one[2] = {*p, 0};
            append_part(&out, &len, &cap, one);
        }
        p++;
    }
    return out;
}

static void send_tap_t(void) {
    send_vk('T');
}

static DWORD WINAPI exec_worker(LPVOID param) {
    ExecWorker *work = (ExecWorker *)param;
    Bind *b = &work->bind;
    char *expanded = NULL;
    wchar_t *value = NULL;
    int missing_static = 0;
    int restore_clipboard = work->restore_clipboard;
    ClipboardBackup backup;
    DWORD wait_result = g_execMutex ? WaitForSingleObject(g_execMutex, 3000) : WAIT_OBJECT_0;
    clipboard_backup_init(&backup);
    if (wait_result != WAIT_OBJECT_0 && wait_result != WAIT_ABANDONED) goto cleanup;

    if (b->type != ACTION_KEYS) {
        expanded = expand_placeholders(b->value ? b->value : "", &missing_static);
        if (missing_static) {
            post_ui_notification(
                L"Сначала захватите Static ID: зажмите клавишу сканера в GTA.",
                L"Static ID не захвачен",
                L"Зажмите клавишу сканера в GTA, затем повторите команду.");
            goto cleanup;
        }
        if (!expanded) goto cleanup;
        value = utf8_to_wide(expanded);
    }

    if (work->from_trigger) {
        if (!send_backspaces(work->erase_chars)) goto cleanup;
        Sleep(25);
    } else {
        if (b->type != ACTION_KEYS && b->open_chat) {
            send_tap_t();
            Sleep(120);
            g_chatMode = 1;
            g_reportMode = 0;
            g_cursorFree = 0;
        }
    }

    if (b->type == ACTION_KEYS) {
        send_key_combo(b->value ? b->value : "");
    } else {
        /* Кнопка overlay создаётся с WS_EX_NOACTIVATE: не переключаем
           foreground и не кликаем по игре, чтобы CEF не потерял поле
           активного обращения. Для обычных биндов это тоже безопасно:
           горячая клавиша уже пришла из активного окна GTA. */
        if (restore_clipboard) clipboard_backup_save(&backup);
        if (clipboard_set_text(value)) {
            Sleep(35);
            send_paste();
            Sleep(250);
        }
        if (restore_clipboard) clipboard_backup_restore(&backup);
    }

    if (work->from_trigger && (b->trigger_enter || work->force_enter)) {
        Sleep(60);
        send_vk(VK_RETURN);
        if (b->type != ACTION_KEYS) g_chatMode = 0;
    }
    if (!work->from_trigger && b->send_enter) {
        send_vk(VK_RETURN);
        if (b->type != ACTION_KEYS && b->open_chat) g_chatMode = 0;
    }

cleanup:
    if (g_execMutex && (wait_result == WAIT_OBJECT_0 || wait_result == WAIT_ABANDONED)) ReleaseMutex(g_execMutex);
    clipboard_backup_free(&backup);
    free(expanded);
    free(value);
    free(b->name);
    free(b->category);
    free(b->hotkey);
    free(b->value);
    free(b->triggers);
    free(work);
    return 0;
}

void input_execute_bind(int index) {
    Bind *src = config_bind_at(index);
    ExecWorker *work;
    HANDLE thread;
    int i;
    if (!src) return;
    work = (ExecWorker *)xmalloc(sizeof(ExecWorker));
    memset(work, 0, sizeof(ExecWorker));
    work->bind = *src;
    work->bind.name = xstrdup(src->name);
    work->bind.category = xstrdup(src->category);
    work->bind.hotkey = xstrdup(src->hotkey);
    work->bind.value = xstrdup(src->value);
    work->bind.triggers = NULL;
    for (i = 0; i < src->trigger_count; i++) {
        work->bind.triggers = (char **)xrealloc(work->bind.triggers, sizeof(char *) * (i + 1));
        work->bind.triggers[i] = xstrdup(src->triggers[i]);
    }
    work->bind.trigger_count = src->trigger_count;
    work->erase_chars = 0;
    work->from_trigger = 0;
    work->restore_clipboard = g_config.restore_clipboard;
    thread = CreateThread(NULL, 0, exec_worker, work, 0, NULL);
    if (thread) CloseHandle(thread);
    else free(work);
}

void input_execute_report_bind(int index) {
    Bind *src = config_bind_at(index);
    ExecWorker *work;
    HANDLE thread;
    HWND game;
    int i;
    if (!src || src->type != ACTION_TEXT) return;
    game = input_game_window();
    if (!game) return;
    work = (ExecWorker *)xmalloc(sizeof(ExecWorker));
    memset(work, 0, sizeof(ExecWorker));
    work->bind = *src;
    work->bind.name = xstrdup(src->name);
    work->bind.category = xstrdup(src->category);
    work->bind.hotkey = xstrdup(src->hotkey);
    work->bind.value = xstrdup(src->value);
    work->bind.triggers = NULL;
    for (i = 0; i < src->trigger_count; i++) {
        work->bind.triggers = (char **)xrealloc(work->bind.triggers, sizeof(char *) * (size_t)(i + 1));
        work->bind.triggers[i] = xstrdup(src->triggers[i]);
    }
    work->bind.trigger_count = src->trigger_count;
    work->bind.open_chat = 0;
    work->bind.send_enter = 0;
    work->bind.trigger_enter = 0;
    work->erase_chars = 0;
    work->from_trigger = 0;
    work->force_enter = 0;
    work->restore_clipboard = g_config.restore_clipboard;
    thread = CreateThread(NULL, 0, exec_worker, work, 0, NULL);
    if (thread) CloseHandle(thread);
    else free(work);
}

void input_execute_from_message(WPARAM wParam, LPARAM lParam) {
    ExecuteMessage *msg = (ExecuteMessage *)wParam;
    if (!msg) return;
    if (lParam) {
        Bind *src = config_bind_at(msg->bind_index);
        if (src) {
            ExecWorker *work = (ExecWorker *)xmalloc(sizeof(ExecWorker));
            int i;
            memset(work, 0, sizeof(ExecWorker));
            work->bind = *src;
            work->bind.name = xstrdup(src->name);
            work->bind.category = xstrdup(src->category);
            work->bind.hotkey = xstrdup(src->hotkey);
            work->bind.value = xstrdup(src->value);
            work->bind.triggers = NULL;
            for (i = 0; i < src->trigger_count; i++) {
                work->bind.triggers = (char **)xrealloc(work->bind.triggers, sizeof(char *) * (i + 1));
                work->bind.triggers[i] = xstrdup(src->triggers[i]);
            }
            work->bind.trigger_count = src->trigger_count;
            work->erase_chars = msg->erase_chars;
            work->from_trigger = 1;
            work->force_enter = msg->force_enter;
            work->restore_clipboard = g_config.restore_clipboard;
            {
                HANDLE thread = CreateThread(NULL, 0, exec_worker, work, 0, NULL);
                if (thread) CloseHandle(thread);
                else free(work);
            }
        }
    } else {
        input_execute_bind(msg->bind_index);
    }
    free(msg);
}

void input_init(void) {
    g_execMutex = CreateMutexW(NULL, FALSE, NULL);
    g_hook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard_proc, GetModuleHandleW(NULL), 0);
    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouse_proc, GetModuleHandleW(NULL), 0);
    if (!g_hook || !g_mouseHook) {
        ui_set_status(L"Не удалось установить клавиатурный hook: часть быстрых замен может не работать.");
    }
    input_register_hotkeys();
}

void input_shutdown(void) {
    input_unregister_hotkeys();
    if (g_hook) {
        UnhookWindowsHookEx(g_hook);
        g_hook = NULL;
    }
    if (g_mouseHook) {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = NULL;
    }
}
