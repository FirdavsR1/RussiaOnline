#include "app.h"

#define CLIENT_W 1240
#define CLIENT_H 780
#define TITLE_H 72
#define SIDEBAR_W 218
#define CONTENT_X 242
#define CONTENT_R 1216
#define MAX_PAGES 5
#define MAX_PAGE_CONTROLS 360

/* Majestic Tools inspired: почти чёрная боковая панель, графитовые карточки
   и красный акцент. Все координаты заданы в логических пикселях. */
#define COL_BG          RGB(17, 17, 21)
#define COL_SIDEBAR     RGB(10, 10, 13)
#define COL_CARD        RGB(23, 23, 28)
#define COL_CARD_ALT    RGB(27, 27, 34)
#define COL_FIELD       RGB(30, 30, 36)
#define COL_FIELD_ALT   RGB(25, 25, 31)
#define COL_BORDER      RGB(44, 44, 54)
#define COL_BORDER_HOT  RGB(66, 66, 78)
#define COL_TEXT        RGB(236, 236, 241)
#define COL_MUTED       RGB(140, 140, 153)
#define COL_ACCENT      RGB(227, 38, 61)
#define COL_ACCENT_HOT  RGB(255, 61, 85)
#define COL_ACCENT_DIM  RGB(92, 16, 25)
#define COL_OK          RGB(62, 207, 110)
#define COL_WARN        RGB(255, 90, 90)

typedef struct {
    HWND hwnd;
    HWND edit;
    int done;
    int result;
    wchar_t value[512];
} PromptState;

static HFONT g_font;
static HFONT g_fontSmall;
static HFONT g_fontCaption;
static HFONT g_fontBold;
static HFONT g_fontTitle;
static HFONT g_fontLogo;
static HFONT g_fontHuge;
static HFONT g_fontMono;
static HBRUSH g_bgBrush;
static HBRUSH g_fieldBrush;
static HBRUSH g_cardBrush;
static HWND g_pageControls[MAX_PAGES][MAX_PAGE_CONTROLS];
static int g_pageCount[MAX_PAGES];
static int g_buildingPage = -1;
static int g_currentPage;
static int g_currentBind = -1;
static int g_refreshing;
static int g_overGame;
static int g_gamePresentationActive = -1;
static int g_scaleDpi = 96;
static DWORD g_lastToggleAt;
static NOTIFYICONDATAW g_tray;
static int g_trayAdded;
static int g_trayHintShown;
static UINT g_taskbarCreatedMsg;
static HWND g_binds;
static HWND g_answers;
static HWND g_adminList;
static HWND g_name;
static HWND g_reportTitle;
static HWND g_type;
static HWND g_hotkey;
static HWND g_triggers;
static HWND g_value;
static HWND g_enabled;
static HWND g_sendEnter;
static HWND g_answerName;
static HWND g_answerValue;
static HWND g_answerZone;
static HWND g_answerEnabled;
static HWND g_status;
static HWND g_gameStatus;
static HWND g_toggleHotkey;
static HWND g_restoreClip;
static HWND g_reportModeCombo;
static HWND g_reportModeStatus;
static HWND g_captureBind;
static HWND g_captureToggle;
static HWND g_scanHotkey;
static HWND g_captureScan;
static HWND g_scanShape;
static HWND g_scanWidth;
static HWND g_scanHeight;
static HWND g_scanOffsetX;
static HWND g_scanOffsetY;
static HWND g_scanAutoCopy;
static HWND g_scanSound;
static HWND g_scanValue;
static HWND g_scanStatusLabel;
static HWND g_scanManual;
static HWND g_scanTemplate;
static HWND g_scanHistory;
static HWND g_reportOpacity;
static HWND g_reportScale;
static HWND g_reportHints;
static HWND g_reportOpacityAnswers;
static HWND g_reportScaleAnswers;
static HWND g_reportHintsAnswers;
static HWND g_reportAutoSendAnswers;
static int g_pendingTestBind = -1;
static int g_pendingReportPreview;
static int g_hotkeyConflict;
static int g_togglePollDown;
static void update_bind_type_ui(void);
static void load_answer_editor(int index);
static int hotkey_assignment_conflict(const char *hotkey, int bind_index, int is_toggle, int is_scanner, wchar_t *message, size_t cap);
static void load_settings_controls(void);
static HWND g_settingsStatus;
static wchar_t g_statusBuffer[256] = L"Готов к работе.";

static int sx(int v) { return (v * g_scaleDpi + 48) / 96; }

static HWND page_control(HWND hwnd) {
    if (hwnd && g_buildingPage >= 0 && g_buildingPage < MAX_PAGES) {
        int n = g_pageCount[g_buildingPage];
        if (n < MAX_PAGE_CONTROLS) g_pageControls[g_buildingPage][n++] = hwnd;
        g_pageCount[g_buildingPage] = n;
    }
    return hwnd;
}

static void set_font(HWND hwnd, HFONT font) {
    if (hwnd) SendMessageW(hwnd, WM_SETFONT, (WPARAM)(font ? font : g_font), TRUE);
}

static HWND make_label(HWND parent, const wchar_t *text, int x, int y, int w, int h, HFONT font) {
    HWND ctl = CreateWindowExW(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
        sx(x), sx(y), sx(w), sx(h), parent, NULL, g_hInst, NULL);
    set_font(ctl, font ? font : g_font);
    return page_control(ctl);
}

