#include "app.h"

#define CLIENT_W 1120
#define CLIENT_H 720
#define TITLE_H 64
#define SIDEBAR_W 196
#define MAX_PAGE_CONTROLS 220

typedef struct {
    HWND hwnd;
    HWND edit;
    int done;
    int result;
    wchar_t value[512];
} PromptState;

static HFONT g_font = NULL;
static HFONT g_fontBold = NULL;
static HFONT g_fontSmall = NULL;
static HFONT g_fontHuge = NULL;
static HFONT g_fontMono = NULL;
static HFONT g_fontTitle = NULL;
static HFONT g_fontCaption = NULL;
static HBRUSH g_bgBrush = NULL;
static HBRUSH g_editBrush = NULL;
static HBRUSH g_panelBrush = NULL;
static HWND g_categories = NULL;
static HWND g_binds = NULL;
static HWND g_name = NULL;
static HWND g_category = NULL;
static HWND g_type = NULL;
static HWND g_context = NULL;
static HWND g_hotkey = NULL;
static HWND g_triggers = NULL;
static HWND g_value = NULL;
static HWND g_enabled = NULL;
static HWND g_openChat = NULL;
static HWND g_sendEnter = NULL;
static HWND g_status = NULL;
static HWND g_gameStatus = NULL;
static HWND g_toggleHotkey = NULL;
static HWND g_restoreClip = NULL;
static HWND g_captureBind = NULL;
static HWND g_captureToggle = NULL;
static HWND g_triggerEnter = NULL;
static HWND g_scanHotkey = NULL;
static HWND g_captureScan = NULL;
static HWND g_scanWidth = NULL;
static HWND g_scanHeight = NULL;
static HWND g_scanOffsetX = NULL;
static HWND g_scanOffsetY = NULL;
static HWND g_scanAutoCopy = NULL;
static HWND g_scanSound = NULL;
static HWND g_scanValue = NULL;
static HWND g_scanStatusLabel = NULL;
static HWND g_scanManual = NULL;
static HWND g_scanTemplate = NULL;
static HWND g_scanHistory = NULL;
static HWND g_settingsStatus = NULL;
static HWND g_pageControls[3][MAX_PAGE_CONTROLS];
static int g_pageCount[3];
static int g_buildingPage = -1;
static int g_currentPage = 0;
static int g_currentBind = -1;
static int g_refreshing = 0;
static int save_scanner_controls(void);
static int g_overGame = 0;
static int g_scaleDpi = 96;
static NOTIFYICONDATAW g_tray;
static int g_trayAdded = 0;
static UINT g_taskbarCreatedMsg = 0;
static int g_trayRetryTick = 0;
static int g_trayHintShown = 0;
static PromptState *g_prompt = NULL;
static HWND g_shade = NULL;
static HWND g_sidebarHotkey = NULL;
static DWORD g_lastToggleAt = 0;

static const COLORREF COLOR_BG = RGB(9, 13, 19);
static const COLORREF COLOR_PANEL = RGB(17, 24, 34);
static const COLORREF COLOR_PANEL_ALT = RGB(22, 31, 44);
static const COLORREF COLOR_EDIT = RGB(11, 17, 26);
static const COLORREF COLOR_TEXT = RGB(236, 242, 250);
static const COLORREF COLOR_MUTED = RGB(133, 151, 175);
static const COLORREF COLOR_ACCENT = RGB(82, 224, 166);
static const COLORREF COLOR_ACCENT_DARK = RGB(19, 55, 48);
static const COLORREF COLOR_BORDER = RGB(38, 52, 70);
static const COLORREF COLOR_BLUE = RGB(92, 150, 255);

static int scale_value(int v) {
    return (v * g_scaleDpi + 48) / 96;
}

static int sx(int v) { return scale_value(v); }

static HWND page_control(HWND hwnd) {
    if (hwnd && g_buildingPage >= 0 && g_buildingPage <= 2) {
        int n = g_pageCount[g_buildingPage];
        if (n < MAX_PAGE_CONTROLS) g_pageControls[g_buildingPage][n++] = hwnd;
        g_pageCount[g_buildingPage] = n;
    }
    return hwnd;
}

static void switch_page(int page) {
    int p, i;
    if (page < 0 || page > 2) return;
    g_currentPage = page;
    for (p = 0; p < 3; p++) {
        for (i = 0; i < g_pageCount[p]; i++) {
            if (g_pageControls[p][i]) ShowWindow(g_pageControls[p][i], p == page ? SW_SHOW : SW_HIDE);
        }
    }
    if (page == 1) ui_scan_updated();
    InvalidateRect(g_hwnd, NULL, TRUE);
}

static void set_font(HWND hwnd, HFONT font) {
    if (hwnd) SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
}

static HWND make_label(HWND parent, const wchar_t *text, int x, int y, int w, int h, HFONT font) {
    HWND hctl = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, sx(x), sx(y), sx(w), sx(h), parent, NULL, g_hInst, NULL);
    set_font(hctl, font ? font : g_font);
    return page_control(hctl);
}

static HWND make_button(HWND parent, const wchar_t *text, int id, int x, int y, int w, int h) {
    HWND hctl = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(hctl, g_font);
    return page_control(hctl);
}

static HWND make_edit(HWND parent, int id, int x, int y, int w, int h, int multiline) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
    HWND hctl;
    if (multiline) style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL;
    hctl = CreateWindowExW(0, L"EDIT", L"", style, sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(hctl, g_font);
    SendMessageW(hctl, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(sx(8), sx(8)));
    return page_control(hctl);
}

static HWND make_combo(HWND parent, int id, int x, int y, int w, int h) {
    HWND hctl = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | WS_VSCROLL,
        sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(hctl, g_font);
    SendMessageW(hctl, CB_SETITEMHEIGHT, (WPARAM)-1, sx(26));
    SendMessageW(hctl, CB_SETITEMHEIGHT, 0, sx(26));
    return page_control(hctl);
}

static HWND make_check(HWND parent, const wchar_t *text, int id, int x, int y, int w, int h) {
    HWND hctl = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_FLAT, sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(hctl, g_font);
    return page_control(hctl);
}

static wchar_t *get_text(HWND hwnd) {
    int len = GetWindowTextLengthW(hwnd);
    wchar_t *buf = (wchar_t *)xmalloc(((size_t)len + 1) * sizeof(wchar_t));
    GetWindowTextW(hwnd, buf, len + 1);
    return buf;
}

static void set_text_utf8(HWND hwnd, const char *text) {
    wchar_t *w = utf8_to_wide(text ? text : "");
    SetWindowTextW(hwnd, w);
    free(w);
}

static char *get_text_utf8(HWND hwnd) {
    wchar_t *w = get_text(hwnd);
    char *u = wide_to_utf8(w);
    free(w);
    return u;
}

static void combo_set_utf8(HWND combo, const char *text) {
    wchar_t *w = utf8_to_wide(text ? text : "");
    int count = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
    int i;
    for (i = 0; i < count; i++) {
        wchar_t buf[256];
        SendMessageW(combo, CB_GETLBTEXT, i, (LPARAM)buf);
        if (wcscmp(buf, w) == 0) {
            SendMessageW(combo, CB_SETCURSEL, i, 0);
            free(w);
            return;
        }
    }
    free(w);
}

static char *combo_get_utf8(HWND combo) {
    int sel = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    wchar_t buf[512];
    if (sel < 0) return xstrdup("");
    SendMessageW(combo, CB_GETLBTEXT, sel, (LPARAM)buf);
    return wide_to_utf8(buf);
}

static void refresh_category_combo(void) {
    int i;
    SendMessageW(g_category, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_config.category_count; i++) {
        wchar_t *w = utf8_to_wide(g_config.categories[i]);
        SendMessageW(g_category, CB_ADDSTRING, 0, (LPARAM)w);
        free(w);
    }
}

void ui_set_status(const wchar_t *text) {
    if (g_status) SetWindowTextW(g_status, text);
    if (g_scanStatusLabel && g_currentPage == 1) SetWindowTextW(g_scanStatusLabel, text);
    if (g_settingsStatus && g_currentPage == 2) SetWindowTextW(g_settingsStatus, text);
}

static void load_editor(int bindIndex);

void ui_refresh_binds(void) {
    LVITEMW item;
    int catSel = (int)SendMessageW(g_categories, LB_GETCURSEL, 0, 0);
    int i;
    int selected_row = -1;
    char *category = NULL;
    if (catSel >= 0 && catSel < g_config.category_count) category = g_config.categories[catSel];
    g_refreshing = 1;
    ListView_DeleteAllItems(g_binds);
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        wchar_t name[256];
        wchar_t detail[512];
        wchar_t *wname;
        wchar_t *wdetail;
        int row;
        if (category && (!b->category || strcmp(b->category, category) != 0)) continue;
        wname = utf8_to_wide(b->name ? b->name : "");
        if (b->hotkey && *b->hotkey) {
            char *tmp = NULL;
            if (b->trigger_count > 0) {
                size_t len = strlen(b->triggers[0]) + strlen(b->hotkey) + 8;
                tmp = (char *)xmalloc(len);
                _snprintf(tmp, len, "%s  ·  %s", b->triggers[0], b->hotkey);
                wdetail = utf8_to_wide(tmp);
                free(tmp);
            } else {
                wdetail = utf8_to_wide(b->hotkey);
            }
        } else if (b->trigger_count > 0) {
            int j;
            size_t len = 1;
            char *joined;
            for (j = 0; j < b->trigger_count; j++) len += strlen(b->triggers[j]) + 2;
            joined = (char *)xmalloc(len);
            joined[0] = 0;
            for (j = 0; j < b->trigger_count; j++) {
                if (j) strcat(joined, ", ");
                strcat(joined, b->triggers[j]);
            }
            wdetail = utf8_to_wide(joined);
            free(joined);
        } else {
            wdetail = utf8_to_wide("—");
        }
        wcsncpy(name, wname, 255);
        name[255] = 0;
        wcsncpy(detail, wdetail, 511);
        detail[511] = 0;
        free(wname);
        free(wdetail);
        memset(&item, 0, sizeof(item));
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = ListView_GetItemCount(g_binds);
        item.iSubItem = 0;
        item.pszText = name;
        item.lParam = (LPARAM)i;
        row = ListView_InsertItem(g_binds, &item);
        ListView_SetItemText(g_binds, row, 1, detail);
        if (i == g_currentBind) selected_row = row;
    }
    g_refreshing = 0;
    if (ListView_GetItemCount(g_binds) > 0) {
        LVITEMW selected;
        if (selected_row < 0) selected_row = 0;
        ListView_SetItemState(g_binds, selected_row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        memset(&selected, 0, sizeof(selected));
        selected.mask = LVIF_PARAM;
        selected.iItem = selected_row;
        if (ListView_GetItem(g_binds, &selected)) load_editor((int)selected.lParam);
    } else {
        load_editor(-1);
    }
}

