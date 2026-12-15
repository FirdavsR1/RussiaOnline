#include "app.h"
#include <ctype.h>

typedef struct {
    int bind_index;
    int erase_chars;
    int force_enter;
    int chat_command;
} ExecuteMessage;

typedef struct {
    Bind bind;
    int erase_chars;
    int from_trigger;
    int force_enter;
    int chat_command;
    int restore_clipboard;
    int report_click;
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
/* Physical key state seen by the low-level hook. GetAsyncKeyState() alone is
   not reliable inside the hook while a captured modifier is being swallowed,
   so remember the key events ourselves as well. */
static BYTE g_physDown[256];
static BYTE g_swallowKeyUp[256];
static int g_adminPendingBind = -1;
static int g_adminPendingErase = 0;

typedef struct {
    int bind_index;
    UINT mods;
    UINT vk;
} CachedBindHotkey;

/* Кэш только ускоряет hook: он не является источником истины. Ревизия
   конфига меняется при каждом сохранении, поэтому после добавления или
   удаления кнопки обращения индексы обычных биндов не могут остаться
   привязанными к старым позициям. */
static CachedBindHotkey g_bindHotkeys[MAX_BINDS];
static int g_bindHotkeyCount = 0;
static UINT g_scannerMods = 0;
static UINT g_scannerVk = 0;
static int g_scannerValid = 0;
static unsigned long g_hotkeyCacheRevision = 0;
static int g_hotkeyCacheValid = 0;
static BYTE g_asyncDown[256];
static DWORD g_lastKeyEventTick[256];
static DWORD g_lastKeyboardHookTick = 0;
static DWORD g_hookMismatchSince = 0;
static DWORD g_lastHookRecover = 0;
static int g_hookRecoverPending = 0;
static volatile DWORD g_lastInjectedInputTick = 0;

static void cancel_admin_trigger(void) {
    g_adminPendingBind = -1;
    g_adminPendingErase = 0;
    if (g_hwnd) KillTimer(g_hwnd, 3);
}

static int parse_hotkey(const char *text, UINT *modifiers, UINT *vk);
static int format_key_name(UINT vk, char *out, size_t cap);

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

static void post_execute_message_ex(int index, int erase_chars, int from_trigger,
    int force_enter, int chat_command) {
    ExecuteMessage *msg = (ExecuteMessage *)xmalloc(sizeof(ExecuteMessage));
    msg->bind_index = index;
    msg->erase_chars = erase_chars;
    msg->force_enter = force_enter;
    msg->chat_command = chat_command;
    PostMessageW(g_hwnd, WM_APP_EXECUTE, (WPARAM)msg, from_trigger ? 1 : 0);
}

static void post_execute_message(int index, int erase_chars, int from_trigger, int force_enter) {
    post_execute_message_ex(index, erase_chars, from_trigger, force_enter, 0);
}

static void post_chat_command_message(int index, int erase_chars, int force_enter) {
    post_execute_message_ex(index, erase_chars, 1, force_enter, 1);
}

static int physical_key_down(UINT vk) {
    int async_down = (GetAsyncKeyState((int)vk) & 0x8000) != 0;
    if (vk < 256 && g_physDown[vk]) {
        /* Для поглощённой клавиши GetAsyncKeyState может показать
           отпускание, пока она физически ещё зажата (особенно при захвате
           сочетания). Доверяем состоянию hook. */
        if (g_swallowKeyUp[vk]) return 1;
        /* Hook мог пропустить отпускание (Alt+Tab, блокировка сеанса,
           зависший кадр игры). Не даём старому состоянию навсегда
           заблокировать модификаторы бинда. */
        if (!async_down) g_physDown[vk] = 0;
        else return 1;
    }
    return async_down;
}

static int physical_ctrl_down(void) {
    return physical_key_down(VK_CONTROL) || physical_key_down(VK_LCONTROL) || physical_key_down(VK_RCONTROL);
}

static int physical_alt_down(void) {
    return physical_key_down(VK_MENU) || physical_key_down(VK_LMENU) || physical_key_down(VK_RMENU);
}

static int physical_shift_down(void) {
    return physical_key_down(VK_SHIFT) || physical_key_down(VK_LSHIFT) || physical_key_down(VK_RSHIFT);
}

static int physical_win_down(void) {
    return physical_key_down(VK_LWIN) || physical_key_down(VK_RWIN);
}

static int hotkey_modifiers_state_match(UINT mods) {
    if (((mods & MOD_CONTROL) != 0) != (physical_ctrl_down() != 0)) return 0;
    if (((mods & MOD_ALT) != 0) != (physical_alt_down() != 0)) return 0;
    if (((mods & MOD_SHIFT) != 0) != (physical_shift_down() != 0)) return 0;
    if (((mods & MOD_WIN) != 0) != (physical_win_down() != 0)) return 0;
    return 1;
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
    if (hwnd && hwnd == g_lastGameHwnd && now - g_lastGameCheck < 50) {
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
        /* Потеря фокуса не меняет состояние открытых панелей. Пользователь
           может Alt+Tab в другую программу и вернуться: биндер и кнопки
           должны остаться ровно в том же состоянии. */
        if (g_hwnd && GetForegroundWindow() == g_hwnd) return L"ПАНЕЛЬ БИНДЕРА";
        if (g_reportMode) return L"ФОН · ОБРАЩЕНИЯ";
        if (g_chatMode) return L"ФОН · ЧАТ";
        if (g_cursorFree) return L"ФОН · КУРСОР";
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
        if (!b->enabled || b->is_answer) continue;
        /* check_triggers вызывается только из открытого чата, поэтому
           контекст горячей клавиши здесь не нужен. Чат-команда может
           запускать любой тип бинда, включая клавиши и цепочку. */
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
                    int force_enter = (b->type == ACTION_COMMAND) ? b->send_enter : 0;
                    clear_typed();
                    post_execute_message(i, len, 1, force_enter);
                    free(trigger);
                    return;
                }
            }
            free(trigger);
        }
    }
}