static HWND make_button(HWND parent, const wchar_t *text, int id, int x, int y, int w, int h) {
    HWND ctl = CreateWindowExW(0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(ctl, g_font);
    return page_control(ctl);
}

static HWND make_edit(HWND parent, int id, int x, int y, int w, int h, int multiline) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
    HWND ctl;
    if (multiline) style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL;
    ctl = CreateWindowExW(0, L"EDIT", L"", style, sx(x), sx(y), sx(w), sx(h),
        parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(ctl, g_font);
    SendMessageW(ctl, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(sx(9), sx(9)));
    return page_control(ctl);
}

static HWND make_combo(HWND parent, int id, int x, int y, int w, int h) {
    /* CBS_HASSTRINGS обязателен для owner-drawn combo: без него
       CB_GETLBTEXT возвращает item-data вместо UTF-16 текста, из-за чего
       вместо русских названий рисовались случайные символы. */
    HWND ctl = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
        sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(ctl, g_font);
    SendMessageW(ctl, CB_SETITEMHEIGHT, (WPARAM)-1, sx(27));
    SendMessageW(ctl, CB_SETITEMHEIGHT, 0, sx(27));
    return page_control(ctl);
}

static HWND make_check(HWND parent, const wchar_t *text, int id, int x, int y, int w, int h) {
    HWND ctl = CreateWindowExW(0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_FLAT,
        sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(ctl, g_font);
    return page_control(ctl);
}

static HWND make_list(HWND parent, int id, int x, int y, int w, int h) {
    HWND ctl = CreateWindowExW(0, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
        LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
        sx(x), sx(y), sx(w), sx(h), parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(ctl, g_font);
    SendMessageW(ctl, LB_SETITEMHEIGHT, 0, sx(34));
    return page_control(ctl);
}

static wchar_t *get_text(HWND hwnd) {
    int len = hwnd ? GetWindowTextLengthW(hwnd) : 0;
    wchar_t *buf = (wchar_t *)xmalloc(((size_t)len + 1) * sizeof(wchar_t));
    if (len) GetWindowTextW(hwnd, buf, len + 1);
    else buf[0] = 0;
    return buf;
}

static char *get_text_utf8(HWND hwnd) {
    wchar_t *w = get_text(hwnd);
    char *u = wide_to_utf8(w);
    free(w);
    return u;
}

static void set_text_utf8(HWND hwnd, const char *text) {
    wchar_t *w = utf8_to_wide(text ? text : "");
    if (hwnd) SetWindowTextW(hwnd, w);
    free(w);
}

static wchar_t *combo_item_text(HWND combo, int index) {
    int len;
    wchar_t *text;
    if (!combo || index < 0) {
        wchar_t *empty = (wchar_t *)xmalloc(sizeof(wchar_t));
        empty[0] = 0;
        return empty;
    }
    len = (int)SendMessageW(combo, CB_GETLBTEXTLEN, index, 0);
    if (len < 0) len = 0;
    text = (wchar_t *)xmalloc(((size_t)len + 1) * sizeof(wchar_t));
    if (len) SendMessageW(combo, CB_GETLBTEXT, index, (LPARAM)text);
    text[len] = 0;
    return text;
}

static void combo_set_utf8(HWND combo, const char *text) {
    wchar_t *w = utf8_to_wide(text ? text : "");
    int i, count = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
    int found = -1;
    for (i = 0; i < count; i++) {
        wchar_t *item = combo_item_text(combo, i);
        int equal = wcscmp(item, w) == 0;
        free(item);
        if (equal) { found = i; break; }
    }
    if (found < 0 && *w && count > 0) found = 0;
    SendMessageW(combo, CB_SETCURSEL, found, 0);
    free(w);
}

static char *combo_get_utf8(HWND combo) {
    int sel = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    wchar_t *text;
    char *utf8;
    if (sel < 0) return xstrdup("");
    text = combo_item_text(combo, sel);
    utf8 = wide_to_utf8(text);
    free(text);
    return utf8;
}

static void fill_round(HDC dc, int l, int t, int r, int b, int radius, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, sx(l), sx(t), sx(r), sx(b), sx(radius), sx(radius));
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void draw_text(HDC dc, const wchar_t *text, int l, int t, int r, int b,
    HFONT font, COLORREF color, UINT flags) {
    RECT rc = {sx(l), sx(t), sx(r), sx(b)};
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    SelectObject(dc, font ? font : g_font);
    DrawTextW(dc, text, -1, &rc, flags | DT_NOPREFIX);
}

static void switch_page(int page) {
    int p, i;
    if (page < 0 || page >= MAX_PAGES) return;
    g_currentPage = page;
    for (p = 0; p < MAX_PAGES; p++) {
        for (i = 0; i < g_pageCount[p]; i++) {
            if (g_pageControls[p][i]) ShowWindow(g_pageControls[p][i], p == page ? SW_SHOW : SW_HIDE);
        }
    }
    if (page == 1 || page == 2) {
        /* При возврате в раздел выбираем запись именно этого раздела:
           g_currentBind мог остаться от кнопки/бинда другой страницы. */
        ui_refresh_binds();
    }
    if (page == 1) update_bind_type_ui();
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static int selected_list_data(HWND list) {
    int sel = (int)SendMessageW(list, LB_GETCURSEL, 0, 0);
    if (sel < 0) return -1;
    return (int)SendMessageW(list, LB_GETITEMDATA, sel, 0);
}

static void select_list_data(HWND list, int data) {
    int i, count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
    for (i = 0; i < count; i++) {
        if ((int)SendMessageW(list, LB_GETITEMDATA, i, 0) == data) {
            SendMessageW(list, LB_SETCURSEL, i, 0);
            return;
        }
    }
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
        char *normalized;
        size_t len;
        if (next) *next = 0;
        while (*line == ' ' || *line == '\t') line++;
        len = strlen(line);
        while (len && (line[len - 1] == ' ' || line[len - 1] == '\t' || line[len - 1] == '\r')) line[--len] = 0;
        if (*line) {
            /* Единый формат чат-команды для всех типов: в редакторе без
               хвостового пробела, внутри — с пробелом. Поэтому команда
               работает и по Enter, и по вводу с завершающим пробелом. */
            normalized = (char *)xmalloc(len + 2);
            memcpy(normalized, line, len);
            normalized[len] = ' ';
            normalized[len + 1] = 0;
            b->triggers = (char **)xrealloc(b->triggers, sizeof(char *) * (b->trigger_count + 1));
            b->triggers[b->trigger_count++] = normalized;
        }
        if (!next) break;
        cursor = next + 1;
    }
    free(u);
    free(w);
}

static void set_editor_enabled(int enabled) {
    HWND controls[] = {g_name, g_type, g_hotkey, g_triggers, g_value,
        g_enabled, g_sendEnter, g_captureBind,
        GetDlgItem(g_hwnd, IDC_INSERT_STATIC), GetDlgItem(g_hwnd, IDC_SAVE), GetDlgItem(g_hwnd, IDC_TEST)};
    int i;
    for (i = 0; i < (int)(sizeof(controls) / sizeof(controls[0])); i++) {
        if (controls[i]) EnableWindow(controls[i], enabled);
    }
}

static void control_visible(HWND control, int visible) {
    if (!control) return;
    EnableWindow(control, visible);
    ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
}

static void update_bind_type_ui(void) {
    int type;
    int triggers;
    int send_enter;
    if (!g_type) return;
    type = (int)SendMessageW(g_type, CB_GETCURSEL, 0, 0);
    if (type < 0) type = ACTION_TEXT;
    /* Горячее сочетание и/или чат-команда доступны каждому бинду.
       Enter после действия имеет смысл для текстовых и командных типов. */
    triggers = 1;
    send_enter = type == ACTION_TEXT || type == ACTION_COMMAND || type == ACTION_ADMIN_STATIC;
    control_visible(g_triggers, triggers);
    control_visible(g_sendEnter, send_enter);
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
}

static void load_editor(int index) {
    Bind *b = config_bind_at(index);
    int i;
    g_refreshing = 1;
    if (!b || b->is_answer) {
        g_currentBind = -1;
        if (g_name) SetWindowTextW(g_name, L"");
        if (g_hotkey) SetWindowTextW(g_hotkey, L"");
        if (g_triggers) SetWindowTextW(g_triggers, L"");
        if (g_value) SetWindowTextW(g_value, L"");
        if (g_type) SendMessageW(g_type, CB_SETCURSEL, 0, 0);
        set_editor_enabled(0);
        g_refreshing = 0;
        update_bind_type_ui();
        return;
    }
    g_currentBind = index;
    set_editor_enabled(1);
    set_text_utf8(g_name, b->name);
    SendMessageW(g_type, CB_SETCURSEL, b->type >= 0 && b->type <= ACTION_SEQUENCE ? b->type : 0, 0);
    set_text_utf8(g_hotkey, b->hotkey);
    {
        size_t len = 1;
        char *joined;
        wchar_t *w;
        for (i = 0; i < b->trigger_count; i++) len += strlen(b->triggers[i]) + 2;
        joined = (char *)xmalloc(len);
        joined[0] = 0;
        for (i = 0; i < b->trigger_count; i++) {
            size_t n = strlen(b->triggers[i]);
            if (i) strcat(joined, "\r\n");
            strcat(joined, b->triggers[i]);
            if (n && (b->triggers[i][n - 1] == ' ' || b->triggers[i][n - 1] == '\t')) joined[strlen(joined) - 1] = 0;
        }
        w = utf8_to_wide(joined);
        SetWindowTextW(g_triggers, w);
        free(w);
        free(joined);
    }
    set_text_utf8(g_value, b->value);
    SendMessageW(g_enabled, BM_SETCHECK, b->enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_sendEnter, BM_SETCHECK, b->send_enter ? BST_CHECKED : BST_UNCHECKED, 0);
    g_refreshing = 0;
    update_bind_type_ui();
}

static int save_current_bind(void) {
    Bind *b = config_bind_at(g_currentBind);
    char *name, *hotkey, *value, *old_hotkey;
    int type;
    if (!b || b->is_answer) return 0;
    g_hotkeyConflict = 0;
    old_hotkey = xstrdup(b->hotkey ? b->hotkey : "");
    name = get_text_utf8(g_name);
    hotkey = get_text_utf8(g_hotkey);
    value = get_text_utf8(g_value);
    type = (int)SendMessageW(g_type, CB_GETCURSEL, 0, 0);
    if (type < 0 || type > ACTION_SEQUENCE) type = ACTION_TEXT;
    if (*hotkey) {
        char normalized[128];
        wchar_t conflict[512];
        if (!input_normalize_hotkey(hotkey, normalized, sizeof(normalized))) {
            ui_set_status(L"Сочетание не распознано. Пример: Ctrl + Alt + F1.");
            free(name); free(hotkey); free(value); free(old_hotkey);
            return 0;
        }
        free(hotkey);
        hotkey = xstrdup(normalized);
        if (hotkey_assignment_conflict(hotkey, g_currentBind, 0, 0, conflict, 512)) {
            ui_set_status(conflict);
            g_hotkeyConflict = 1;
            set_text_utf8(g_hotkey, old_hotkey);
            free(name); free(hotkey); free(value); free(old_hotkey);
            return 0;
        }
    }
    free(old_hotkey);
    if (type == ACTION_KEYS && value && *value) {
        char normalized_value[128];
        if (input_normalize_hotkey(value, normalized_value, sizeof(normalized_value))) {
            free(value);
            value = xstrdup(normalized_value);
            set_text_utf8(g_value, value);
        }
    }
    free(b->name); free(b->hotkey); free(b->value);
    b->name = name;
    b->hotkey = hotkey;
    b->value = value;
    b->type = type;
    b->is_answer = 0;
    b->show_in_reports = 0;
    b->context = 3;
    b->open_chat = type == ACTION_TEXT || type == ACTION_COMMAND || type == ACTION_ADMIN_STATIC;
    b->send_enter = (type == ACTION_TEXT || type == ACTION_COMMAND || type == ACTION_ADMIN_STATIC)
        && SendMessageW(g_sendEnter, BM_GETCHECK, 0, 0) == BST_CHECKED;
    b->trigger_enter = 0;
    b->enabled = SendMessageW(g_enabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
    parse_trigger_edit(b);
    config_save();
    input_register_hotkeys();
    ui_refresh_binds();
    return 1;
}

static int has_static_token(const char *text) {
    const char *p = text;
    while (p && *p) {
        const char *end = strchr(p, '}');
        size_t n;
        if (*p != '{' || !end) { p++; continue; }
        n = (size_t)(end - p - 1);
        if ((n == 6 && _strnicmp(p + 1, "static", 6) == 0) ||
            (n == 9 && _strnicmp(p + 1, "static_id", 9) == 0) ||
            (n == 2 && _strnicmp(p + 1, "id", 2) == 0)) return 1;
        p = end + 1;
    }
    return 0;
}

static int utf8_ieq(const char *a, const char *b) {
    wchar_t *wa = utf8_to_wide(a ? a : "");
    wchar_t *wb = utf8_to_wide(b ? b : "");
    int equal = CompareStringOrdinal(wa, -1, wb, -1, TRUE) == CSTR_EQUAL;
    free(wa); free(wb);
    return equal;
}

static void validation_message(wchar_t *message, size_t cap, const wchar_t *fmt,
    const char *arg1, const char *arg2, const char *arg3) {
    wchar_t *a = utf8_to_wide(arg1 ? arg1 : "");
    wchar_t *b = utf8_to_wide(arg2 ? arg2 : "");
    wchar_t *c = utf8_to_wide(arg3 ? arg3 : "");
    _snwprintf(message, cap, fmt, a, b, c);
    free(a); free(b); free(c);
}

static int hotkey_assignment_conflict(const char *hotkey, int bind_index, int is_toggle,
    int is_scanner, wchar_t *message, size_t cap) {
    int i;
    if (!hotkey || !*hotkey) return 0;
    if (!is_toggle && g_config.toggle_hotkey && *g_config.toggle_hotkey &&
        input_hotkey_equal(hotkey, g_config.toggle_hotkey)) {
        validation_message(message, cap, L"%ls уже используется для открытия биндера", hotkey, NULL, NULL);
        return 1;
    }
    if (!is_scanner && g_config.scanner.hotkey && *g_config.scanner.hotkey &&
        input_hotkey_equal(hotkey, g_config.scanner.hotkey)) {
        validation_message(message, cap, L"%ls уже используется сканером Static ID", hotkey, NULL, NULL);
        return 1;
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (i == bind_index || b->is_answer || !b->enabled || !b->hotkey || !*b->hotkey) continue;
        if (input_hotkey_equal(hotkey, b->hotkey)) {
            validation_message(message, cap, L"%ls уже назначено бинду «%ls»", hotkey, b->name, NULL);
            return 1;
        }
    }
    return 0;
}

static int validation_check(wchar_t *message, size_t cap) {
    int i, j;
    if (!g_config.toggle_hotkey || !*g_config.toggle_hotkey || !input_validate_hotkey(g_config.toggle_hotkey)) {
        validation_message(message, cap, L"Не распознана клавиша открытия: %ls", g_config.toggle_hotkey, NULL, NULL);
        return 0;
    }
    if (!g_config.scanner.hotkey || !*g_config.scanner.hotkey || !input_validate_hotkey(g_config.scanner.hotkey)) {
        validation_message(message, cap, L"Не распознана клавиша сканера: %ls", g_config.scanner.hotkey, NULL, NULL);
        return 0;
    }
    if (input_hotkey_equal(g_config.toggle_hotkey, g_config.scanner.hotkey)) {
        validation_message(message, cap, L"Клавиша сканера %ls совпадает с клавишей открытия", g_config.scanner.hotkey, NULL, NULL);
        return 0;
    }
    if (g_config.scanner.width < 120 || g_config.scanner.height < 60) {
        _snwprintf(message, cap, L"Слишком маленькая область сканирования");
        return 0;
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (b->is_answer) continue;
        if (b->enabled && (!b->name || !*b->name)) {
            _snwprintf(message, cap, L"У одного из биндов не заполнено название");
            return 0;
        }
        if (b->hotkey && *b->hotkey && !input_validate_hotkey(b->hotkey)) {
            validation_message(message, cap, L"«%ls»: не распознана клавиша %ls", b->name, b->hotkey, NULL);
            return 0;
        }
        if (b->enabled && b->type != ACTION_KEYS && (!b->value || !*b->value)) {
            validation_message(message, cap, L"«%ls»: пустой текст или команда", b->name, NULL, NULL);
            return 0;
        }
        if (b->enabled && b->type == ACTION_KEYS && (!b->value || !input_validate_hotkey(b->value))) {
            validation_message(message, cap, L"«%ls»: укажите сочетание клавиш, например Ctrl+Shift+F1", b->name, NULL, NULL);
            return 0;
        }
        if (b->enabled && b->type == ACTION_ADMIN_STATIC && !has_static_token(b->value)) {
            validation_message(message, cap, L"«%ls»: в админ-шаблоне нужен {static}", b->name, NULL, NULL);
            return 0;
        }
        if (b->enabled) {
            int t;
            for (t = 0; t < b->trigger_count; t++) {
                size_t len = strlen(b->triggers[t]);
                if (!len || (b->triggers[t][len - 1] != ' ' && b->triggers[t][len - 1] != '\t')) {
                    validation_message(message, cap, L"«%ls»: чат-команда «%ls» должна заканчиваться пробелом",
                        b->name, b->triggers[t], NULL);
                    return 0;
                }
            }
        }
        if (b->enabled && b->hotkey && *b->hotkey) {
            if (input_hotkey_equal(b->hotkey, g_config.toggle_hotkey)) {
                validation_message(message, cap, L"%ls уже используется для открытия биндера", b->hotkey, NULL, NULL);
                return 0;
            }
            if (input_hotkey_equal(b->hotkey, g_config.scanner.hotkey)) {
                validation_message(message, cap, L"%ls уже используется сканером Static ID", b->hotkey, NULL, NULL);
                return 0;
            }
        }
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!b->enabled || b->is_answer) continue;
        for (j = i + 1; j < g_config.bind_count; j++) {
            Bind *o = &g_config.binds[j];
            int k, m;
            if (!o->enabled || o->is_answer) continue;
            if (b->hotkey && o->hotkey && *b->hotkey && *o->hotkey && input_hotkey_equal(b->hotkey, o->hotkey)) {
                validation_message(message, cap, L"Конфликт клавиши %ls: «%ls» и «%ls»", b->hotkey, b->name, o->name);
                return 0;
            }
            /* Чат-команда запускает любой тип бинда, поэтому
               дубликаты проверяются между всеми биндами, а не только
               между текстовыми сокращениями. */
            for (k = 0; k < b->trigger_count; k++) {
                for (m = 0; m < o->trigger_count; m++) {
                    if (utf8_ieq(b->triggers[k], o->triggers[m])) {
                        validation_message(message, cap, L"Конфликт чат-команды «%ls»: «%ls» и «%ls»",
                            b->triggers[k], b->name, o->name);
                        return 0;
                    }
                }
            }
        }
    }
    return 1;
}

static void save_all(void) {
    wchar_t message[512];
    if (!save_current_bind()) return;
    if (g_hotkeyConflict) return;
    if (!validation_check(message, 512)) {
        ui_set_status(message);
        return;
    }
    config_save();
    input_register_hotkeys();
    ui_set_status(L"Сохранено. Бинды обновлены.");
}

static int read_int_control(HWND hwnd, int fallback, int min_value, int max_value) {
    wchar_t *text = get_text(hwnd);
    int value = fallback;
    if (*text) swscanf(text, L"%d", &value);
    free(text);
    if (value < min_value) value = min_value;
    if (value > max_value) value = max_value;
    return value;
}

static int save_scanner_controls(void) {
    char *hotkey = get_text_utf8(g_scanHotkey);
    g_hotkeyConflict = 0;
    int width = read_int_control(g_scanWidth, 720, 120, 1800);
    int height = read_int_control(g_scanHeight, 240, 60, 900);
    int ox = read_int_control(g_scanOffsetX, 0, -1200, 1200);
    int oy = read_int_control(g_scanOffsetY, 0, -800, 800);
    int shape = g_config.scanner.shape;
    if (g_scanShape) {
        shape = SendMessageW(g_scanShape, CB_GETCURSEL, 0, 0) == SCAN_SHAPE_ELLIPSE
            ? SCAN_SHAPE_ELLIPSE : SCAN_SHAPE_RECTANGLE;
    }
    if (!input_validate_hotkey(hotkey)) {
        ui_set_status(L"Клавиша сканера не распознана.");
        free(hotkey);
        return 0;
    }
    {
        char normalized[128];
        wchar_t conflict[512];
        input_normalize_hotkey(hotkey, normalized, sizeof(normalized));
        if (hotkey_assignment_conflict(normalized, -1, 0, 1, conflict, 512)) {
            ui_set_status(conflict);
            g_hotkeyConflict = 1;
            set_text_utf8(g_scanHotkey, g_config.scanner.hotkey);
        } else {
            free(g_config.scanner.hotkey);
            g_config.scanner.hotkey = xstrdup(normalized);
            set_text_utf8(g_scanHotkey, normalized);
        }
    }
    free(hotkey);
    g_config.scanner.width = width;
    g_config.scanner.height = height;
    g_config.scanner.offset_x = ox;
    g_config.scanner.offset_y = oy;
    g_config.scanner.shape = shape;
    g_config.scanner.auto_copy = SendMessageW(g_scanAutoCopy, BM_GETCHECK, 0, 0) == BST_CHECKED;
    g_config.scanner.sound = SendMessageW(g_scanSound, BM_GETCHECK, 0, 0) == BST_CHECKED;
    config_save();
    input_register_hotkeys();
    return 1;
}

static int save_appearance_controls(void) {
    int from_answers = g_currentPage == 2;
    HWND opacity = from_answers ? g_reportOpacityAnswers : g_reportOpacity;
    HWND scale = from_answers ? g_reportScaleAnswers : g_reportScale;
    HWND hints = from_answers ? g_reportHintsAnswers : g_reportHints;
    g_config.report.opacity = read_int_control(opacity, g_config.report.opacity, 140, 255);
    g_config.report.scale = read_int_control(scale, g_config.report.scale, 80, 140);
    g_config.report.show_hints = SendMessageW(hints, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (from_answers && g_reportAutoSendAnswers) {
        g_config.report.auto_send = SendMessageW(g_reportAutoSendAnswers, BM_GETCHECK, 0, 0) == BST_CHECKED;
    }
    load_settings_controls();
    config_save();
    ui_set_status(L"Оформление кнопок обращений сохранено.");
    return 1;
}

static void load_settings_controls(void) {
    set_text_utf8(g_toggleHotkey, g_config.toggle_hotkey);
    SendMessageW(g_restoreClip, BM_SETCHECK, g_config.restore_clipboard ? BST_CHECKED : BST_UNCHECKED, 0);
    set_text_utf8(g_scanHotkey, g_config.scanner.hotkey);
    {
        wchar_t b[64];
        if (g_scanShape) SendMessageW(g_scanShape, CB_SETCURSEL,
            g_config.scanner.shape == SCAN_SHAPE_ELLIPSE ? SCAN_SHAPE_ELLIPSE : SCAN_SHAPE_RECTANGLE, 0);
        _snwprintf(b, 64, L"%d", g_config.scanner.width); SetWindowTextW(g_scanWidth, b);
        _snwprintf(b, 64, L"%d", g_config.scanner.height); SetWindowTextW(g_scanHeight, b);
        _snwprintf(b, 64, L"%d", g_config.scanner.offset_x); SetWindowTextW(g_scanOffsetX, b);
        _snwprintf(b, 64, L"%d", g_config.scanner.offset_y); SetWindowTextW(g_scanOffsetY, b);
        _snwprintf(b, 64, L"%d", g_config.report.opacity); SetWindowTextW(g_reportOpacity, b);
        _snwprintf(b, 64, L"%d", g_config.report.scale); SetWindowTextW(g_reportScale, b);
    }
    SendMessageW(g_scanAutoCopy, BM_SETCHECK, g_config.scanner.auto_copy ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_scanSound, BM_SETCHECK, g_config.scanner.sound ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportModeCombo) SendMessageW(g_reportModeCombo, CB_SETCURSEL,
        g_config.report.mode == REPORT_MODE_AUTO ? 0 : 1, 0);
    if (g_reportHints) SendMessageW(g_reportHints, BM_SETCHECK, g_config.report.show_hints ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportHintsAnswers) SendMessageW(g_reportHintsAnswers, BM_SETCHECK, g_config.report.show_hints ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportAutoSendAnswers) SendMessageW(g_reportAutoSendAnswers, BM_SETCHECK,
        g_config.report.auto_send ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportOpacityAnswers) {
        wchar_t b[64];
        _snwprintf(b, 64, L"%d", g_config.report.opacity); SetWindowTextW(g_reportOpacityAnswers, b);
        _snwprintf(b, 64, L"%d", g_config.report.scale); SetWindowTextW(g_reportScaleAnswers, b);
    }
}

void ui_set_status(const wchar_t *text) {
    wcsncpy(g_statusBuffer, text ? text : L"", 255);
    g_statusBuffer[255] = 0;
    if (g_status) SetWindowTextW(g_status, g_statusBuffer);
    if (g_settingsStatus) SetWindowTextW(g_settingsStatus, g_statusBuffer);
}

void ui_refresh_categories(void) {
    /* Категории остались только как служебное поле зон кнопок в JSON.
       В интерфейсе биндов их больше нет. */
    ui_refresh_binds();
}

void ui_refresh_binds(void) {
    int i;
    if (!g_binds && !g_answers) return;
    g_refreshing = 1;
    if (g_binds) {
        SendMessageW(g_binds, LB_RESETCONTENT, 0, 0);
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            const wchar_t *kind;
            wchar_t *name, *detail;
            wchar_t line[512];
            int row;
            if (b->is_answer) continue;
            if (b->type == ACTION_COMMAND) kind = L"КОМАНДА";
            else if (b->type == ACTION_KEYS) kind = L"ДЕЙСТВИЕ";
            else if (b->type == ACTION_ADMIN_STATIC) kind = L"STATIC ID";
            else if (b->type == ACTION_SEQUENCE) kind = L"ЦЕПОЧКА";
            else kind = L"ТЕКСТ В ЧАТ";
            name = utf8_to_wide(b->name ? b->name : "Бинд");
            detail = utf8_to_wide((b->hotkey && *b->hotkey) ? b->hotkey :
                (b->trigger_count ? b->triggers[0] : "без клавиши"));
            _snwprintf(line, 512, L"%ls%ls\n%ls · %ls", b->enabled ? L"" : L"[выкл] ", name, kind, detail);
            row = (int)SendMessageW(g_binds, LB_ADDSTRING, 0, (LPARAM)line);
            SendMessageW(g_binds, LB_SETITEMDATA, row, i);
            free(name); free(detail);
        }
    }
    if (g_answers) {
        SendMessageW(g_answers, LB_RESETCONTENT, 0, 0);
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            wchar_t *cat;
            wchar_t title[160];
            wchar_t line[512];
            const wchar_t *zone;
            int row;
            if (!b->is_answer) continue;
            config_bind_short_title(b, title, 160);
            if (!title[0]) {
                wchar_t *name = utf8_to_wide(b->name ? b->name : "Ответ");
                wcsncpy(title, name, 159); title[159] = 0;
                free(name);
            }
            cat = utf8_to_wide(b->category ? b->category : "");
            if (wcsstr(cat, L"Персонаж") || wcsstr(cat, L"персонаж")) zone = L"ПЕРСОНАЖ";
            else if (wcsstr(cat, L"Задан") || wcsstr(cat, L"задан")) zone = L"ЗАДАНИЯ";
            else zone = L"ОБРАЩЕНИЕ";
            _snwprintf(line, 512, L"%ls%ls%ls\n%ls · %ls", b->enabled ? L"" : L"[выкл] ",
                b->show_in_reports ? L"" : L"[скрыта] ", title, zone,
                b->show_in_reports ? L"НА ПАНЕЛИ" : L"СКРЫТА");
            row = (int)SendMessageW(g_answers, LB_ADDSTRING, 0, (LPARAM)line);
            SendMessageW(g_answers, LB_SETITEMDATA, row, i);
            free(cat);
        }
    }
    if (g_adminList) {
        SendMessageW(g_adminList, LB_RESETCONTENT, 0, 0);
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            wchar_t *name, *trigger;
            wchar_t line[512];
            int row;
            if (b->is_answer || b->type != ACTION_ADMIN_STATIC) continue;
            name = utf8_to_wide(b->name ? b->name : "Команда");
            trigger = utf8_to_wide(b->trigger_count ? b->triggers[0] : "без сокращения");
            _snwprintf(line, 512, L"%ls\n%ls", name, trigger);
            row = (int)SendMessageW(g_adminList, LB_ADDSTRING, 0, (LPARAM)line);
            SendMessageW(g_adminList, LB_SETITEMDATA, row, i);
            free(name); free(trigger);
        }
    }
    g_refreshing = 0;
    if (g_currentPage == 2 && g_answers) {
        select_list_data(g_answers, g_currentBind);
        if (SendMessageW(g_answers, LB_GETCURSEL, 0, 0) < 0 && SendMessageW(g_answers, LB_GETCOUNT, 0, 0) > 0) {
            SendMessageW(g_answers, LB_SETCURSEL, 0, 0);
        }
        load_answer_editor(selected_list_data(g_answers));
    } else if (g_binds) {
        select_list_data(g_binds, g_currentBind);
        if (SendMessageW(g_binds, LB_GETCURSEL, 0, 0) < 0 && SendMessageW(g_binds, LB_GETCOUNT, 0, 0) > 0) {
            SendMessageW(g_binds, LB_SETCURSEL, 0, 0);
        }
        load_editor(selected_list_data(g_binds));
    }
}

void ui_edit_bind(int index) {
    Bind *b = config_bind_at(index);
    if (!b) return;
    ui_show();
    g_currentBind = index;
    if (b->is_answer) {
        switch_page(2);
        ui_refresh_binds();
        select_list_data(g_answers, index);
        load_answer_editor(index);
    } else {
        switch_page(1);
        ui_refresh_binds();
        select_list_data(g_binds, index);
        load_editor(index);
    }
}

static void refresh_scan_history(void) {
    int i;
    if (!g_scanHistory) return;
    SendMessageW(g_scanHistory, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_config.scanner.history_count; i++) {
        wchar_t *w = utf8_to_wide(g_config.scanner.history[i]);
        SendMessageW(g_scanHistory, LB_ADDSTRING, 0, (LPARAM)w);
        free(w);
    }
    if (g_config.scanner.last_static && *g_config.scanner.last_static) {
        set_text_utf8(g_scanValue, g_config.scanner.last_static);
    } else {
        SetWindowTextW(g_scanValue, L"—");
    }
}

void ui_scan_updated(void) {
    char id[64] = "";
    int confidence = 0;
    int completed = scanner_consume_completion();
    if (scanner_get_last_id(id, sizeof(id), &confidence) && *id) {
        set_text_utf8(g_scanValue, id);
    } else {
        SetWindowTextW(g_scanValue, L"—");
    }
    if (g_scanStatusLabel) SetWindowTextW(g_scanStatusLabel, scanner_status_text());
    if (completed) {
        int ok = scanner_last_result_ok();
        refresh_scan_history();
        if (ok) {
            int copied = 1;
            if (g_config.scanner.auto_copy) copied = scanner_copy_last_id();
            if (g_config.scanner.sound && input_is_game_active()) Beep(1650, 45);
            config_save();
            {
                wchar_t message[192];
                wchar_t *w = utf8_to_wide(id);
                _snwprintf(message, 192, copied ? L"Static ID %ls захвачен. В чате введите !dm." :
                    L"Static ID %ls захвачен, но буфер занят.", w);
                free(w);
                ui_tray_balloon(L"Static ID захвачен", message);
            }
            SetTimer(g_hwnd, 2, 1000, NULL);
        } else {
            SetTimer(g_hwnd, 2, 1800, NULL);
        }
    } else {
        refresh_scan_history();
    }
}

void ui_report_updated(void) {
    ui_refresh_binds();
}

static LRESULT CALLBACK prompt_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    PromptState *state = (PromptState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_CREATE) {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        state = (PromptState *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)state);
        return 0;
    }
    if (!state) return DefWindowProcW(hwnd, msg, wParam, lParam);
    if (msg == WM_COMMAND) {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            GetWindowTextW(state->edit, state->value, 511);
            state->result = 1;
            state->done = 1;
            return 0;
        }
        if (id == IDCANCEL) {
            state->done = 1;
            return 0;
        }
    }
    if (msg == WM_CLOSE) {
        state->done = 1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static int prompt_text(HWND parent, const wchar_t *title, const wchar_t *initial, wchar_t *out, size_t cap) {
    static int registered;
    PromptState state;
    MSG msg;
    RECT rc;
    int x, y;
    if (!registered) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = prompt_proc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"ROBPrompt400";
        RegisterClassW(&wc);
        registered = 1;
    }
    memset(&state, 0, sizeof(state));
    GetWindowRect(parent, &rc);
    x = rc.left + ((rc.right - rc.left) - sx(480)) / 2;
    y = rc.top + ((rc.bottom - rc.top) - sx(180)) / 2;
    state.hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"ROBPrompt400", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, x, y, sx(480), sx(180), parent, NULL, g_hInst, &state);
    if (!state.hwnd) return 0;
    CreateWindowExW(0, L"STATIC", title, WS_CHILD | WS_VISIBLE, sx(20), sx(18), sx(440), sx(24),
        state.hwnd, NULL, g_hInst, NULL);
    state.edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", initial ? initial : L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, sx(20), sx(56), sx(440), sx(30),
        state.hwnd, NULL, g_hInst, NULL);
    CreateWindowExW(0, L"BUTTON", L"Сохранить", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
        sx(248), sx(108), sx(104), sx(30), state.hwnd, (HMENU)IDOK, g_hInst, NULL);
    CreateWindowExW(0, L"BUTTON", L"Отмена", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        sx(358), sx(108), sx(104), sx(30), state.hwnd, (HMENU)IDCANCEL, g_hInst, NULL);
    EnableWindow(parent, FALSE);
    SetFocus(state.edit);
    while (!state.done && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(state.hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(parent, TRUE);
    if (IsWindow(state.hwnd)) DestroyWindow(state.hwnd);
    SetForegroundWindow(parent);
    if (state.result && out && cap) {
        wcsncpy(out, state.value, cap - 1);
        out[cap - 1] = 0;
        return 1;
    }
    return 0;
}

static int answer_zone_from_bind(const Bind *b) {
    const char *category = b && b->category ? b->category : "";
    if (strstr(category, "Персонаж") || strstr(category, "персонаж")) return 1;
    if (strstr(category, "Задан") || strstr(category, "задан")) return 2;
    return 0;
}

static const char *answer_zone_category(int zone) {
    if (zone == 1) return "Персонаж";
    if (zone == 2) return "Задания";
    return "Быстрые ответы";
}

static void load_answer_editor(int index) {
    Bind *b = config_bind_at(index);
    HWND controls[] = {g_answerName, g_reportTitle, g_answerZone, g_answerValue, g_answerEnabled,
        GetDlgItem(g_hwnd, IDC_SAVE_ANSWER)};
    int enabled = b && b->is_answer;
    int i;
    for (i = 0; i < (int)(sizeof(controls) / sizeof(controls[0])); i++) {
        if (controls[i]) EnableWindow(controls[i], enabled);
    }
    if (!enabled) {
        if (g_answerName) SetWindowTextW(g_answerName, L"");
        if (g_reportTitle) SetWindowTextW(g_reportTitle, L"");
        if (g_answerValue) SetWindowTextW(g_answerValue, L"");
        if (g_answerZone) SendMessageW(g_answerZone, CB_SETCURSEL, 0, 0);
        if (g_answerEnabled) SendMessageW(g_answerEnabled, BM_SETCHECK, BST_UNCHECKED, 0);
        return;
    }
    g_currentBind = index;
    set_text_utf8(g_answerName, b->name);
    set_text_utf8(g_reportTitle, b->report_title);
    set_text_utf8(g_answerValue, b->value);
    SendMessageW(g_answerZone, CB_SETCURSEL, answer_zone_from_bind(b), 0);
    SendMessageW(g_answerEnabled, BM_SETCHECK, b->enabled ? BST_CHECKED : BST_UNCHECKED, 0);
}

static int save_current_answer(void) {
    int index = g_answers ? selected_list_data(g_answers) : g_currentBind;
    Bind *b = config_bind_at(index);
    char *name, *title, *value;
    int zone;
    if (!b || !b->is_answer) return 0;
    name = get_text_utf8(g_answerName);
    title = get_text_utf8(g_reportTitle);
    value = get_text_utf8(g_answerValue);
    zone = (int)SendMessageW(g_answerZone, CB_GETCURSEL, 0, 0);
    if (zone < 0 || zone > 2) zone = 0;
    if (!*value) {
        ui_set_status(L"Введите текст, который кнопка вставит в поле ответа.");
        SetFocus(g_answerValue);
        free(name); free(title); free(value);
        return 0;
    }
    free(b->name); free(b->report_title); free(b->value); free(b->category);
    if (*name) b->name = name;
    else { b->name = xstrdup("Ответ"); free(name); }
    b->report_title = title;
    b->value = value;
    b->category = xstrdup(answer_zone_category(zone));
    b->type = ACTION_TEXT;
    b->is_answer = 1;
    b->enabled = SendMessageW(g_answerEnabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
    b->context = 2;
    b->open_chat = 0;
    b->send_enter = 0;
    b->trigger_enter = 0;
    config_save();
    ui_refresh_binds();
    select_list_data(g_answers, index);
    load_answer_editor(index);
    ui_set_status(L"Кнопка обращения сохранена отдельно от биндов.");
    return 1;
}

static void add_answer_ui(int zone) {
    int index = config_create_answer(zone);
    if (index < 0) return;
    g_currentBind = index;
    switch_page(2);
    ui_refresh_binds();
    select_list_data(g_answers, index);
    load_answer_editor(index);
    SetFocus(g_answerName);
    ui_set_status(L"Новая кнопка: укажите название и текст, затем сохраните.");
}

static void delete_answer_ui(void) {
    int index = g_answers ? selected_list_data(g_answers) : g_currentBind;
    Bind *b = config_bind_at(index);
    if (!b || !b->is_answer) return;
    if (MessageBoxW(g_hwnd, L"Удалить выбранную кнопку обращения?", L"Russia Online Binder",
        MB_YESNO | MB_ICONQUESTION) == IDYES) {
        config_delete_bind(index);
        g_currentBind = -1;
        ui_refresh_binds();
    }
}

static void toggle_answer_ui(void) {
    int index = selected_list_data(g_answers);
    Bind *b = config_bind_at(index);
    if (!b || !b->is_answer) return;
    b->show_in_reports = !b->show_in_reports;
    config_save();
    ui_refresh_binds();
    select_list_data(g_answers, index);
    load_answer_editor(index);
    ui_set_status(b->show_in_reports ? L"Кнопка возвращена на панель." : L"Кнопка убрана с панели.");
}

static void add_bind_ui(int type) {
    int index = config_create_bind(type, NULL);
    if (index < 0) return;
    g_currentBind = index;
    switch_page(1);
    ui_refresh_binds();
    select_list_data(g_binds, index);
    load_editor(index);
    SetFocus(g_name);
}

static void add_bind_in_current_category(void) {
    add_bind_ui(ACTION_TEXT);
}

static void add_category_bind_ui(const char *category, const char *name) {
    int zone = 0;
    int index;
    Bind *b;
    if (category && strstr(category, "Персонаж")) zone = 1;
    else if (category && strstr(category, "Задан")) zone = 2;
    index = config_create_answer(zone);
    if (index < 0) return;
    b = config_bind_at(index);
    if (name && *name) {
        free(b->name);
        b->name = xstrdup(name);
        config_save();
    }
    g_currentBind = index;
    switch_page(2);
    ui_refresh_binds();
    select_list_data(g_answers, index);
    load_answer_editor(index);
    SetFocus(g_answerName);
}

static void delete_bind_ui(void) {
    Bind *b;
    if (g_currentBind < 0) return;
    b = config_bind_at(g_currentBind);
    if (b && b->is_answer) { delete_answer_ui(); return; }
    if (MessageBoxW(g_hwnd, L"Удалить выбранный бинд?", L"Russia Online Binder",
        MB_YESNO | MB_ICONQUESTION) == IDYES) {
        config_delete_bind(g_currentBind);
        g_currentBind = -1;
        ui_refresh_binds();
        input_register_hotkeys();
    }
}

static int has_static_token_preview(const char *value) {
    return has_static_token(value);
}

static void create_dm_from_template(void) {
    char *value = get_text_utf8(g_scanTemplate);
    int i;
    if (!has_static_token_preview(value)) {
        ui_set_status(L"В шаблоне наказания нужен плейсхолдер {static}.");
        free(value);
        return;
    }
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (b->type == ACTION_ADMIN_STATIC && b->name && strcmp(b->name, "DM · 120 минут") == 0) {
            free(b->value);
            b->value = value;
            value = NULL;
            config_save();
            ui_refresh_binds();
            ui_set_status(L"Шаблон !dm обновлён.");
            break;
        }
    }
    if (value) {
        int index = config_create_bind(ACTION_ADMIN_STATIC, "Админ · Static ID");
        Bind *b = config_bind_at(index);
        if (b) {
            free(b->name); free(b->value);
            b->name = xstrdup("DM · 120 минут");
            b->value = value;
            b->trigger_count = 0;
            b->triggers = NULL;
            b->triggers = (char **)xrealloc(b->triggers, sizeof(char *));
            b->triggers[b->trigger_count++] = xstrdup("!dm ");
            b->triggers = (char **)xrealloc(b->triggers, sizeof(char *) * 2);
            b->triggers[b->trigger_count++] = xstrdup("!вь ");
            config_save();
            ui_refresh_binds();
            ui_set_status(L"Создан шаблон !dm.");
        }
        value = NULL;
    }
    free(value);
}

static int copy_config_to(const wchar_t *target) {
    wchar_t source[MAX_PATH];
    config_path(source, MAX_PATH);
    config_save();
    return CopyFileW(source, target, FALSE);
}

static void export_config_ui(void) {
    OPENFILENAMEW ofn;
    wchar_t path[MAX_PATH] = L"RussiaOnlineBinder-config.json";
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"JSON\0*.json\0Все файлы\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"json";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        ui_set_status(copy_config_to(path) ? L"Настройки экспортированы." : L"Не удалось экспортировать настройки.");
    }
}