static void set_editor_enabled(int enabled) {
    HWND controls[] = {g_name, g_category, g_type, g_context, g_hotkey, g_triggers, g_value, g_enabled, g_openChat, g_sendEnter, g_triggerEnter, g_captureBind, GetDlgItem(g_hwnd, IDC_INSERT_STATIC), GetDlgItem(g_hwnd, IDC_SAVE), GetDlgItem(g_hwnd, IDC_TEST)};
    int i;
    for (i = 0; i < (int)(sizeof(controls) / sizeof(controls[0])); i++) {
        if (controls[i]) EnableWindow(controls[i], enabled);
    }
}

static void load_editor(int bindIndex) {
    Bind *b = config_bind_at(bindIndex);
    int i;
    g_refreshing = 1;
    if (!b) {
        g_currentBind = -1;
        SetWindowTextW(g_name, L"");
        SetWindowTextW(g_hotkey, L"");
        SetWindowTextW(g_triggers, L"");
        SetWindowTextW(g_value, L"");
        SendMessageW(g_enabled, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g_openChat, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g_sendEnter, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g_triggerEnter, BM_SETCHECK, BST_UNCHECKED, 0);
        set_editor_enabled(0);
        g_refreshing = 0;
        return;
    }
    g_currentBind = bindIndex;
    set_editor_enabled(1);
    set_text_utf8(g_name, b->name);
    refresh_category_combo();
    combo_set_utf8(g_category, b->category);
    SendMessageW(g_type, CB_SETCURSEL, b->type >= 0 && b->type <= ACTION_ADMIN_STATIC ? b->type : 0, 0);
    SendMessageW(g_context, CB_SETCURSEL, b->context >= 0 && b->context <= 3 ? b->context : 0, 0);
    set_text_utf8(g_hotkey, b->hotkey);
    {
        size_t len = 1;
        char *joined;
        wchar_t *w;
        for (i = 0; i < b->trigger_count; i++) len += strlen(b->triggers[i]) + 2;
        joined = (char *)xmalloc(len);
        joined[0] = 0;
        for (i = 0; i < b->trigger_count; i++) {
            if (i) strcat(joined, "\r\n");
            strcat(joined, b->triggers[i]);
        }
        w = utf8_to_wide(joined);
        SetWindowTextW(g_triggers, w);
        free(w);
        free(joined);
    }
    set_text_utf8(g_value, b->value);
    SendMessageW(g_enabled, BM_SETCHECK, b->enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_openChat, BM_SETCHECK, b->open_chat ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_sendEnter, BM_SETCHECK, b->send_enter ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_triggerEnter, BM_SETCHECK, b->trigger_enter ? BST_CHECKED : BST_UNCHECKED, 0);
    g_refreshing = 0;
}

static void clear_triggers(Bind *b) {
    int i;
    for (i = 0; i < b->trigger_count; i++) free(b->triggers[i]);
    free(b->triggers);
    b->triggers = NULL;
    b->trigger_count = 0;
}

static void parse_trigger_edit(Bind *b) {
    wchar_t *w = get_text(g_triggers);
    char *u = wide_to_utf8(w);
    char *cursor = u;
    clear_triggers(b);
    while (*cursor && b->trigger_count < MAX_TRIGGERS) {
        char *line = cursor;
        char *next = strchr(cursor, '\n');
        size_t len;
        char *normalized;
        if (next) *next = 0;
        while (*line == ' ' || *line == '\t') line++;
        len = strlen(line);
        while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t' || line[len - 1] == '\r')) line[--len] = 0;
        if (!*line) {
            if (!next) break;
            cursor = next + 1;
            continue;
        }
        /* Для текстовых шаблонов пробел в конце обязателен: без него замена не работает. */
        normalized = (char *)xmalloc(len + 2);
        memcpy(normalized, line, len);
        normalized[len] = (b->type == ACTION_TEXT || b->type == ACTION_ADMIN_STATIC) ? ' ' : 0;
        normalized[len + 1] = 0;
        b->triggers = (char **)xrealloc(b->triggers, sizeof(char *) * (b->trigger_count + 1));
        b->triggers[b->trigger_count++] = normalized;
        if (!next) break;
        cursor = next + 1;
    }
    free(u);
    free(w);
}