/* Точная чат-команда подтверждается Enter. В отличие от автозамены
   по пробелу, здесь команда должна занимать весь ввод. Сравниваем без
   хвостового пробела, поэтому .start и .start<пробел> одинаковы. */
static int chat_command_on_enter(int *erase_chars, int *force_enter) {
    int typed_len = g_typedLen;
    int i, j;
    while (typed_len > 0 && (g_typed[typed_len - 1] == L' ' || g_typed[typed_len - 1] == L'\t')) {
        typed_len--;
    }
    if (typed_len <= 0) return -1;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!b->enabled || b->is_answer) continue;
        for (j = 0; j < b->trigger_count; j++) {
            wchar_t *trigger = utf8_to_wide(b->triggers[j]);
            int len = (int)wcslen(trigger);
            int match = 1;
            int k;
            while (len > 0 && (trigger[len - 1] == L' ' || trigger[len - 1] == L'\t')) len--;
            if (len <= 0 || len != typed_len) {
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
                *erase_chars = g_typedLen;
                /* Старое поведение админ-команд: после подстановки
                   команда сразу отправляется. Для остальных биндов
                   используется настройка «Enter после отправки». */
                *force_enter = (b->type == ACTION_ADMIN_STATIC) ? 1 : 0;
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
        if (!b->enabled || b->type != ACTION_ADMIN_STATIC) continue;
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
    {
        Bind *b = config_bind_at(index);
        if (!b || !b->enabled) return;
    }
    /* Точное админ-сокращение уже подтверждено в открытом чате; контекст
       горячей клавиши для автозамены не проверяем. */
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
        if (g_hwnd) KillTimer(g_hwnd, 7);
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

    /* Modifier state must come from the hook's own physical key tracking:
       while capturing, the modifier keydown is swallowed before the main
       key arrives, and GetAsyncKeyState() may already report it as released. */
    if (physical_ctrl_down()) strcat(combo, "Ctrl+");
    if (physical_alt_down()) strcat(combo, "Alt+");
    if (physical_shift_down()) strcat(combo, "Shift+");
    if (physical_win_down()) strcat(combo, "Win+");

    /* При выключенном NumLock Windows присылает VK_END/VK_DOWN и т. п.
       Скан-код позволяет сохранить именно физическую клавишу Numpad. */
    if (!(k->flags & LLKHF_EXTENDED)) {
        static const BYTE scans[10] = {0x52, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49};
        int ni;
        for (ni = 0; ni < 10; ni++) {
            if ((BYTE)k->scanCode == scans[ni]) {
                sprintf(key, "Numpad%d", ni);
                goto key_ready;
            }
        }
        if ((BYTE)k->scanCode == 0x53) { strcpy(key, "NumpadDot"); goto key_ready; }
        if ((BYTE)k->scanCode == 0x4E) { strcpy(key, "NumpadAdd"); goto key_ready; }
        if ((BYTE)k->scanCode == 0x4A) { strcpy(key, "NumpadSub"); goto key_ready; }
        if ((BYTE)k->scanCode == 0x37) { strcpy(key, "NumpadMult"); goto key_ready; }
    }
    if ((k->flags & LLKHF_EXTENDED) && (BYTE)k->scanCode == 0x35) {
        strcpy(key, "NumpadDiv");
        goto key_ready;
    }

    if (!format_key_name(k->vkCode, key, sizeof(key))) {
        PostMessageW(g_hwnd, WM_APP_HOTKEY_CAPTURED, 0, target);
        g_captureActive = 0;
        g_captureTarget = 0;
        if (g_hwnd) KillTimer(g_hwnd, 7);
        input_register_hotkeys();
        return;
    }
key_ready:
    strcat(combo, key);
    {
        char normalized[128];
        if (input_normalize_hotkey(combo, normalized, sizeof(normalized))) {
            wcombo = utf8_to_wide(normalized);
        } else {
            wcombo = utf8_to_wide(combo);
        }
    }
    g_captureActive = 0;
    g_captureTarget = 0;
    if (g_hwnd) KillTimer(g_hwnd, 7);
    input_register_hotkeys();
    PostMessageW(g_hwnd, WM_APP_HOTKEY_CAPTURED, (WPARAM)wcombo, (LPARAM)target);
}

static int hotkey_modifiers_match(UINT mods) {
    return hotkey_modifiers_state_match(mods);
}

/* Numpad scan codes do not depend on NumLock. RegisterHotKey cannot distinguish
   NumLock-off Numpad from navigation keys, so Numpad binds are handled here. */
static int numpad_vk_from_scan(const KBDLLHOOKSTRUCT *k) {
    static const BYTE scans[10] = {0x52, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49};
    int i;
    if (!(k->flags & LLKHF_EXTENDED)) {
        for (i = 0; i < 10; i++) if (scans[i] == (BYTE)k->scanCode) return VK_NUMPAD0 + i;
        switch ((BYTE)k->scanCode) {
            case 0x53: return VK_DECIMAL;
            case 0x4E: return VK_ADD;
            case 0x4A: return VK_SUBTRACT;
            case 0x37: return VK_MULTIPLY;
            default: break;
        }
    } else if ((BYTE)k->scanCode == 0x35) {
        return VK_DIVIDE;
    }
    return 0;
}

static int mech_action_button_point(int x, int y) {
    HWND game = input_game_window();
    RECT client;
    POINT origin = {0, 0};
    int cw, ch;
    int left, top, right, bottom;
    if (!game || !IsWindow(game) || IsIconic(game)) return 0;
    if (!GetClientRect(game, &client) || !ClientToScreen(game, &origin)) return 0;
    cw = client.right - client.left;
    ch = client.bottom - client.top;
    if (cw < 640 || ch < 360) return 0;
    /* Область кнопок быстрых действий, обведённых на image-27:
       x=1125..1904, y=876..984 при 1920x1080. Привязываем её к правому
       нижнему углу, как игровой интерфейс, и немного расширяем. Жёлтая
       разметка — только ориентир, её цвет во время игры не проверяется. */
    left = origin.x + cw - 815 * ch / 1080;
    right = origin.x + cw - 4 * ch / 1080;
    top = origin.y + ch - 220 * ch / 1080;
    bottom = origin.y + ch - 80 * ch / 1080;
    return x >= left && x < right && y >= top && y < bottom;
}

static LRESULT CALLBACK mouse_proc(int code, WPARAM wParam, LPARAM lParam) {
    MSLLHOOKSTRUCT *m = (MSLLHOOKSTRUCT *)lParam;
    if (code == HC_ACTION && m && !(m->flags & LLMHF_INJECTED)) {
        if (wParam == WM_LBUTTONDOWN && input_is_game_active()) {
            clear_typed();
            /* MECH: закрываем только по кнопкам быстрых действий справа
               внизу. Обычный клик по обращениям панель не скрывает. */
            if (g_config.report.mode == REPORT_MODE_MECH
                && g_reportMode && !report_overlay_is_editing()
                && !report_overlay_is_button_point(m->pt.x, m->pt.y)
                && mech_action_button_point(m->pt.x, m->pt.y)) {
                g_reportMode = 0;
                g_chatMode = 0;
                clear_typed();
                report_overlay_hide();
            }
        }
    }
    return CallNextHookEx(g_mouseHook, code, wParam, lParam);
}

static int hotkey_vk_matches_key(const KBDLLHOOKSTRUCT *k, UINT vk) {
    if ((vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) || vk == VK_DECIMAL ||
        vk == VK_ADD || vk == VK_SUBTRACT || vk == VK_MULTIPLY || vk == VK_DIVIDE) {
        return numpad_vk_from_scan(k) == (int)vk;
    }
    return k->vkCode == vk;
}

static void refresh_hotkey_cache(int force) {
    int i;
    if (!force && g_hotkeyCacheValid && g_hotkeyCacheRevision == g_config.revision) return;
    g_hotkeyCacheValid = 1;
    g_hotkeyCacheRevision = g_config.revision;
    g_bindHotkeyCount = 0;
    g_scannerValid = parse_hotkey(g_config.scanner.hotkey, &g_scannerMods, &g_scannerVk);
    for (i = 0; i < g_config.bind_count && i < MAX_BINDS; i++) {
        Bind *b = &g_config.binds[i];
        UINT mods = 0, vk = 0;
        if (!b->enabled || b->is_answer || !b->hotkey || !*b->hotkey) continue;
        if (!parse_hotkey(b->hotkey, &mods, &vk)) continue;
        g_bindHotkeys[g_bindHotkeyCount].bind_index = i;
        g_bindHotkeys[g_bindHotkeyCount].mods = mods;
        g_bindHotkeys[g_bindHotkeyCount].vk = vk;
        g_bindHotkeyCount++;
    }
}

static int fallback_bind_from_key(const KBDLLHOOKSTRUCT *k) {
    int i;
    for (i = 0; i < g_bindHotkeyCount; i++) {
        Bind *b = &g_config.binds[g_bindHotkeys[i].bind_index];
        if (!b->enabled || b->is_answer) continue;
        if (!hotkey_vk_matches_key(k, g_bindHotkeys[i].vk)) continue;
        if (!hotkey_modifiers_match(g_bindHotkeys[i].mods)) continue;
        return g_bindHotkeys[i].bind_index;
    }
    return -1;
}

static int scanner_hotkey_match(const KBDLLHOOKSTRUCT *k) {
    if (!g_scannerValid) return 0;
    return hotkey_vk_matches_key(k, g_scannerVk) && hotkey_modifiers_match(g_scannerMods);
}

static int scanner_fallback_key(const KBDLLHOOKSTRUCT *k) {
    if (g_chatMode || g_reportMode || g_cursorFree) return 0;
    return scanner_hotkey_match(k);
}

static int is_cursor_free_key(const KBDLLHOOKSTRUCT *k) {
    /* ё / ` / ~ на основной клавиатуре, а также / — в игре они освобождают
       курсор. Numpad / имеет extended-флаг и сюда не попадает. */
    if (k->scanCode == 0x29) return 1;
    if (!(k->flags & LLKHF_EXTENDED) && (BYTE)k->scanCode == 0x35) return 1;
    return k->vkCode == VK_OEM_2;
}

static LRESULT CALLBACK keyboard_proc(int code, WPARAM wParam, LPARAM lParam) {
    KBDLLHOOKSTRUCT *k = (KBDLLHOOKSTRUCT *)lParam;
    int down;

    g_lastKeyboardHookTick = GetTickCount();
    if (code != HC_ACTION || !k) return CallNextHookEx(g_hook, code, wParam, lParam);
    if (k->flags & LLKHF_INJECTED) return CallNextHookEx(g_hook, code, wParam, lParam);

    down = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    if (k->vkCode < 256) {
        g_lastKeyEventTick[k->vkCode] = GetTickCount();
        /* Если keyup потерялся при Alt+Tab/блокировке, новый физический
           keydown всё равно обязан начать бинд заново. Повторы той же
           удерживаемой клавиши этот флаг не сбрасывают. */
        if (down && !g_physDown[k->vkCode]) {
            g_keyDown[k->vkCode] = 0;
            g_swallowKeyUp[k->vkCode] = 0;
        }
        g_physDown[k->vkCode] = down ? 1 : 0;
    }

    if (g_captureActive && down) {
        if (k->vkCode < 256) g_swallowKeyUp[k->vkCode] = 1;
        capture_key(k);
        return 1;
    }

    if (!down) {
        if (k->vkCode < 256) {
            g_keyDown[k->vkCode] = 0;
            /* Если keydown мы перехватили, парный keyup тоже должен быть
               поглощён. Иначе игра/Windows получают «отпускание» клавиши,
               нажатие которой не видели, и могут издавать системный beep. */
            if (g_swallowKeyUp[k->vkCode]) {
                g_swallowKeyUp[k->vkCode] = 0;
                return 1;
            }
        }
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    /* Резервное открытие: игра и некоторые оверлеи перехватывают RegisterHotKey.
       Низкоуровневый hook видит физическую клавишу даже в полноэкранной GTA. */
    {
        UINT toggleMods = 0, toggleVk = 0;
        if (parse_hotkey(g_config.toggle_hotkey, &toggleMods, &toggleVk)
            && hotkey_vk_matches_key(k, toggleVk) && hotkey_modifiers_match(toggleMods)) {
            if (k->vkCode < 256) g_swallowKeyUp[k->vkCode] = 1;
            if (key_is_down_once(k->vkCode)) PostMessageW(g_hwnd, WM_APP_TOGGLE, 0, 0);
            return 1;
        }
    }

    if (!input_is_game_active()) {
        /* Сбрасываем только буфер набираемого текста, но не открытые
           панели: Alt+Tab не должен ничего сворачивать. Клавиши в других
           программах не перехватываем: например, сканер на «3» не должен
           мешать печатать цифру в браузере. */
        if (scanner_hotkey_match(k) && key_is_down_once(k->vkCode)) {
            post_ui_notification(L"Сканер работает только в активном окне GTA.", L"Сканер", L"");
        }
        if (g_typedLen) {
            g_typedLen = 0;
            g_typed[0] = 0;
            cancel_admin_trigger();
        }
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (scanner_fallback_key(k)) {
        if (k->vkCode < 256) g_swallowKeyUp[k->vkCode] = 1;
        if (key_is_down_once(k->vkCode)) PostMessageW(g_hwnd, WM_HOTKEY, HOTKEY_SCAN_ID, 0);
        return 1;
    }

    {
        int bind = fallback_bind_from_key(k);
        if (bind >= 0 && input_can_execute_bind(bind)) {
            if (k->vkCode < 256) g_swallowKeyUp[k->vkCode] = 1;
            if (key_is_down_once(k->vkCode)) post_execute_message(bind, 0, 0, 0);
            return 1;
        }
    }

    if (k->vkCode == VK_ESCAPE) {
        if (key_is_down_once(k->vkCode)) reset_modes();
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (is_cursor_free_key(k) && !g_chatMode && !g_reportMode) {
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
                    int force_enter = 0;
                    int trigger_index = chat_command_on_enter(&erase_chars, &force_enter);
                    if (trigger_index >= 0) {
                        /* Служебная команда не должна уйти в игровой чат:
                           Enter проглатывается, а набранные символы
                           удаляются перед запуском бинда. */
                        clear_typed();
                        post_chat_command_message(trigger_index, erase_chars, force_enter);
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
        /* MECH: повторная 4 закрывает панель. В AUTO клавиша 4
           видимость не меняет — панель следует за окном обращений. */
        if (k->scanCode == 0x05) {
            if (g_config.report.mode == REPORT_MODE_MECH && key_is_down_once(k->vkCode)) {
                g_reportMode = 0;
                g_chatMode = 0;
                clear_typed();
                report_overlay_hide();
            }
            return CallNextHookEx(g_hook, code, wParam, lParam);
        }
        /* В обращениях работают только отдельные кнопки. Никаких дописей
           и автоподстановок по набранному тексту: всё уходит в поле игры. */
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (k->scanCode == 0x05) { /* 4 */
        if (key_is_down_once(k->vkCode) && g_config.report.mode == REPORT_MODE_MECH) {
            g_reportMode = 1;
            g_chatMode = 0;
            g_cursorFree = 0;
            clear_typed();
        }
        return CallNextHookEx(g_hook, code, wParam, lParam);
    }

    if (k->scanCode == 0x14) { /* physical T, also Russian Е */
        if (key_is_down_once(k->vkCode)) {
            g_chatMode = 1;
            g_reportMode = 0;
            g_cursorFree = 0;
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
    if (ascii_ieq(token, "CapsLock") || ascii_ieq(token, "Caps")) return VK_CAPITAL;
    if (ascii_ieq(token, "NumLock")) return VK_NUMLOCK;
    if (ascii_ieq(token, "ScrollLock")) return VK_SCROLL;
    if (ascii_ieq(token, "Plus") || ascii_ieq(token, "AddKey")) return VK_OEM_PLUS;
    if (ascii_ieq(token, "Minus") || ascii_ieq(token, "SubtractKey")) return VK_OEM_MINUS;
    if (ascii_ieq(token, "Comma")) return VK_OEM_COMMA;
    if (ascii_ieq(token, "Period") || ascii_ieq(token, "Dot")) return VK_OEM_PERIOD;
    if (ascii_ieq(token, "Slash") || ascii_ieq(token, "Question")) return VK_OEM_2;
    if (ascii_ieq(token, "Backslash")) return VK_OEM_5;
    if (ascii_ieq(token, "Semicolon")) return VK_OEM_1;
    if (ascii_ieq(token, "Quote")) return VK_OEM_7;
    if (ascii_ieq(token, "Backtick") || ascii_ieq(token, "Tilde")) return VK_OEM_3;
    if (ascii_ieq(token, "LeftBracket") || ascii_ieq(token, "LBracket")) return VK_OEM_4;
    if (ascii_ieq(token, "RightBracket") || ascii_ieq(token, "RBracket")) return VK_OEM_6;
    if (ascii_ieq(token, "OEM102")) return VK_OEM_102;
    if (_strnicmp(token, "Numpad", 6) == 0 && token[6] >= '0' && token[6] <= '9' && token[7] == 0) {
        return VK_NUMPAD0 + (token[6] - '0');
    }
    if (_strnicmp(token, "Num", 3) == 0 && token[3] >= '0' && token[3] <= '9' && token[4] == 0) {
        return VK_NUMPAD0 + (token[3] - '0');
    }
    if (ascii_ieq(token, "NumpadMult") || ascii_ieq(token, "Multiply")) return VK_MULTIPLY;
    if (ascii_ieq(token, "NumpadAdd") || ascii_ieq(token, "Add")) return VK_ADD;
    if (ascii_ieq(token, "NumpadSub") || ascii_ieq(token, "Subtract")) return VK_SUBTRACT;
    if (ascii_ieq(token, "NumpadDot") || ascii_ieq(token, "Decimal")) return VK_DECIMAL;
    if (ascii_ieq(token, "NumpadDiv") || ascii_ieq(token, "Divide")) return VK_DIVIDE;
    if (token[0] == 'F' || token[0] == 'f') {
        if (sscanf(token + 1, "%d", &n) == 1 && n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (strlen(token) == 1) {
        unsigned char c = (unsigned char)token[0];
        /* A–Z и 0–9 — это физические клавиши. VkKeyScanW зависит от
           текущей раскладки: на русской «Alt+E» мог не распознаться вовсе,
           хотя клавиша E в игре и в hook приходит как VK_E. */
        if (c >= 'a' && c <= 'z') return 'A' + (c - 'a');
        if (c >= 'A' && c <= 'Z') return c;
        if (c >= '0' && c <= '9') return c;
        {
            wchar_t *w = utf8_to_wide(token);
            SHORT vk = VkKeyScanW(w[0]);
            free(w);
            if (vk != -1) return LOBYTE(vk);
        }
    }
    return 0;
}

static int parse_hotkey(const char *text, UINT *modifiers, UINT *vk) {
    char copy[128];
    char *cursor;
    int key = 0;
    int key_seen = 0;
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
        if (*token) {
            if (ascii_ieq(token, "Ctrl") || ascii_ieq(token, "Control")) mods |= MOD_CONTROL;
            else if (ascii_ieq(token, "Alt")) mods |= MOD_ALT;
            else if (ascii_ieq(token, "Shift")) mods |= MOD_SHIFT;
            else if (ascii_ieq(token, "Win") || ascii_ieq(token, "Windows")) mods |= MOD_WIN;
            else {
                int parsed = parse_key_name(token);
                if (!parsed || key_seen) return 0;
                key = parsed;
                key_seen = 1;
            }
        }
        if (!next) break;
        cursor = next + 1;
    }
    if (!key) return 0;
    *modifiers = mods;
    *vk = (UINT)key;
    return 1;
}

static int format_key_name(UINT vk, char *out, size_t cap) {
    const char *name = NULL;
    char buf[32];
    if (!out || cap == 0) return 0;
    if (vk >= 'A' && vk <= 'Z') {
        buf[0] = (char)vk; buf[1] = 0; name = buf;
    } else if (vk >= '0' && vk <= '9') {
        buf[0] = (char)vk; buf[1] = 0; name = buf;
    } else if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        sprintf(buf, "Numpad%u", (unsigned)(vk - VK_NUMPAD0)); name = buf;
    } else if (vk >= VK_F1 && vk <= VK_F24) {
        sprintf(buf, "F%u", (unsigned)(vk - VK_F1 + 1)); name = buf;
    } else {
        switch (vk) {
            case VK_ESCAPE: name = "Esc"; break;
            case VK_RETURN: name = "Enter"; break;
            case VK_SPACE: name = "Space"; break;
            case VK_TAB: name = "Tab"; break;
            case VK_BACK: name = "Backspace"; break;
            case VK_INSERT: name = "Insert"; break;
            case VK_DELETE: name = "Delete"; break;
            case VK_HOME: name = "Home"; break;
            case VK_END: name = "End"; break;
            case VK_PRIOR: name = "PageUp"; break;
            case VK_NEXT: name = "PageDown"; break;
            case VK_LEFT: name = "Left"; break;
            case VK_RIGHT: name = "Right"; break;
            case VK_UP: name = "Up"; break;
            case VK_DOWN: name = "Down"; break;
            case VK_SNAPSHOT: name = "PrintScreen"; break;
            case VK_PAUSE: name = "Pause"; break;
            case VK_CAPITAL: name = "CapsLock"; break;
            case VK_NUMLOCK: name = "NumLock"; break;
            case VK_SCROLL: name = "ScrollLock"; break;
            case VK_OEM_PLUS: name = "Plus"; break;
            case VK_OEM_MINUS: name = "Minus"; break;
            case VK_OEM_COMMA: name = "Comma"; break;
            case VK_OEM_PERIOD: name = "Period"; break;
            case VK_OEM_1: name = "Semicolon"; break;
            case VK_OEM_2: name = "Slash"; break;
            case VK_OEM_3: name = "Backtick"; break;
            case VK_OEM_4: name = "LeftBracket"; break;
            case VK_OEM_5: name = "Backslash"; break;
            case VK_OEM_6: name = "RightBracket"; break;
            case VK_OEM_7: name = "Quote"; break;
            case VK_OEM_102: name = "OEM102"; break;
            case VK_MULTIPLY: name = "NumpadMult"; break;
            case VK_ADD: name = "NumpadAdd"; break;
            case VK_SUBTRACT: name = "NumpadSub"; break;
            case VK_DECIMAL: name = "NumpadDot"; break;
            case VK_DIVIDE: name = "NumpadDiv"; break;
            default: {
                wchar_t mapped = (wchar_t)MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR);
                char *utf8;
                if (!mapped || mapped < 0x20) return 0;
                utf8 = wide_to_utf8_n(&mapped, 1);
                if (!utf8 || !utf8[0] || utf8[1]) { free(utf8); return 0; }
                if (strlen(utf8) >= cap) { free(utf8); return 0; }
                strcpy(out, utf8);
                free(utf8);
                return 1;
            }
        }
    }
    if (strlen(name) >= cap) return 0;
    strcpy(out, name);
    return 1;
}

int input_normalize_hotkey(const char *text, char *out, size_t cap) {
    UINT mods = 0, vk = 0;
    char key[32];
    size_t used = 0;
    if (!out || cap == 0) return 0;
    out[0] = 0;
    if (!parse_hotkey(text, &mods, &vk) || !format_key_name(vk, key, sizeof(key))) return 0;
#define APPEND_PART(s) do {     size_t n_ = strlen(s);     if (used && used + 3 < cap) { strcpy(out + used, " + "); used += 3; }     if (used + n_ >= cap) return 0;     strcpy(out + used, s); used += n_; } while (0)
    if (mods & MOD_CONTROL) APPEND_PART("Ctrl");
    if (mods & MOD_ALT) APPEND_PART("Alt");
    if (mods & MOD_SHIFT) APPEND_PART("Shift");
    if (mods & MOD_WIN) APPEND_PART("Win");
    APPEND_PART(key);
#undef APPEND_PART
    return 1;
}

int input_hotkey_equal(const char *a, const char *b) {
    UINT am = 0, bm = 0, av = 0, bv = 0;
    if (!parse_hotkey(a, &am, &av) || !parse_hotkey(b, &bm, &bv)) return 0;
    return am == bm && av == bv;
}

int input_validate_hotkey(const char *text) {
    UINT mods = 0, vk = 0;
    return parse_hotkey(text, &mods, &vk);
}

static int hotkey_vk_is_down(UINT vk) {
    static const BYTE nav_for_numpad[10] = {
        VK_INSERT, VK_END, VK_DOWN, VK_NEXT, VK_LEFT,
        VK_CLEAR, VK_RIGHT, VK_HOME, VK_UP, VK_PRIOR
    };
    if (physical_key_down(vk)) return 1;
    /* При выключенном NumLock физическая клавиша Numpad приходит как
       навигационная. Проверяем оба варианта, чтобы удержание сканера
       не обрывалось после отпускания. */
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        BYTE nav = nav_for_numpad[vk - VK_NUMPAD0];
        return (GetAsyncKeyState(nav) & 0x8000) != 0 || g_keyDown[nav] != 0;
    }
    if (vk == VK_DECIMAL) return (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0 || g_keyDown[VK_DELETE];
    return 0;
}

int input_hotkey_is_down(const char *text) {
    UINT mods = 0, vk = 0;
    if (!parse_hotkey(text, &mods, &vk)) return 0;
    if (!hotkey_modifiers_match(mods)) return 0;
    return hotkey_vk_is_down(vk);
}

static void recover_input_hooks(void) {
    DWORD now = GetTickCount();
    int vk;
    if (now - g_lastHookRecover < 2000) return;
    g_lastHookRecover = now;
    g_hookRecoverPending = 0;
    g_hookMismatchSince = 0;
    if (g_hook) UnhookWindowsHookEx(g_hook);
    if (g_mouseHook) UnhookWindowsHookEx(g_mouseHook);
    g_hook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard_proc, GetModuleHandleW(NULL), 0);
    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouse_proc, GetModuleHandleW(NULL), 0);
    for (vk = 1; vk < 256; vk++) {
        int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        g_asyncDown[vk] = (BYTE)down;
        g_physDown[vk] = (BYTE)down;
        g_keyDown[vk] = down;
        g_swallowKeyUp[vk] = 0;
        g_lastKeyEventTick[vk] = now;
    }
    if (!g_hook || !g_mouseHook) {
        ui_set_status(L"Не удалось восстановить клавиатурный hook. Перезапустите Binder.");
    }
}

void input_set_report_window_state(int open) {
    static int last_open = -1;
    open = open ? 1 : 0;
    if (last_open != open) {
        /* Переход закрыто -> открыто: сбрасываем игровой/чат-контекст
           один раз. Если пользователь затем открыл чат поверх окна, не
           выключаем его повторной синхронизацией. */
        if (open) {
            g_chatMode = 0;
            g_cursorFree = 0;
            clear_typed();
        }
        last_open = open;
    }
    if (!open && g_reportMode) clear_typed();
    g_reportMode = open;
}

void input_tick(void) {
    int vk;
    int mismatch = 0;
    DWORD now = GetTickCount();
    int game_active;
    int recent_injected;
    /* Разбор конфига выполняется в таймере, а не внутри low-level hook:
       hook не должен зависеть от количества записей и времени парсинга. */
    refresh_hotkey_cache(0);
    game_active = input_is_game_active();
    recent_injected = now - g_lastInjectedInputTick < 350;
    /* Во время захвата сочетания поглощённые модификаторы специально
       живут по событиям hook: GetAsyncKeyState здесь не источник истины. */
    if (g_captureActive) return;
    /* Windows иногда не доставляет hook отпускание клавиши (Alt+Tab,
       блокировка, тяжёлый кадр игры). Сбрасываем только те состояния,
       которые противоречат физической клавиатуре. */
    for (vk = 1; vk < 256; vk++) {
        int async_down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        g_asyncDown[vk] = (BYTE)async_down;
        if (async_down != g_physDown[vk] && !g_swallowKeyUp[vk]) mismatch = 1;
        if (g_swallowKeyUp[vk]) {
            /* Поглощённая клавиша могла остаться зажатой. Если событий
               по ней давно не было, считаем отпускание потерянным. */
            if (now - g_lastKeyEventTick[vk] > 2000) {
                g_keyDown[vk] = 0;
                g_physDown[vk] = 0;
                g_swallowKeyUp[vk] = 0;
            }
            continue;
        }
        if (!async_down) {
            g_keyDown[vk] = 0;
            g_physDown[vk] = 0;
        }
    }
    /* Если Windows молча сняла low-level hook, состояние физической
       клавиатуры расходится с тем, что видел hook. Восстанавливаем его
       без участия пользователя; раньше это внешне лечилось только
       повторным сохранением биндов. Собственные SendInput-события не
       считаем признаком поломки: hook намеренно их пропускает. */
    if (game_active && !recent_injected) {
        if (mismatch) {
            if (!g_hookMismatchSince) g_hookMismatchSince = now;
            if (now - g_hookMismatchSince >= 120
                && now - g_lastKeyboardHookTick >= 120) {
                g_hookRecoverPending = 1;
            }
        } else {
            g_hookMismatchSince = 0;
        }
    } else {
        g_hookMismatchSince = 0;
    }
    if (g_hookRecoverPending) recover_input_hooks();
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
    refresh_hotkey_cache(1);
    if (!g_hwnd) return;
    input_unregister_hotkeys();
    if (parse_hotkey(g_config.toggle_hotkey, &mods, &vk)) {
        /* Открытие панели остаётся по-настоящему глобальным. Даже если
           Windows не даёт зарегистрировать клавишу, работают hook и опрос. */
        RegisterHotKey(g_hwnd, HOTKEY_TOGGLE_ID, mods | MOD_NOREPEAT, vk);
    }
    /* Сканер и бинды обрабатывает low-level hook только пока активна GTA.
       RegisterHotKey делает клавишу глобальной: например, назначенный на
       сканер «3» переставал печататься в браузере. Теперь вне игры все
       нажатия проходят в обычную программу без перехвата. Кэш hook
       перестраивается по ревизии конфига, поэтому повторное «Сохранить»
       не требуется для оживления клавиш после сдвига индексов. */
}

void input_capture_hotkey(int target) {
    input_unregister_hotkeys();
    g_captureTarget = target;
    g_captureActive = 1;
    /* Если пользователь передумал и ушёл в игру, не оставляем перехват
       клавиатуры навсегда. */
    if (g_hwnd) SetTimer(g_hwnd, 7, 10000, NULL);
}

static UINT send_input_tracked(UINT count, INPUT *inputs, int size) {
    g_lastInjectedInputTick = GetTickCount();
    return SendInput(count, inputs, size);
}

static int click_report_field(void) {
    HWND game = input_game_window();
    RECT client;
    POINT origin = {0, 0};
    INPUT in[2];
    int width, height, x, y;
    if (!game || !IsWindow(game) || !GetClientRect(game, &client)) return 0;
    if (!ClientToScreen(game, &origin)) return 0;
    width = client.right - client.left;
    height = client.bottom - client.top;
    if (width < 320 || height < 200) return 0;
    /* Поле ответа в F2 → Обращения: самая нижняя строка правой панели.
       Координаты считаются от клиентской области, поэтому одинаково
       работают в оконном и borderless-режиме и не зависят от DPI.
       По разметке игрового экрана 1920×1080 центр поля находится
       примерно на 96% высоты; прежние 77% попадали в блок выше. */
    x = origin.x + width * 79 / 100;
    y = origin.y + height * 96 / 100;
    if (!SetCursorPos(x, y)) return 0;
    Sleep(45);
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].type = INPUT_MOUSE;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    return send_input_tracked(2, in, sizeof(INPUT)) == 2;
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
    return send_input_tracked(4, in, sizeof(INPUT)) == 4;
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
    sent = (int)send_input_tracked(count * 2, in, sizeof(INPUT));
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
    return send_input_tracked(2, in, sizeof(INPUT)) == 2;
}

/* Игровой чат может опрашивать клавиатуру по кадрам. Мгновенная пара
   keydown/keyup иногда проходит между опросами, поэтому Enter отправляется
   скан-кодом и удерживается несколько кадров. */
static int send_enter_key(void) {
    INPUT in[2];
    WORD scan = (WORD)MapVirtualKeyW(VK_RETURN, MAPVK_VK_TO_VSC);
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wScan = scan;
    in[0].ki.dwFlags = KEYEVENTF_SCANCODE;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wScan = scan;
    in[1].ki.dwFlags = KEYEVENTF_SCANCODE | KEYEVENTF_KEYUP;
    if (send_input_tracked(1, &in[0], sizeof(INPUT)) != 1) return 0;
    Sleep(60);
    return send_input_tracked(1, &in[1], sizeof(INPUT)) == 1;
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
    return send_input_tracked(n, in, sizeof(INPUT)) == (UINT)n;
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

static void paste_wide_text(const wchar_t *text) {
    if (!text) return;
    if (clipboard_set_text(text)) {
        Sleep(35);
        send_paste();
        Sleep(180);
    }
}

static void open_chat_for_sequence(void) {
    if (g_chatMode) return;
    send_tap_t();
    Sleep(120);
    g_chatMode = 1;
    g_reportMode = 0;
    g_cursorFree = 0;
}

/* Цепочка: каждая непустая строка — отдельный шаг.
   @Ctrl+Alt+F1 — действие клавишами;
   /команда — команда в чат;
   обычный текст — сообщение в чат.
   Чат-шаги отправляются по очереди с Enter. */
static int execute_sequence(const char *value) {
    const char *cursor = value ? value : "";
    int steps = 0;
    while (*cursor) {
        const char *end = strchr(cursor, '\n');
        size_t len = end ? (size_t)(end - cursor) : strlen(cursor);
        char *line = (char *)xmalloc(len + 1);
        char *trim = line;
        size_t n;
        memcpy(line, cursor, len);
        line[len] = 0;
        while (*trim == ' ' || *trim == '\t' || *trim == '\r') trim++;
        n = strlen(trim);
        while (n && (trim[n - 1] == '\r' || trim[n - 1] == '\t' || trim[n - 1] == ' ')) trim[--n] = 0;
        if (*trim) {
            if (*trim == '@') {
                const char *combo = trim + 1;
                while (*combo == ' ' || *combo == '\t') combo++;
                if (input_validate_hotkey(combo)) {
                    send_key_combo(combo);
                    steps++;
                    Sleep(140);
                }
            } else {
                wchar_t *wide = utf8_to_wide(trim);
                open_chat_for_sequence();
                paste_wide_text(wide);
                free(wide);
                Sleep(60);
                send_enter_key();
                g_chatMode = 0;
                steps++;
                Sleep(180);
            }
        }
        free(line);
        if (!end) break;
        cursor = end + 1;
    }
    return steps > 0;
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

    if (b->type == ACTION_SEQUENCE) {
        if (!input_is_game_active()) goto cleanup;
        if (work->from_trigger) {
            /* Цепочка, вызванная чат-командой, сначала стирает служебный
               ввод, затем выполняется из игрового контекста — так же,
               как при запуске горячей клавишей. */
            if (!send_backspaces(work->erase_chars)) goto cleanup;
            Sleep(25);
            send_vk(VK_ESCAPE);
            Sleep(100);
            g_chatMode = 0;
            g_reportMode = 0;
            g_cursorFree = 0;
        }
        if (restore_clipboard) clipboard_backup_save(&backup);
        execute_sequence(expanded);
        if (restore_clipboard) clipboard_backup_restore(&backup);
        goto cleanup;
    }

    if (work->report_click) {
        /* Кнопка обращения не должна печатать вслепую: сначала фокус
           ставится в поле ответа, затем туда вставляется текст. Enter
           намеренно не отправляется — пользователь проверяет и отправляет. */
        if (b->type == ACTION_KEYS || !input_is_game_active()) goto cleanup;
        if (!click_report_field()) goto cleanup;
        Sleep(140);
    }

    if (work->from_trigger) {
        if (!send_backspaces(work->erase_chars)) goto cleanup;
        Sleep(25);
        if (b->type == ACTION_KEYS) {
            /* Команда с клавишами тоже должна сработать в игре, а не
               внутри открытой строки чата. */
            send_vk(VK_ESCAPE);
            Sleep(100);
            g_chatMode = 0;
            g_reportMode = 0;
            g_cursorFree = 0;
        }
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
        /* Окно биндера не активируется, поэтому после клика по кнопке
           фокус остаётся у игры. Для кнопки обращения перед этим явно
           поставлен клик в поле ответа; обычные бинды приходят из GTA. */
        if (restore_clipboard) clipboard_backup_save(&backup);
        if (clipboard_set_text(value)) {
            Sleep(35);
            send_paste();
            Sleep(250);
        }
        if (restore_clipboard) clipboard_backup_restore(&backup);
    }

    if (work->from_trigger && b->type != ACTION_KEYS && b->type != ACTION_SEQUENCE) {
        int do_enter = b->trigger_enter || work->force_enter;
        /* Чат-команда запускает тот же бинд: для неё действует настройка
           «Enter после отправки». Автозамены по пробелу сохраняют старое
           поведение и управляются только trigger_enter. */
        if (work->chat_command && b->send_enter) do_enter = 1;
        if (do_enter) {
            Sleep(60);
            send_enter_key();
            g_chatMode = 0;
        }
    }
    if (!work->from_trigger && b->send_enter) {
        /* После вставки даём полю применить текст и только затем
           удерживаем Enter, чтобы игра гарантированно увидела нажатие. */
        Sleep(120);
        send_enter_key();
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
    {
        int ti;
        for (ti = 0; ti < b->trigger_count; ti++) free(b->triggers[ti]);
    }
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
    if (!src || src->type == ACTION_KEYS) return;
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
    /* Галочка «Автоотправка» на панели обращений: обычный сценарий
       остаётся «клик → вставка», а при включённой настройке добавляется
       финальный Enter. */
    work->bind.send_enter = g_config.report.auto_send ? 1 : 0;
    work->bind.trigger_enter = 0;
    work->erase_chars = 0;
    work->from_trigger = 0;
    work->force_enter = 0;
    work->restore_clipboard = g_config.restore_clipboard;
    work->report_click = 1;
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
            work->chat_command = msg->chat_command;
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