static void import_config_ui(void) {
    OPENFILENAMEW ofn;
    wchar_t path[MAX_PATH] = L"";
    wchar_t target[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"JSON\0*.json\0Все файлы\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    if (MessageBoxW(g_hwnd, L"Заменить текущие настройки выбранным файлом?", L"Импорт",
        MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    config_path(target, MAX_PATH);
    if (!CopyFileW(path, target, FALSE)) {
        ui_set_status(L"Не удалось импортировать файл.");
        return;
    }
    config_load();
    scanner_init();
    load_settings_controls();
    ui_refresh_categories();
    ui_scan_updated();
    input_register_hotkeys();
    ui_set_status(L"Настройки импортированы.");
}

static void open_config_folder(void) {
    wchar_t path[MAX_PATH];
    wchar_t folder[MAX_PATH];
    wchar_t *slash;
    config_path(path, MAX_PATH);
    wcsncpy(folder, path, MAX_PATH - 1);
    folder[MAX_PATH - 1] = 0;
    slash = wcsrchr(folder, L'\\');
    if (slash) *slash = 0;
    ShellExecuteW(g_hwnd, L"open", folder, NULL, NULL, SW_SHOWNORMAL);
}

static void reset_config_ui(void) {
    if (MessageBoxW(g_hwnd, L"Вернуть все бинды и настройки к заводским?", L"Сброс настроек",
        MB_YESNO | MB_ICONWARNING) != IDYES) return;
    config_defaults();
    config_save();
    scanner_init();
    g_currentBind = -1;
    load_settings_controls();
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
    /* Глобальные клавиши не должны превращаться в системные уведомления,
       когда пользователь работает в другой программе. Статусы остаются
       в окне биндера. */
    if (!input_is_game_active()) return;
    if (!g_trayAdded) add_tray();
    if (!g_trayAdded) return;
    g_tray.uFlags = NIF_INFO;
    wcsncpy(g_tray.szInfoTitle, title ? title : L"", 63); g_tray.szInfoTitle[63] = 0;
    wcsncpy(g_tray.szInfo, text ? text : L"", 255); g_tray.szInfo[255] = 0;
    g_tray.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
}

static void show_tray_menu(void) {
    HMENU menu = CreatePopupMenu();
    POINT pt;
    wchar_t openLabel[192];
    wchar_t *hotkey = utf8_to_wide(g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
    AppendMenuW(menu, MF_STRING, 0, L"Russia Online Binder v" APP_VERSION);
    EnableMenuItem(menu, 0, MF_BYCOMMAND | MF_GRAYED);
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    _snwprintf(openLabel, 192, L"Открыть панель\t%ls", hotkey);
    AppendMenuW(menu, MF_STRING, IDC_TRAY_OPEN, openLabel);
    AppendMenuW(menu, MF_STRING, IDC_TRAY_SETTINGS, L"Настройки");
    AppendMenuW(menu, MF_STRING, IDC_TRAY_COPY_ID, L"Копировать последний Static ID");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, IDC_TRAY_EXIT, L"Выход");
    free(hotkey);
    GetCursorPos(&pt);
    SetForegroundWindow(g_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, g_hwnd, NULL);
    DestroyMenu(menu);
    PostMessageW(g_hwnd, WM_NULL, 0, 0);
}

static void focus_window(HWND hwnd) {
    HWND foreground;
    DWORD foreground_thread;
    DWORD current_thread;
    BOOL attached = FALSE;
    if (!hwnd || !IsWindow(hwnd)) return;
    if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    BringWindowToTop(hwnd);
    foreground = GetForegroundWindow();
    foreground_thread = foreground ? GetWindowThreadProcessId(foreground, NULL) : 0;
    current_thread = GetCurrentThreadId();
    if (foreground_thread && foreground_thread != current_thread) {
        attached = AttachThreadInput(current_thread, foreground_thread, TRUE);
    }
    SetForegroundWindow(hwnd);
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
    if (attached) AttachThreadInput(current_thread, foreground_thread, FALSE);
}

static int main_window_is_foreground(void) {
    HWND foreground = GetForegroundWindow();
    if (!foreground) return 0;
    if (foreground == g_hwnd) return 1;
    return GetAncestor(foreground, GA_ROOT) == g_hwnd;
}

/* Alt+Tab не закрывает панель, но окно не должно оставаться поверх всех
   программ. Состояние (биндер, обращения, чат, курсор) храним отдельно от
   видимости: при возвращении в игровой контекст всё восстанавливается. */
static void sync_game_presentation(void) {
    HWND game;
    int in_game_context;
    if (!g_overGame) {
        g_gamePresentationActive = -1;
        return;
    }
    if (!IsWindowVisible(g_hwnd)) {
        g_gamePresentationActive = -1;
        return;
    }
    game = input_game_window();
    in_game_context = (input_is_game_active() || main_window_is_foreground()) && game && IsWindow(game);
    /* Не дёргаем topmost-состояние каждые 50 мс: в borderless это даёт
       мерцание и кратковременное исчезновение окна/overlay. Меняем Z-order
       только при реальном переходе между игрой и другой программой. */
    if (in_game_context) {
        if (g_gamePresentationActive != 1) {
            SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            g_gamePresentationActive = 1;
        }
    } else if (g_gamePresentationActive != 0) {
        SetWindowPos(g_hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        g_gamePresentationActive = 0;
    }
}

void ui_show(void) {
    HWND game = input_game_window();
    int game_present = game && IsWindow(game);
    HMONITOR monitor = game_present ? MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST)
        : MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi;
    RECT rc;
    int w = sx(CLIENT_W), h = sx(CLIENT_H), x, y;
    report_overlay_hide();
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(monitor, &mi);
    if (w > mi.rcWork.right - mi.rcWork.left) w = mi.rcWork.right - mi.rcWork.left;
    if (h > mi.rcWork.bottom - mi.rcWork.top) h = mi.rcWork.bottom - mi.rcWork.top;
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
    g_gamePresentationActive = game_present ? 1 : 0;
    {
        LONG_PTR ex = GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE);
        if (!(ex & WS_EX_LAYERED)) SetWindowLongPtrW(g_hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
    }
    SetLayeredWindowAttributes(g_hwnd, 0, game_present ? 225 : 255, LWA_ALPHA);
    SetWindowPos(g_hwnd, game_present ? HWND_TOPMOST : HWND_NOTOPMOST, x, y, w, h,
        SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    ShowWindow(g_hwnd, IsIconic(g_hwnd) ? SW_RESTORE : SW_SHOW);
    focus_window(g_hwnd);
    if (g_gameStatus) SetWindowTextW(g_gameStatus, input_game_mode());
}

void ui_hide(void) {
    HWND game = input_game_window();
    ShowWindow(g_hwnd, SW_HIDE);
    if (g_overGame && game && IsWindow(game)) focus_window(game);
    g_overGame = 0;
    g_gamePresentationActive = -1;
    if (!g_trayHintShown) {
        ui_tray_balloon(L"Биндер остался в трее", L"Правый клик по значку: открыть панель, настройки или полностью выйти.");
        g_trayHintShown = 1;
    }
}

void ui_toggle(void) {
    HWND foreground = GetForegroundWindow();
    /* Окно могло остаться видимым, но уйти за GTA. В этом случае Alt+E
       должен поднять его на передний план, а не «закрыть» впустую. */
    if (IsWindowVisible(g_hwnd) && (foreground == g_hwnd || (foreground && IsChild(g_hwnd, foreground)))) {
        ui_hide();
    } else {
        ui_show();
    }
}

static void ui_toggle_guarded(void) {
    DWORD now = GetTickCount();
    if (now - g_lastToggleAt < 300) return;
    g_lastToggleAt = now;
    ui_toggle();
}

static int is_primary_button(int id) {
    return id == IDC_SAVE || id == IDC_SAVE_SETTINGS || id == IDC_SAVE_SCAN ||
        id == IDC_SAVE_APPEARANCE || id == IDC_SCAN_CREATE_DM || id == IDC_SCAN_TEST ||
        id == IDC_TEST_REPORT;
}

static int is_danger_button(int id) {
    return id == IDC_TRAY_EXIT || id == IDC_RESET_CONFIG || id == IDC_DEL_BIND || id == IDC_DEL_CAT;
}

static int is_nav_button(int id) {
    return id == IDC_NAV_HOME || id == IDC_NAV_BINDS || id == IDC_NAV_ANSWERS ||
        id == IDC_NAV_SCAN || id == IDC_NAV_SETTINGS;
}

static int nav_page_for(int id) {
    if (id == IDC_NAV_HOME) return 0;
    if (id == IDC_NAV_BINDS) return 1;
    if (id == IDC_NAV_ANSWERS) return 2;
    if (id == IDC_NAV_SCAN) return 3;
    if (id == IDC_NAV_SETTINGS) return 4;
    return -1;
}

static void draw_button(const DRAWITEMSTRUCT *dis) {
    int id = (int)dis->CtlID;
    int nav = is_nav_button(id);
    int navPage = nav_page_for(id);
    int active = nav && navPage == g_currentPage;
    int primary = is_primary_button(id);
    int danger = is_danger_button(id);
    int pressed = (dis->itemState & ODS_SELECTED) != 0;
    int disabled = (dis->itemState & ODS_DISABLED) != 0;
    int focus = (dis->itemState & ODS_FOCUS) != 0;
    int hover = 0;
    COLORREF bg = COL_CARD_ALT, border = COL_BORDER, textColor = COL_TEXT;
    RECT rc = dis->rcItem;
    {
        POINT pt;
        RECT wr;
        GetCursorPos(&pt);
        GetWindowRect(dis->hwndItem, &wr);
        hover = PtInRect(&wr, pt);
    }
    HBRUSH brush;
    HPEN pen;
    HGDIOBJ oldBrush, oldPen;
    wchar_t text[160];
    if (active) {
        bg = hover ? RGB(126, 24, 39) : COL_ACCENT_DIM;
        border = hover ? COL_ACCENT_HOT : COL_ACCENT_DIM;
        textColor = RGB(255, 214, 220);
    } else if (primary) {
        bg = pressed ? RGB(184, 29, 48) : (hover ? COL_ACCENT_HOT : COL_ACCENT);
        border = bg;
        textColor = RGB(255, 255, 255);
    } else if (pressed) {
        bg = RGB(34, 34, 42);
    } else if (hover) {
        bg = nav ? RGB(23, 23, 30) : RGB(42, 42, 52);
        border = nav ? RGB(49, 32, 39) : COL_BORDER_HOT;
    } else if (nav) {
        bg = COL_SIDEBAR;
        border = COL_SIDEBAR;
    }
    if (focus && !primary) border = COL_ACCENT;
    if (danger && !pressed) textColor = RGB(255, 139, 148);
    if (disabled) {
        bg = RGB(24, 24, 29);
        border = RGB(34, 34, 41);
        textColor = RGB(82, 82, 94);
    }
    brush = CreateSolidBrush(bg);
    pen = CreatePen(PS_SOLID, 1, border);
    oldBrush = SelectObject(dis->hDC, brush);
    oldPen = SelectObject(dis->hDC, pen);
    RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, sx(nav ? 9 : 7), sx(nav ? 9 : 7));
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
    if (active) {
        RECT bar = {rc.left + sx(2), rc.top + sx(10), rc.left + sx(5), rc.bottom - sx(10)};
        HBRUSH accent = CreateSolidBrush(COL_ACCENT_HOT);
        FillRect(dis->hDC, &bar, accent);
        DeleteObject(accent);
    }
    GetWindowTextW(dis->hwndItem, text, 160);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, textColor);
    SelectObject(dis->hDC, (nav || primary) ? g_fontBold : g_font);
    if (nav) {
        rc.left += sx(20);
        rc.right -= sx(8);
        DrawTextW(dis->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    } else {
        DrawTextW(dis->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}

static void draw_listbox_item(const DRAWITEMSTRUCT *dis) {
    wchar_t text[512];
    wchar_t *line2;
    RECT rc = dis->rcItem;
    int selected = (dis->itemState & ODS_SELECTED) != 0;
    COLORREF bg = selected ? COL_ACCENT_DIM : ((dis->itemID & 1) ? COL_FIELD_ALT : COL_FIELD);
    HBRUSH brush = CreateSolidBrush(bg);
    FillRect(dis->hDC, &rc, brush);
    DeleteObject(brush);
    if (selected) {
        RECT bar = {rc.left, rc.top, rc.left + sx(3), rc.bottom};
        HBRUSH accent = CreateSolidBrush(COL_ACCENT_HOT);
        FillRect(dis->hDC, &bar, accent);
        DeleteObject(accent);
    }
    /* В owner-draw LISTBOX текст строки нужно брать через LB_GETTEXT.
       GetWindowTextW относится ко всему контролу и давал пустые строки. */
    if (dis->itemID == (UINT)-1) {
        text[0] = 0;
    } else {
        int len = (int)SendMessageW(dis->hwndItem, LB_GETTEXTLEN, dis->itemID, 0);
        if (len < 0) len = 0;
        if (len > 511) len = 511;
        if (len) SendMessageW(dis->hwndItem, LB_GETTEXT, dis->itemID, (LPARAM)text);
        text[len] = 0;
    }
    line2 = wcschr(text, L'\n');
    if (line2) *line2++ = 0;
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, selected ? RGB(255, 231, 234) : COL_TEXT);
    SelectObject(dis->hDC, g_font);
    {
        RECT first = {rc.left + sx(12), rc.top + sx(3), rc.right - sx(8), rc.top + sx(21)};
        DrawTextW(dis->hDC, text, -1, &first, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    if (line2 && *line2) {
        RECT second = {rc.left + sx(12), rc.top + sx(20), rc.right - sx(8), rc.bottom - sx(2)};
        SetTextColor(dis->hDC, selected ? RGB(245, 172, 182) : COL_MUTED);
        SelectObject(dis->hDC, g_fontSmall);
        DrawTextW(dis->hDC, line2, -1, &second, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    if (dis->itemState & ODS_FOCUS) {
        RECT focus = rc;
        InflateRect(&focus, -sx(2), -sx(2));
        DrawFocusRect(dis->hDC, &focus);
    }
}

static void draw_combo_item(const DRAWITEMSTRUCT *dis) {
    wchar_t *text;
    RECT rc = dis->rcItem;
    int is_list_item = dis->itemID != (UINT)-1;
    int sel = is_list_item ? (int)dis->itemID
        : (int)SendMessageW(dis->hwndItem, CB_GETCURSEL, 0, 0);
    int selected = is_list_item && (dis->itemState & ODS_SELECTED) != 0;
    HBRUSH brush;
    if (sel >= 0 && sel < (int)SendMessageW(dis->hwndItem, CB_GETCOUNT, 0, 0)) {
        text = combo_item_text(dis->hwndItem, sel);
    } else {
        int len = GetWindowTextLengthW(dis->hwndItem);
        text = (wchar_t *)xmalloc(((size_t)len + 1) * sizeof(wchar_t));
        if (len) GetWindowTextW(dis->hwndItem, text, len + 1);
        text[len] = 0;
    }
    brush = CreateSolidBrush(selected ? COL_ACCENT_DIM : COL_FIELD);
    FillRect(dis->hDC, &rc, brush);
    DeleteObject(brush);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, selected ? RGB(255, 231, 234) : COL_TEXT);
    SelectObject(dis->hDC, g_font);
    rc.left += sx(9);
    DrawTextW(dis->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    free(text);
}

static void paint_card(HDC dc, int x, int y, int r, int b, const wchar_t *caption) {
    fill_round(dc, x, y, r, b, 12, COL_CARD, COL_BORDER);
    if (caption && *caption) draw_text(dc, caption, x + 18, y + 14, r - 18, y + 36,
        g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static void paint_header(HDC dc, const wchar_t *title, const wchar_t *subtitle) {
    draw_text(dc, title, CONTENT_X, 74, 850, 106, g_fontTitle, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, subtitle, CONTENT_X, 108, 1100, 124, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static void paint_ui(HWND hwnd, HDC dc) {
    RECT side = {0, 0, sx(SIDEBAR_W), sx(CLIENT_H)};
    RECT top = {0, 0, sx(CLIENT_W), sx(TITLE_H)};
    HBRUSH sideBrush = CreateSolidBrush(COL_SIDEBAR);
    HBRUSH topBrush = CreateSolidBrush(COL_BG);
    int bindCount = 0, i;
    wchar_t number[64];
    (void)hwnd;
    FillRect(dc, &side, sideBrush);
    FillRect(dc, &top, topBrush);
    DeleteObject(sideBrush);
    DeleteObject(topBrush);

    fill_round(dc, 18, 17, 58, 57, 11, COL_ACCENT, COL_ACCENT);
    draw_text(dc, L"R", 18, 17, 58, 57, g_fontTitle, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"RUSSIA ONLINE", 70, 14, 300, 36, g_fontBold, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"ADMIN BINDER", 70, 35, 300, 54, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fill_round(dc, 318, 21, 382, 47, 8, COL_CARD_ALT, COL_BORDER);
    draw_text(dc, L"v" APP_VERSION, 318, 21, 382, 47, g_fontCaption, COL_MUTED, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    draw_text(dc, L"НАВИГАЦИЯ", 20, 84, 190, 104, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fill_round(dc, 14, 676, 204, 758, 12, COL_CARD, COL_BORDER);
    draw_text(dc, L"БЫСТРОЕ ОТКРЫТИЕ", 28, 690, 190, 710, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    {
        wchar_t *w = utf8_to_wide(g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
        draw_text(dc, w, 28, 710, 190, 738, g_fontBold, COL_ACCENT_HOT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        free(w);
    }
    draw_text(dc, L"× — в трей · выход в меню трея", 28, 738, 192, 754, g_fontSmall, COL_MUTED,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    for (i = 0; i < g_config.bind_count; i++) {
        if (!g_config.binds[i].is_answer && g_config.binds[i].enabled) bindCount++;
    }

    if (g_currentPage == 0) {
        paint_header(dc, L"Обзор", L"ВСЁ НЕОБХОДИМОЕ ДЛЯ РАБОТЫ В ОБРАЩЕНИЯХ — В ОДНОМ ОКНЕ");
        paint_card(dc, CONTENT_X, 126, 474, 226, L"СТАТУС");
        paint_card(dc, 490, 126, 722, 226, L"АКТИВНЫЕ БИНДЫ");
        paint_card(dc, 738, 126, 970, 226, L"ПОСЛЕДНИЙ STATIC ID");
        paint_card(dc, 986, 126, CONTENT_R, 226, L"ВЕРСИЯ");
        draw_text(dc, input_game_mode(), CONTENT_X + 18, 164, 456, 198, g_fontTitle, COL_OK,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        _snwprintf(number, 64, L"%d", bindCount);
        draw_text(dc, number, 508, 164, 704, 214, g_fontHuge, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        {
            char id[64];
            int confidence = 0;
            wchar_t *w;
            if (!scanner_get_last_id(id, sizeof(id), &confidence) || !*id) strcpy(id, "—");
            w = utf8_to_wide(id);
            draw_text(dc, w, 756, 164, 952, 214, g_fontHuge, COL_ACCENT_HOT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            free(w);
        }
        draw_text(dc, L"v" APP_VERSION, 1004, 164, 1198, 198, g_fontTitle, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Majestic edition", 1004, 198, 1198, 218, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        paint_card(dc, CONTENT_X, 244, 850, 438, L"БЫСТРЫЙ СТАРТ");
        paint_card(dc, 866, 244, CONTENT_R, 438, L"СТАТУС СИСТЕМЫ");
        draw_text(dc, L"1", CONTENT_X + 20, 282, CONTENT_X + 52, 316, g_fontBold, COL_ACCENT_HOT, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Настройте чат-бинды и отдельные кнопки обращений", CONTENT_X + 62, 280, 828, 316,
            g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"2", CONTENT_X + 20, 326, CONTENT_X + 52, 360, g_fontBold, COL_ACCENT_HOT, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"В GTA нажмите 4 — появятся отдельные кнопки ответов", CONTENT_X + 62, 324, 828, 360,
            g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"3", CONTENT_X + 20, 370, CONTENT_X + 52, 404, g_fontBold, COL_ACCENT_HOT, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Зажмите клавишу сканера, наведите рамку на Static ID и отпустите", CONTENT_X + 62, 368, 828, 408,
            g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Alt+E", 886, 282, 972, 310, g_fontBold, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"открыть / скрыть", 980, 282, 1196, 310, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Окно и tray", 886, 326, 1010, 352, g_fontBold, COL_OK, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"готовы к работе", 1010, 326, 1196, 352, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"RU / EN", 886, 370, 972, 396, g_fontBold, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"сокращения и Numpad", 980, 370, 1196, 396, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        paint_card(dc, CONTENT_X, 456, CONTENT_R, 722, L"БЫСТРЫЕ ДЕЙСТВИЯ");
        draw_text(dc, L"Новый ответ сразу получает отдельную кнопку в игровом разделе «Обращения».", CONTENT_X + 18, 492,
            CONTENT_R - 18, 516, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Все настройки доступны в интерфейсе. Скрытых параметров в config.json не требуется.",
            CONTENT_X + 18, 642, CONTENT_R - 18, 668, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (g_currentPage == 1) {
        int type = g_type ? (int)SendMessageW(g_type, CB_GETCURSEL, 0, 0) : ACTION_TEXT;
        paint_header(dc, L"Бинды", L"ТОЛЬКО ЧАТ И ДЕЙСТВИЯ · КНОПКИ ОБРАЩЕНИЙ В ОТДЕЛЬНОМ РАЗДЕЛЕ");
        paint_card(dc, CONTENT_X, 126, 724, 722, L"СПИСОК БИНДОВ");
        paint_card(dc, 740, 126, CONTENT_R, 722, L"РЕДАКТОР БИНДА");
        draw_text(dc, L"НАЗВАНИЕ", 758, 166, 1200, 184, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ТИП", 758, 226, 1200, 244, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"СОЧЕТАНИЕ КЛАВИШ · НЕОБЯЗАТЕЛЬНО", 758, 286, 1200, 304,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"КОРОТКИЕ КОМАНДЫ В ЧАТЕ · ПО ОДНОМУ В СТРОКЕ", 758, 346, 1200, 364,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, type == ACTION_KEYS ? L"СОЧЕТАНИЕ ДЕЙСТВИЯ"
            : (type == ACTION_SEQUENCE ? L"ШАГИ ЦЕПОЧКИ · КАЖДАЯ СТРОКА ОТДЕЛЬНО" : L"ТЕКСТ / КОМАНДА"),
            758, 430, 1058, 448, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (type == ACTION_SEQUENCE) {
            draw_text(dc, L"Каждая строка — шаг: @Ctrl+Shift+F1 — клавиши, /команда — команда в чат, обычный текст — сообщение. Команда .start в чате запускает цепочку по Enter.",
                758, 608, 1198, 666, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        } else if (type == ACTION_KEYS) {
            draw_text(dc, L"Пример: Ctrl+Shift+F1. Действие срабатывает только в активной GTA. Из чата его можно вызвать командой из поля выше.",
                758, 608, 1198, 666, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        } else {
            draw_text(dc, L"{static} — Static ID · {clipboard} — буфер · {time} / {date}. Чат-команда, например .start, запускает этот же бинд по Enter.",
                758, 608, 1198, 666, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        }
        draw_text(dc, L"Бинд не создаёт кнопку в обращениях. Для этого используйте отдельный раздел «Кнопки обращений».",
            260, 724, 706, 744, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (g_currentPage == 2) {
        paint_header(dc, L"Кнопки обращений", L"ОТДЕЛЬНО ОТ БИНДОВ · КЛИК → ВСТАВКА · ENTER ПО «АВТООТПРАВКЕ»");
        paint_card(dc, CONTENT_X, 126, 718, 722, L"КАК ЭТО ВЫГЛЯДИТ В GTA");
        paint_card(dc, 734, 126, CONTENT_R, 722, L"КНОПКИ · ОТДЕЛЬНЫЙ СПИСОК");
        draw_text(dc, L"После 4 поверх игры появятся только отдельные кнопки:", CONTENT_X + 18, 162, 698, 188,
            g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ПЕРСОНАЖ", CONTENT_X + 24, 206, 370, 230, g_fontCaption, COL_ACCENT_HOT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ЗАДАНИЯ", CONTENT_X + 24, 294, 370, 318, g_fontCaption, COL_ACCENT_HOT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ОБРАЩЕНИЕ · БЫСТРЫЕ ОТВЕТЫ", CONTENT_X + 24, 382, 680, 406, g_fontCaption, COL_ACCENT_HOT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Без галочки отправку завершаете вы. С «Автоотправкой» биндер после вставки сам нажимает Enter.",
            CONTENT_X + 24, 650, 694, 682, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        draw_text(dc, L"Кнопки можно двигать, растягивать и редактировать в режиме раскладки.",
            CONTENT_X + 24, 688, 694, 714, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
    } else if (g_currentPage == 3) {
        paint_header(dc, L"Static ID", L"УДЕРЖИВАЙТЕ КЛАВИШУ · НАВЕДИТЕ РАМКУ · ОТПУСТИТЕ ДЛЯ РАСПОЗНАВАНИЯ");
        paint_card(dc, CONTENT_X, 126, 718, 314, L"ПОСЛЕДНИЙ STATIC ID");
        paint_card(dc, 734, 126, CONTENT_R, 314, L"БЫСТРЫЙ СЦЕНАРИЙ");
        paint_card(dc, CONTENT_X, 322, 718, 722, L"НАСТРОЙКИ ЗАХВАТА И ИСТОРИЯ");
        paint_card(dc, 734, 322, CONTENT_R, 722, L"АДМИН-КОМАНДЫ И НАКАЗАНИЯ");
        draw_text(dc, L"СОЧЕТАНИЕ СКАНИРОВАНИЯ", CONTENT_X + 18, 260, 700, 278, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"1  Зажмите клавишу сканера в GTA", 752, 162, 1198, 186, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"2  Наведите рамку на число Static ID", 752, 188, 1198, 212, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"3  Отпустите клавишу — ID попадёт в {static}", 752, 214, 1198, 238, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"4  Введите !dm в чате или нажмите кнопку ответа", 752, 240, 1198, 264, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ФОРМА, РАЗМЕР И СМЕЩЕНИЕ РАМКИ", CONTENT_X + 18, 360, 700, 380, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ШИРИНА", CONTENT_X + 18, 390, 340, 408, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ВЫСОТА", 352, 390, 448, 408, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"СДВИГ X", 464, 390, 560, 408, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"СДВИГ Y", 576, 390, 672, 408, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ИСТОРИЯ · ДВОЙНОЙ КЛИК — ВЫБРАТЬ", CONTENT_X + 18, 516, 700, 536, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Двойной клик по команде открывает её в редакторе.", 752, 548, 1198, 570,
            g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ШАБЛОН ДЛЯ !dm", 752, 588, 1198, 608, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        paint_header(dc, L"Настройки", L"КЛАВИШИ · БУФЕР ОБМЕНА · ОФОРМЛЕНИЕ · ДАННЫЕ · ФОНОВЫЙ РЕЖИМ");
        paint_card(dc, CONTENT_X, 126, 718, 356, L"ГОРЯЧИЕ КЛАВИШИ");
        paint_card(dc, 734, 126, CONTENT_R, 356, L"ФАЙЛ НАСТРОЕК");
        paint_card(dc, CONTENT_X, 360, 718, 632, L"ПАнель кнопок и обслуживание");
        paint_card(dc, 734, 360, CONTENT_R, 632, L"РАБОТА В ФОНЕ");
        draw_text(dc, L"КЛАВИША ОТКРЫТИЯ ПАНЕЛИ", CONTENT_X + 18, 166, 700, 186, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Одна клавиша или Ctrl / Alt / Shift / Win.", CONTENT_X + 18, 254,
            698, 274, g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        {
            wchar_t path[MAX_PATH];
            config_path(path, MAX_PATH);
            draw_text(dc, path, 752, 164, 1198, 206, g_fontSmall, COL_TEXT, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
        }
        draw_text(dc, L"Экспорт переносит бинды, сокращения, клавиши, сканер и оформление.", 752, 218,
            1198, 256, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        draw_text(dc, L"ПРОЗРАЧНОСТЬ  ·  140–255", CONTENT_X + 18, 400, 390, 420, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"МАСШТАБ, %  ·  80–140", 410, 400, 700, 420, g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"× скрывает панель, но не завершает биндер. Значок возле часов остаётся доступен.",
            752, 404, 1198, 452, g_font, COL_TEXT, DT_LEFT | DT_WORDBREAK);
        draw_text(dc, L"Полный выход: правый клик по значку в трее → «Выход» либо красная кнопка ниже.",
            752, 476, 1198, 522, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        draw_text(dc, L"Раскладка: движение кнопок, размер за край, двойной клик — текст.",
            752, 524, 1198, 544, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
    }
}

static void paint_window_buffered(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC paint_dc = BeginPaint(hwnd, &ps);
    RECT rc;
    HDC mem;
    HBITMAP bitmap;
    HGDIOBJ old_bitmap;
    int w, h;
    GetClientRect(hwnd, &rc);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }
    mem = CreateCompatibleDC(paint_dc);
    bitmap = CreateCompatibleBitmap(paint_dc, w, h);
    if (!mem || !bitmap) {
        if (bitmap) DeleteObject(bitmap);
        if (mem) DeleteDC(mem);
        paint_ui(hwnd, paint_dc);
        EndPaint(hwnd, &ps);
        return;
    }
    old_bitmap = SelectObject(mem, bitmap);
    paint_ui(hwnd, mem);
    BitBlt(paint_dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static void create_home_page(HWND hwnd) {
    g_buildingPage = 0;
    make_button(hwnd, L"+  Кнопка обращения", IDC_ADD_ANSWER, 260, 532, 196, 34);
    make_button(hwnd, L"+  Команда", IDC_NEW_COMMAND, 472, 532, 196, 34);
    make_button(hwnd, L"+  Сочетание", IDC_NEW_KEYS, 684, 532, 196, 34);
    make_button(hwnd, L"+  Наказание", IDC_NEW_ADMIN, 896, 532, 196, 34);
    make_button(hwnd, L"Настроить кнопки в GTA", IDC_GO_ANSWERS, 260, 580, 252, 34);
    make_button(hwnd, L"Открыть сканер", IDC_GO_SCAN, 528, 580, 220, 34);
    make_button(hwnd, L"Перейти в игру", IDC_OPEN_GAME, 764, 580, 220, 34);
}

static void create_binds_page(HWND hwnd) {
    g_buildingPage = 1;
    g_binds = make_list(hwnd, IDC_BINDS, 260, 162, 446, 474);
    make_button(hwnd, L"+  Добавить", IDC_ADD_BIND, 260, 648, 224, 28);
    make_button(hwnd, L"Удалить", IDC_DEL_BIND, 494, 648, 212, 28);
    make_label(hwnd, L"Кнопки обращений настраиваются в отдельном разделе слева.",
        260, 684, 446, 30, g_fontSmall);

    g_name = make_edit(hwnd, IDC_NAME, 758, 186, 440, 28, 0);
    g_type = make_combo(hwnd, IDC_TYPE, 758, 246, 440, 180);
    g_hotkey = make_edit(hwnd, IDC_HOTKEY, 758, 306, 264, 28, 0);
    g_captureBind = make_button(hwnd, L"Назначить", IDC_CAPTURE_BIND, 1032, 306, 166, 28);
    g_triggers = make_edit(hwnd, IDC_TRIGGERS, 758, 366, 440, 56, 1);
    g_value = make_edit(hwnd, IDC_VALUE, 758, 450, 440, 110, 1);
    make_button(hwnd, L"+ {static}", IDC_INSERT_STATIC, 1076, 424, 122, 22);
    g_enabled = make_check(hwnd, L"Бинд включён", IDC_ENABLED, 758, 574, 200, 22);
    g_sendEnter = make_check(hwnd, L"Enter после отправки", IDC_SENDENTER, 972, 574, 226, 22);
    make_button(hwnd, L"Проверить", IDC_TEST, 758, 682, 132, 28);
    make_button(hwnd, L"Сохранить и проверить", IDC_SAVE, 900, 682, 298, 28);

    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Текст в чат");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Команда в чат");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Действие · клавиши");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Команда · {static}");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Цепочка · чат / клавиши");
    SendMessageW(g_type, CB_SETCURSEL, 0, 0);
}

static void create_answers_page(HWND hwnd) {
    g_buildingPage = 2;
    make_label(hwnd, L"ПРОЗРАЧНОСТЬ · 140–255", CONTENT_X + 18, 430, 190, 20, g_fontCaption);
    g_reportOpacityAnswers = make_edit(hwnd, IDC_REPORT_OPACITY, 260, 456, 120, 28, 0);
    make_label(hwnd, L"МАСШТАБ, % · 80–140", 410, 430, 220, 20, g_fontCaption);
    g_reportScaleAnswers = make_edit(hwnd, IDC_REPORT_SCALE, 410, 456, 120, 28, 0);
    g_reportHintsAnswers = make_check(hwnd, L"Показывать подсказки на панелях", IDC_REPORT_HINTS, 260, 496, 430, 24);
    g_reportAutoSendAnswers = make_check(hwnd, L"Автоотправка · Enter после вставки", IDC_REPORT_AUTOSEND, 260, 614, 430, 24);
    make_button(hwnd, L"Сохранить оформление", IDC_SAVE_APPEARANCE, 260, 536, 210, 30);
    make_button(hwnd, L"Показать превью", IDC_TEST_REPORT, 486, 536, 210, 30);
    make_button(hwnd, L"Двигать / размер", IDC_EDIT_LAYOUT, 260, 580, 210, 28);
    make_button(hwnd, L"Перейти к настройкам", IDC_GO_SETTINGS, 486, 580, 210, 28);

    g_answers = make_list(hwnd, IDC_ANSWER_LIST, 752, 162, 446, 190);
    make_button(hwnd, L"Скрыть / вернуть", IDC_ANSWER_TOGGLE, 752, 362, 140, 28);
    make_button(hwnd, L"Удалить", IDC_DEL_ANSWER, 902, 362, 130, 28);
    make_button(hwnd, L"+  Кнопка", IDC_ADD_ANSWER, 1042, 362, 156, 28);

    make_label(hwnd, L"НАЗВАНИЕ", 752, 400, 220, 18, g_fontCaption);
    g_answerName = make_edit(hwnd, IDC_NAME, 752, 420, 220, 28, 0);
    make_label(hwnd, L"ТЕКСТ НА КНОПКЕ · НЕОБЯЗАТЕЛЬНО", 984, 400, 214, 18, g_fontCaption);
    g_reportTitle = make_edit(hwnd, IDC_REPORT_TITLE, 984, 420, 214, 28, 0);

    make_label(hwnd, L"ГДЕ ПОКАЗЫВАТЬ", 752, 458, 220, 18, g_fontCaption);
    g_answerZone = make_combo(hwnd, IDC_ANSWER_ZONE, 752, 478, 220, 150);
    SendMessageW(g_answerZone, CB_ADDSTRING, 0, (LPARAM)L"Обращение · общие");
    SendMessageW(g_answerZone, CB_ADDSTRING, 0, (LPARAM)L"Персонаж");
    SendMessageW(g_answerZone, CB_ADDSTRING, 0, (LPARAM)L"Задания");
    SendMessageW(g_answerZone, CB_SETCURSEL, 0, 0);
    g_answerEnabled = make_check(hwnd, L"Кнопка включена", IDC_ANSWER_ENABLED, 984, 484, 214, 22);

    make_label(hwnd, L"ТЕКСТ ДЛЯ ПОЛЯ ОТВЕТА", 752, 516, 446, 18, g_fontCaption);
    g_answerValue = make_edit(hwnd, IDC_ANSWER_VALUE, 752, 536, 446, 110, 1);
    make_button(hwnd, L"Сохранить кнопку", IDC_SAVE_ANSWER, 752, 664, 220, 28);
    make_button(hwnd, L"Настроить панель в GTA", IDC_EDIT_LAYOUT, 984, 664, 214, 28);
}

static void create_scan_page(HWND hwnd) {
    g_buildingPage = 3;
    g_scanValue = make_label(hwnd, L"—", 260, 164, 440, 36, g_fontTitle);
    g_scanStatusLabel = make_label(hwnd, L"Готов к сканированию", 260, 206, 440, 22, g_fontSmall);
    make_button(hwnd, L"Копировать ID", IDC_SCAN_COPY, 260, 232, 128, 26);
    make_button(hwnd, L"Очистить", IDC_SCAN_CLEAR, 396, 232, 108, 26);
    g_scanManual = make_edit(hwnd, IDC_SCAN_MANUAL, 516, 232, 90, 26, 0);
    make_button(hwnd, L"Применить", IDC_SCAN_USE_MANUAL, 614, 232, 86, 26);
    g_scanHotkey = make_edit(hwnd, IDC_SCAN_HOTKEY, 260, 280, 200, 26, 0);
    g_captureScan = make_button(hwnd, L"Назначить", IDC_CAPTURE_SCAN, 468, 280, 232, 26);
    make_button(hwnd, L"Проверить сканер", IDC_SCAN_TEST, 752, 280, 218, 26);
    make_button(hwnd, L"Область", IDC_SCAN_PREVIEW, 982, 280, 216, 26);

    g_scanWidth = make_edit(hwnd, IDC_SCAN_WIDTH, 260, 412, 100, 28, 0);
    g_scanHeight = make_edit(hwnd, IDC_SCAN_HEIGHT, 372, 412, 100, 28, 0);
    g_scanOffsetX = make_edit(hwnd, IDC_SCAN_OFFSET_X, 484, 412, 100, 28, 0);
    g_scanOffsetY = make_edit(hwnd, IDC_SCAN_OFFSET_Y, 596, 412, 100, 28, 0);
    make_label(hwnd, L"Форма:", 260, 454, 54, 22, g_fontSmall);
    g_scanShape = make_combo(hwnd, IDC_SCAN_SHAPE, 318, 452, 140, 150);
    SendMessageW(g_scanShape, CB_ADDSTRING, 0, (LPARAM)L"Прямоугольник");
    SendMessageW(g_scanShape, CB_ADDSTRING, 0, (LPARAM)L"Овал");
    SendMessageW(g_scanShape, CB_SETCURSEL, 0, 0);
    g_scanAutoCopy = make_check(hwnd, L"Копировать ID", IDC_SCAN_AUTOCOPY, 470, 454, 120, 22);
    g_scanSound = make_check(hwnd, L"Звук", IDC_SCAN_SOUND, 600, 454, 100, 22);
    make_button(hwnd, L"Сохранить", IDC_SAVE_SCAN, 260, 486, 136, 28);
    make_button(hwnd, L"Сканировать", IDC_SCAN_TEST, 406, 486, 142, 28);
    make_button(hwnd, L"Показать область", IDC_SCAN_PREVIEW, 558, 486, 142, 28);
    g_scanHistory = make_list(hwnd, IDC_SCAN_HISTORY, 260, 540, 440, 156);
    SendMessageW(g_scanHistory, LB_SETITEMHEIGHT, 0, sx(28));

    g_adminList = make_list(hwnd, IDC_ADMIN_LIST, 752, 360, 446, 148);
    make_button(hwnd, L"Редактировать", IDC_ADMIN_EDIT, 752, 516, 218, 26);
    make_button(hwnd, L"+  Админ-команда", IDC_NEW_ADMIN, 982, 516, 216, 26);
    g_scanTemplate = make_edit(hwnd, IDC_SCAN_TEMPLATE, 752, 614, 446, 28, 0);
    make_button(hwnd, L"Создать / обновить !dm", IDC_SCAN_CREATE_DM, 752, 652, 446, 26);
    make_button(hwnd, L"DM · 60", IDC_PRESET_DM60, 752, 686, 104, 24);
    make_button(hwnd, L"DM · 120", IDC_PRESET_DM120, 864, 686, 104, 24);
    make_button(hwnd, L"DM · 180", IDC_PRESET_DM180, 976, 686, 104, 24);
    make_button(hwnd, L"Static ID", IDC_PRESET_ID, 1088, 686, 110, 24);
}

static void create_settings_page(HWND hwnd) {
    g_buildingPage = 4;
    g_toggleHotkey = make_edit(hwnd, IDC_TOGGLE_HOTKEY, 260, 196, 250, 28, 0);
    g_captureToggle = make_button(hwnd, L"Назначить", IDC_CAPTURE_TOGGLE, 520, 196, 180, 28);
    g_restoreClip = make_check(hwnd, L"Восстанавливать буфер обмена после вставки", IDC_RESTORE_CLIP, 260, 232, 440, 22);
    make_button(hwnd, L"Сохранить настройки", IDC_SAVE_SETTINGS, 260, 278, 210, 30);
    make_button(hwnd, L"Открыть конфиг", IDC_OPEN_CONFIG, 486, 278, 214, 30);
    make_label(hwnd, L"РЕЖИМ ПАНЕЛИ", 278, 312, 190, 20, g_fontCaption);
    g_reportModeCombo = make_combo(hwnd, IDC_REPORT_MODE, 486, 308, 214, 120);
    SendMessageW(g_reportModeCombo, CB_ADDSTRING, 0, (LPARAM)L"AUTO · по окну");
    SendMessageW(g_reportModeCombo, CB_ADDSTRING, 0, (LPARAM)L"MECH · вручную");
    SendMessageW(g_reportModeCombo, CB_SETCURSEL, 1, 0);
    g_reportModeStatus = make_label(hwnd, L"", 260, 338, 440, 18, g_fontSmall);

    make_button(hwnd, L"Экспорт настроек", IDC_EXPORT, 752, 276, 214, 30);
    make_button(hwnd, L"Импорт настроек", IDC_IMPORT, 980, 276, 218, 30);

    g_reportOpacity = make_edit(hwnd, IDC_REPORT_OPACITY, 260, 442, 120, 28, 0);
    g_reportScale = make_edit(hwnd, IDC_REPORT_SCALE, 410, 442, 120, 28, 0);
    g_reportHints = make_check(hwnd, L"Показывать подсказки на кнопках", IDC_REPORT_HINTS, 260, 482, 440, 22);
    make_button(hwnd, L"Сохранить оформление", IDC_SAVE_APPEARANCE, 260, 526, 210, 30);
    make_button(hwnd, L"Папка настроек", IDC_OPEN_CONFIG, 486, 526, 214, 30);
    make_button(hwnd, L"Сбросить всё", IDC_RESET_CONFIG, 260, 572, 210, 28);
    g_settingsStatus = make_label(hwnd, L"", 486, 572, 214, 44, g_fontSmall);

    make_button(hwnd, L"Двигать / размер", IDC_EDIT_LAYOUT, 752, 548, 214, 30);
    make_button(hwnd, L"Сбросить раскладку", IDC_RESET_LAYOUT, 980, 548, 218, 30);
    make_button(hwnd, L"Свернуть в трей", IDC_HIDE, 752, 592, 214, 30);
    make_button(hwnd, L"Выйти полностью", IDC_TRAY_EXIT, 980, 592, 218, 30);
}

static void create_permanent_controls(HWND hwnd) {
    g_buildingPage = -1;
    make_button(hwnd, L"Обзор", IDC_NAV_HOME, 14, 116, 190, 42);
    make_button(hwnd, L"Бинды", IDC_NAV_BINDS, 14, 164, 190, 42);
    make_button(hwnd, L"Кнопки обращений", IDC_NAV_ANSWERS, 14, 212, 190, 42);
    make_button(hwnd, L"Static ID", IDC_NAV_SCAN, 14, 260, 190, 42);
    make_button(hwnd, L"Настройки", IDC_NAV_SETTINGS, 14, 308, 190, 42);
    g_gameStatus = make_label(hwnd, L"● ВНЕ ИГРЫ", 780, 25, 282, 22, g_fontCaption);
    make_button(hwnd, L"—", IDC_HIDE, 1080, 18, 48, 32);
    make_button(hwnd, L"×", IDC_CLOSE, 1136, 18, 62, 32);
    g_status = make_label(hwnd, g_statusBuffer, CONTENT_X, 748, 974, 20, g_fontSmall);
    g_buildingPage = -1;
}

static void show_report_preview(void) {
    if (!input_game_window()) {
        ui_set_status(L"Для превью нужно активное окно GTA.");
        return;
    }
    g_pendingReportPreview = 1;
    ui_hide();
    ui_set_status(L"Превью панелей показано поверх GTA.");
    SetTimer(g_hwnd, 6, 400, NULL);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_taskbarCreatedMsg && msg == g_taskbarCreatedMsg) {
        g_trayAdded = 0;
        add_tray();
        return 0;
    }
    switch (msg) {
        case WM_ERASEBKGND: {
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect((HDC)wParam, &rc, g_bgBrush);
            return 1;
        }
        case WM_PAINT:
            paint_window_buffered(hwnd);
            return 0;
        case WM_NCHITTEST: {
            POINT pt = {(int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam)};
            ScreenToClient(hwnd, &pt);
            if (pt.y >= 0 && pt.y < sx(TITLE_H) && pt.x < sx(1060)) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)wParam;
            HWND ctl = (HWND)lParam;
            HFONT font = (HFONT)SendMessageW(ctl, WM_GETFONT, 0, 0);
            int on_base = (ctl == g_gameStatus || ctl == g_status);
            /* NULL_BRUSH + TRANSPARENT оставлял старые символы под новыми:
               получались «двойные» Static ID и наезжающий текст. Стираем
               фон родным цветом карточки/окна перед каждой перерисовкой. */
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, on_base ? COL_BG : COL_CARD);
            if (ctl == g_gameStatus) SetTextColor(dc, input_is_game_active() ? COL_OK : COL_MUTED);
            else if (ctl == g_scanValue) SetTextColor(dc, COL_ACCENT_HOT);
            else if (font == g_fontSmall || font == g_fontCaption) SetTextColor(dc, COL_MUTED);
            else SetTextColor(dc, COL_TEXT);
            return (LRESULT)(on_base ? g_bgBrush : g_cardBrush);
        }
        case WM_CTLCOLORBTN: {
            HDC dc = (HDC)wParam;
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, COL_TEXT);
            return (LRESULT)g_cardBrush;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = (HDC)wParam;
            SetBkColor(dc, COL_FIELD);
            SetTextColor(dc, COL_TEXT);
            return (LRESULT)g_fieldBrush;
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
            if (dis->CtlType == ODT_LISTBOX) { draw_listbox_item(dis); return TRUE; }
            if (dis->CtlType == ODT_COMBOBOX) { draw_combo_item(dis); return TRUE; }
            draw_button(dis);
            return TRUE;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (is_nav_button(id)) {
                switch_page(nav_page_for(id));
                return 0;
            }
            switch (id) {
                case IDC_HIDE:
                case IDC_CLOSE:
                    ui_hide();
                    return 0;
                case IDC_TRAY_OPEN:
                    ui_toggle();
                    return 0;
                case IDC_TRAY_SETTINGS:
                    ui_show();
                    switch_page(4);
                    return 0;
                case IDC_TRAY_COPY_ID:
                    if (scanner_copy_last_id()) ui_tray_balloon(L"Static ID", L"Последний Static ID скопирован в буфер.");
                    else ui_tray_balloon(L"Static ID", L"Сначала захватите Static ID в GTA.");
                    return 0;
                case IDC_GO_ANSWERS:
                    switch_page(2);
                    return 0;
                case IDC_GO_SCAN:
                    switch_page(3);
                    return 0;
                case IDC_GO_SETTINGS:
                    switch_page(4);
                    return 0;
                case IDC_EDIT_LAYOUT:
                    if (report_overlay_is_editing()) {
                        report_overlay_edit_mode(0);
                        ui_set_status(L"Режим раскладки выключен, расположение сохранено.");
                    } else if (!input_game_window()) {
                        ui_set_status(L"Для раскладки кнопок запустите GTA.");
                    } else {
                        ui_hide();
                        if (report_overlay_edit_mode(1)) {
                            ui_set_status(L"Режим раскладки: тяните кнопки, за край меняйте размер, двойной клик редактирует текст.");
                            ui_tray_balloon(L"Редактирование кнопок",
                                L"Тяните кнопку. За край — размер. Двойной клик — текст. «Готово» — сохранить.");
                        } else {
                            ui_set_status(L"Не удалось открыть раскладку кнопок.");
                        }
                    }
                    return 0;
                case IDC_RESET_LAYOUT:
                    report_overlay_reset_layout();
                    ui_set_status(L"Раскладка кнопок возвращена к автоматической.");
                    return 0;
                case IDC_TRAY_EXIT:
                    DestroyWindow(hwnd);
                    return 0;
                case IDC_ADD_BIND: add_bind_in_current_category(); return 0;
                case IDC_DEL_BIND: delete_bind_ui(); return 0;
                case IDC_ADD_ANSWER: add_answer_ui(0); return 0;
                case IDC_SAVE_ANSWER: save_current_answer(); return 0;
                case IDC_DEL_ANSWER: delete_answer_ui(); return 0;
                case IDC_NEW_TEXT:
                    add_bind_ui(ACTION_TEXT);
                    return 0;
                case IDC_NEW_CHARACTER:
                    add_category_bind_ui("Персонаж", "Новый ответ персонажа");
                    return 0;
                case IDC_NEW_TASK:
                    add_category_bind_ui("Задания", "Новый ответ задания");
                    return 0;
                case IDC_NEW_COMMAND: add_bind_ui(ACTION_COMMAND); return 0;
                case IDC_NEW_KEYS: add_bind_ui(ACTION_KEYS); return 0;
                case IDC_NEW_ADMIN: add_bind_ui(ACTION_ADMIN_STATIC); return 0;
                case IDC_CAPTURE_BIND:
                    input_capture_hotkey(CAPTURE_BIND);
                    SetWindowTextW(g_captureBind, L"Нажмите сочетание…");
                    ui_set_status(L"Нажмите клавишу или сочетание. Esc — отмена.");
                    return 0;
                case IDC_CAPTURE_TOGGLE:
                    input_capture_hotkey(CAPTURE_TOGGLE);
                    SetWindowTextW(g_captureToggle, L"Нажмите сочетание…");
                    ui_set_status(L"Нажмите клавишу или сочетание для открытия панели.");
                    return 0;
                case IDC_CAPTURE_SCAN:
                    input_capture_hotkey(CAPTURE_SCANNER);
                    SetWindowTextW(g_captureScan, L"Нажмите сочетание…");
                    ui_set_status(L"Нажмите клавишу или сочетание для сканера.");
                    return 0;
                case IDC_SAVE:
                    save_all();
                    return 0;
                case IDC_TEST:
                    if (save_current_bind()) {
                        wchar_t message[512];
                        if (g_hotkeyConflict) return 0;
                        if (validation_check(message, 512)) {
                            g_pendingTestBind = g_currentBind;
                            ui_hide();
                            ui_set_status(L"Проверка бинда в GTA…");
                            SetTimer(hwnd, 5, 450, NULL);
                        } else ui_set_status(message);
                    }
                    return 0;
                case IDC_INSERT_STATIC: {
                    int start = 0, end = 0;
                    SendMessageW(g_value, EM_GETSEL, (WPARAM)&start, (LPARAM)&end);
                    SendMessageW(g_value, EM_REPLACESEL, TRUE, (LPARAM)L"{static}");
                    SetFocus(g_value);
                    return 0;
                }
                case IDC_SAVE_SCAN:
                    if (save_scanner_controls() && !g_hotkeyConflict) ui_set_status(L"Настройки сканера сохранены.");
                    return 0;
                case IDC_SAVE_SETTINGS: {
                    char *hotkey = get_text_utf8(g_toggleHotkey);
                    char normalized[128];
                    wchar_t conflict[512];
                    if (!input_normalize_hotkey(hotkey, normalized, sizeof(normalized))) {
                        ui_set_status(L"Клавиша открытия не распознана.");
                    } else if (hotkey_assignment_conflict(normalized, -1, 1, 0, conflict, 512)) {
                        set_text_utf8(g_toggleHotkey, g_config.toggle_hotkey);
                        ui_set_status(conflict);
                    } else {
                        free(g_config.toggle_hotkey);
                        g_config.toggle_hotkey = xstrdup(normalized);
                        g_config.restore_clipboard = SendMessageW(g_restoreClip, BM_GETCHECK, 0, 0) == BST_CHECKED;
                        if (g_reportModeCombo) {
                            g_config.report.mode = SendMessageW(g_reportModeCombo, CB_GETCURSEL, 0, 0) == 0
                                ? REPORT_MODE_AUTO : REPORT_MODE_MECH;
                        }
                        set_text_utf8(g_toggleHotkey, normalized);
                        config_save();
                        input_register_hotkeys();
                        ui_set_status(L"Настройки сохранены.");
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    free(hotkey);
                    return 0;
                }
                case IDC_REPORT_MODE:
                    if (code == CBN_SELCHANGE) {
                        int auto_mode = SendMessageW((HWND)lParam, CB_GETCURSEL, 0, 0) == 0;
                        g_config.report.mode = auto_mode ? REPORT_MODE_AUTO : REPORT_MODE_MECH;
                        g_reportMode = 0;
                        g_chatMode = 0;
                        g_cursorFree = 0;
                        report_overlay_hide();
                        config_save();
                        ui_set_status(auto_mode
                            ? L"AUTO: панель определяется по тексту окна обращений."
                            : L"MECH: 4 / Esc / кнопки действий — закрыть.");
                        if (g_reportModeStatus) SetWindowTextW(g_reportModeStatus, report_watcher_status());
                    }
                    return 0;
                case IDC_SAVE_APPEARANCE:
                    save_appearance_controls();
                    ui_refresh_binds();
                    return 0;
                case IDC_SCAN_COPY:
                    ui_set_status(scanner_copy_last_id() ? L"Static ID скопирован." : L"Static ID ещё не захвачен.");
                    return 0;
                case IDC_SCAN_CLEAR:
                    scanner_clear_last_id();
                    config_save();
                    SetWindowTextW(g_scanValue, L"—");
                    ui_set_status(L"Последний Static ID очищен.");
                    return 0;
                case IDC_SCAN_USE_MANUAL: {
                    char *id = get_text_utf8(g_scanManual);
                    char digits[64];
                    int n = 0, i;
                    for (i = 0; id[i] && n < 63; i++) if (id[i] >= '0' && id[i] <= '9') digits[n++] = id[i];
                    digits[n] = 0;
                    free(id);
                    if (n < 2) ui_set_status(L"Введите числовой Static ID.");
                    else {
                        scanner_set_last_id(digits, 100);
                        config_save();
                        ui_scan_updated();
                        ui_set_status(L"Static ID установлен вручную.");
                    }
                    return 0;
                }
                case IDC_SCAN_TEST:
                    if (save_scanner_controls() && !g_hotkeyConflict) {
                        ui_hide();
                        scanner_scan_once();
                    }
                    return 0;
                case IDC_SCAN_PREVIEW:
                    if (save_scanner_controls() && !g_hotkeyConflict) {
                        ui_hide();
                        scanner_show_preview();
                    }
                    return 0;
                case IDC_SCAN_CREATE_DM: create_dm_from_template(); return 0;
                case IDC_PRESET_DM60: set_text_utf8(g_scanTemplate, "/ajail {static} 60 DM"); return 0;
                case IDC_PRESET_DM120: set_text_utf8(g_scanTemplate, "/ajail {static} 120 DM"); return 0;
                case IDC_PRESET_DM180: set_text_utf8(g_scanTemplate, "/ajail {static} 180 DM"); return 0;
                case IDC_PRESET_ID: set_text_utf8(g_scanTemplate, "{static}"); return 0;
                case IDC_EXPORT: export_config_ui(); return 0;
                case IDC_IMPORT: import_config_ui(); return 0;
                case IDC_OPEN_CONFIG: open_config_folder(); return 0;
                case IDC_RESET_CONFIG: reset_config_ui(); return 0;
                case IDC_OPEN_GAME:
                    if (input_game_window()) ui_hide();
                    else ui_set_status(L"Окно GTA не найдено. Сначала запустите игру.");
                    return 0;
                case IDC_TEST_REPORT: show_report_preview(); return 0;
                case IDC_REPORT_AUTOSEND:
                    if (code == BN_CLICKED) {
                        g_config.report.auto_send =
                            SendMessageW((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
                        config_save();
                        ui_set_status(g_config.report.auto_send
                            ? L"Автоотправка включена: после вставки будет нажат Enter."
                            : L"Автоотправка выключена: вставка остановится перед Enter.");
                    }
                    return 0;
                case IDC_ANSWER_TOGGLE:
                    toggle_answer_ui();
                    return 0;
                case IDC_ANSWER_EDIT: {
                    int index = selected_list_data(g_answers);
                    if (index >= 0) {
                        g_currentBind = index;
                        load_answer_editor(index);
                        SetFocus(g_answerValue);
                    }
                    return 0;
                }
                case IDC_ADMIN_EDIT: {
                    int index = selected_list_data(g_adminList);
                    if (index >= 0) {
                        g_currentBind = index;
                        switch_page(1);
                        ui_refresh_binds();
                        select_list_data(g_binds, index);
                        load_editor(index);
                    }
                    return 0;
                }
                default: break;
            }
            if (id == IDC_BINDS && code == LBN_SELCHANGE && !g_refreshing) {
                load_editor(selected_list_data(g_binds));
                return 0;
            }
            if (id == IDC_ANSWER_LIST && code == LBN_SELCHANGE && !g_refreshing) {
                load_answer_editor(selected_list_data(g_answers));
                return 0;
            }
            if (id == IDC_TYPE && code == CBN_SELCHANGE) {
                update_bind_type_ui();
                return 0;
            }
            if (id == IDC_SCAN_HISTORY && code == LBN_DBLCLK) {
                int sel = (int)SendMessageW(g_scanHistory, LB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < g_config.scanner.history_count) {
                    scanner_set_last_id(g_config.scanner.history[sel], 100);
                    config_save();
                    ui_scan_updated();
                }
                return 0;
            }
            if (id == IDC_ADMIN_LIST && code == LBN_DBLCLK) {
                SendMessageW(hwnd, WM_COMMAND, IDC_ADMIN_EDIT, 0);
                return 0;
            }
            if (id == IDC_ANSWER_LIST && code == LBN_DBLCLK) {
                SendMessageW(hwnd, WM_COMMAND, IDC_ANSWER_EDIT, 0);
                return 0;
            }
            break;
        }
        case WM_HOTKEY:
            if (wParam == HOTKEY_TOGGLE_ID) { ui_toggle_guarded(); return 0; }
            /* Зарегистрированные Windows клавиши сканера и биндов глобальны.
               Вне игры они не должны запускать действия или показывать
               уведомления — только Alt+E остаётся глобальным переключателем. */
            if (!input_is_game_active()) return 0;
            if (wParam == HOTKEY_SCAN_ID) { scanner_hotkey_pressed(); return 0; }
            if (wParam >= HOTKEY_BIND_BASE && wParam < HOTKEY_BIND_BASE + MAX_BINDS) {
                int index = (int)wParam - HOTKEY_BIND_BASE;
                if (input_can_execute_bind(index)) input_execute_bind(index);
                else ui_set_status(L"Бинд заблокирован: не подходит текущий режим игры.");
                return 0;
            }
            break;
        case WM_APP_EXECUTE:
            input_execute_from_message(wParam, lParam);
            return 0;
        case WM_APP_HOTKEY_CAPTURED: {
            wchar_t *captured = (wchar_t *)wParam;
            int target = (int)lParam;
            g_hotkeyConflict = 0;
            SetWindowTextW(g_captureBind, L"Назначить");
            SetWindowTextW(g_captureToggle, L"Назначить");
            SetWindowTextW(g_captureScan, L"Назначить");
            if (captured) {
                char *u = wide_to_utf8(captured);
                char normalized[128];
                if (input_normalize_hotkey(u, normalized, sizeof(normalized))) {
                    wchar_t conflict[512];
                    int conflict_found = hotkey_assignment_conflict(normalized,
                        target == CAPTURE_BIND ? g_currentBind : -1,
                        target == CAPTURE_TOGGLE, target == CAPTURE_SCANNER,
                        conflict, 512);
                    if (conflict_found) {
                        ui_set_status(conflict);
                        if (target == CAPTURE_BIND) {
                            Bind *b = config_bind_at(g_currentBind);
                            set_text_utf8(g_hotkey, b && b->hotkey ? b->hotkey : "");
                        } else if (target == CAPTURE_TOGGLE) {
                            set_text_utf8(g_toggleHotkey, g_config.toggle_hotkey);
                        } else if (target == CAPTURE_SCANNER) {
                            set_text_utf8(g_scanHotkey, g_config.scanner.hotkey);
                        }
                    } else {
                        if (target == CAPTURE_TOGGLE) {
                            free(g_config.toggle_hotkey);
                            g_config.toggle_hotkey = xstrdup(normalized);
                            set_text_utf8(g_toggleHotkey, normalized);
                            config_save();
                        } else if (target == CAPTURE_BIND && g_currentBind >= 0) {
                            set_text_utf8(g_hotkey, normalized);
                            save_current_bind();
                        } else if (target == CAPTURE_SCANNER) {
                            free(g_config.scanner.hotkey);
                            g_config.scanner.hotkey = xstrdup(normalized);
                            set_text_utf8(g_scanHotkey, normalized);
                            config_save();
                        }
                        if (!g_hotkeyConflict) ui_set_status(L"Сочетание сохранено.");
                    }
                } else {
                    ui_set_status(L"Не удалось распознать сочетание.");
                }
                free(u);
                free(captured);
                ui_refresh_binds();
                input_register_hotkeys();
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
        case WM_APP_TRAY: {
            static DWORD last_menu_at;
            UINT event = LOWORD(lParam);
            if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
                DWORD now = GetTickCount();
                /* В зависимости от версии Shell может прийти и WM_RBUTTONUP,
                   и WM_CONTEXTMENU. Второе меню не открываем. */
                if (now - last_menu_at < 500) return 0;
                last_menu_at = now;
                show_tray_menu();
                return 0;
            }
            if (event == WM_LBUTTONDBLCLK || event == WM_LBUTTONUP ||
                event == NIN_SELECT || event == NIN_KEYSELECT) {
                /* НЕЛЬЗЯ переключаться дважды на пару NIN_SELECT +
                   WM_LBUTTONUP от одного щелчка. */
                ui_toggle_guarded();
                return 0;
            }
            break;
        }
        case WM_TIMER:
            if (wParam == 1) {
                const wchar_t *mode = input_game_mode();
                wchar_t oldMode[128];
                if (g_gameStatus) {
                    oldMode[0] = 0;
                    GetWindowTextW(g_gameStatus, oldMode, 128);
                    if (wcscmp(oldMode, mode) != 0) SetWindowTextW(g_gameStatus, mode);
                }
                if (!g_trayAdded) add_tray();
            } else if (wParam == 2) {
                KillTimer(hwnd, 2);
                scanner_hide_overlay();
            } else if (wParam == 3) {
                KillTimer(hwnd, 3);
                input_admin_trigger_timer();
            } else if (wParam == 4) {
                int toggle_down;
                input_tick();
                toggle_down = !g_captureActive && input_hotkey_is_down(g_config.toggle_hotkey);
                if (toggle_down && !g_togglePollDown) {
                    g_togglePollDown = 1;
                    ui_toggle_guarded();
                } else if (!toggle_down) {
                    g_togglePollDown = 0;
                }
                sync_game_presentation();
                if (g_reportModeStatus) {
                    const wchar_t *mode_status = report_watcher_status();
                    wchar_t old_status[256];
                    old_status[0] = 0;
                    GetWindowTextW(g_reportModeStatus, old_status, 256);
                    if (wcscmp(old_status, mode_status) != 0) {
                        SetWindowTextW(g_reportModeStatus, mode_status);
                    }
                }
                if (g_config.report.mode == REPORT_MODE_AUTO && report_watcher_available()) {
                    /* AUTO: панель следует за фактическим состоянием окна
                       обращений, определённым по его тексту. */
                    input_set_report_window_state(report_watcher_is_open());
                }
                if (report_overlay_is_editing()) {
                    /* Редактор раскладки не должен оставаться поверх окна
                       настроек, но и не выходит из режима редактирования. */
                    report_overlay_sync(!IsWindowVisible(hwnd) && input_is_game_active());
                } else if (report_overlay_is_preview()) {
                    /* Ручное превью из настроек: показываем раскладку до
                       возврата в окно настроек. На игровое состояние оно не
                       влияет. */
                    report_overlay_sync(input_is_game_active() && !IsWindowVisible(hwnd));
                } else if (g_config.report.mode == REPORT_MODE_AUTO && report_watcher_available()) {
                    /* Главное правило AUTO: окно открыто — кнопки видны;
                       закрыто — скрыты. */
                    report_overlay_sync(input_is_game_active()
                        && report_watcher_is_open() && !IsWindowVisible(hwnd));
                } else {
                    /* MECH: 4 / Esc / кнопки быстрых действий. */
                    report_overlay_sync(input_is_game_active() && g_reportMode && !g_chatMode
                        && !g_cursorFree && !IsWindowVisible(hwnd));
                }
            } else if (wParam == 5) {
                int index = g_pendingTestBind;
                KillTimer(hwnd, 5);
                g_pendingTestBind = -1;
                if (index >= 0) input_execute_bind(index);
            } else if (wParam == 6) {
                KillTimer(hwnd, 6);
                if (g_pendingReportPreview) {
                    g_pendingReportPreview = 0;
                    g_reportMode = 1;
                    g_chatMode = 0;
                    g_cursorFree = 0;
                    report_overlay_show_preview();
                }
            } else if (wParam == 7) {
                KillTimer(hwnd, 7);
                if (g_captureActive) {
                    g_captureActive = 0;
                    g_captureTarget = 0;
                    input_register_hotkeys();
                    PostMessageW(hwnd, WM_APP_HOTKEY_CAPTURED, 0, 0);
                }
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE) { ui_hide(); return 0; }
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
            KillTimer(hwnd, 3);
            KillTimer(hwnd, 4);
            KillTimer(hwnd, 5);
            KillTimer(hwnd, 6);
            KillTimer(hwnd, 7);
            remove_tray();
            report_overlay_shutdown();
            scanner_shutdown();
            input_shutdown();
            config_save();
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int ui_init(int nCmdShow) {
    WNDCLASSEXW wc;
    HDC dc;
    int dpi;
    int w, h;
    RECT rc;
    (void)nCmdShow;
    dc = GetDC(NULL);
    dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(NULL, dc);
    if (dpi < 64) dpi = 64;
    if (dpi > 240) dpi = 240;
    /* Масштабируем интерфейс под рабочую область. Иначе на 1080p со
       scaling 150% окно обрезается, а нижние кнопки остаются за экраном. */
    {
        RECT work;
        int fit_w, fit_h, fit;
        if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
            int aw = work.right - work.left - 24;
            int ah = work.bottom - work.top - 24;
            if (aw > 320 && ah > 240) {
                fit_w = aw * 96 / CLIENT_W;
                fit_h = ah * 96 / CLIENT_H;
                fit = fit_w < fit_h ? fit_w : fit_h;
                if (fit < 64) fit = 64;
                if (dpi > fit) dpi = fit;
            }
        }
    }
    g_scaleDpi = dpi;

    g_bgBrush = CreateSolidBrush(COL_BG);
    g_fieldBrush = CreateSolidBrush(COL_FIELD);
    g_cardBrush = CreateSolidBrush(COL_CARD);
    g_font = CreateFontW(-sx(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontSmall = CreateFontW(-sx(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontCaption = CreateFontW(-sx(11), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontBold = CreateFontW(-sx(14), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontTitle = CreateFontW(-sx(24), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontLogo = CreateFontW(-sx(24), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontHuge = CreateFontW(-sx(34), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontMono = CreateFontW(-sx(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"RussiaOnlineBinderWindow";
    wc.hbrBackground = g_bgBrush;
    if (!RegisterClassExW(&wc)) return 0;

    w = sx(CLIENT_W);
    h = sx(CLIENT_H);
    rc.left = 0; rc.top = 0; rc.right = w; rc.bottom = h;
    AdjustWindowRectEx(&rc, WS_POPUP | WS_SYSMENU, FALSE, WS_EX_APPWINDOW);
    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_LAYERED, L"RussiaOnlineBinderWindow",
        L"Russia Online Binder v" APP_VERSION, WS_POPUP | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, g_hInst, NULL);
    if (!g_hwnd) return 0;
    {
        HRGN rgn = CreateRoundRectRgn(0, 0, rc.right - rc.left + 1, rc.bottom - rc.top + 1, sx(14), sx(14));
        if (rgn) SetWindowRgn(g_hwnd, rgn, TRUE);
    }
    g_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    create_permanent_controls(g_hwnd);
    create_home_page(g_hwnd);
    create_binds_page(g_hwnd);
    create_answers_page(g_hwnd);
    create_scan_page(g_hwnd);
    create_settings_page(g_hwnd);
    g_buildingPage = -1;
    load_settings_controls();
    set_text_utf8(g_scanTemplate, "/ajail {static} 120 DM");
    ui_refresh_categories();
    ui_scan_updated();
    add_tray();
    report_overlay_init();
    switch_page(0);
    SetTimer(g_hwnd, 1, 500, NULL);
    SetTimer(g_hwnd, 4, 50, NULL);
    return 1;
}