static int save_current_bind(void) {
    Bind *b = config_bind_at(g_currentBind);
    char *name, *category, *hotkey, *value;
    int type, context;
    if (!b) return 0;
    name = get_text_utf8(g_name);
    category = combo_get_utf8(g_category);
    hotkey = get_text_utf8(g_hotkey);
    value = get_text_utf8(g_value);
    type = (int)SendMessageW(g_type, CB_GETCURSEL, 0, 0);
    context = (int)SendMessageW(g_context, CB_GETCURSEL, 0, 0);
    free(b->name);
    free(b->category);
    free(b->hotkey);
    free(b->value);
    b->name = name;
    b->category = category;
    b->hotkey = hotkey;
    b->value = value;
    b->type = type < 0 ? 0 : type;
    b->context = context < 0 ? 0 : context;
    b->only_reports = (b->context == 1);
    b->enabled = SendMessageW(g_enabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
    b->open_chat = SendMessageW(g_openChat, BM_GETCHECK, 0, 0) == BST_CHECKED;
    /* Админ-команда при ручной/тестовой вставке должна попадать в чат. */
    if (b->type == ACTION_ADMIN_STATIC) {
        b->open_chat = 1;
        SendMessageW(g_openChat, BM_SETCHECK, BST_CHECKED, 0);
    }
    b->send_enter = SendMessageW(g_sendEnter, BM_GETCHECK, 0, 0) == BST_CHECKED;
    b->trigger_enter = SendMessageW(g_triggerEnter, BM_GETCHECK, 0, 0) == BST_CHECKED;
    parse_trigger_edit(b);
    return 1;
}

static int has_static_token(const char *text) {
    const char *p = text;
    while (p && *p) {
        const char *end = strchr(p, '}');
        size_t n;
        if (*p != '{' || !end) {
            p++;
            continue;
        }
        n = (size_t)(end - p - 1);
        if ((n == 6 && _strnicmp(p + 1, "static", 6) == 0)
            || (n == 9 && _strnicmp(p + 1, "static_id", 9) == 0)
            || (n == 2 && _strnicmp(p + 1, "id", 2) == 0)) return 1;
        p = end + 1;
    }
    return 0;
}

static int utf8_ieq(const char *a, const char *b) {
    wchar_t *wa = utf8_to_wide(a ? a : "");
    wchar_t *wb = utf8_to_wide(b ? b : "");
    int equal = CompareStringOrdinal(wa, -1, wb, -1, TRUE) == CSTR_EQUAL;
    free(wa);
    free(wb);
    return equal;
}

static int contexts_overlap(int a, int b) {
    if (a == 0 || b == 0) return 1;
    return a == b;
}

static void validation_message(wchar_t *message, size_t cap, const wchar_t *fmt,
    const char *arg1, const char *arg2, const char *arg3) {
    wchar_t *a = utf8_to_wide(arg1 ? arg1 : "");
    wchar_t *b = utf8_to_wide(arg2 ? arg2 : "");
    wchar_t *c = utf8_to_wide(arg3 ? arg3 : "");
    _snwprintf(message, cap, fmt, a, b, c);
    free(a);
    free(b);
    free(c);
}

static int validation_check(wchar_t *message, size_t cap) {
    int i, j, k;
    if (g_config.toggle_hotkey && *g_config.toggle_hotkey && !input_validate_hotkey(g_config.toggle_hotkey)) {
        validation_message(message, cap, L"Не распознана клавиша открытия: %ls", g_config.toggle_hotkey, NULL, NULL);
        return 0;
    }
    if (!g_config.scanner.hotkey || !*g_config.scanner.hotkey || !input_validate_hotkey(g_config.scanner.hotkey)) {
        validation_message(message, cap, L"Не распознана клавиша сканера: %ls", g_config.scanner.hotkey ? g_config.scanner.hotkey : "", NULL, NULL);
        return 0;
    }
    if (g_config.toggle_hotkey && _stricmp(g_config.scanner.hotkey, g_config.toggle_hotkey) == 0) {
        validation_message(message, cap, L"Клавиша сканера %ls совпадает с клавишей открытия", g_config.scanner.hotkey, NULL, NULL);
        return 0;
    }
    if (g_config.scanner.width < 120 || g_config.scanner.height < 60) {
        _snwprintf(message, cap, L"Слишком маленькая область сканирования");
        return 0;
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (b->enabled && b->hotkey && *b->hotkey && g_config.toggle_hotkey && _stricmp(b->hotkey, g_config.toggle_hotkey) == 0) {
            validation_message(message, cap, L"Клавиша %ls уже используется для открытия биндера", b->hotkey, NULL, NULL);
            return 0;
        }
        if (b->enabled && b->hotkey && *b->hotkey && g_config.scanner.hotkey && _stricmp(b->hotkey, g_config.scanner.hotkey) == 0) {
            validation_message(message, cap, L"Клавиша %ls уже используется сканером Static ID", b->hotkey, NULL, NULL);
            return 0;
        }
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (b->hotkey && *b->hotkey && !input_validate_hotkey(b->hotkey)) {
            validation_message(message, cap, L"«%ls»: не распознана клавиша %ls", b->name ? b->name : "Бинд", b->hotkey, NULL);
            return 0;
        }
        if (b->enabled && b->type != ACTION_KEYS && (!b->value || !*b->value)) {
            validation_message(message, cap, L"«%ls»: пустой текст или команда", b->name ? b->name : "Бинд", NULL, NULL);
            return 0;
        }
        if (b->enabled && b->type == ACTION_KEYS && (!b->value || !*b->value || !input_validate_hotkey(b->value))) {
            validation_message(message, cap, L"«%ls»: укажите комбинацию клавиш, например Ctrl+Shift+F1", b->name ? b->name : "Бинд", NULL, NULL);
            return 0;
        }
        if (b->enabled && b->type == ACTION_ADMIN_STATIC && !has_static_token(b->value)) {
            validation_message(message, cap, L"«%ls»: в админ-шаблоне нужен плейсхолдер {static}", b->name ? b->name : "Бинд", NULL, NULL);
            return 0;
        }
        if (b->enabled && (b->type == ACTION_TEXT || b->type == ACTION_ADMIN_STATIC)) {
            int t;
            for (t = 0; t < b->trigger_count; t++) {
                size_t len = strlen(b->triggers[t]);
                if (len == 0 || (b->triggers[t][len - 1] != ' ' && b->triggers[t][len - 1] != '\t')) {
                    validation_message(message, cap, L"«%ls»: сокращение «%ls» не заканчивается пробелом",
                        b->name ? b->name : "Бинд", b->triggers[t], NULL);
                    return 0;
                }
            }
        }
        for (j = i + 1; j < g_config.bind_count; j++) {
            Bind *o = &g_config.binds[j];
            if (b->enabled && o->enabled && b->hotkey && o->hotkey && *b->hotkey && *o->hotkey && _stricmp(b->hotkey, o->hotkey) == 0) {
                validation_message(message, cap, L"Конфликт клавиши %ls: «%ls» и «%ls»", b->hotkey, b->name, o->name);
                return 0;
            }
            if (b->enabled && o->enabled
                && (b->type == ACTION_TEXT || b->type == ACTION_ADMIN_STATIC)
                && (o->type == ACTION_TEXT || o->type == ACTION_ADMIN_STATIC)
                && contexts_overlap(b->context, o->context)) {
                for (k = 0; k < b->trigger_count; k++) {
                    int m;
                    for (m = 0; m < o->trigger_count; m++) {
                        if (utf8_ieq(b->triggers[k], o->triggers[m])) {
                            validation_message(message, cap, L"Конфликт сокращения «%ls»: «%ls» и «%ls»",
                                b->triggers[k], b->name ? b->name : "Бинд", o->name ? o->name : "Бинд");
                            return 0;
                        }
                    }
                }
            }
        }
    }
    return 1;
}

static void save_all(void) {
    wchar_t message[512];
    char *toggle;
    if (!save_scanner_controls()) return;
    toggle = get_text_utf8(g_toggleHotkey);
    if (!*toggle || !input_validate_hotkey(toggle)) {
        ui_set_status(L"Укажите корректную клавишу открытия, например Alt+E");
        free(toggle);
        return;
    }
    save_current_bind();
    free(g_config.toggle_hotkey);
    g_config.toggle_hotkey = toggle;
    if (g_sidebarHotkey) set_text_utf8(g_sidebarHotkey, g_config.toggle_hotkey);
    g_config.restore_clipboard = SendMessageW(g_restoreClip, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (!validation_check(message, 512)) {
        ui_set_status(message);
        return;
    }
    if (!config_save()) {
        ui_set_status(L"Не удалось сохранить config.json");
        return;
    }
    ui_refresh_binds();
    ui_set_status(L"Сохранено. Проверки пройдены.");
    input_register_hotkeys();
}

static void add_bind_ui(void) {
    int cat = (int)SendMessageW(g_categories, LB_GETCURSEL, 0, 0);
    const char *category;
    int index;
    if (g_config.category_count == 0) {
        config_add_category("Свои бинды");
        ui_refresh_categories();
        SendMessageW(g_categories, LB_SETCURSEL, 0, 0);
        cat = 0;
    }
    category = (cat >= 0 && cat < g_config.category_count) ? g_config.categories[cat] : "";
    index = config_add_bind(category);
    if (index >= 0) {
        int i, row = 0;
        ui_refresh_binds();
        for (i = 0; i < ListView_GetItemCount(g_binds); i++) {
            LVITEMW item;
            memset(&item, 0, sizeof(item));
            item.mask = LVIF_PARAM;
            item.iItem = i;
            ListView_GetItem(g_binds, &item);
            if ((int)item.lParam == index) row = i;
        }
        ListView_SetItemState(g_binds, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        load_editor(index);
    }
}

static void delete_bind_ui(void) {
    if (g_currentBind < 0) return;
    if (MessageBoxW(g_hwnd, L"Удалить выбранный бинд?", L"Russia Online Binder", MB_YESNO | MB_ICONQUESTION) == IDYES) {
        config_delete_bind(g_currentBind);
        g_currentBind = -1;
        ui_refresh_binds();
    }
}

static LRESULT CALLBACK prompt_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) {
                GetWindowTextW(g_prompt->edit, g_prompt->value, 512);
                g_prompt->result = 1;
                g_prompt->done = 1;
                return 0;
            }
            if (LOWORD(wParam) == IDCANCEL) {
                g_prompt->done = 1;
                return 0;
            }
            break;
        case WM_CLOSE:
            g_prompt->done = 1;
            return 0;
        case WM_DESTROY:
            g_prompt->done = 1;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static int prompt_text(HWND parent, const wchar_t *title, const wchar_t *initial, wchar_t *out, size_t cap) {
    WNDCLASSW wc;
    PromptState state;
    MSG msg;
    RECT rc;
    int x, y;
    memset(&state, 0, sizeof(state));
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = prompt_proc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"ROBPromptWindow";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = g_panelBrush;
    RegisterClassW(&wc);
    GetWindowRect(parent, &rc);
    x = rc.left + ((rc.right - rc.left) - sx(430)) / 2;
    y = rc.top + ((rc.bottom - rc.top) - sx(150)) / 2;
    state.hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"ROBPromptWindow", title, WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, sx(430), sx(150), parent, NULL, g_hInst, NULL);
    state.edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", initial, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, sx(16), sx(48), sx(398), sx(30), state.hwnd, NULL, g_hInst, NULL);
    set_font(state.edit, g_font);
    {
        HWND ok = CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, sx(224), sx(94), sx(90), sx(30), state.hwnd, (HMENU)IDOK, g_hInst, NULL);
        HWND cancel = CreateWindowExW(0, L"BUTTON", L"Отмена", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, sx(322), sx(94), sx(90), sx(30), state.hwnd, (HMENU)IDCANCEL, g_hInst, NULL);
        set_font(ok, g_font);
        set_font(cancel, g_font);
    }
    g_prompt = &state;
    EnableWindow(parent, FALSE);
    ShowWindow(state.hwnd, SW_SHOW);
    SetFocus(state.edit);
    while (!state.done && GetMessageW(&msg, NULL, 0, 0)) {
        if (!IsDialogMessageW(state.hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
    DestroyWindow(state.hwnd);
    g_prompt = NULL;
    if (state.result) {
        wcsncpy(out, state.value, cap - 1);
        out[cap - 1] = 0;
        return 1;
    }
    return 0;
}

static void add_category_ui(void) {
    wchar_t name[256];
    char *u;
    if (!prompt_text(g_hwnd, L"Новая категория", L"", name, 256)) return;
    u = wide_to_utf8(name);
    if (*u) config_add_category(u);
    free(u);
    ui_refresh_categories();
}

static void rename_category_ui(void) {
    int sel = (int)SendMessageW(g_categories, LB_GETCURSEL, 0, 0);
    wchar_t name[256];
    wchar_t *w;
    char *u;
    if (sel < 0 || sel >= g_config.category_count) return;
    w = utf8_to_wide(g_config.categories[sel]);
    if (prompt_text(g_hwnd, L"Переименовать категорию", w, name, 256)) {
        u = wide_to_utf8(name);
        if (*u) config_rename_category(sel, u);
        free(u);
    }
    free(w);
    ui_refresh_categories();
}

static void delete_category_ui(void) {
    int sel = (int)SendMessageW(g_categories, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= g_config.category_count) return;
    if (MessageBoxW(g_hwnd, L"Удалить категорию и все её бинды?", L"Russia Online Binder", MB_YESNO | MB_ICONWARNING) == IDYES) {
        config_delete_category(sel);
        g_currentBind = -1;
        ui_refresh_categories();
    }
}

void ui_refresh_categories(void) {
    int i;
    int sel = (int)SendMessageW(g_categories, LB_GETCURSEL, 0, 0);
    SendMessageW(g_categories, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_config.category_count; i++) {
        wchar_t *w = utf8_to_wide(g_config.categories[i]);
        SendMessageW(g_categories, LB_ADDSTRING, 0, (LPARAM)w);
        free(w);
    }
    if (sel < 0 || sel >= g_config.category_count) sel = 0;
    if (g_config.category_count > 0) SendMessageW(g_categories, LB_SETCURSEL, sel, 0);
    refresh_category_combo();
    ui_refresh_binds();
}

static void refresh_scan_history(void) {
    int i;
    if (!g_scanHistory) return;
    SendMessageW(g_scanHistory, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_config.scanner.history_count; i++) {
        wchar_t *w = utf8_to_wide(g_config.scanner.history[i]);
        wchar_t line[160];
        _snwprintf(line, 160, L"%ls%ls", i == 0 ? L"●  " : L"    ", w);
        SendMessageW(g_scanHistory, LB_ADDSTRING, 0, (LPARAM)line);
        free(w);
    }
}

void ui_scan_updated(void) {
    char id[64] = "";
    int conf = 0;
    wchar_t value[128];
    int completed = scanner_consume_completion();
    if (scanner_get_last_id(id, sizeof(id), &conf) && *id) {
        wchar_t *w = utf8_to_wide(id);
        _snwprintf(value, 128, L"%ls", w);
        free(w);
    } else {
        wcscpy(value, L"—");
    }
    if (g_scanValue) SetWindowTextW(g_scanValue, value);
    if (g_scanStatusLabel) SetWindowTextW(g_scanStatusLabel, scanner_status_text());
    if (g_scanHistory && completed) refresh_scan_history();
    if (completed) {
        int ok = scanner_last_result_ok();
        if (ok) {
            int copied = 1;
            if (g_scanAutoCopy) g_config.scanner.auto_copy = SendMessageW(g_scanAutoCopy, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (g_scanSound) g_config.scanner.sound = SendMessageW(g_scanSound, BM_GETCHECK, 0, 0) == BST_CHECKED;
            config_save();
            if (g_config.scanner.auto_copy) copied = scanner_copy_last_id();
            if (g_config.scanner.sound) MessageBeep(MB_OK);
            {
                wchar_t message[192];
                if (copied) {
                    _snwprintf(message, 192, L"Static ID %ls захвачен. В чате введите !dm.", value);
                } else {
                    _snwprintf(message, 192, L"Static ID %ls захвачен, но буфер занят. Скопируйте ID из окна биндера.", value);
                }
                ui_tray_balloon(L"Static ID захвачен", message);
            }
            SetTimer(g_hwnd, 2, 1000, NULL);
        } else {
            SetTimer(g_hwnd, 2, 1800, NULL);
        }
    }
}

static int read_int_control(HWND hwnd, int fallback, int min_value, int max_value) {
    wchar_t *w = get_text(hwnd);
    int value = _wtoi(w);
    free(w);
    if (value < min_value) value = min_value;
    if (value > max_value) value = max_value;
    if (!value && fallback) return fallback;
    return value;
}

static int save_scanner_controls(void) {
    char *hotkey;
    if (!g_scanHotkey) return 1;
    hotkey = get_text_utf8(g_scanHotkey);
    if (!*hotkey || !input_validate_hotkey(hotkey)) {
        ui_set_status(L"Не распознана клавиша сканера. Пример: Ctrl+Alt+S");
        free(hotkey);
        return 0;
    }
    free(g_config.scanner.hotkey);
    g_config.scanner.hotkey = hotkey;
    g_config.scanner.width = read_int_control(g_scanWidth, 640, 120, 1800);
    g_config.scanner.height = read_int_control(g_scanHeight, 180, 60, 900);
    g_config.scanner.offset_x = read_int_control(g_scanOffsetX, 0, -1200, 1200);
    g_config.scanner.offset_y = read_int_control(g_scanOffsetY, 0, -800, 800);
    g_config.scanner.auto_copy = SendMessageW(g_scanAutoCopy, BM_GETCHECK, 0, 0) == BST_CHECKED;
    g_config.scanner.sound = SendMessageW(g_scanSound, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return 1;
}

static void load_settings_controls(void) {
    wchar_t number[32];
    set_text_utf8(g_toggleHotkey, g_config.toggle_hotkey);
    if (g_sidebarHotkey) set_text_utf8(g_sidebarHotkey, g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
    set_text_utf8(g_scanHotkey, g_config.scanner.hotkey);
    if (g_restoreClip) SendMessageW(g_restoreClip, BM_SETCHECK, g_config.restore_clipboard ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_scanAutoCopy) SendMessageW(g_scanAutoCopy, BM_SETCHECK, g_config.scanner.auto_copy ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_scanSound) SendMessageW(g_scanSound, BM_SETCHECK, g_config.scanner.sound ? BST_CHECKED : BST_UNCHECKED, 0);
    _snwprintf(number, 32, L"%d", g_config.scanner.width);
    SetWindowTextW(g_scanWidth, number);
    _snwprintf(number, 32, L"%d", g_config.scanner.height);
    SetWindowTextW(g_scanHeight, number);
    _snwprintf(number, 32, L"%d", g_config.scanner.offset_x);
    SetWindowTextW(g_scanOffsetX, number);
    _snwprintf(number, 32, L"%d", g_config.scanner.offset_y);
    SetWindowTextW(g_scanOffsetY, number);
}

static void select_bind_in_list(int bind_index) {
    int i;
    for (i = 0; i < g_config.category_count; i++) {
        if (strcmp(g_config.categories[i], "Админ · Static ID") == 0) {
            SendMessageW(g_categories, LB_SETCURSEL, i, 0);
            break;
        }
    }
    ui_refresh_binds();
    for (i = 0; i < ListView_GetItemCount(g_binds); i++) {
        LVITEMW item;
        memset(&item, 0, sizeof(item));
        item.mask = LVIF_PARAM;
        item.iItem = i;
        ListView_GetItem(g_binds, &item);
        if ((int)item.lParam == bind_index) {
            ListView_SetItemState(g_binds, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            load_editor(bind_index);
            break;
        }
    }
}

static void create_dm_from_template(void) {
    char *value = get_text_utf8(g_scanTemplate);
    int i, index = -1;
    if (!*value) {
        ui_set_status(L"Шаблон пуст. Пример: /ajail {static} 120 DM");
        free(value);
        return;
    }
    for (i = 0; i < g_config.category_count; i++) {
        if (strcmp(g_config.categories[i], "Админ · Static ID") == 0) break;
    }
    if (i == g_config.category_count) config_add_category("Админ · Static ID");
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        int t;
        for (t = 0; t < b->trigger_count; t++) {
            if (_stricmp(b->triggers[t], "!dm ") == 0 || _stricmp(b->triggers[t], "!dm") == 0) {
                index = i;
                break;
            }
        }
        if (index >= 0) break;
    }
    if (index < 0) {
        index = config_add_bind("Админ · Static ID");
        if (index >= 0) {
            Bind *b = config_bind_at(index);
            free(b->name);
            b->name = xstrdup("DM · быстрый шаблон");
            b->type = ACTION_ADMIN_STATIC;
            b->context = 0;
            b->open_chat = 1;
            b->send_enter = 0;
            b->trigger_enter = 0;
            clear_triggers(b);
            b->triggers = (char **)xrealloc(b->triggers, sizeof(char *) * 2);
            b->triggers[0] = xstrdup("!dm ");
            b->triggers[1] = xstrdup("!вь ");
            b->trigger_count = 2;
        }
    }
    if (index >= 0) {
        Bind *b = config_bind_at(index);
        free(b->value);
        b->value = xstrdup(value);
        b->type = ACTION_ADMIN_STATIC;
        b->context = 0;
        b->open_chat = 1;
        b->enabled = 1;
        config_save();
        ui_refresh_categories();
        select_bind_in_list(index);
        ui_set_status(L"Шаблон !dm сохранён. Теперь в чате введите !dm.");
        input_register_hotkeys();
    }
    free(value);
}

static int copy_config_to(const wchar_t *target) {
    wchar_t source[MAX_PATH];
    config_path(source, MAX_PATH);
    return CopyFileW(source, target, FALSE) != 0;
}

static void export_config_ui(void) {
    wchar_t path[MAX_PATH] = L"RussiaOnlineBinder-config.json";
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"JSON-настройки (*.json)\0*.json\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"json";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        if (!config_save() || !copy_config_to(path)) ui_set_status(L"Не удалось экспортировать настройки.");
        else ui_set_status(L"Настройки экспортированы.");
    }
}

static void import_config_ui(void) {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn;
    wchar_t target[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"JSON-настройки (*.json)\0*.json\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    config_path(target, MAX_PATH);
    if (!CopyFileW(path, target, FALSE)) {
        ui_set_status(L"Не удалось импортировать файл.");
        return;
    }
    scanner_shutdown();
    config_load();
    scanner_init();
    load_settings_controls();
    refresh_scan_history();
    ui_refresh_categories();
    ui_scan_updated();
    input_register_hotkeys();
    ui_set_status(L"Настройки импортированы.");
}

static void open_config_folder(void) {
    wchar_t path[MAX_PATH];
    wchar_t *slash;
    config_path(path, MAX_PATH);
    slash = wcsrchr(path, L'\\');
    if (slash) *slash = 0;
    ShellExecuteW(g_hwnd, L"open", path, NULL, NULL, SW_SHOW);
}

static void reset_config_ui(void) {
    if (MessageBoxW(g_hwnd, L"Сбросить все бинды, шаблоны и настройки сканера к значениям по умолчанию?", L"Russia Online Binder", MB_YESNO | MB_ICONWARNING) != IDYES) return;
    scanner_shutdown();
    config_defaults();
    config_save();
    scanner_init();
    load_settings_controls();
    refresh_scan_history();
    ui_refresh_categories();
    ui_scan_updated();
    input_register_hotkeys();
    ui_set_status(L"Настройки сброшены.");
}

static void add_tray(void) {
    if (g_trayAdded) return;
    memset(&g_tray, 0, sizeof(g_tray));
    g_tray.cbSize = sizeof(g_tray);
    g_tray.hWnd = g_hwnd;
    g_tray.uID = 1;
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    g_tray.uCallbackMessage = WM_APP_TRAY;
    g_tray.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    if (!g_tray.hIcon) g_tray.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcscpy(g_tray.szTip, L"Russia Online Binder v" APP_VERSION);
    if (Shell_NotifyIconW(NIM_ADD, &g_tray)) {
        g_trayAdded = 1;
        g_tray.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &g_tray);
    } else {
        g_trayAdded = 0;
    }
}

static void remove_tray(void) {
    if (g_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &g_tray);
        g_trayAdded = 0;
    }
}

void ui_tray_balloon(const wchar_t *title, const wchar_t *text) {
    if (!g_trayAdded) return;
    g_tray.uFlags = NIF_INFO;
    wcsncpy(g_tray.szInfoTitle, title, 63);
    g_tray.szInfoTitle[63] = 0;
    wcsncpy(g_tray.szInfo, text, 255);
    g_tray.szInfo[255] = 0;
    g_tray.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
}

static void show_tray_menu(void) {
    HMENU menu = CreatePopupMenu();
    POINT pt;
    wchar_t openLabel[160];
    AppendMenuW(menu, MF_STRING, 0, L"Russia Online Binder v" APP_VERSION);
    EnableMenuItem(menu, 0, MF_BYCOMMAND | MF_GRAYED);
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    {
        wchar_t *hotkey = utf8_to_wide(g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
        _snwprintf(openLabel, 160, L"Открыть / скрыть\t%ls", hotkey);
        free(hotkey);
    }
    AppendMenuW(menu, MF_STRING, 1, openLabel);
    AppendMenuW(menu, MF_STRING, 4, L"Копировать последний Static ID");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, 2, L"Выход");
    GetCursorPos(&pt);
    SetForegroundWindow(g_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, g_hwnd, NULL);
    DestroyMenu(menu);
}

static LRESULT CALLBACK shade_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void hide_game_shade(void) {
    if (g_shade && IsWindow(g_shade)) ShowWindow(g_shade, SW_HIDE);
}

static void show_game_shade(HWND game) {
    static int registered = 0;
    RECT rc;
    if (!game || !IsWindow(game)) {
        hide_game_shade();
        return;
    }
    if (!registered) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = shade_proc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = L"RussiaOnlineBinderShade";
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        RegisterClassW(&wc);
        registered = 1;
    }
    if (!g_shade || !IsWindow(g_shade)) {
        g_shade = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"RussiaOnlineBinderShade", L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
        if (!g_shade) return;
        SetLayeredWindowAttributes(g_shade, 0, 35, LWA_ALPHA);
    }
    if (!GetWindowRect(game, &rc)) return;
    SetWindowPos(g_shade, HWND_TOPMOST, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void ui_show(void) {
    HWND game = input_game_window();
    report_overlay_hide();
    int game_present = game && IsWindow(game);
    HMONITOR monitor = game_present ? MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST) : MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi;
    RECT rc;
    int w = sx(CLIENT_W);
    int h = sx(CLIENT_H);
    int x, y;
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(monitor, &mi);
    rc = mi.rcWork;
    if (w > rc.right - rc.left) w = rc.right - rc.left;
    if (h > rc.bottom - rc.top) h = rc.bottom - rc.top;
    if (game_present && GetWindowRect(game, &rc)) {
        x = rc.left + ((rc.right - rc.left) - w) / 2;
        y = rc.top + ((rc.bottom - rc.top) - h) / 2;
    } else {
        x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
        y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;
    }
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    g_overGame = game_present;
    if (game_present) show_game_shade(game);
    SetLayeredWindowAttributes(g_hwnd, 0, game_present ? 220 : 255, LWA_ALPHA);
    SetWindowPos(g_hwnd, game_present ? HWND_TOPMOST : HWND_NOTOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    ShowWindow(g_hwnd, SW_SHOW);
    SetForegroundWindow(g_hwnd);
    SetActiveWindow(g_hwnd);
}

void ui_hide(void) {
    HWND game = input_game_window();
    ShowWindow(g_hwnd, SW_HIDE);
    hide_game_shade();
    if (g_overGame && game && IsWindow(game)) {
        SetForegroundWindow(game);
    }
    g_overGame = 0;
    if (!g_trayHintShown) {
        ui_tray_balloon(L"Биндер остался в трее", L"Значок возле часов. Правый клик: открыть панель или полностью выйти.");
        g_trayHintShown = 1;
    }
}

void ui_toggle(void) {
    if (IsWindowVisible(g_hwnd)) ui_hide();
    else ui_show();
}

static void ui_toggle_guarded(void) {
    DWORD now = GetTickCount();
    if (now - g_lastToggleAt < 300) return;
    g_lastToggleAt = now;
    ui_toggle();
}

static void draw_button(const DRAWITEMSTRUCT *dis) {
    int id = (int)dis->CtlID;
    int is_nav = id == IDC_NAV_BINDS || id == IDC_NAV_SCAN || id == IDC_NAV_SETTINGS;
    int nav_active = (id == IDC_NAV_BINDS && g_currentPage == 0)
        || (id == IDC_NAV_SCAN && g_currentPage == 1)
        || (id == IDC_NAV_SETTINGS && g_currentPage == 2);
    int primary = id == IDC_SAVE || id == IDC_SAVE_SCAN || id == IDC_SAVE_SETTINGS || id == IDC_SCAN_CREATE_DM || id == IDC_SCAN_TEST;
    int danger = id == IDC_TRAY_EXIT || id == IDC_RESET_CONFIG || id == IDC_DEL_BIND || id == IDC_DEL_CAT;
    int pressed = (dis->itemState & ODS_SELECTED) != 0;
    int disabled = (dis->itemState & ODS_DISABLED) != 0;
    COLORREF bg = COLOR_PANEL_ALT;
    COLORREF border = COLOR_BORDER;
    COLORREF text_color = COLOR_TEXT;
    RECT rc = dis->rcItem;
    HBRUSH brush;
    HPEN pen;
    HGDIOBJ oldBrush, oldPen;
    wchar_t text[128];

    if (nav_active) {
        bg = COLOR_ACCENT_DARK;
        border = COLOR_ACCENT_DARK;
        text_color = RGB(193, 255, 227);
    } else if (primary) {
        bg = pressed ? RGB(63, 191, 143) : COLOR_ACCENT;
        border = bg;
        text_color = RGB(6, 28, 23);
    } else if (pressed) {
        bg = RGB(35, 49, 67);
    } else if (is_nav) {
        bg = COLOR_PANEL;
        border = COLOR_PANEL;
    }
    if (danger && !pressed) text_color = RGB(255, 139, 148);
    if (disabled) {
        bg = RGB(24, 31, 41);
        text_color = RGB(78, 92, 110);
    }
    brush = CreateSolidBrush(bg);
    pen = CreatePen(PS_SOLID, 1, border);
    oldBrush = SelectObject(dis->hDC, brush);
    oldPen = SelectObject(dis->hDC, pen);
    RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, sx(is_nav ? 10 : 8), sx(is_nav ? 10 : 8));
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    if (nav_active) {
        RECT bar = {rc.left + sx(2), rc.top + sx(10), rc.left + sx(5), rc.bottom - sx(10)};
        HBRUSH accent = CreateSolidBrush(COLOR_ACCENT);
        FillRect(dis->hDC, &bar, accent);
        DeleteObject(accent);
    }

    GetWindowTextW(dis->hwndItem, text, 128);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, text_color);
    SelectObject(dis->hDC, is_nav || primary ? g_fontBold : g_font);
    if (is_nav) {
        rc.left += sx(20);
        rc.right -= sx(8);
        DrawTextW(dis->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        DrawTextW(dis->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static HWND make_caption(HWND parent, const wchar_t *text, int x, int y, int w, int h) {
    return make_label(parent, text, x, y, w, h, g_fontCaption);
}

static void fill_round_rect(HDC dc, int x, int y, int r, int b, int radius, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, sx(x), sx(y), sx(r), sx(b), sx(radius), sx(radius));
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void draw_ui_text(HDC dc, const wchar_t *text, int x, int y, int r, int b, HFONT font, COLORREF color, UINT flags) {
    RECT rc = {sx(x), sx(y), sx(r), sx(b)};
    HGDIOBJ old = SelectObject(dc, font ? font : g_font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rc, flags);
    SelectObject(dc, old);
}

static void draw_combo_item(const DRAWITEMSTRUCT *dis) {
    wchar_t text[512];
    RECT rc = dis->rcItem;
    int field = (dis->itemState & ODS_COMBOBOXEDIT) != 0 || dis->itemID == (UINT)-1;
    int selected = (dis->itemState & ODS_SELECTED) != 0;
    COLORREF bg = field ? COLOR_EDIT : (selected ? COLOR_ACCENT_DARK : COLOR_PANEL_ALT);
    HBRUSH brush = CreateSolidBrush(bg);
    FillRect(dis->hDC, &rc, brush);
    DeleteObject(brush);

    text[0] = 0;
    if (dis->itemID == (UINT)-1) {
        int sel = (int)SendMessageW(dis->hwndItem, CB_GETCURSEL, 0, 0);
        if (sel >= 0) SendMessageW(dis->hwndItem, CB_GETLBTEXT, sel, (LPARAM)text);
    } else {
        SendMessageW(dis->hwndItem, CB_GETLBTEXT, dis->itemID, (LPARAM)text);
    }
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, field ? COLOR_TEXT : (selected ? RGB(196, 255, 230) : COLOR_TEXT));
    SelectObject(dis->hDC, g_font);
    rc.left += sx(10);
    rc.right -= sx(field ? 30 : 10);
    DrawTextW(dis->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (field) {
        RECT arrow = dis->rcItem;
        arrow.left = arrow.right - sx(26);
        SetTextColor(dis->hDC, COLOR_MUTED);
        DrawTextW(dis->hDC, L"▾", -1, &arrow, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void draw_listbox_item(const DRAWITEMSTRUCT *dis) {
    wchar_t text[512];
    RECT rc = dis->rcItem;
    int selected = (dis->itemState & ODS_SELECTED) != 0;
    HBRUSH bg = CreateSolidBrush(selected ? RGB(24, 53, 50) : COLOR_EDIT);
    FillRect(dis->hDC, &rc, bg);
    DeleteObject(bg);
    if (selected) {
        RECT bar = {rc.left, rc.top + sx(5), rc.left + sx(3), rc.bottom - sx(5)};
        HBRUSH accent = CreateSolidBrush(COLOR_ACCENT);
        FillRect(dis->hDC, &bar, accent);
        DeleteObject(accent);
    }
    if (dis->itemID == (UINT)-1) return;
    SendMessageW(dis->hwndItem, LB_GETTEXT, dis->itemID, (LPARAM)text);
    rc.left += sx(dis->CtlID == IDC_CATEGORIES ? 14 : 12);
    rc.right -= sx(8);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, selected ? RGB(196, 255, 230) : COLOR_TEXT);
    SelectObject(dis->hDC, dis->CtlID == IDC_SCAN_HISTORY ? g_fontMono : g_font);
    DrawTextW(dis->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void create_modern_ui(HWND hwnd) {
    LVCOLUMNW col;
    int i;

    /* Постоянная часть: фирменная панель, навигация и окно поверх игры. */
    g_buildingPage = -1;
    make_button(hwnd, L"Бинды", IDC_NAV_BINDS, 14, 112, 168, 42);
    make_button(hwnd, L"Static ID", IDC_NAV_SCAN, 14, 160, 168, 42);
    make_button(hwnd, L"Настройки", IDC_NAV_SETTINGS, 14, 208, 168, 42);
    g_sidebarHotkey = make_label(hwnd, L"Alt+E", 28, 638, 140, 28, g_fontBold);
    g_gameStatus = make_label(hwnd, L"● ВНЕ ИГРЫ", 754, 23, 206, 20, g_fontCaption);
    make_button(hwnd, L"—", IDC_HIDE, 1000, 16, 44, 32);
    make_button(hwnd, L"×", IDC_CLOSE, 1052, 16, 48, 32);

    /* Страница 0: библиотека биндов. */
    g_buildingPage = 0;
    make_label(hwnd, L"Библиотека биндов", 212, 74, 600, 30, g_fontTitle);
    make_caption(hwnd, L"КАТЕГОРИИ, СОКРАЩЕНИЯ И КЛАВИШИ · НАСТРОЙКА ПОД СЕБЯ", 214, 106, 720, 18);
    g_categories = page_control(CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
        sx(224), sx(180), sx(144), sx(388), hwnd, (HMENU)IDC_CATEGORIES, g_hInst, NULL));
    set_font(g_categories, g_font);
    SendMessageW(g_categories, LB_SETITEMHEIGHT, 0, sx(36));
    g_binds = page_control(CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER,
        sx(404), sx(180), sx(240), sx(388), hwnd, (HMENU)IDC_BINDS, g_hInst, NULL));
    set_font(g_binds, g_font);
    ListView_SetExtendedListViewStyle(g_binds, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    {
        HIMAGELIST rows = ImageList_Create(1, sx(36), ILC_COLOR32, 1, 1);
        if (rows) {
            ImageList_SetImageCount(rows, 1);
            ListView_SetImageList(g_binds, rows, LVSIL_SMALL);
        }
    }
    memset(&col, 0, sizeof(col));
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.cx = sx(126);
    col.pszText = L"Название";
    ListView_InsertColumn(g_binds, 0, &col);
    col.cx = sx(110);
    col.pszText = L"Сокращение / клавиша";
    ListView_InsertColumn(g_binds, 1, &col);
    make_button(hwnd, L"+", IDC_ADD_CAT, 224, 574, 42, 24);
    make_button(hwnd, L"Имя", IDC_REN_CAT, 272, 574, 70, 24);
    make_button(hwnd, L"×", IDC_DEL_CAT, 348, 574, 32, 24);
    make_button(hwnd, L"+  Добавить", IDC_ADD_BIND, 404, 574, 116, 24);
    make_button(hwnd, L"Удалить", IDC_DEL_BIND, 526, 574, 118, 24);
    make_caption(hwnd, L"КАТЕГОРИИ", 224, 152, 144, 18);
    make_caption(hwnd, L"БИНДЫ", 404, 152, 240, 18);

    make_caption(hwnd, L"РЕДАКТОР БИНДА", 684, 152, 350, 18);
    make_caption(hwnd, L"НАЗВАНИЕ", 684, 176, 404, 18);
    g_name = make_edit(hwnd, IDC_NAME, 684, 196, 404, 28, 0);
    make_caption(hwnd, L"КАТЕГОРИЯ", 684, 234, 404, 18);
    g_category = make_combo(hwnd, IDC_CATEGORY, 684, 254, 404, 180);
    make_caption(hwnd, L"ТИП ДЕЙСТВИЯ", 684, 292, 190, 18);
    make_caption(hwnd, L"КОНТЕКСТ", 886, 292, 202, 18);
    g_type = make_combo(hwnd, IDC_TYPE, 684, 312, 190, 180);
    g_context = make_combo(hwnd, IDC_CONTEXT, 886, 312, 202, 180);
    make_caption(hwnd, L"КЛАВИША-БИНД · НЕОБЯЗАТЕЛЬНО", 684, 350, 230, 18);
    g_hotkey = make_edit(hwnd, IDC_HOTKEY, 684, 370, 230, 28, 0);
    g_captureBind = make_button(hwnd, L"Назначить", IDC_CAPTURE_BIND, 924, 370, 164, 28);
    make_caption(hwnd, L"СОКРАЩЕНИЯ · ПО ОДНОМУ В СТРОКЕ", 684, 408, 404, 18);
    g_triggers = make_edit(hwnd, IDC_TRIGGERS, 684, 428, 404, 54, 1);
    make_caption(hwnd, L"ТЕКСТ / КОМАНДА / ШАБЛОН", 684, 490, 278, 18);
    make_button(hwnd, L"+ {static}", IDC_INSERT_STATIC, 970, 486, 118, 22);
    g_value = make_edit(hwnd, IDC_VALUE, 684, 510, 404, 80, 1);
    g_enabled = make_check(hwnd, L"Бинд включён", IDC_ENABLED, 684, 600, 190, 24);
    g_openChat = make_check(hwnd, L"Открывать чат", IDC_OPENCHAT, 884, 600, 204, 24);
    g_sendEnter = make_check(hwnd, L"Enter после вставки", IDC_SENDENTER, 684, 628, 202, 24);
    g_triggerEnter = make_check(hwnd, L"Enter после замены", IDC_TRIGGER_ENTER, 894, 628, 194, 24);
    make_button(hwnd, L"Проверить", IDC_TEST, 684, 660, 132, 28);
    make_button(hwnd, L"Сохранить и проверить", IDC_SAVE, 828, 660, 260, 28);
    g_status = make_label(hwnd, L"Настройки сохраняются автоматически в config.json.", 212, 620, 444, 32, g_fontSmall);
    make_label(hwnd, L"После 4: «Персонаж» и «Задания» — кнопки у своих разделов, остальные ответы — у раздела «Обращение».", 212, 654, 444, 28, g_fontSmall);
    make_label(hwnd, L"{static} — Static ID · {clipboard} — буфер · {time} / {date} — время и дата", 212, 686, 444, 26, g_fontSmall);

    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Текст / сообщение");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Игровая команда");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Комбинация клавиш");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Админ-команда со Static ID");
    SendMessageW(g_context, CB_ADDSTRING, 0, (LPARAM)L"Везде в игре");
    SendMessageW(g_context, CB_ADDSTRING, 0, (LPARAM)L"Только в обращениях");
    SendMessageW(g_context, CB_ADDSTRING, 0, (LPARAM)L"Только в чате");
    SendMessageW(g_context, CB_ADDSTRING, 0, (LPARAM)L"Вне чата и обращений");
    SendMessageW(g_type, CB_SETCURSEL, 0, 0);
    SendMessageW(g_context, CB_SETCURSEL, 0, 0);

    /* Страница 1: сканер и наказания. */
    g_buildingPage = 1;
    make_label(hwnd, L"Static ID и наказания", 212, 74, 650, 30, g_fontTitle);
    make_caption(hwnd, L"ЗАХВАТ ID С ЭКРАНА · ШАБЛОНЫ КОМАНД · ИСТОРИЯ", 214, 106, 720, 18);
    make_caption(hwnd, L"ПОСЛЕДНИЙ STATIC ID", 228, 152, 400, 18);
    g_scanValue = make_label(hwnd, L"—", 228, 176, 490, 50, g_fontHuge);
    g_scanStatusLabel = make_label(hwnd, L"Готов к сканированию", 228, 228, 490, 24, g_font);
    make_button(hwnd, L"Копировать ID", IDC_SCAN_COPY, 228, 272, 140, 28);
    make_button(hwnd, L"Очистить", IDC_SCAN_CLEAR, 376, 272, 150, 28);
    g_scanManual = make_edit(hwnd, IDC_SCAN_MANUAL, 540, 272, 90, 28, 0);
    make_button(hwnd, L"Применить", IDC_SCAN_USE_MANUAL, 636, 272, 86, 28);

    make_caption(hwnd, L"БЫСТРЫЙ СЦЕНАРИЙ", 766, 152, 320, 18);
    make_label(hwnd, L"1  Зажми клавишу сканера в GTA\n2  Наведи рамку на Static ID\n3  Отпусти клавишу\n4  В чате введи  !dm", 766, 182, 320, 92, g_font);
    make_button(hwnd, L"Проверить сканер", IDC_SCAN_TEST, 766, 282, 322, 30);

    make_caption(hwnd, L"НАСТРОЙКИ ЗАХВАТА", 228, 370, 480, 18);
    make_caption(hwnd, L"КЛАВИША · УДЕРЖИВАТЬ", 228, 398, 200, 18);
    g_scanHotkey = make_edit(hwnd, IDC_SCAN_HOTKEY, 228, 418, 200, 28, 0);
    g_captureScan = make_button(hwnd, L"Назначить", IDC_CAPTURE_SCAN, 436, 418, 160, 28);
    g_scanAutoCopy = make_check(hwnd, L"Копировать ID", IDC_SCAN_AUTOCOPY, 608, 422, 120, 24);
    make_caption(hwnd, L"ШИРИНА", 228, 462, 100, 18);
    make_caption(hwnd, L"ВЫСОТА", 344, 462, 100, 18);
    make_caption(hwnd, L"СДВИГ X", 460, 462, 100, 18);
    make_caption(hwnd, L"СДВИГ Y", 576, 462, 100, 18);
    g_scanWidth = make_edit(hwnd, IDC_SCAN_WIDTH, 228, 484, 100, 28, 0);
    g_scanHeight = make_edit(hwnd, IDC_SCAN_HEIGHT, 344, 484, 100, 28, 0);
    g_scanOffsetX = make_edit(hwnd, IDC_SCAN_OFFSET_X, 460, 484, 100, 28, 0);
    g_scanOffsetY = make_edit(hwnd, IDC_SCAN_OFFSET_Y, 576, 484, 100, 28, 0);
    g_scanSound = make_check(hwnd, L"Звук", IDC_SCAN_SOUND, 680, 488, 54, 24);
    make_button(hwnd, L"Сохранить", IDC_SAVE_SCAN, 228, 534, 154, 28);
    make_button(hwnd, L"Показать область", IDC_SCAN_PREVIEW, 392, 534, 150, 28);
    make_button(hwnd, L"Сканировать", IDC_SCAN_TEST, 552, 534, 170, 28);
    make_label(hwnd, L"Центральная рамка не закрывает игру. Настрой размер и смещение под свой интерфейс.", 228, 568, 490, 18, g_fontSmall);

    make_caption(hwnd, L"ИСТОРИЯ · ДВОЙНОЙ КЛИК — ВЫБРАТЬ", 766, 370, 322, 18);
    g_scanHistory = page_control(CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
        sx(766), sx(398), sx(322), sx(150), hwnd, (HMENU)IDC_SCAN_HISTORY, g_hInst, NULL));
    set_font(g_scanHistory, g_fontMono);
    SendMessageW(g_scanHistory, LB_SETITEMHEIGHT, 0, sx(30));
    make_label(hwnd, L"ID остаётся доступен для всех шаблонов как {static}.", 766, 556, 322, 28, g_fontSmall);

    make_caption(hwnd, L"БЫСТРЫЙ ШАБЛОН НАКАЗАНИЯ", 228, 612, 480, 18);
    g_scanTemplate = make_edit(hwnd, IDC_SCAN_TEMPLATE, 228, 636, 530, 28, 0);
    make_button(hwnd, L"Создать / обновить !dm", IDC_SCAN_CREATE_DM, 770, 636, 318, 28);
    make_button(hwnd, L"DM · 60", IDC_PRESET_DM60, 228, 674, 100, 24);
    make_button(hwnd, L"DM · 120", IDC_PRESET_DM120, 336, 674, 100, 24);
    make_button(hwnd, L"DM · 180", IDC_PRESET_DM180, 444, 674, 100, 24);
    make_button(hwnd, L"Только Static ID", IDC_PRESET_ID, 552, 674, 150, 24);

    /* Страница 2: настройки, переносимость и фоновый режим. */
    g_buildingPage = 2;
    make_label(hwnd, L"Настройки", 212, 74, 500, 30, g_fontTitle);
    make_caption(hwnd, L"КЛАВИШИ · БУФЕР ОБМЕНА · ДАННЫЕ · РАБОТА В ФОНЕ", 214, 106, 760, 18);
    make_caption(hwnd, L"ОСНОВНЫЕ", 228, 152, 400, 18);
    make_caption(hwnd, L"КЛАВИША ОТКРЫТИЯ ОКНА", 228, 184, 400, 18);
    g_toggleHotkey = make_edit(hwnd, IDC_TOGGLE_HOTKEY, 228, 206, 200, 28, 0);
    g_captureToggle = make_button(hwnd, L"Назначить", IDC_CAPTURE_TOGGLE, 438, 206, 206, 28);
    g_restoreClip = make_check(hwnd, L"Восстанавливать буфер обмена после вставки", IDC_RESTORE_CLIP, 228, 250, 416, 24);
    make_button(hwnd, L"Сохранить настройки", IDC_SAVE_SETTINGS, 228, 296, 210, 30);
    make_label(hwnd, L"Alt+E работает даже если Windows сообщает, что клавиша занята: есть резервный обработчик физической клавиши.", 228, 342, 398, 48, g_fontSmall);

    make_caption(hwnd, L"ФАЙЛ НАСТРОЕК", 672, 152, 412, 18);
    {
        wchar_t path[MAX_PATH];
        config_path(path, MAX_PATH);
        make_label(hwnd, path, 672, 184, 412, 40, g_fontSmall);
    }
    make_label(hwnd, L"Перенос биндов и настроек сканера на другой ПК через JSON. Автозапуск и синхронизация не используются.", 672, 234, 412, 42, g_fontSmall);
    make_button(hwnd, L"Экспорт настроек", IDC_EXPORT, 672, 290, 200, 28);
    make_button(hwnd, L"Импорт настроек", IDC_IMPORT, 884, 290, 200, 28);

    make_caption(hwnd, L"ОБСЛУЖИВАНИЕ", 228, 424, 850, 18);
    make_button(hwnd, L"Открыть папку настроек", IDC_OPEN_CONFIG, 228, 456, 230, 30);
    make_button(hwnd, L"Сбросить всё", IDC_RESET_CONFIG, 470, 456, 180, 30);
    make_label(hwnd, L"Если GTA запущена от администратора, биндер тоже нужно запустить от имени администратора.", 228, 506, 850, 24, g_fontSmall);
    g_settingsStatus = make_label(hwnd, L"", 228, 548, 850, 28, g_fontSmall);

    make_caption(hwnd, L"РАБОТА В ФОНЕ", 228, 616, 400, 18);
    make_label(hwnd, L"Кнопка × скрывает панель, но не завершает биндер. Полный выход — правый клик по значку в трее → «Выход».", 228, 642, 570, 44, g_fontSmall);
    make_button(hwnd, L"Свернуть в трей", IDC_HIDE, 820, 636, 126, 30);
    make_button(hwnd, L"Выйти полностью", IDC_TRAY_EXIT, 958, 636, 130, 30);

    load_settings_controls();
    {
        wchar_t initialStatus[192];
        wchar_t *hotkey = utf8_to_wide(g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
        _snwprintf(initialStatus, 192, L"%ls — открыть/скрыть. Настройки сохраняются в config.json.", hotkey);
        free(hotkey);
        SetWindowTextW(g_status, initialStatus);
    }
    set_text_utf8(g_scanTemplate, "/ajail {static} 120 DM");
    refresh_scan_history();
    ListView_SetBkColor(g_binds, COLOR_EDIT);
    ListView_SetTextBkColor(g_binds, COLOR_EDIT);
    ListView_SetTextColor(g_binds, COLOR_TEXT);
    add_tray();
    report_overlay_init();
    ui_refresh_categories();
    ui_scan_updated();
    switch_page(0);
    g_buildingPage = -1;
    SetTimer(hwnd, 1, 500, NULL);
    SetTimer(hwnd, 4, 50, NULL);
    (void)i;
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_taskbarCreatedMsg && msg == g_taskbarCreatedMsg) {
        g_trayAdded = 0;
        add_tray();
        return 0;
    }
    switch (msg) {
        case WM_CREATE:
            create_modern_ui(hwnd);
            return 0;
        case WM_TIMER:
            if (wParam == 1) {
                const wchar_t *mode = input_game_mode();
                HWND game = input_game_window();
                int game_present = game && IsWindow(game);
                if (g_overGame && IsWindowVisible(hwnd) && !input_is_game_active()) {
                    HWND fg = GetForegroundWindow();
                    if (fg != hwnd) {
                        g_overGame = 0;
                        ShowWindow(hwnd, SW_HIDE);
                        hide_game_shade();
                    }
                }
                if (g_gameStatus) {
                    const wchar_t *shown = (game_present && IsWindowVisible(hwnd)) ? L"ИГРА · ПАНЕЛЬ" : mode;
                    wchar_t status[128];
                    _snwprintf(status, 128, L"● %ls", shown);
                    SetWindowTextW(g_gameStatus, status);
                }
                if (!g_trayAdded) {
                    g_trayRetryTick++;
                    if (g_trayRetryTick >= 4) {
                        g_trayRetryTick = 0;
                        add_tray();
                    }
                } else {
                    g_trayRetryTick = 0;
                    _snwprintf(g_tray.szTip, 128, L"Russia Online Binder v" APP_VERSION L" · %ls", mode);
                    g_tray.uFlags = NIF_TIP | NIF_SHOWTIP;
                    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
                    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
                }
            }
            if (wParam == 2) {
                KillTimer(hwnd, 2);
                scanner_hide_overlay();
            }
            if (wParam == 4) {
                /* Третий независимый путь открытия: работает даже если hook или
                   RegisterHotKey были заблокированы игрой/другим overlay. */
                static int was_down = 0;
                int is_down = input_hotkey_is_down(g_config.toggle_hotkey);
                if (!g_captureActive && is_down && !was_down) ui_toggle_guarded();
                was_down = is_down;
                report_overlay_sync(g_reportMode && !g_chatMode && !g_cursorFree
                    && !IsWindowVisible(hwnd) && input_is_game_active());
            }
            if (wParam == 3) {
                KillTimer(hwnd, 3);
                input_admin_trigger_timer();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case 1: /* tray: open/hide */
                    ui_toggle();
                    return 0;
                case 2: /* tray: exit */
                    DestroyWindow(hwnd);
                    return 0;
                case 4: /* tray: copy static id */
                    if (scanner_copy_last_id()) ui_tray_balloon(L"Static ID", L"Последний Static ID скопирован в буфер.");
                    else ui_tray_balloon(L"Static ID", L"Сначала захватите Static ID в GTA.");
                    return 0;
                case IDC_HIDE:
                    ui_hide();
                    return 0;
                case IDC_CLOSE:
                    ui_hide();
                    return 0;
                case IDC_NAV_BINDS:
                    switch_page(0);
                    return 0;
                case IDC_NAV_SCAN:
                    switch_page(1);
                    return 0;
                case IDC_NAV_SETTINGS:
                    switch_page(2);
                    return 0;
                case IDC_SCAN_COPY:
                    if (scanner_copy_last_id()) ui_set_status(L"Static ID скопирован в буфер.");
                    else ui_set_status(L"Сначала захватите Static ID.");
                    return 0;
                case IDC_SCAN_CLEAR:
                    scanner_clear_history();
                    refresh_scan_history();
                    config_save();
                    ui_scan_updated();
                    ui_set_status(L"История сканирований очищена.");
                    return 0;
                case IDC_SCAN_USE_MANUAL: {
                    char *id = get_text_utf8(g_scanManual);
                    size_t i;
                    int valid = *id != 0;
                    for (i = 0; id[i]; i++) {
                        if (id[i] < '0' || id[i] > '9') valid = 0;
                    }
                    if (!valid) {
                        ui_set_status(L"Введите числовой Static ID вручную.");
                    } else {
                        scanner_set_last_id(id, 100);
                        config_save();
                        refresh_scan_history();
                        ui_scan_updated();
                        ui_set_status(L"Static ID задан вручную и готов к подстановке.");
                    }
                    free(id);
                    return 0;
                }
                case IDC_SCAN_TEST: {
                    HWND game;
                    if (!save_scanner_controls()) return 0;
                    config_save();
                    game = input_game_window();
                    if (!game) {
                        ui_set_status(L"Окно GTA не найдено. Откройте игру и повторите.");
                        return 0;
                    }
                    ui_hide();
                    SetForegroundWindow(game);
                    Sleep(350);
                    scanner_scan_once();
                    return 0;
                }
                case IDC_SCAN_PREVIEW: {
                    HWND game;
                    if (!save_scanner_controls()) return 0;
                    config_save();
                    game = input_game_window();
                    if (!game) {
                        ui_set_status(L"Окно GTA не найдено. Откройте игру и повторите.");
                        return 0;
                    }
                    ui_hide();
                    SetForegroundWindow(game);
                    Sleep(350);
                    scanner_show_preview();
                    return 0;
                }
                case IDC_SCAN_CREATE_DM:
                    create_dm_from_template();
                    return 0;
                case IDC_PRESET_DM60:
                    set_text_utf8(g_scanTemplate, "/ajail {static} 60 DM");
                    return 0;
                case IDC_PRESET_DM120:
                    set_text_utf8(g_scanTemplate, "/ajail {static} 120 DM");
                    return 0;
                case IDC_PRESET_DM180:
                    set_text_utf8(g_scanTemplate, "/ajail {static} 180 DM");
                    return 0;
                case IDC_PRESET_ID:
                    set_text_utf8(g_scanTemplate, "{static}");
                    return 0;
                case IDC_INSERT_STATIC: {
                    char *value = get_text_utf8(g_value);
                    size_t len = strlen(value);
                    char *next = (char *)xmalloc(len + 12);
                    strcpy(next, value);
                    if (len && value[len - 1] != ' ') strcat(next, " ");
                    strcat(next, "{static}");
                    set_text_utf8(g_value, next);
                    free(next);
                    free(value);
                    return 0;
                }
                case IDC_EXPORT:
                    export_config_ui();
                    return 0;
                case IDC_IMPORT:
                    import_config_ui();
                    return 0;
                case IDC_OPEN_CONFIG:
                    open_config_folder();
                    return 0;
                case IDC_RESET_CONFIG:
                    reset_config_ui();
                    return 0;
                case IDC_SCAN_HISTORY:
                    if (HIWORD(wParam) == LBN_DBLCLK) {
                        int sel = (int)SendMessageW(g_scanHistory, LB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < g_config.scanner.history_count) {
                            scanner_set_last_id(g_config.scanner.history[sel], 100);
                            config_save();
                            refresh_scan_history();
                            ui_scan_updated();
                            ui_set_status(L"Static ID выбран из истории.");
                        }
                    }
                    return 0;
                case IDC_ADD_BIND:
                    add_bind_ui();
                    return 0;
                case IDC_DEL_BIND:
                    delete_bind_ui();
                    return 0;
                case IDC_ADD_CAT:
                    add_category_ui();
                    return 0;
                case IDC_REN_CAT:
                    rename_category_ui();
                    return 0;
                case IDC_DEL_CAT:
                    delete_category_ui();
                    return 0;
                case IDC_SAVE:
                case IDC_SAVE_SCAN:
                case IDC_SAVE_SETTINGS:
                    save_all();
                    return 0;
                case IDC_TRAY_EXIT:
                    DestroyWindow(hwnd);
                    return 0;
                case IDC_TEST: {
                    HWND game;
                    save_current_bind();
                    if (!config_save()) {
                        ui_set_status(L"Не удалось сохранить перед проверкой");
                        return 0;
                    }
                    game = input_game_window();
                    if (!game) {
                        ui_set_status(L"Проверка не запущена: окно GTA не найдено. Откройте игру и повторите.");
                        return 0;
                    }
                    ui_hide();
                    SetForegroundWindow(game);
                    Sleep(350);
                    input_execute_bind(g_currentBind);
                    ui_set_status(L"Проверка выполнена в GTA.");
                    return 0;
                }
                case IDC_CAPTURE_BIND:
                    if (g_currentBind < 0) return 0;
                    SetWindowTextW(g_captureBind, L"Нажмите клавишу… Esc — отмена");
                    ui_set_status(L"Назначьте клавишу бинда. Ожидание ввода…");
                    input_capture_hotkey(2);
                    return 0;
                case IDC_CAPTURE_TOGGLE:
                    SetWindowTextW(g_captureToggle, L"Нажмите клавишу…");
                    ui_set_status(L"Назначьте клавишу открытия. Ожидание ввода…");
                    input_capture_hotkey(1);
                    return 0;
                case IDC_CAPTURE_SCAN:
                    SetWindowTextW(g_captureScan, L"Нажмите клавишу…");
                    ui_set_status(L"Назначьте клавишу сканера. Ожидание ввода…");
                    input_capture_hotkey(3);
                    return 0;
                case IDC_CATEGORIES:
                    if (HIWORD(wParam) == LBN_SELCHANGE && !g_refreshing) {
                        g_currentBind = -1;
                        ui_refresh_binds();
                    }
                    return 0;
                case IDC_TYPE:
                    if (HIWORD(wParam) == CBN_SELCHANGE && !g_refreshing) {
                        int type = (int)SendMessageW(g_type, CB_GETCURSEL, 0, 0);
                        SendMessageW(g_context, CB_SETCURSEL, type == ACTION_TEXT ? 1 : (type == ACTION_COMMAND ? 3 : 0), 0);
                    }
                    return 0;
                default:
                    break;
            }
            break;

        case WM_NOTIFY:
            if (((NMHDR *)lParam)->hwndFrom == g_binds && ((NMHDR *)lParam)->code == NM_CUSTOMDRAW) {
                NMLVCUSTOMDRAW *cd = (NMLVCUSTOMDRAW *)lParam;
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    int selected = (cd->nmcd.uItemState & CDIS_SELECTED) != 0;
                    cd->clrTextBk = selected ? RGB(24, 53, 50) : COLOR_EDIT;
                    cd->clrText = selected ? RGB(196, 255, 230) : COLOR_TEXT;
                    cd->nmcd.uItemState &= ~CDIS_SELECTED;
                    return CDRF_NEWFONT;
                }
            }
            if (((NMHDR *)lParam)->hwndFrom == g_binds && ((NMHDR *)lParam)->code == LVN_ITEMCHANGED && !g_refreshing) {
                NMLISTVIEW *lv = (NMLISTVIEW *)lParam;
                if ((lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0) {
                    LVITEMW item;
                    memset(&item, 0, sizeof(item));
                    item.mask = LVIF_PARAM;
                    item.iItem = lv->iItem;
                    ListView_GetItem(g_binds, &item);
                    load_editor((int)item.lParam);
                }
            }
            return 0;

        case WM_HOTKEY:
            if (wParam == HOTKEY_TOGGLE_ID) {
                ui_toggle_guarded();
                return 0;
            }
            if (wParam == HOTKEY_SCAN_ID) {
                scanner_hotkey_pressed();
                return 0;
            }
            if (wParam >= HOTKEY_BIND_BASE && wParam < HOTKEY_BIND_BASE + MAX_BINDS) {
                int index = (int)wParam - HOTKEY_BIND_BASE;
                if (input_can_execute_bind(index)) {
                    input_execute_bind(index);
                } else {
                    ui_set_status(L"Бинд заблокирован: GTA не активно или не подходит контекст.");
                }
                return 0;
            }
            break;

        case WM_APP_EXECUTE:
            input_execute_from_message(wParam, lParam);
            return 0;

        case WM_APP_HOTKEY_CAPTURED: {
            wchar_t *captured = (wchar_t *)wParam;
            int target = (int)lParam;
            SetWindowTextW(g_captureBind, L"Назначить клавишу");
            SetWindowTextW(g_captureToggle, L"Назначить клавишу");
            SetWindowTextW(g_captureScan, L"Назначить клавишу");
            if (captured) {
                char *u = wide_to_utf8(captured);
                if (target == 1) {
                    free(g_config.toggle_hotkey);
                    g_config.toggle_hotkey = xstrdup(u);
                    set_text_utf8(g_toggleHotkey, u);
                    config_save();
                } else if (target == 2 && g_currentBind >= 0) {
                    SetWindowTextW(g_hotkey, captured);
                    save_current_bind();
                    config_save();
                } else if (target == 3) {
                    free(g_config.scanner.hotkey);
                    g_config.scanner.hotkey = xstrdup(u);
                    set_text_utf8(g_scanHotkey, u);
                    config_save();
                }
                free(u);
                free(captured);
                ui_refresh_binds();
                {
                    wchar_t message[512];
                    if (!validation_check(message, 512)) {
                        ui_set_status(message);
                        input_register_hotkeys();
                    } else {
                        ui_set_status(L"Клавиша назначена и сохранена.");
                        input_register_hotkeys();
                    }
                }
            } else {
                ui_set_status(L"Назначение клавиши отменено.");
            }
            return 0;
        }

        case WM_APP_SCAN_UPDATE:
            ui_scan_updated();
            return 0;

        case WM_APP_NOTIFY: {
            UiNotification *note = (UiNotification *)lParam;
            if (note) {
                ui_set_status(note->status);
                ui_tray_balloon(note->title, note->text);
                free(note);
            }
            return 0;
        }

        case WM_APP_TRAY:
            if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
                show_tray_menu();
                return 0;
            }
            if (LOWORD(lParam) == WM_LBUTTONDBLCLK || LOWORD(lParam) == WM_LBUTTONUP) {
                ui_show();
                return 0;
            }
            break;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT side = {0, sx(TITLE_H), sx(SIDEBAR_W), sx(CLIENT_H)};
            HBRUSH sideBrush = CreateSolidBrush(COLOR_PANEL);
            FillRect(dc, &side, sideBrush);
            DeleteObject(sideBrush);

            /* Фирменный знак и верхняя панель. */
            fill_round_rect(dc, 18, 15, 52, 49, 10, COLOR_ACCENT, COLOR_ACCENT);
            draw_ui_text(dc, L"R", 18, 15, 52, 49, g_fontTitle, RGB(6, 28, 23), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            draw_ui_text(dc, L"RUSSIA ONLINE", 64, 12, 280, 34, g_fontBold, COLOR_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            draw_ui_text(dc, L"ADMIN BINDER", 64, 33, 280, 50, g_fontCaption, COLOR_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            fill_round_rect(dc, 292, 20, 352, 44, 8, COLOR_PANEL_ALT, COLOR_BORDER);
            draw_ui_text(dc, L"v" APP_VERSION, 292, 20, 352, 44, g_fontCaption, COLOR_MUTED, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            fill_round_rect(dc, 738, 14, 976, 50, 12, COLOR_PANEL_ALT, COLOR_BORDER);

            /* Боковая навигация и подсказка быстрого открытия. */
            draw_ui_text(dc, L"НАВИГАЦИЯ", 18, 82, 170, 100, g_fontCaption, COLOR_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            fill_round_rect(dc, 14, 604, 182, 700, 12, COLOR_PANEL_ALT, COLOR_BORDER);
            draw_ui_text(dc, L"БЫСТРОЕ ОТКРЫТИЕ", 28, 616, 170, 636, g_fontCaption, COLOR_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            draw_ui_text(dc, L"Трей: открыть / выйти", 28, 670, 174, 690, g_fontSmall, COLOR_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            /* Карточки текущей страницы. */
            if (g_currentPage == 0) {
                fill_round_rect(dc, 212, 138, 384, 602, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 396, 138, 656, 602, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 668, 138, 1104, 694, 14, COLOR_PANEL, COLOR_BORDER);
            } else if (g_currentPage == 1) {
                fill_round_rect(dc, 212, 138, 738, 344, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 750, 138, 1104, 344, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 212, 356, 738, 588, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 750, 356, 1104, 588, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 212, 600, 1104, 704, 14, COLOR_PANEL, COLOR_BORDER);
            } else {
                fill_round_rect(dc, 212, 138, 644, 398, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 656, 138, 1104, 398, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 212, 410, 1104, 586, 14, COLOR_PANEL, COLOR_BORDER);
                fill_round_rect(dc, 212, 598, 1104, 704, 14, COLOR_PANEL, COLOR_BORDER);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt = {(int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam)};
            ScreenToClient(hwnd, &pt);
            if (pt.y >= 0 && pt.y < sx(TITLE_H) && pt.x < sx(CLIENT_W - 140)) return HTCAPTION;
            return HTCLIENT;
        }

        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)wParam;
            HWND ctl = (HWND)lParam;
            HFONT font = (HFONT)SendMessageW(ctl, WM_GETFONT, 0, 0);
            SetBkMode(dc, TRANSPARENT);
            if (ctl == g_sidebarHotkey || ctl == g_scanValue) SetTextColor(dc, COLOR_ACCENT);
            else if (ctl == g_gameStatus) SetTextColor(dc, (input_game_window() && IsWindow(input_game_window())) ? COLOR_ACCENT : COLOR_MUTED);
            else if (font == g_fontSmall || font == g_fontCaption) SetTextColor(dc, COLOR_MUTED);
            else SetTextColor(dc, COLOR_TEXT);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }

        case WM_CTLCOLORBTN: {
            HDC dc = (HDC)wParam;
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, COLOR_TEXT);
            return (LRESULT)g_panelBrush;
        }

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = (HDC)wParam;
            SetBkColor(dc, COLOR_EDIT);
            SetTextColor(dc, COLOR_TEXT);
            return (LRESULT)g_editBrush;
        }

        case WM_ERASEBKGND: {
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect((HDC)wParam, &rc, g_bgBrush);
            return 1;
        }

        case WM_DRAWITEM: {
            DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
            if (dis->CtlType == ODT_LISTBOX) {
                draw_listbox_item(dis);
                return TRUE;
            }
            if (dis->CtlType == ODT_COMBOBOX) {
                draw_combo_item(dis);
                return TRUE;
            }
            draw_button(dis);
            return TRUE;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO *)lParam;
            mmi->ptMinTrackSize.x = sx(CLIENT_W);
            mmi->ptMinTrackSize.y = sx(CLIENT_H);
            return 0;
        }

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE) {
                ui_hide();
                return 0;
            }
            break;

        case WM_CLOSE:
            ui_hide();
            return 0;

        case WM_APP_SHOW:
            ui_show();
            return 0;

        case WM_APP_TOGGLE:
            ui_toggle_guarded();
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            KillTimer(hwnd, 2);
            KillTimer(hwnd, 4);
            if (g_shade && IsWindow(g_shade)) DestroyWindow(g_shade);
            g_shade = NULL;
            remove_tray();
            report_overlay_shutdown();
            scanner_shutdown();
            input_shutdown();
            config_save();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int ui_init(int nCmdShow) {
    WNDCLASSEXW wc;
    HDC dc;
    RECT work;
    int dpi;
    int maxDpiW, maxDpiH;
    (void)nCmdShow;

    g_bgBrush = CreateSolidBrush(COLOR_BG);
    g_editBrush = CreateSolidBrush(COLOR_EDIT);
    g_panelBrush = CreateSolidBrush(COLOR_PANEL);
    dc = GetDC(NULL);
    dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
    if (dc) ReleaseDC(NULL, dc);
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        work.left = 0; work.top = 0; work.right = 1920; work.bottom = 1080;
    }
    maxDpiW = 96 * (work.right - work.left) / CLIENT_W;
    maxDpiH = 96 * (work.bottom - work.top) / CLIENT_H;
    if (dpi > 130) dpi = 130;
    if (dpi > maxDpiW) dpi = maxDpiW;
    if (dpi > maxDpiH) dpi = maxDpiH;
    if (dpi < 60) dpi = 60;
    g_scaleDpi = dpi;
    g_font = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontBold = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontSmall = CreateFontW(-MulDiv(8, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontHuge = CreateFontW(-MulDiv(32, dpi, 72), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Consolas");
    g_fontMono = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Consolas");
    g_fontTitle = CreateFontW(-MulDiv(20, dpi, 72), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontCaption = CreateFontW(-MulDiv(8, dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    g_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"RussiaOnlineBinderWindow";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = g_bgBrush;
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, L"RussiaOnlineBinderWindow", L"Russia Online Binder v" APP_VERSION, WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, 0, 0, sx(CLIENT_W), sx(CLIENT_H), NULL, NULL, g_hInst, NULL);
    if (g_hwnd) {
        HRGN region = CreateRoundRectRgn(0, 0, sx(CLIENT_W) + 1, sx(CLIENT_H) + 1, sx(18), sx(18));
        if (region) SetWindowRgn(g_hwnd, region, TRUE);
        SetLayeredWindowAttributes(g_hwnd, 0, 255, LWA_ALPHA);
    }
    return g_hwnd != NULL;
}
