#include "app.h"

#define CLIENT_W 1060
#define CLIENT_H 720
#define TITLE_H 44
#define MAX_PAGE_CONTROLS 180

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
static PromptState *g_prompt = NULL;

static const COLORREF COLOR_BG = RGB(16, 21, 29);
static const COLORREF COLOR_PANEL = RGB(23, 33, 48);
static const COLORREF COLOR_EDIT = RGB(10, 16, 25);
static const COLORREF COLOR_TEXT = RGB(237, 244, 255);
static const COLORREF COLOR_MUTED = RGB(148, 166, 189);
static const COLORREF COLOR_ACCENT = RGB(70, 230, 170);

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
    hctl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", style, sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(hctl, g_font);
    return page_control(hctl);
}

static HWND make_combo(HWND parent, int id, int x, int y, int w, int h) {
    HWND hctl = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(hctl, g_font);
    return page_control(hctl);
}

static HWND make_check(HWND parent, const wchar_t *text, int id, int x, int y, int w, int h) {
    HWND hctl = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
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

static int validation_check(wchar_t *message, size_t cap) {
    int i, j, k;
    if (g_config.toggle_hotkey && *g_config.toggle_hotkey && !input_validate_hotkey(g_config.toggle_hotkey)) {
        _snwprintf(message, cap, L"Не распознана клавиша открытия: %S", g_config.toggle_hotkey);
        return 0;
    }
    if (!g_config.scanner.hotkey || !*g_config.scanner.hotkey || !input_validate_hotkey(g_config.scanner.hotkey)) {
        _snwprintf(message, cap, L"Не распознана клавиша сканера: %S", g_config.scanner.hotkey ? g_config.scanner.hotkey : "");
        return 0;
    }
    if (g_config.toggle_hotkey && _stricmp(g_config.scanner.hotkey, g_config.toggle_hotkey) == 0) {
        _snwprintf(message, cap, L"Клавиша сканера %S совпадает с клавишей открытия", g_config.scanner.hotkey);
        return 0;
    }
    if (g_config.scanner.width < 120 || g_config.scanner.height < 60) {
        _snwprintf(message, cap, L"Слишком маленькая область сканирования");
        return 0;
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (b->enabled && b->hotkey && *b->hotkey && g_config.toggle_hotkey && _stricmp(b->hotkey, g_config.toggle_hotkey) == 0) {
            _snwprintf(message, cap, L"Клавиша %S уже используется для открытия биндера", b->hotkey);
            return 0;
        }
        if (b->enabled && b->hotkey && *b->hotkey && g_config.scanner.hotkey && _stricmp(b->hotkey, g_config.scanner.hotkey) == 0) {
            _snwprintf(message, cap, L"Клавиша %S уже используется сканером Static ID", b->hotkey);
            return 0;
        }
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (b->hotkey && *b->hotkey && !input_validate_hotkey(b->hotkey)) {
            _snwprintf(message, cap, L"«%S»: не распознана клавиша %S", b->name ? b->name : "Бинд", b->hotkey);
            return 0;
        }
        if (b->enabled && b->type != ACTION_KEYS && (!b->value || !*b->value)) {
            _snwprintf(message, cap, L"«%S»: пустой текст или команда", b->name ? b->name : "Бинд");
            return 0;
        }
        if (b->enabled && b->type == ACTION_KEYS && (!b->value || !*b->value || !input_validate_hotkey(b->value))) {
            _snwprintf(message, cap, L"«%S»: укажите комбинацию клавиш, например Ctrl+Shift+F1", b->name ? b->name : "Бинд");
            return 0;
        }
        if (b->enabled && b->type == ACTION_ADMIN_STATIC && !has_static_token(b->value)) {
            _snwprintf(message, cap, L"«%S»: в админ-шаблоне нужен плейсхолдер {static}", b->name ? b->name : "Бинд");
            return 0;
        }
        if (b->enabled && (b->type == ACTION_TEXT || b->type == ACTION_ADMIN_STATIC)) {
            int t;
            for (t = 0; t < b->trigger_count; t++) {
                size_t len = strlen(b->triggers[t]);
                if (len == 0 || (b->triggers[t][len - 1] != ' ' && b->triggers[t][len - 1] != '\t')) {
                    wchar_t *w = utf8_to_wide(b->triggers[t]);
                    _snwprintf(message, cap, L"«%S»: сокращение «%s» не заканчивается пробелом", b->name, w);
                    free(w);
                    return 0;
                }
            }
        }
        for (j = i + 1; j < g_config.bind_count; j++) {
            Bind *o = &g_config.binds[j];
            if (b->enabled && o->enabled && b->hotkey && o->hotkey && *b->hotkey && *o->hotkey && _stricmp(b->hotkey, o->hotkey) == 0) {
                _snwprintf(message, cap, L"Конфликт клавиши %S: «%S» и «%S»", b->hotkey, b->name, o->name);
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
                            wchar_t *w = utf8_to_wide(b->triggers[k]);
                            _snwprintf(message, cap, L"Конфликт сокращения «%s»: «%S» и «%S»", w,
                                b->name ? b->name : "Бинд", o->name ? o->name : "Бинд");
                            free(w);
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
        _snwprintf(line, 160, L"%s%s", i == 0 ? L"●  " : L"    ", w);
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
        _snwprintf(value, 128, L"%s", w);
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
                    _snwprintf(message, 192, L"Static ID %s захвачен. В чате введите !dm.", value);
                } else {
                    _snwprintf(message, 192, L"Static ID %s захвачен, но буфер занят. Скопируйте ID из окна биндера.", value);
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
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_tray.uCallbackMessage = WM_APP_TRAY;
    g_tray.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    if (!g_tray.hIcon) g_tray.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcscpy(g_tray.szTip, L"Russia Online Binder v" APP_VERSION);
    if (Shell_NotifyIconW(NIM_ADD, &g_tray)) g_trayAdded = 1;
    g_tray.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_tray);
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
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
}

static void show_tray_menu(void) {
    HMENU menu = CreatePopupMenu();
    POINT pt;
    wchar_t openLabel[160];
    _snwprintf(openLabel, 160, L"Открыть / скрыть\t%S", g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
    AppendMenuW(menu, MF_STRING, 1, openLabel);
    AppendMenuW(menu, MF_STRING, 4, L"Копировать последний Static ID");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, 2, L"Выход");
    GetCursorPos(&pt);
    SetForegroundWindow(g_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, g_hwnd, NULL);
    DestroyMenu(menu);
}

void ui_show(void) {
    int game_active = input_is_game_active();
    HWND game = game_active ? input_game_window() : NULL;
    HMONITOR monitor = game ? MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST) : MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY);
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
    if (game && GetWindowRect(game, &rc)) {
        x = rc.left + ((rc.right - rc.left) - w) / 2;
        y = rc.top + ((rc.bottom - rc.top) - h) / 2;
    } else {
        x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
        y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;
    }
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    g_overGame = game && IsWindow(game);
    SetWindowPos(g_hwnd, g_overGame ? HWND_TOPMOST : HWND_NOTOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    ShowWindow(g_hwnd, SW_SHOW);
    SetForegroundWindow(g_hwnd);
    SetActiveWindow(g_hwnd);
}

void ui_hide(void) {
    HWND game = input_game_window();
    ShowWindow(g_hwnd, SW_HIDE);
    if (g_overGame && game && IsWindow(game)) {
        SetForegroundWindow(game);
    }
    g_overGame = 0;
}

void ui_toggle(void) {
    if (IsWindowVisible(g_hwnd)) ui_hide();
    else ui_show();
}

static void draw_button(const DRAWITEMSTRUCT *dis) {
    int id = (int)dis->CtlID;
    int nav_active = (id == IDC_NAV_BINDS && g_currentPage == 0)
        || (id == IDC_NAV_SCAN && g_currentPage == 1)
        || (id == IDC_NAV_SETTINGS && g_currentPage == 2);
    COLORREF bg = nav_active ? RGB(35, 85, 73) : ((dis->itemState & ODS_SELECTED) ? RGB(39, 60, 84) : COLOR_PANEL);
    COLORREF border = (nav_active || (dis->itemState & ODS_FOCUS)) ? COLOR_ACCENT : RGB(57, 76, 99);
    HBRUSH brush = CreateSolidBrush(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(dis->hDC, brush);
    HGDIOBJ oldPen = SelectObject(dis->hDC, pen);
    wchar_t text[128];
    RECT rc = dis->rcItem;
    GetWindowTextW(dis->hwndItem, text, 128);
    RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, sx(7), sx(7));
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, (dis->itemState & ODS_DISABLED) ? RGB(93, 107, 126) : (nav_active ? RGB(190, 255, 228) : COLOR_TEXT));
    SelectObject(dis->hDC, nav_active ? g_fontBold : g_font);
    DrawTextW(dis->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (dis->itemState & ODS_FOCUS) {
        RECT focus = rc;
        InflateRect(&focus, -3, -3);
        DrawFocusRect(dis->hDC, &focus);
    }
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_buildingPage = -1;
            make_label(hwnd, L"RUSSIA ONLINE · BINDER", 16, 12, 310, 22, g_fontBold);
            make_label(hwnd, L"v" APP_VERSION, 330, 14, 60, 18, g_fontSmall);
            make_button(hwnd, L"Бинды", IDC_NAV_BINDS, 402, 8, 92, 28);
            make_button(hwnd, L"Static ID", IDC_NAV_SCAN, 500, 8, 112, 28);
            make_button(hwnd, L"Настройки", IDC_NAV_SETTINGS, 618, 8, 112, 28);
            g_gameStatus = make_label(hwnd, L"● ВНЕ ИГРЫ", 752, 12, 208, 22, g_fontBold);
            make_button(hwnd, L"—", IDC_HIDE, 972, 8, 30, 28);
            make_button(hwnd, L"×", IDC_CLOSE, 1008, 8, 36, 28);

            /* Page 0: bind editor. */
            g_buildingPage = 0;
            g_categories = page_control(CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY, sx(16), sx(88), sx(190), sx(468), hwnd, (HMENU)IDC_CATEGORIES, g_hInst, NULL));
            set_font(g_categories, g_font);
            g_binds = page_control(CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, sx(220), sx(88), sx(330), sx(468), hwnd, (HMENU)IDC_BINDS, g_hInst, NULL));
            set_font(g_binds, g_font);
            ListView_SetExtendedListViewStyle(g_binds, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
            {
                LVCOLUMNW col;
                memset(&col, 0, sizeof(col));
                col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
                col.cx = sx(172);
                col.pszText = L"Название";
                ListView_InsertColumn(g_binds, 0, &col);
                col.cx = sx(144);
                col.pszText = L"Сокращение / клавиша";
                ListView_InsertColumn(g_binds, 1, &col);
            }
            g_name = make_edit(hwnd, IDC_NAME, 564, 110, 480, 28, 0);
            g_category = make_combo(hwnd, IDC_CATEGORY, 564, 176, 480, 180);
            g_type = make_combo(hwnd, IDC_TYPE, 564, 242, 200, 180);
            g_context = make_combo(hwnd, IDC_CONTEXT, 778, 242, 266, 180);
            g_hotkey = make_edit(hwnd, IDC_HOTKEY, 564, 308, 290, 28, 0);
            g_captureBind = make_button(hwnd, L"Назначить клавишу", IDC_CAPTURE_BIND, 864, 307, 180, 30);
            g_triggers = make_edit(hwnd, IDC_TRIGGERS, 564, 376, 480, 72, 1);
            g_value = make_edit(hwnd, IDC_VALUE, 564, 482, 480, 100, 1);
            g_enabled = make_check(hwnd, L"Бинды включены", IDC_ENABLED, 564, 596, 170, 24);
            g_openChat = make_check(hwnd, L"Открыть чат перед вставкой", IDC_OPENCHAT, 734, 596, 310, 24);
            g_sendEnter = make_check(hwnd, L"Нажать Enter после вставки", IDC_SENDENTER, 564, 624, 260, 24);
            g_triggerEnter = make_check(hwnd, L"Enter после замены сокращения", IDC_TRIGGER_ENTER, 790, 624, 254, 24);
            make_button(hwnd, L"Удалить бинд", IDC_DEL_BIND, 220, 566, 155, 32);
            make_button(hwnd, L"Добавить бинд", IDC_ADD_BIND, 385, 566, 165, 32);
            make_button(hwnd, L"Удалить", IDC_DEL_CAT, 16, 566, 58, 32);
            make_button(hwnd, L"+", IDC_ADD_CAT, 80, 566, 52, 32);
            make_button(hwnd, L"Имя", IDC_REN_CAT, 138, 566, 68, 32);
            make_button(hwnd, L"Проверить", IDC_TEST, 564, 662, 220, 32);
            make_button(hwnd, L"Сохранить и проверить", IDC_SAVE, 796, 662, 248, 32);
            make_button(hwnd, L"+ {static}", IDC_INSERT_STATIC, 940, 456, 104, 22);

            make_label(hwnd, L"КАТЕГОРИИ", 16, 62, 190, 20, g_fontSmall);
            make_label(hwnd, L"БИНДЫ", 220, 62, 330, 20, g_fontSmall);
            make_label(hwnd, L"НАЗВАНИЕ", 564, 88, 480, 18, g_fontSmall);
            make_label(hwnd, L"КАТЕГОРИЯ", 564, 154, 480, 18, g_fontSmall);
            make_label(hwnd, L"ТИП ДЕЙСТВИЯ", 564, 220, 200, 18, g_fontSmall);
            make_label(hwnd, L"КОНТЕКСТ ПРОВЕРКИ", 778, 220, 266, 18, g_fontSmall);
            make_label(hwnd, L"КЛАВИША-БИНД (НЕОБЯЗАТЕЛЬНО)", 564, 286, 290, 18, g_fontSmall);
            make_label(hwnd, L"СОКРАЩЕНИЯ · ПО ОДНОМУ В СТРОКЕ", 564, 354, 480, 18, g_fontSmall);
            make_label(hwnd, L"ТЕКСТ / КОМАНДА / ШАБЛОН", 564, 460, 360, 18, g_fontSmall);
            g_status = make_label(hwnd, L"Настройки сохраняются в config.json.", 16, 610, 534, 38, g_fontSmall);
            make_label(hwnd, L"Плейсхолдеры: {static}, {clipboard}, {time}, {date}. Для админ-команд доступен Static ID.", 16, 668, 534, 20, g_fontSmall);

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

            /* Page 1: static ID scanner and admin templates. */
            g_buildingPage = 1;
            make_label(hwnd, L"ПОСЛЕДНИЙ STATIC ID", 32, 100, 300, 18, g_fontSmall);
            g_scanValue = make_label(hwnd, L"—", 32, 124, 590, 58, g_fontHuge);
            g_scanStatusLabel = make_label(hwnd, L"Готов к сканированию", 32, 188, 600, 24, g_font);
            make_button(hwnd, L"Копировать ID", IDC_SCAN_COPY, 32, 228, 176, 32);
            make_button(hwnd, L"Очистить историю", IDC_SCAN_CLEAR, 218, 228, 176, 32);
            g_scanManual = make_edit(hwnd, IDC_SCAN_MANUAL, 410, 228, 116, 30, 0);
            make_button(hwnd, L"Применить", IDC_SCAN_USE_MANUAL, 536, 228, 108, 30);

            make_label(hwnd, L"БЫСТРЫЙ СЦЕНАРИЙ", 692, 100, 310, 18, g_fontSmall);
            make_label(hwnd, L"1. Зажмите Ctrl+Alt+S в GTA\n2. Наведите рамку на Static ID\n3. Отпустите клавишу\n4. В чате: !dm", 692, 128, 330, 104, g_font);
            make_button(hwnd, L"Проверить сканер", IDC_SCAN_TEST, 692, 240, 332, 30);

            make_label(hwnd, L"КЛАВИША ЗАХВАТА · УДЕРЖИВАТЬ", 16, 304, 360, 18, g_fontSmall);
            g_scanHotkey = make_edit(hwnd, IDC_SCAN_HOTKEY, 16, 328, 230, 30, 0);
            g_captureScan = make_button(hwnd, L"Назначить клавишу", IDC_CAPTURE_SCAN, 256, 327, 190, 30);
            g_scanAutoCopy = make_check(hwnd, L"Копировать ID в буфер", IDC_SCAN_AUTOCOPY, 460, 332, 210, 24);

            make_label(hwnd, L"ШИРИНА", 16, 376, 100, 18, g_fontSmall);
            make_label(hwnd, L"ВЫСОТА", 132, 376, 100, 18, g_fontSmall);
            make_label(hwnd, L"СДВИГ X", 248, 376, 110, 18, g_fontSmall);
            make_label(hwnd, L"СДВИГ Y", 374, 376, 110, 18, g_fontSmall);
            g_scanWidth = make_edit(hwnd, IDC_SCAN_WIDTH, 16, 400, 100, 30, 0);
            g_scanHeight = make_edit(hwnd, IDC_SCAN_HEIGHT, 132, 400, 100, 30, 0);
            g_scanOffsetX = make_edit(hwnd, IDC_SCAN_OFFSET_X, 248, 400, 110, 30, 0);
            g_scanOffsetY = make_edit(hwnd, IDC_SCAN_OFFSET_Y, 374, 400, 110, 30, 0);
            g_scanSound = make_check(hwnd, L"Звук при захвате", IDC_SCAN_SOUND, 510, 404, 160, 24);
            make_button(hwnd, L"Сохранить настройки", IDC_SAVE, 16, 452, 220, 32);
            make_button(hwnd, L"Показать область", IDC_SCAN_PREVIEW, 246, 452, 180, 32);
            make_button(hwnd, L"Сканировать сейчас", IDC_SCAN_TEST, 436, 452, 210, 32);
            make_label(hwnd, L"Размеры задаются для Full HD и масштабируются под окно GTA. Если сканер захватывает лишние цифры, уменьшите область или сместите её.", 16, 498, 630, 42, g_fontSmall);

            make_label(hwnd, L"ИСТОРИЯ · ДВОЙНОЙ КЛИК — ВЫБРАТЬ", 672, 304, 372, 18, g_fontSmall);
            g_scanHistory = page_control(CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY, sx(672), sx(328), sx(372), sx(158), hwnd, (HMENU)IDC_SCAN_HISTORY, g_hInst, NULL));
            set_font(g_scanHistory, g_fontMono);
            make_label(hwnd, L"ID сохраняется даже без копирования в буфер. Выбранный ID можно использовать в любом шаблоне как {static}.", 672, 498, 372, 42, g_fontSmall);

            make_label(hwnd, L"БЫСТРЫЙ ШАБЛОН НАКАЗАНИЯ", 16, 556, 400, 18, g_fontSmall);
            g_scanTemplate = make_edit(hwnd, IDC_SCAN_TEMPLATE, 16, 580, 680, 32, 0);
            make_button(hwnd, L"Создать / обновить !dm", IDC_SCAN_CREATE_DM, 712, 580, 332, 32);
            make_button(hwnd, L"DM · 60", IDC_PRESET_DM60, 16, 622, 112, 28);
            make_button(hwnd, L"DM · 120", IDC_PRESET_DM120, 138, 622, 112, 28);
            make_button(hwnd, L"DM · 180", IDC_PRESET_DM180, 260, 622, 112, 28);
            make_button(hwnd, L"Только Static ID", IDC_PRESET_ID, 382, 622, 160, 28);
            make_label(hwnd, L"Команда уходит в чат без автоматического Enter — сначала вы видите результат. Автоотправку можно включить в редакторе бинда.", 16, 656, 1028, 22, g_fontSmall);
            make_label(hwnd, L"Плейсхолдеры: {static} — захваченный ID, {clipboard} — буфер, {time} — время, {date} — дата.", 16, 682, 1028, 22, g_fontSmall);

            /* Page 2: general settings and data. */
            g_buildingPage = 2;
            make_label(hwnd, L"ОСНОВНЫЕ", 16, 84, 480, 20, g_fontSmall);
            make_label(hwnd, L"КЛАВИША ОТКРЫТИЯ ОКНА", 16, 116, 300, 18, g_fontSmall);
            g_toggleHotkey = make_edit(hwnd, IDC_TOGGLE_HOTKEY, 16, 140, 220, 30, 0);
            g_captureToggle = make_button(hwnd, L"Назначить клавишу", IDC_CAPTURE_TOGGLE, 246, 139, 200, 30);
            g_restoreClip = make_check(hwnd, L"Восстанавливать буфер обмена после вставки", IDC_RESTORE_CLIP, 16, 188, 450, 24);
            make_button(hwnd, L"Сохранить настройки", IDC_SAVE, 16, 236, 220, 32);
            make_label(hwnd, L"Окно открывается поверх GTA. Если игра свёрнута, биндер скрывается вместе с потерей фокуса.", 16, 282, 470, 42, g_fontSmall);

            make_label(hwnd, L"ФАЙЛ НАСТРОЕК", 522, 84, 522, 20, g_fontSmall);
            {
                wchar_t path[MAX_PATH];
                config_path(path, MAX_PATH);
                make_label(hwnd, path, 522, 116, 522, 42, g_fontSmall);
            }
            make_label(hwnd, L"Можно перенести бинды и настройки сканера на другой ПК. Автозапуск и фоновая синхронизация не используются.", 522, 166, 522, 42, g_fontSmall);
            make_button(hwnd, L"Экспорт настроек", IDC_EXPORT, 522, 226, 250, 32);
            make_button(hwnd, L"Импорт настроек", IDC_IMPORT, 794, 226, 250, 32);

            make_label(hwnd, L"ОБСЛУЖИВАНИЕ", 16, 352, 1028, 20, g_fontSmall);
            make_button(hwnd, L"Открыть папку настроек", IDC_OPEN_CONFIG, 16, 384, 250, 34);
            make_button(hwnd, L"Сбросить всё", IDC_RESET_CONFIG, 282, 384, 180, 34);
            make_label(hwnd, L"Для ввода в GTA, запущенную от администратора, биндер тоже нужно запустить от администратора.", 16, 436, 1028, 24, g_fontSmall);
            g_settingsStatus = make_label(hwnd, L"", 16, 470, 1028, 28, g_fontSmall);

            load_settings_controls();
            {
                wchar_t initialStatus[192];
                _snwprintf(initialStatus, 192, L"%S — открыть/скрыть. Настройки сохраняются в config.json.", g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
                SetWindowTextW(g_status, initialStatus);
            }
            set_text_utf8(g_scanTemplate, "/ajail {static} 120 DM");
            refresh_scan_history();
            ListView_SetBkColor(g_binds, COLOR_EDIT);
            ListView_SetTextBkColor(g_binds, COLOR_EDIT);
            ListView_SetTextColor(g_binds, COLOR_TEXT);
            add_tray();
            ui_refresh_categories();
            ui_scan_updated();
            switch_page(0);
            g_buildingPage = -1;
            SetTimer(hwnd, 1, 500, NULL);
            return 0;
        case WM_TIMER:
            if (wParam == 1) {
                const wchar_t *mode = input_game_mode();
                if (g_overGame && IsWindowVisible(hwnd) && !input_is_game_active()) {
                    HWND fg = GetForegroundWindow();
                    if (fg != hwnd) {
                        g_overGame = 0;
                        ShowWindow(hwnd, SW_HIDE);
                    }
                }
                wchar_t status[128];
                _snwprintf(status, 128, L"● %s", mode);
                SetWindowTextW(g_gameStatus, status);
                if (g_trayAdded) {
                    _snwprintf(g_tray.szTip, 128, L"Russia Online Binder v" APP_VERSION L" · %s", mode);
                    g_tray.uFlags = NIF_TIP;
                    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
                    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
                }
            }
            if (wParam == 2) {
                KillTimer(hwnd, 2);
                scanner_hide_overlay();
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
                    save_all();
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
                ui_toggle();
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

        case WM_DRAWITEM:
            draw_button((const DRAWITEMSTRUCT *)lParam);
            return TRUE;

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC dc = (HDC)wParam;
            HWND ctl = (HWND)lParam;
            SetBkMode(dc, TRANSPARENT);
            SetBkColor(dc, COLOR_BG);
            if (ctl == g_gameStatus) {
                SetTextColor(dc, input_is_game_active() ? COLOR_ACCENT : COLOR_MUTED);
            } else if (ctl == g_status || ctl == g_scanStatusLabel) {
                SetTextColor(dc, ctl == g_scanStatusLabel ? COLOR_TEXT : COLOR_MUTED);
            } else if (ctl == g_scanValue) {
                SetTextColor(dc, COLOR_ACCENT);
            } else {
                SetTextColor(dc, COLOR_TEXT);
            }
            return (LRESULT)g_bgBrush;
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

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT title = {0, 0, sx(CLIENT_W), sx(TITLE_H)};
            RECT accent = {0, sx(TITLE_H) - 2, sx(CLIENT_W), sx(TITLE_H)};
            FillRect(dc, &title, g_panelBrush);
            if (g_currentPage == 1 || g_currentPage == 2) {
                HPEN cardPen = CreatePen(PS_SOLID, 1, RGB(43, 61, 81));
                HGDIOBJ oldPen = SelectObject(dc, cardPen);
                HGDIOBJ oldBrush = SelectObject(dc, g_panelBrush);
                if (g_currentPage == 1) {
                    RoundRect(dc, sx(16), sx(82), sx(656), sx(272), sx(12), sx(12));
                    RoundRect(dc, sx(672), sx(82), sx(1044), sx(282), sx(12), sx(12));
                    RoundRect(dc, sx(16), sx(292), sx(656), sx(552), sx(12), sx(12));
                    RoundRect(dc, sx(672), sx(292), sx(1044), sx(552), sx(12), sx(12));
                    RoundRect(dc, sx(16), sx(544), sx(1044), sx(710), sx(12), sx(12));
                } else {
                    RoundRect(dc, sx(16), sx(72), sx(496), sx(334), sx(12), sx(12));
                    RoundRect(dc, sx(522), sx(72), sx(1044), sx(270), sx(12), sx(12));
                    RoundRect(dc, sx(16), sx(340), sx(1044), sx(480), sx(12), sx(12));
                }
                SelectObject(dc, oldBrush);
                SelectObject(dc, oldPen);
                DeleteObject(cardPen);
            }
            {
                HBRUSH accentBrush = CreateSolidBrush(COLOR_ACCENT);
                FillRect(dc, &accent, accentBrush);
                DeleteObject(accentBrush);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt = {(int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam)};
            ScreenToClient(hwnd, &pt);
            if (pt.y >= 0 && pt.y < sx(TITLE_H) && pt.x < sx(950)) return HTCAPTION;
            return HTCLIENT;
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

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            KillTimer(hwnd, 2);
            remove_tray();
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

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"RussiaOnlineBinderWindow";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = g_bgBrush;
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"RussiaOnlineBinderWindow", L"Russia Online Binder", WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, 0, 0, sx(CLIENT_W), sx(CLIENT_H), NULL, NULL, g_hInst, NULL);
    return g_hwnd != NULL;
}
