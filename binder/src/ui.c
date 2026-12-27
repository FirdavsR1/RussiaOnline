#include "app.h"

#define CLIENT_W 1280
#define CLIENT_H 800
#define TITLE_H 68
#define CONTENT_X 26
#define CONTENT_R 1254
#define PAGE_TOP 146
#define PAGE_BOTTOM 724
#define MAX_PAGES 7
#define MAX_PAGE_CONTROLS 360

/* Sinset-inspired neutral graphite theme. Russia Online keeps its own red
   accent, while spacing, hierarchy and quiet surfaces follow the reference. */
/* Theme-aware palette. g_config.theme is loaded before the window is
   created, so the same paint code serves both dark and light modes. */
#define IS_LIGHT_THEME() (g_config.theme == APP_THEME_LIGHT)
#define COL_BG          (IS_LIGHT_THEME() ? RGB(242, 244, 247) : RGB(19, 19, 19))
#define COL_SIDEBAR     (IS_LIGHT_THEME() ? RGB(255, 255, 255) : RGB(19, 19, 19))
#define COL_CARD        (IS_LIGHT_THEME() ? RGB(255, 255, 255) : RGB(23, 23, 23))
#define COL_CARD_ALT    (IS_LIGHT_THEME() ? RGB(247, 248, 250) : RGB(26, 26, 26))
#define COL_FIELD       (IS_LIGHT_THEME() ? RGB(248, 249, 251) : RGB(20, 20, 20))
#define COL_FIELD_ALT   (IS_LIGHT_THEME() ? RGB(255, 255, 255) : RGB(24, 24, 24))
#define COL_BORDER      (IS_LIGHT_THEME() ? RGB(222, 225, 230) : RGB(38, 38, 38))
#define COL_BORDER_HOT  (IS_LIGHT_THEME() ? RGB(188, 193, 201) : RGB(58, 58, 58))
#define COL_TEXT        (IS_LIGHT_THEME() ? RGB(28, 30, 34) : RGB(248, 248, 248))
#define COL_MUTED       (IS_LIGHT_THEME() ? RGB(102, 108, 118) : RGB(148, 148, 148))
#define COL_ACCENT      (IS_LIGHT_THEME() ? RGB(224, 55, 58) : RGB(234, 64, 61))
#define COL_ACCENT_HOT  (IS_LIGHT_THEME() ? RGB(199, 40, 46) : RGB(255, 106, 99))
#define COL_ACCENT_DIM  (IS_LIGHT_THEME() ? RGB(255, 229, 230) : RGB(62, 28, 27))
#define COL_OK          (IS_LIGHT_THEME() ? RGB(30, 145, 65) : RGB(69, 205, 99))
#define COL_WARN        (IS_LIGHT_THEME() ? RGB(205, 43, 48) : RGB(255, 106, 99))
#define COL_SELECTED_TEXT    (IS_LIGHT_THEME() ? RGB(126, 25, 32) : RGB(255, 231, 234))
#define COL_SELECTED_SUBTEXT (IS_LIGHT_THEME() ? RGB(157, 55, 62) : RGB(245, 172, 182))
#define COL_NAV_HOVER   (IS_LIGHT_THEME() ? RGB(238, 240, 243) : RGB(29, 29, 29))
#define COL_BUTTON_HOVER (IS_LIGHT_THEME() ? RGB(238, 240, 243) : RGB(38, 38, 38))
#define COL_BUTTON_PRESSED (IS_LIGHT_THEME() ? RGB(228, 231, 235) : RGB(34, 34, 34))
#define COL_DANGER_TEXT (IS_LIGHT_THEME() ? RGB(198, 40, 45) : RGB(255, 133, 130))
#define COL_DISABLED_BG (IS_LIGHT_THEME() ? RGB(237, 238, 240) : RGB(25, 25, 25))
#define COL_DISABLED_BORDER (IS_LIGHT_THEME() ? RGB(224, 225, 228) : RGB(34, 34, 34))
#define COL_DISABLED_TEXT (IS_LIGHT_THEME() ? RGB(155, 158, 164) : RGB(82, 82, 82))
#define COL_VACATION_BG (IS_LIGHT_THEME() ? RGB(255, 246, 209) : RGB(57, 46, 17))
#define COL_VACATION_BORDER (IS_LIGHT_THEME() ? RGB(218, 172, 53) : RGB(148, 111, 29))
#define COL_VACATION_TEXT (IS_LIGHT_THEME() ? RGB(142, 96, 0) : RGB(255, 207, 84))
#define COL_VACATION_SELECTED (IS_LIGHT_THEME() ? RGB(255, 237, 174) : RGB(73, 58, 18))
#define COL_NORM_OK_BG (IS_LIGHT_THEME() ? RGB(226, 246, 232) : RGB(20, 45, 30))
#define COL_NORM_OK_BORDER (IS_LIGHT_THEME() ? RGB(105, 177, 122) : RGB(49, 112, 69))
#define COL_NORM_OK_TEXT (IS_LIGHT_THEME() ? RGB(25, 122, 58) : RGB(109, 220, 143))
#define COL_NORM_BAD_BG (IS_LIGHT_THEME() ? RGB(255, 232, 233) : RGB(52, 25, 28))
#define COL_NORM_BAD_BORDER (IS_LIGHT_THEME() ? RGB(220, 128, 133) : RGB(121, 51, 58))
#define COL_NORM_BAD_TEXT (IS_LIGHT_THEME() ? RGB(184, 39, 47) : RGB(255, 137, 143))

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
static HBRUSH g_topBrush;
static HWND g_pageControls[MAX_PAGES][MAX_PAGE_CONTROLS];
static int g_pageCount[MAX_PAGES];
static int g_buildingPage = -1;
static int g_currentPage;
static int g_currentBind = -1;
static int g_loadedBind = -1;
static int g_loadedAnswer = -1;
static int g_bindDirty;
static int g_answerDirty;
static int g_staticDirty;
static int g_scannerDirty;
static int g_appearanceDirty;
static int g_settingsDirty;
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
static HWND g_type;
static HWND g_hotkey;
static HWND g_triggers;
static HWND g_value;
static HWND g_enabled;
static HWND g_sendEnter;
static HWND g_answerName;
static HWND g_answerValue;
static HWND g_answerTrackStats;
static HWND g_status;
static HWND g_gameStatus;
static HWND g_toggleHotkey;
static HWND g_restoreClip;
static HWND g_captureBind;
static HWND g_captureToggle;
static HWND g_scanHotkey;
static HWND g_captureScan;
static HWND g_scanWidth;
static HWND g_scanHeight;
static HWND g_scanOffsetX;
static HWND g_scanOffsetY;
static HWND g_scanAutoCopy;
static HWND g_scanValue;
static HWND g_scanStatusLabel;
static HWND g_scanManual;
static HWND g_scanTemplate;
static HWND g_scanHistory;
static HWND g_scanShape;
static HWND g_reportModeCombo;
static HWND g_bindSearch;
static HWND g_varPicker;
static HWND g_answerVarPicker;
static HWND g_staticList;
static HWND g_staticName;
static HWND g_staticValue;
static HWND g_staticVar;
static HWND g_uiAnimations;
static HWND g_startMinimized;
static HWND g_notifications;
static HWND g_theme;
static HWND g_normWeekday;
static HWND g_normWeekend;
static HWND g_reportOpacity;
static HWND g_reportScale;
static HWND g_reportHints;
static HWND g_reportAutoSend;
static HWND g_reportOpacityAnswers;
static HWND g_reportScaleAnswers;
static HWND g_reportHintsAnswers;
static HWND g_reportAutoSendAnswers;
static int g_pendingTestBind = -1;
static int g_pendingReportPreview;
static int g_hotkeyConflict;
static int g_togglePollDown;
static int g_currentStatic = -1;
static int g_autoRawOpen;
static int g_autoGameSeen;
static DWORD g_autoClosedSince;
static int g_fadeAlpha;
static int g_fadeTarget = 255;
static void update_bind_type_ui(void);
static void load_answer_editor(int index);
static int hotkey_assignment_conflict(const char *hotkey, int bind_index, int is_toggle, int is_scanner, wchar_t *message, size_t cap);
static void load_settings_controls(void);
static void refresh_static_controls(void);
static void load_static_editor(int index);
static void save_visible_page(void);
static void refresh_stats_controls(void);
static void refresh_calendar_controls(void);
static void calendar_ensure_selection(void);
static int stats_page_command(int id, int code);
static int calendar_page_command(int id);
static int calendar_handle_click_point(int px, int py);
static void paint_stats_page(HDC dc, const StatsSummary *summary);
static void paint_calendar_page(HDC dc);
static void create_stats_page(HWND hwnd);
static void create_calendar_page(HWND hwnd);
static void calendar_select_date(int year, int month, int day, int change_month);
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

static void round_control(HWND ctl, int radius) {
    RECT rc;
    HRGN rgn;
    if (!ctl || !GetWindowRect(ctl, &rc)) return;
    rgn = CreateRoundRectRgn(0, 0, rc.right - rc.left + 1, rc.bottom - rc.top + 1,
        sx(radius), sx(radius));
    if (rgn) SetWindowRgn(ctl, rgn, TRUE);
}

static HWND make_edit(HWND parent, int id, int x, int y, int w, int h, int multiline) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
    HWND ctl;
    if (multiline) style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL;
    ctl = CreateWindowExW(0, L"EDIT", L"", style, sx(x), sx(y), sx(w), sx(h),
        parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    set_font(ctl, g_font);
    SendMessageW(ctl, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(sx(9), sx(9)));
    round_control(ctl, 8);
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
    round_control(ctl, 9);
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
    if (page == 5) refresh_stats_controls();
    if (page == 6) {
        calendar_ensure_selection();
        refresh_calendar_controls();
    }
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
        g_loadedBind = -1;
        g_bindDirty = 0;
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
    g_loadedBind = index;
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
    g_bindDirty = 0;
    update_bind_type_ui();
}

static int save_current_bind(void) {
    Bind *b = config_bind_at(g_loadedBind);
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
        if (hotkey_assignment_conflict(hotkey, g_loadedBind, 0, 0, conflict, 512)) {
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
    g_bindDirty = 0;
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
        {
            char token[96];
            size_t copy_len = n < sizeof(token) - 1 ? n : sizeof(token) - 1;
            memcpy(token, p + 1, copy_len);
            token[copy_len] = 0;
            if (config_static_variable_index(token) >= 0) return 1;
        }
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
    save_visible_page();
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
            free(hotkey);
            g_scannerDirty = 0;
            return 0;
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
    g_config.scanner.auto_copy = SendMessageW(g_scanAutoCopy, BM_GETCHECK, 0, 0) == BST_CHECKED;
    g_config.scanner.sound = 0;
    if (g_scanShape) {
        int shape = (int)SendMessageW(g_scanShape, CB_GETCURSEL, 0, 0);
        g_config.scanner.shape = shape == SCAN_SHAPE_ELLIPSE ? SCAN_SHAPE_ELLIPSE : SCAN_SHAPE_RECTANGLE;
    }
    config_save();
    input_register_hotkeys();
    g_scannerDirty = 0;
    return 1;
}

static void set_edit_integer(HWND control, int value) {
    wchar_t b[64];
    if (!control) return;
    _snwprintf(b, 64, L"%d", value);
    SetWindowTextW(control, b);
}

/* The same report-panel appearance can be edited from «Ответы» and from
   «Настройки». Keep both copies in sync so the last edited value is the one
   saved, no matter which tab is visible when «Сохранить» is pressed. */
static void sync_appearance_peer(HWND source) {
    HWND target = NULL;
    int wasRefreshing;
    if (!source) return;
    wasRefreshing = g_refreshing;
    g_refreshing = 1;
    if (source == g_reportOpacity || source == g_reportOpacityAnswers) {
        target = source == g_reportOpacity ? g_reportOpacityAnswers : g_reportOpacity;
        if (target) {
            wchar_t b[64];
            GetWindowTextW(source, b, 64);
            SetWindowTextW(target, b);
        }
    } else if (source == g_reportScale || source == g_reportScaleAnswers) {
        target = source == g_reportScale ? g_reportScaleAnswers : g_reportScale;
        if (target) {
            wchar_t b[64];
            GetWindowTextW(source, b, 64);
            SetWindowTextW(target, b);
        }
    } else if (source == g_reportHints || source == g_reportHintsAnswers ||
               source == g_reportAutoSend || source == g_reportAutoSendAnswers) {
        int checked = SendMessageW(source, BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (source == g_reportHints || source == g_reportHintsAnswers) {
            target = source == g_reportHints ? g_reportHintsAnswers : g_reportHints;
        } else {
            target = source == g_reportAutoSend ? g_reportAutoSendAnswers : g_reportAutoSend;
        }
        if (target) SendMessageW(target, BM_SETCHECK,
            checked ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    g_refreshing = wasRefreshing;
}

static void apply_theme(void) {
    HBRUSH oldBg, oldField, oldCard, oldTop;
    if (!g_hwnd) return;
    oldBg = g_bgBrush;
    oldField = g_fieldBrush;
    oldCard = g_cardBrush;
    oldTop = g_topBrush;
    g_bgBrush = CreateSolidBrush(COL_BG);
    g_fieldBrush = CreateSolidBrush(COL_FIELD);
    g_cardBrush = CreateSolidBrush(COL_CARD);
    g_topBrush = CreateSolidBrush(COL_SIDEBAR);
    SetClassLongPtrW(g_hwnd, GCLP_HBRBACKGROUND, (LONG_PTR)g_bgBrush);
    if (oldBg) DeleteObject(oldBg);
    if (oldField) DeleteObject(oldField);
    if (oldCard) DeleteObject(oldCard);
    if (oldTop) DeleteObject(oldTop);
    RedrawWindow(g_hwnd, NULL, NULL,
        RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

static int save_appearance_controls(void) {
    HWND opacity = g_reportOpacity ? g_reportOpacity : g_reportOpacityAnswers;
    HWND scale = g_reportScale ? g_reportScale : g_reportScaleAnswers;
    HWND hints = g_reportHints ? g_reportHints : g_reportHintsAnswers;
    HWND autoSend = g_reportAutoSend ? g_reportAutoSend : g_reportAutoSendAnswers;
    int wasRefreshing = g_refreshing;
    g_config.report.opacity = read_int_control(opacity, g_config.report.opacity, 140, 255);
    g_config.report.scale = read_int_control(scale, g_config.report.scale, 80, 140);
    if (hints) {
        g_config.report.show_hints = SendMessageW(hints, BM_GETCHECK, 0, 0) == BST_CHECKED;
    }
    if (autoSend) {
        g_config.report.auto_send = SendMessageW(autoSend, BM_GETCHECK, 0, 0) == BST_CHECKED;
    }
    /* read_int_control clamps the value; show the actually stored numbers in
       both copies of the editor instead of leaving an out-of-range value. */
    g_refreshing = 1;
    set_edit_integer(g_reportOpacity, g_config.report.opacity);
    set_edit_integer(g_reportOpacityAnswers, g_config.report.opacity);
    set_edit_integer(g_reportScale, g_config.report.scale);
    set_edit_integer(g_reportScaleAnswers, g_config.report.scale);
    g_refreshing = wasRefreshing;
    g_appearanceDirty = 0;
    return 1;
}

static void load_appearance_controls(void) {
    set_edit_integer(g_reportOpacity, g_config.report.opacity);
    set_edit_integer(g_reportOpacityAnswers, g_config.report.opacity);
    set_edit_integer(g_reportScale, g_config.report.scale);
    set_edit_integer(g_reportScaleAnswers, g_config.report.scale);
    if (g_reportHints) SendMessageW(g_reportHints, BM_SETCHECK,
        g_config.report.show_hints ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportHintsAnswers) SendMessageW(g_reportHintsAnswers, BM_SETCHECK,
        g_config.report.show_hints ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportAutoSend) SendMessageW(g_reportAutoSend, BM_SETCHECK,
        g_config.report.auto_send ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_reportAutoSendAnswers) SendMessageW(g_reportAutoSendAnswers, BM_SETCHECK,
        g_config.report.auto_send ? BST_CHECKED : BST_UNCHECKED, 0);
}

static void load_settings_controls(void) {
    g_refreshing = 1;
    set_text_utf8(g_toggleHotkey, g_config.toggle_hotkey);
    SendMessageW(g_restoreClip, BM_SETCHECK, g_config.restore_clipboard ? BST_CHECKED : BST_UNCHECKED, 0);
    set_text_utf8(g_scanHotkey, g_config.scanner.hotkey);
    {
        wchar_t b[64];
        _snwprintf(b, 64, L"%d", g_config.scanner.width); SetWindowTextW(g_scanWidth, b);
        _snwprintf(b, 64, L"%d", g_config.scanner.height); SetWindowTextW(g_scanHeight, b);
        _snwprintf(b, 64, L"%d", g_config.scanner.offset_x); SetWindowTextW(g_scanOffsetX, b);
        _snwprintf(b, 64, L"%d", g_config.scanner.offset_y); SetWindowTextW(g_scanOffsetY, b);
    }
    load_appearance_controls();
    SendMessageW(g_scanAutoCopy, BM_SETCHECK, g_config.scanner.auto_copy ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_scanShape) SendMessageW(g_scanShape, CB_SETCURSEL,
        g_config.scanner.shape == SCAN_SHAPE_ELLIPSE ? SCAN_SHAPE_ELLIPSE : SCAN_SHAPE_RECTANGLE, 0);
    if (g_theme) SendMessageW(g_theme, CB_SETCURSEL,
        g_config.theme == APP_THEME_LIGHT ? 1 : 0, 0);
    if (g_reportModeCombo) SendMessageW(g_reportModeCombo, CB_SETCURSEL,
        g_config.report.mode == REPORT_MODE_AUTO ? 0 : 1, 0);
    if (g_uiAnimations) SendMessageW(g_uiAnimations, BM_SETCHECK,
        g_config.ui_animations ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_startMinimized) SendMessageW(g_startMinimized, BM_SETCHECK,
        g_config.start_minimized ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_notifications) SendMessageW(g_notifications, BM_SETCHECK,
        g_config.notifications ? BST_CHECKED : BST_UNCHECKED, 0);
    set_edit_integer(g_normWeekday, g_config.report_norm_weekday);
    set_edit_integer(g_normWeekend, g_config.report_norm_weekend);
    g_refreshing = 0;
    g_scannerDirty = 0;
    g_appearanceDirty = 0;
    g_settingsDirty = 0;
    apply_theme();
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

static int wide_contains_ci(const wchar_t *text, const wchar_t *needle) {
    size_t i, n;
    if (!text || !needle || !*needle) return 1;
    n = wcslen(needle);
    for (i = 0; text[i]; i++) {
        size_t j;
        for (j = 0; j < n; j++) {
            wchar_t a = text[i + j];
            wchar_t b = needle[j];
            if (!a) break;
            if (a >= L'A' && a <= L'Z') a += 32;
            if (b >= L'A' && b <= L'Z') b += 32;
            if (a >= 0x0410 && a <= 0x042F) a += 32;
            if (b >= 0x0410 && b <= 0x042F) b += 32;
            if (a == 0x0401) a = 0x0451;
            if (b == 0x0401) b = 0x0451;
            if (a != b) break;
        }
        if (j == n) return 1;
    }
    return 0;
}

void ui_refresh_binds(void) {
    int i;
    wchar_t *filter = get_text(g_bindSearch);
    if (!g_binds && !g_answers) { free(filter); return; }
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
            if (*filter) {
                wchar_t *search_name = utf8_to_wide(b->name ? b->name : "");
                wchar_t *search_key = utf8_to_wide(b->hotkey ? b->hotkey : "");
                int found = wide_contains_ci(search_name, filter) || wide_contains_ci(search_key, filter);
                free(search_name); free(search_key);
                if (!found) continue;
            }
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
            wchar_t title[160];
            wchar_t line[512];
            int row;
            if (!b->is_answer) continue;
            config_bind_short_title(b, title, 160);
            if (!*title) wcscpy(title, L"Ответ");
            {
                wchar_t *answer = utf8_to_wide(b->value ? b->value : "");
                wchar_t preview[180];
                size_t j;
                wcsncpy(preview, answer, 170);
                preview[170] = 0;
                for (j = 0; preview[j]; j++) {
                    if (preview[j] == L'\r' || preview[j] == L'\n' || preview[j] == L'\t')
                        preview[j] = L' ';
                }
                if (!*preview) wcscpy(preview, L"Текст ответа ещё не заполнен");
                _snwprintf(line, 512, L"%ls\n%ls", title, preview);
                free(answer);
            }
            row = (int)SendMessageW(g_answers, LB_ADDSTRING, 0, (LPARAM)line);
            SendMessageW(g_answers, LB_SETITEMDATA, row, i);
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
    free(filter);
    g_refreshing = 0;
    if (g_currentPage == 2 && g_answers) {
        int selected;
        select_list_data(g_answers, g_loadedAnswer >= 0 ? g_loadedAnswer : g_currentBind);
        if (SendMessageW(g_answers, LB_GETCURSEL, 0, 0) < 0 && SendMessageW(g_answers, LB_GETCOUNT, 0, 0) > 0) {
            SendMessageW(g_answers, LB_SETCURSEL, 0, 0);
        }
        selected = selected_list_data(g_answers);
        /* Не перечитываем редактор при обычном переключении вкладок или
           поиске: несохранённый текст должен дожить до «Сохранить». */
        if (selected != g_loadedAnswer && !g_answerDirty) load_answer_editor(selected);
    } else if (g_currentPage == 1 && g_binds) {
        int selected;
        select_list_data(g_binds, g_loadedBind >= 0 ? g_loadedBind : g_currentBind);
        if (SendMessageW(g_binds, LB_GETCURSEL, 0, 0) < 0 && SendMessageW(g_binds, LB_GETCOUNT, 0, 0) > 0) {
            SendMessageW(g_binds, LB_SETCURSEL, 0, 0);
        }
        selected = selected_list_data(g_binds);
        if (selected != g_loadedBind && !g_bindDirty) load_editor(selected);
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

static void load_answer_editor(int index) {
    Bind *b = config_bind_at(index);
    HWND controls[] = {g_answerName, g_answerValue, g_answerTrackStats, GetDlgItem(g_hwnd, IDC_SAVE_ANSWER)};
    int enabled = b && b->is_answer;
    int i;
    g_refreshing = 1;
    for (i = 0; i < (int)(sizeof(controls) / sizeof(controls[0])); i++) {
        if (controls[i]) EnableWindow(controls[i], enabled);
    }
    if (!enabled) {
        g_loadedAnswer = -1;
        g_answerDirty = 0;
        if (g_answerName) SetWindowTextW(g_answerName, L"");
        if (g_answerValue) SetWindowTextW(g_answerValue, L"");
        if (g_answerTrackStats) SendMessageW(g_answerTrackStats, BM_SETCHECK, BST_UNCHECKED, 0);
        g_refreshing = 0;
        return;
    }
    g_currentBind = index;
    g_loadedAnswer = index;
    set_text_utf8(g_answerName, (b->name && *b->name) ? b->name : b->report_title);
    set_text_utf8(g_answerValue, b->value);
    if (g_answerTrackStats) SendMessageW(g_answerTrackStats, BM_SETCHECK,
        b->track_reports ? BST_CHECKED : BST_UNCHECKED, 0);
    g_refreshing = 0;
    g_answerDirty = 0;
}

static int save_current_answer(void) {
    int index = g_loadedAnswer;
    Bind *b = config_bind_at(index);
    char *name, *value;
    if (!b || !b->is_answer) return 0;
    name = get_text_utf8(g_answerName);
    value = get_text_utf8(g_answerValue);
    if (!*value) {
        ui_set_status(L"Введите текст, который кнопка вставит в поле ответа.");
        SetFocus(g_answerValue);
        free(name); free(value);
        return 0;
    }
    if (!*name) {
        /* Название кнопки автоматически берётся из первой строки ответа. */
        wchar_t *wide = utf8_to_wide(value);
        wchar_t *line = wide;
        wchar_t *end;
        while (*line == L' ' || *line == L'\t' || *line == L'\r' || *line == L'\n') line++;
        end = line;
        while (*end && *end != L'\r' && *end != L'\n') end++;
        while (end > line && (end[-1] == L' ' || end[-1] == L'\t')) end--;
        *end = 0;
        if (!*line) wcscpy(line, L"Ответ");
        free(name);
        name = wide_to_utf8(line);
        set_text_utf8(g_answerName, name);
        free(wide);
    }
    free(b->name); free(b->report_title); free(b->value); free(b->category);
    b->name = name;
    b->report_title = xstrdup(name);
    b->value = value;
    b->category = xstrdup("Быстрые ответы");
    b->type = ACTION_TEXT;
    b->is_answer = 1;
    b->enabled = 1;
    b->show_in_reports = 1;
    b->track_reports = g_answerTrackStats
        && SendMessageW(g_answerTrackStats, BM_GETCHECK, 0, 0) == BST_CHECKED;
    b->context = 2;
    b->open_chat = 0;
    b->send_enter = 0;
    b->trigger_enter = 0;
    g_answerDirty = 0;
    config_save();
    if (g_currentPage == 2 && g_answers) {
        ui_refresh_binds();
        select_list_data(g_answers, index);
        load_answer_editor(index);
    }
    ui_set_status(L"Кнопка обращения сохранена.");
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
        g_loadedAnswer = -1;
        g_answerDirty = 0;
        ui_refresh_binds();
    }
}

static int static_variable_name_valid(const char *variable) {
    size_t i, n;
    if (!variable || !*variable) return 0;
    n = strlen(variable);
    if (n > 31) return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)variable[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'
            || (i > 0 && c >= '0' && c <= '9'))) return 0;
    }
    if (_stricmp(variable, "static") == 0 || _stricmp(variable, "static_id") == 0 ||
        _stricmp(variable, "id") == 0 || _stricmp(variable, "clipboard") == 0 ||
        _stricmp(variable, "time") == 0 || _stricmp(variable, "date") == 0) return 0;
    return 1;
}

static void refresh_variable_pickers(void) {
    HWND pickers[2];
    int p, i;
    pickers[0] = g_varPicker;
    pickers[1] = g_answerVarPicker;
    for (p = 0; p < 2; p++) {
        if (!pickers[p]) continue;
        SendMessageW(pickers[p], CB_RESETCONTENT, 0, 0);
        SendMessageW(pickers[p], CB_ADDSTRING, 0, (LPARAM)L"{static}");
        for (i = 0; i < g_config.static_count; i++) {
            char *v = g_config.statics[i].variable;
            if (!v || !*v) continue;
            {
                char token[80];
                wchar_t *w;
                _snprintf(token, sizeof(token), "{%s}", v);
                w = utf8_to_wide(token);
                SendMessageW(pickers[p], CB_ADDSTRING, 0, (LPARAM)w);
                free(w);
            }
        }
        SendMessageW(pickers[p], CB_SETCURSEL, 0, 0);
    }
}

static void refresh_static_list(void) {
    int i;
    int was_refreshing = g_refreshing;
    if (!g_staticList) return;
    g_refreshing = 1;
    SendMessageW(g_staticList, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_config.static_count; i++) {
        wchar_t *name = utf8_to_wide(g_config.statics[i].name ? g_config.statics[i].name : "Static ID");
        wchar_t *value = utf8_to_wide(g_config.statics[i].value ? g_config.statics[i].value : "");
        wchar_t *var = utf8_to_wide(g_config.statics[i].variable ? g_config.statics[i].variable : "");
        wchar_t line[384];
        int row;
        _snwprintf(line, 384, L"%ls\n%ls · {%ls}", name, *value ? value : L"ID не задан", var);
        row = (int)SendMessageW(g_staticList, LB_ADDSTRING, 0, (LPARAM)line);
        SendMessageW(g_staticList, LB_SETITEMDATA, row, i);
        free(name); free(value); free(var);
    }
    g_refreshing = was_refreshing;
}

static void refresh_static_controls(void) {
    int index = g_currentStatic;
    refresh_static_list();
    refresh_variable_pickers();
    if (index < 0 || index >= g_config.static_count) index = g_config.static_count ? 0 : -1;
    if (index >= 0) select_list_data(g_staticList, index);
    load_static_editor(index);
}

static void load_static_editor(int index) {
    HWND controls[] = {g_staticName, g_staticValue, g_staticVar};
    int enabled = index >= 0 && index < g_config.static_count;
    int i;
    g_refreshing = 1;
    for (i = 0; i < 3; i++) if (controls[i]) EnableWindow(controls[i], enabled);
    if (!enabled) {
        if (g_staticName) SetWindowTextW(g_staticName, L"");
        if (g_staticValue) SetWindowTextW(g_staticValue, L"");
        if (g_staticVar) SetWindowTextW(g_staticVar, L"");
        g_currentStatic = -1;
        g_staticDirty = 0;
        g_refreshing = 0;
        return;
    }
    g_currentStatic = index;
    set_text_utf8(g_staticName, g_config.statics[index].name);
    set_text_utf8(g_staticValue, g_config.statics[index].value);
    set_text_utf8(g_staticVar, g_config.statics[index].variable);
    g_refreshing = 0;
    g_staticDirty = 0;
}

static int save_current_static(void) {
    StaticVariable *item;
    char *name, *value, *variable;
    int i, unique;
    if (g_currentStatic < 0 || g_currentStatic >= g_config.static_count) return 1;
    item = &g_config.statics[g_currentStatic];
    name = get_text_utf8(g_staticName);
    value = get_text_utf8(g_staticValue);
    variable = get_text_utf8(g_staticVar);
    while (*variable == '{' || *variable == ' ') memmove(variable, variable + 1, strlen(variable));
    {
        size_t n = strlen(variable);
        while (n && (variable[n - 1] == '}' || variable[n - 1] == ' ')) variable[--n] = 0;
    }
    if (!*name) {
        free(name); name = xstrdup("Static ID");
    }
    {
        int n = 0;
        for (i = 0; value[i] && n < 15; i++) {
            if (value[i] >= '0' && value[i] <= '9') value[n++] = value[i];
        }
        value[n] = 0;
    }
    if (!static_variable_name_valid(variable)) {
        ui_set_status(L"Переменная: латиница, цифры и _, до 31 символа; без { } и пробелов.");
        free(name); free(value); free(variable);
        return 0;
    }
    unique = config_static_variable_index(variable);
    if (unique >= 0 && unique != g_currentStatic) {
        ui_set_status(L"Такая переменная уже используется.");
        free(name); free(value); free(variable);
        return 0;
    }
    free(item->name); free(item->value); free(item->variable);
    item->name = name;
    item->value = value;
    item->variable = variable;
    set_text_utf8(g_staticName, item->name);
    set_text_utf8(g_staticValue, item->value);
    set_text_utf8(g_staticVar, item->variable);
    refresh_static_list();
    select_list_data(g_staticList, g_currentStatic);
    refresh_variable_pickers();
    g_staticDirty = 0;
    return 1;
}

static void add_static_ui(void) {
    int index;
    char var[48];
    int n = 1;
    if (!save_current_static()) return;
    do {
        _snprintf(var, sizeof(var), "admin%d", n++);
    } while (config_static_variable_index(var) >= 0);
    index = config_add_static_variable("Новый Static ID", "", var);
    refresh_static_list();
    select_list_data(g_staticList, index);
    load_static_editor(index);
    refresh_variable_pickers();
    config_save();
    SetFocus(g_staticName);
}

static void delete_static_ui(void) {
    int index = g_staticList ? selected_list_data(g_staticList) : g_currentStatic;
    if (index < 0 || index >= g_config.static_count) return;
    if (MessageBoxW(g_hwnd, L"Удалить переменную Static ID?", L"Static ID",
        MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    config_delete_static_variable(index);
    g_currentStatic = -1;
    g_staticDirty = 0;
    refresh_static_list();
    if (g_config.static_count > 0) {
        if (index >= g_config.static_count) index = g_config.static_count - 1;
        select_list_data(g_staticList, index);
        load_static_editor(index);
    } else load_static_editor(-1);
    refresh_variable_pickers();
    config_save();
}

static int copy_text_clipboard(const wchar_t *text) {
    HGLOBAL mem;
    wchar_t *dst;
    size_t bytes;
    if (!text || !OpenClipboard(g_hwnd)) return 0;
    EmptyClipboard();
    bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) { CloseClipboard(); return 0; }
    dst = (wchar_t *)GlobalLock(mem);
    memcpy(dst, text, bytes);
    GlobalUnlock(mem);
    SetClipboardData(CF_UNICODETEXT, mem);
    CloseClipboard();
    return 1;
}

static void copy_static_variable_ui(void) {
    int index = g_staticList ? selected_list_data(g_staticList) : g_currentStatic;
    char token[96];
    wchar_t *w;
    if (index < 0 || index >= g_config.static_count) return;
    _snprintf(token, sizeof(token), "{%s}", g_config.statics[index].variable);
    w = utf8_to_wide(token);
    if (copy_text_clipboard(w)) ui_set_status(L"Переменная скопирована. Вставьте её в бинд или кнопку обращения.");
    free(w);
}

static void use_last_static_ui(void) {
    char id[64];
    int confidence = 0;
    if (g_currentStatic < 0 || g_currentStatic >= g_config.static_count) return;
    if (!scanner_get_last_id(id, sizeof(id), &confidence) || !*id) {
        ui_set_status(L"Сначала захватите или введите последний Static ID.");
        return;
    }
    set_text_utf8(g_staticValue, id);
    save_current_static();
    config_save();
}

static void insert_variable_ui(HWND picker, HWND target) {
    int sel = picker ? (int)SendMessageW(picker, CB_GETCURSEL, 0, 0) : 0;
    char token[96] = "{static}";
    wchar_t *w;
    if (!target) return;
    if (sel > 0 && sel - 1 < g_config.static_count) {
        _snprintf(token, sizeof(token), "{%s}", g_config.statics[sel - 1].variable);
    }
    w = utf8_to_wide(token);
    SendMessageW(target, EM_REPLACESEL, TRUE, (LPARAM)w);
    free(w);
    SetFocus(target);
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
        g_loadedBind = -1;
        g_bindDirty = 0;
        ui_refresh_binds();
        input_register_hotkeys();
    }
}

static void duplicate_bind_ui(void) {
    int index = g_binds ? selected_list_data(g_binds) : g_currentBind;
    int copy;
    if (index < 0) return;
    save_current_bind();
    copy = config_duplicate_bind(index);
    if (copy < 0) return;
    g_currentBind = copy;
    ui_refresh_binds();
    select_list_data(g_binds, copy);
    load_editor(copy);
    ui_set_status(L"Бинд продублирован. Назначьте новое сочетание и сохраните.");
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
    g_currentBind = -1;
    g_loadedBind = -1;
    g_loadedAnswer = -1;
    g_currentStatic = -1;
    g_bindDirty = g_answerDirty = g_staticDirty = 0;
    load_settings_controls();
    refresh_static_controls();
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
    if (MessageBoxW(g_hwnd, L"Вернуть вашу эталонную конфигурацию: 46 биндов, 14 кнопок и настройки сканера?",
        L"Сброс настроек", MB_YESNO | MB_ICONWARNING) != IDYES) return;
    config_reset_reference();
    scanner_init();
    g_currentBind = -1;
    g_loadedBind = -1;
    g_loadedAnswer = -1;
    g_currentStatic = -1;
    g_bindDirty = g_answerDirty = g_staticDirty = 0;
    load_settings_controls();
    refresh_static_controls();
    ui_refresh_categories();
    ui_refresh_binds();
    ui_scan_updated();
    input_register_hotkeys();
    ui_set_status(L"Восстановлен эталонный конфиг: 46 биндов, 14 кнопок, сканер Tab.");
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
    if (!g_config.notifications) return;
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
    g_fadeTarget = game_present ? 225 : 255;
    if (g_config.ui_animations) {
        g_fadeAlpha = 0;
        SetLayeredWindowAttributes(g_hwnd, 0, 0, LWA_ALPHA);
        SetTimer(g_hwnd, 8, 15, NULL);
    } else {
        KillTimer(g_hwnd, 8);
        SetLayeredWindowAttributes(g_hwnd, 0, (BYTE)g_fadeTarget, LWA_ALPHA);
    }
    SetWindowPos(g_hwnd, game_present ? HWND_TOPMOST : HWND_NOTOPMOST, x, y, w, h,
        SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    ShowWindow(g_hwnd, IsIconic(g_hwnd) ? SW_RESTORE : SW_SHOW);
    focus_window(g_hwnd);
}

void ui_hide(void) {
    HWND game = input_game_window();
    int was_visible = IsWindowVisible(g_hwnd);
    ShowWindow(g_hwnd, SW_HIDE);
    if (g_overGame && game && IsWindow(game)) focus_window(game);
    g_overGame = 0;
    g_gamePresentationActive = -1;
    if (was_visible && !g_trayHintShown) {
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
    return id == IDC_GLOBAL_SAVE || id == IDC_SAVE || id == IDC_SAVE_SETTINGS ||
        id == IDC_SAVE_SCAN || id == IDC_SAVE_APPEARANCE || id == IDC_SAVE_ANSWER ||
        id == IDC_SCAN_TEST || id == IDC_TEST_REPORT;
}

static int is_danger_button(int id) {
    return id == IDC_TRAY_EXIT || id == IDC_RESET_CONFIG || id == IDC_DEL_BIND ||
        id == IDC_DEL_CAT || id == IDC_DEL_ANSWER;
}

static int is_nav_button(int id) {
    return id == IDC_NAV_HOME || id == IDC_NAV_BINDS || id == IDC_NAV_ANSWERS ||
        id == IDC_NAV_SCAN || id == IDC_NAV_SETTINGS || id == IDC_NAV_STATS ||
        id == IDC_NAV_CALENDAR;
}

static int nav_page_for(int id) {
    if (id == IDC_NAV_HOME) return 0;
    if (id == IDC_NAV_BINDS) return 1;
    if (id == IDC_NAV_ANSWERS) return 2;
    if (id == IDC_NAV_SCAN) return 3;
    if (id == IDC_NAV_SETTINGS) return 4;
    if (id == IDC_NAV_STATS) return 5;
    if (id == IDC_NAV_CALENDAR) return 6;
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
    POINT pt;
    RECT wr;
    HBRUSH brush;
    HPEN pen;
    HGDIOBJ oldBrush, oldPen;
    wchar_t text[160];

    GetCursorPos(&pt);
    GetWindowRect(dis->hwndItem, &wr);
    hover = PtInRect(&wr, pt);

    if (nav) {
        bg = active ? COL_CARD_ALT : COL_SIDEBAR;
        border = active ? COL_BORDER : COL_SIDEBAR;
        textColor = active ? COL_TEXT : COL_MUTED;
        if (hover && !active) {
            bg = COL_NAV_HOVER;
            border = bg;
            textColor = COL_TEXT;
        }
        if (pressed) bg = COL_BUTTON_PRESSED;
    } else if (primary) {
        bg = pressed ? RGB(190, 45, 46) : (hover ? COL_ACCENT_HOT : COL_ACCENT);
        border = bg;
        textColor = RGB(255, 255, 255);
    } else if (pressed) {
        bg = COL_BUTTON_PRESSED;
        border = COL_BORDER_HOT;
    } else if (hover) {
        bg = COL_BUTTON_HOVER;
        border = COL_BORDER_HOT;
    }
    if (danger && !primary) textColor = COL_DANGER_TEXT;
    if (focus && !primary && !nav) border = COL_ACCENT;
    if (disabled) {
        bg = COL_DISABLED_BG;
        border = COL_DISABLED_BORDER;
        textColor = COL_DISABLED_TEXT;
    }

    brush = CreateSolidBrush(bg);
    pen = CreatePen(PS_SOLID, 1, border);
    oldBrush = SelectObject(dis->hDC, brush);
    oldPen = SelectObject(dis->hDC, pen);
    RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, sx(nav ? 10 : 9), sx(nav ? 10 : 9));
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    if (active) {
        RECT line = {rc.left + sx(12), rc.bottom - sx(3), rc.right - sx(12), rc.bottom - sx(1)};
        HBRUSH accent = CreateSolidBrush(COL_ACCENT);
        FillRect(dis->hDC, &line, accent);
        DeleteObject(accent);
    }

    GetWindowTextW(dis->hwndItem, text, 160);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, textColor);
    SelectObject(dis->hDC, (nav || primary) ? g_fontBold : g_font);
    if (nav) {
        rc.left += sx(8);
        rc.right -= sx(8);
    }
    DrawTextW(dis->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE |
        DT_END_ELLIPSIS | DT_NOPREFIX);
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
    SetTextColor(dis->hDC, selected ? COL_SELECTED_TEXT : COL_TEXT);
    SelectObject(dis->hDC, g_font);
    {
        RECT first = {rc.left + sx(12), rc.top + sx(3), rc.right - sx(8), rc.top + sx(21)};
        DrawTextW(dis->hDC, text, -1, &first, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    if (line2 && *line2) {
        RECT second = {rc.left + sx(12), rc.top + sx(20), rc.right - sx(8), rc.bottom - sx(2)};
        SetTextColor(dis->hDC, selected ? COL_SELECTED_SUBTEXT : COL_MUTED);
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
    SetTextColor(dis->hDC, selected ? COL_SELECTED_TEXT : COL_TEXT);
    SelectObject(dis->hDC, g_font);
    rc.left += sx(9);
    DrawTextW(dis->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    free(text);
}

static void paint_card(HDC dc, int x, int y, int r, int b, const wchar_t *caption) {
    fill_round(dc, x, y, r, b, 14, COL_CARD, COL_BORDER);
    if (caption && *caption) {
        draw_text(dc, caption, x + 16, y + 12, r - 16, y + 34,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void paint_header(HDC dc, const wchar_t *title, const wchar_t *subtitle) {
    draw_text(dc, title, CONTENT_X, 78, 820, 108, g_fontTitle, COL_TEXT,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    draw_text(dc, subtitle, CONTENT_X, 112, 820, 134, g_fontSmall, COL_MUTED,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void paint_number(HDC dc, int x, int y, int n) {
    wchar_t text[8];
    _snwprintf(text, 8, L"%d", n);
    fill_round(dc, x, y, x + 28, y + 28, 8, COL_ACCENT_DIM, COL_ACCENT_DIM);
    draw_text(dc, text, x, y, x + 28, y + 28, g_fontBold, COL_ACCENT_HOT,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void paint_sample_button(HDC dc, int x, int y, int w, const wchar_t *text) {
    fill_round(dc, x, y, x + w, y + 30, 8, COL_FIELD, COL_BORDER);
    draw_text(dc, text, x + 10, y, x + w - 10, y + 30, g_fontSmall, COL_TEXT,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

#include "stats_ui.inc"

static void paint_ui(HWND hwnd, HDC dc) {
    RECT full = {0, 0, sx(CLIENT_W), sx(CLIENT_H)};
    RECT top = {0, 0, sx(CLIENT_W), sx(TITLE_H)};
    RECT line;
    HBRUSH brush = CreateSolidBrush(COL_BG);
    int bindCount = 0, answerCount = 0, i;
    wchar_t number[64];
    (void)hwnd;

    FillRect(dc, &full, brush);
    DeleteObject(brush);
    brush = CreateSolidBrush(COL_SIDEBAR);
    FillRect(dc, &top, brush);
    DeleteObject(brush);
    line = (RECT){0, sx(TITLE_H - 1), sx(CLIENT_W), sx(TITLE_H)};
    brush = CreateSolidBrush(COL_BORDER);
    FillRect(dc, &line, brush);
    DeleteObject(brush);

    fill_round(dc, 18, 14, 58, 54, 11, COL_ACCENT, COL_ACCENT);
    draw_text(dc, L"R", 18, 14, 58, 54, g_fontLogo, RGB(255, 255, 255),
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"RUSSIA ONLINE", 68, 11, 212, 33, g_fontBold, COL_TEXT,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"ADMIN BINDER", 68, 34, 212, 54, g_fontCaption, COL_MUTED,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fill_round(dc, 218, 20, 270, 44, 7, COL_CARD_ALT, COL_BORDER);
    draw_text(dc, L"v" APP_VERSION, 218, 20, 270, 44, g_fontCaption, COL_MUTED,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    for (i = 0; i < g_config.bind_count; i++) {
        if (!g_config.binds[i].enabled) continue;
        if (g_config.binds[i].is_answer) answerCount++;
        else bindCount++;
    }

    if (g_currentPage == 0) {
        paint_header(dc, L"Обзор", L"Состояние биндера, быстрые действия и запуск");

        paint_card(dc, 26, 146, 320, 276, L"СОСТОЯНИЕ GTA");
        paint_card(dc, 336, 146, 630, 276, L"АКТИВНЫЕ БИНДЫ");
        paint_card(dc, 646, 146, 940, 276, L"STATIC ID");
        paint_card(dc, 956, 146, 1250, 276, L"ВЕРСИЯ");

        draw_text(dc, input_game_mode(), 42, 190, 304, 224, g_fontTitle,
            input_is_game_active() ? COL_OK : COL_TEXT,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, input_is_game_active() ? L"Окно игры активно" : L"Ожидание окна GTA",
            42, 232, 304, 254, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        _snwprintf(number, 64, L"%d", bindCount);
        draw_text(dc, number, 352, 184, 614, 232, g_fontHuge, COL_TEXT,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        _snwprintf(number, 64, L"%d кнопок обращений", answerCount);
        draw_text(dc, number, 352, 232, 614, 254, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        {
            char id[64];
            int confidence = 0;
            wchar_t *w;
            if (!scanner_get_last_id(id, sizeof(id), &confidence) || !*id) strcpy(id, "—");
            w = utf8_to_wide(id);
            draw_text(dc, w, 662, 190, 924, 226, g_fontTitle, COL_ACCENT_HOT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            free(w);
        }
        draw_text(dc, L"Доступен как {static}", 662, 232, 924, 254, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        draw_text(dc, L"v" APP_VERSION, 972, 190, 1234, 224, g_fontTitle, COL_TEXT,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Russia Online edition", 972, 232, 1234, 254, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        paint_card(dc, 26, 292, 814, 560, L"БЫСТРЫЙ СТАРТ");
        paint_number(dc, 44, 334, 1);
        draw_text(dc, L"Настройте бинды и единый список кнопок ответов",
            84, 332, 794, 362, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        paint_number(dc, 44, 390, 2);
        draw_text(dc, g_config.report.mode == REPORT_MODE_AUTO
            ? L"Откройте обращения в GTA — панель появится по OCR"
            : L"В GTA нажмите 4 — появятся кнопки ответов",
            84, 388, 794, 418, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        paint_number(dc, 44, 446, 3);
        draw_text(dc, L"Удерживайте сканер на Static ID и отпустите клавишу",
            84, 444, 794, 474, g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, L"Повторный запуск не создаёт вторую копию программы",
            44, 514, 794, 538, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        paint_card(dc, 830, 292, 1254, 560, L"ПАНЕЛЬ");
        {
            wchar_t *w = utf8_to_wide(g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
            draw_text(dc, w, 846, 334, 1000, 362, g_fontBold, COL_TEXT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            free(w);
        }
        draw_text(dc, L"открыть / скрыть", 1010, 334, 1238, 362, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, g_config.report.mode == REPORT_MODE_AUTO ? L"AUTO" : L"MECH",
            846, 390, 1000, 418, g_fontBold,
            g_config.report.mode == REPORT_MODE_AUTO ? COL_OK : COL_TEXT,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, g_config.report.mode == REPORT_MODE_AUTO ? L"по окну обращений" : L"4 / Esc / кнопки",
            1010, 390, 1238, 418, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, L"Tray", 846, 446, 1000, 474, g_fontBold, COL_OK,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"закрытие окна не завершает биндер",
            1010, 446, 1238, 474, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        paint_card(dc, 26, 576, 1254, 724, L"БЫСТРЫЕ ДЕЙСТВИЯ");
    } else if (g_currentPage == 1) {
        int type = g_type ? (int)SendMessageW(g_type, CB_GETCURSEL, 0, 0) : ACTION_TEXT;
        paint_header(dc, L"Бинды", L"Чат, клавиши, Static ID и цепочки");
        paint_card(dc, 26, 146, 490, 724, L"СПИСОК");
        paint_card(dc, 506, 146, 1254, 724, L"РЕДАКТОР");

        _snwprintf(number, 64, L"%d записей", bindCount);
        draw_text(dc, number, 42, 668, 474, 692, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        draw_text(dc, L"НАЗВАНИЕ", 522, 180, 1238, 198, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ТИП", 522, 254, 870, 272, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"СОЧЕТАНИЕ · НЕОБЯЗАТЕЛЬНО", 888, 254, 1238, 272,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"КОМАНДЫ В ЧАТЕ · ПО ОДНОЙ В СТРОКЕ", 522, 324, 1238, 342,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, type == ACTION_KEYS ? L"СОЧЕТАНИЕ ДЕЙСТВИЯ"
            : (type == ACTION_SEQUENCE ? L"ШАГИ ЦЕПОЧКИ" : L"ТЕКСТ / КОМАНДА"),
            522, 430, 1060, 448, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (type == ACTION_SEQUENCE) {
            draw_text(dc, L"Шаг: @Ctrl+Shift+F1 — клавиши · /команда — чат · текст — сообщение.",
                522, 688, 1238, 712, g_fontSmall, COL_MUTED,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else if (type == ACTION_KEYS) {
            draw_text(dc, L"Пример: Ctrl+Shift+F1. Действие выполняется только в активной GTA.",
                522, 688, 1238, 712, g_fontSmall, COL_MUTED,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            draw_text(dc, L"{static} · {myStatic} · {clipboard} · {time} / {date}",
                522, 688, 1238, 712, g_fontSmall, COL_MUTED,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    } else if (g_currentPage == 2) {
        paint_header(dc, L"Кнопки обращений", L"Единый список: название, текст ответа и готовая кнопка в GTA");
        paint_card(dc, 26, 146, 480, 466, L"ЕДИНЫЙ СПИСОК");
        paint_card(dc, 26, 482, 480, 724, L"ОФОРМЛЕНИЕ");
        paint_card(dc, 496, 146, 1254, 724, L"РЕДАКТОР");

        draw_text(dc, L"ПРОЗРАЧНОСТЬ · 140–255", 46, 518, 170, 538,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"МАСШТАБ, % · 80–140", 186, 518, 330, 538,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"НАЗВАНИЕ / ТЕКСТ НА КНОПКЕ", 522, 180, 1238, 198,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ТЕКСТ ДЛЯ ПОЛЯ ОТВЕТА", 522, 260, 1238, 278,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Переменные: {static}, {myStatic}, {clipboard} и другие из раздела Static ID.",
            522, 530, 1238, 552, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, L"Без Enter: после вставки можно проверить и отправить ответ.",
            522, 674, 1238, 700, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (g_currentPage == 3) {
        paint_header(dc, L"Static ID", L"Сканер, последний ID и переменные для биндов и ответов");
        paint_card(dc, 26, 146, 480, 334, L"ПОСЛЕДНИЙ STATIC ID");
        paint_card(dc, 506, 146, 1254, 334, L"БЫСТРЫЙ СЦЕНАРИЙ");
        paint_card(dc, 26, 350, 480, 724, L"ЗАХВАТ");
        paint_card(dc, 506, 350, 1254, 724, L"ПЕРЕМЕННЫЕ STATIC ID");

        paint_number(dc, 526, 196, 1);
        draw_text(dc, L"Зажмите клавишу сканера", 566, 194, 758, 224,
            g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        paint_number(dc, 774, 196, 2);
        draw_text(dc, L"Наведите рамку на ID", 814, 194, 1006, 224,
            g_font, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        paint_number(dc, 1022, 196, 3);
        draw_text(dc, L"Отпустите — {static} готов", 1062, 194, 1238, 224,
            g_fontSmall, COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, L"Свои статики и статики других админов сохраняются как переменные ниже.",
            526, 258, 1238, 286, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        draw_text(dc, L"СОЧЕТАНИЕ СКАНИРОВАНИЯ", 46, 388, 460, 406,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ФОРМА", 46, 454, 226, 472, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ШИРИНА", 246, 454, 346, 472, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ВЫСОТА", 366, 454, 466, 472, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"СДВИГ X", 46, 526, 146, 544, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"СДВИГ Y", 166, 526, 266, 544, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Форма влияет на превью и OCR. Размер и сдвиг — в пикселях.",
            46, 610, 460, 646, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);

        draw_text(dc, L"ИМЯ", 522, 550, 772, 568, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"STATIC ID", 784, 550, 934, 568, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ПЕРЕМЕННАЯ", 946, 550, 1238, 568, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Пример: Мой Static ID · 106762 · {myStatic}. Двойной клик по строке копирует переменную.",
            522, 676, 1238, 704, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (g_currentPage == 4) {
        paint_header(dc, L"Настройки", L"Прозрачность панели, темы и главные параметры Binder");
        paint_card(dc, 26, 146, 626, 406, L"ГОРЯЧИЕ КЛАВИШИ И ПАНЕЛЬ");
        paint_card(dc, 642, 146, 1254, 406, L"ВНЕШНИЙ ВИД");
        paint_card(dc, 26, 422, 626, 724, L"ПРИЛОЖЕНИЕ · НОРМА РЕПОРТОВ");
        paint_card(dc, 642, 422, 1254, 724, L"ДАННЫЕ");

        draw_text(dc, L"КЛАВИША ОТКРЫТИЯ ПАНЕЛИ", 46, 182, 560, 200,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"РЕЖИМ ПАНЕЛИ", 46, 306, 306, 324, g_fontCaption, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, g_config.report.mode == REPORT_MODE_AUTO
            ? report_watcher_status() : L"MECH: 4 — открыть / закрыть, Esc — закрыть.",
            326, 306, 606, 372, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_WORDBREAK);

        draw_text(dc, L"ТЕМА ИНТЕРФЕЙСА", 658, 182, 1238, 200,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"ПРОЗРАЧНОСТЬ · 140–255", 658, 258, 808, 276,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"МАСШТАБ, % · 80–140", 832, 258, 1130, 276,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"140 — прозрачнее, 255 — непрозрачно. Масштаб относится к панели в GTA.",
            658, 370, 1238, 398, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        draw_text(dc, L"НОРМА · БУДНИ", 46, 606, 306, 624,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"НОРМА · ВЫХОДНЫЕ", 330, 606, 606, 624,
            g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text(dc, L"Будни — пн–пт, выходные — сб–вс. Зелёный: норма выполнена, красный: нет. 0 — без подсветки.",
            46, 674, 606, 710, g_fontSmall, COL_MUTED, DT_LEFT | DT_WORDBREAK);
        {
            wchar_t path[MAX_PATH];
            config_path(path, MAX_PATH);
            draw_text(dc, L"ФАЙЛ НАСТРОЕК", 658, 464, 1238, 484,
                g_fontCaption, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            draw_text(dc, path, 658, 490, 1238, 534, g_fontSmall, COL_TEXT,
                DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
        }
        draw_text(dc, L"Бинды, кнопки, сканер, переменные и оформление.",
            658, 542, 1238, 568, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_text(dc, L"Сброс вернёт 46 биндов, 14 кнопок и настройки по умолчанию.",
            950, 638, 1238, 680, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_WORDBREAK);
        draw_text(dc, L"Полный выход — правый клик по значку Binder в трее.",
            658, 694, 1238, 716, g_fontSmall, COL_MUTED,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (g_currentPage == 5) {
        StatsSummary summary;
        stats_summary(&summary);
        paint_header(dc, L"Статистика", L"Нажатия приветствия, сверка с админ-панелью и отпуска");
        paint_stats_page(dc, &summary);
    } else if (g_currentPage == 6) {
        paint_header(dc, L"Календарь", L"Репорты по дням, ручная сверка и отпуска");
        paint_calendar_page(dc);
    }

    line = (RECT){0, sx(744), sx(CLIENT_W), sx(745)};
    brush = CreateSolidBrush(COL_BORDER);
    FillRect(dc, &line, brush);
    DeleteObject(brush);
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
    make_button(hwnd, L"Сканировать", IDC_GO_SCAN, 850, 88, 160, 32);
    make_button(hwnd, L"Перейти в игру", IDC_OPEN_GAME, 1022, 88, 232, 32);
    make_button(hwnd, L"+  Кнопка обращения", IDC_ADD_ANSWER, 42, 620, 260, 34);
    make_button(hwnd, L"+  Команда", IDC_NEW_COMMAND, 314, 620, 220, 34);
    make_button(hwnd, L"+  Сочетание", IDC_NEW_KEYS, 546, 620, 220, 34);
    make_button(hwnd, L"+  Наказание", IDC_NEW_ADMIN, 778, 620, 220, 34);
    make_button(hwnd, L"Кнопки ответов", IDC_GO_ANSWERS, 42, 668, 260, 34);
    make_button(hwnd, L"Static ID", IDC_GO_SCAN, 314, 668, 220, 34);
    make_button(hwnd, L"Бинды", IDC_NAV_BINDS, 546, 668, 220, 34);
    make_button(hwnd, L"Настройки", IDC_GO_SETTINGS, 778, 668, 220, 34);
}

static void create_binds_page(HWND hwnd) {
    g_buildingPage = 1;
    make_button(hwnd, L"Проверить", IDC_TEST, 850, 88, 160, 32);
    make_button(hwnd, L"Дублировать бинд", IDC_BIND_DUPLICATE, 1022, 88, 232, 32);

    g_bindSearch = make_edit(hwnd, IDC_BIND_SEARCH, 42, 180, 432, 30, 0);
    SendMessageW(g_bindSearch, EM_SETCUEBANNER, TRUE, (LPARAM)L"Поиск по названию или клавише");
    g_binds = make_list(hwnd, IDC_BINDS, 42, 222, 432, 380);
    make_button(hwnd, L"+  Добавить", IDC_ADD_BIND, 42, 616, 210, 30);
    make_button(hwnd, L"Удалить", IDC_DEL_BIND, 262, 616, 212, 30);

    g_name = make_edit(hwnd, IDC_NAME, 522, 206, 716, 30, 0);
    g_type = make_combo(hwnd, IDC_TYPE, 522, 276, 350, 180);
    g_hotkey = make_edit(hwnd, IDC_HOTKEY, 888, 276, 214, 30, 0);
    g_captureBind = make_button(hwnd, L"Назначить", IDC_CAPTURE_BIND, 1110, 276, 128, 30);
    g_triggers = make_edit(hwnd, IDC_TRIGGERS, 522, 346, 716, 64, 1);
    g_value = make_edit(hwnd, IDC_VALUE, 522, 452, 716, 128, 1);
    g_varPicker = make_combo(hwnd, IDC_VAR_PICKER, 522, 596, 240, 220);
    make_button(hwnd, L"Вставить переменную", IDC_INSERT_VAR, 774, 596, 168, 30);
    make_button(hwnd, L"+ {static}", IDC_INSERT_STATIC, 954, 596, 128, 30);
    g_enabled = make_check(hwnd, L"Бинд включён", IDC_ENABLED, 522, 644, 240, 22);
    g_sendEnter = make_check(hwnd, L"Enter после отправки", IDC_SENDENTER, 780, 644, 300, 22);

    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Текст в чат");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Команда в чат");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Действие · клавиши");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Команда · {static}");
    SendMessageW(g_type, CB_ADDSTRING, 0, (LPARAM)L"Цепочка · чат / клавиши");
    SendMessageW(g_type, CB_SETCURSEL, 0, 0);
}

static void create_answers_page(HWND hwnd) {
    g_buildingPage = 2;
    make_button(hwnd, L"Показать превью", IDC_TEST_REPORT, 850, 88, 160, 32);
    make_button(hwnd, L"Настроить панель в GTA", IDC_EDIT_LAYOUT, 1022, 88, 232, 32);

    g_answers = make_list(hwnd, IDC_ANSWER_LIST, 42, 184, 422, 228);
    make_button(hwnd, L"+  Добавить", IDC_ADD_ANSWER, 42, 426, 200, 30);
    make_button(hwnd, L"Удалить", IDC_DEL_ANSWER, 254, 426, 210, 30);

    g_answerName = make_edit(hwnd, IDC_NAME, 522, 206, 716, 32, 0);
    g_answerValue = make_edit(hwnd, IDC_ANSWER_VALUE, 522, 284, 716, 180, 1);
    g_answerVarPicker = make_combo(hwnd, IDC_ANSWER_VAR_PICKER, 522, 486, 240, 220);
    make_button(hwnd, L"Вставить переменную", IDC_ANSWER_INSERT_VAR, 774, 486, 168, 30);
    make_button(hwnd, L"+ {static}", IDC_INSERT_STATIC, 954, 486, 128, 30);
    g_answerTrackStats = make_check(hwnd, L"Считать нажатия в статистике репортов",
        IDC_ANSWER_TRACK_STATS, 522, 564, 420, 24);

    g_reportOpacityAnswers = make_edit(hwnd, IDC_REPORT_OPACITY, 46, 542, 120, 30, 0);
    g_reportScaleAnswers = make_edit(hwnd, IDC_REPORT_SCALE, 186, 542, 120, 30, 0);
    g_reportHintsAnswers = make_check(hwnd, L"Подсказки на кнопках", IDC_REPORT_HINTS,
        46, 586, 300, 22);
    g_reportAutoSendAnswers = make_check(hwnd, L"Автоотправка · Enter после вставки",
        IDC_REPORT_AUTOSEND, 46, 622, 330, 22);
}

static void create_scan_page(HWND hwnd) {
    g_buildingPage = 3;
    make_button(hwnd, L"Показать область", IDC_SCAN_PREVIEW, 850, 88, 160, 32);
    make_button(hwnd, L"Сканировать", IDC_SCAN_TEST, 1022, 88, 232, 32);

    g_scanValue = make_label(hwnd, L"—", 46, 186, 414, 38, g_fontTitle);
    g_scanStatusLabel = make_label(hwnd, L"Готов к сканированию", 46, 232, 414, 20, g_fontSmall);
    make_button(hwnd, L"Копировать", IDC_SCAN_COPY, 46, 266, 120, 28);
    make_button(hwnd, L"Очистить", IDC_SCAN_CLEAR, 176, 266, 100, 28);
    g_scanManual = make_edit(hwnd, IDC_SCAN_MANUAL, 286, 266, 100, 28, 0);
    make_button(hwnd, L"Применить", IDC_SCAN_USE_MANUAL, 394, 266, 80, 28);

    g_scanHotkey = make_edit(hwnd, IDC_SCAN_HOTKEY, 46, 410, 230, 30, 0);
    g_captureScan = make_button(hwnd, L"Назначить", IDC_CAPTURE_SCAN, 286, 410, 190, 30);
    g_scanShape = make_combo(hwnd, IDC_SCAN_SHAPE, 46, 476, 180, 150);
    SendMessageW(g_scanShape, CB_ADDSTRING, 0, (LPARAM)L"Прямоугольник");
    SendMessageW(g_scanShape, CB_ADDSTRING, 0, (LPARAM)L"Овал");
    SendMessageW(g_scanShape, CB_SETCURSEL, 0, 0);
    g_scanWidth = make_edit(hwnd, IDC_SCAN_WIDTH, 246, 476, 100, 30, 0);
    g_scanHeight = make_edit(hwnd, IDC_SCAN_HEIGHT, 366, 476, 100, 30, 0);
    g_scanOffsetX = make_edit(hwnd, IDC_SCAN_OFFSET_X, 46, 548, 100, 30, 0);
    g_scanOffsetY = make_edit(hwnd, IDC_SCAN_OFFSET_Y, 166, 548, 100, 30, 0);
    g_scanAutoCopy = make_check(hwnd, L"Копировать ID", IDC_SCAN_AUTOCOPY, 292, 552, 128, 22);

    g_staticList = make_list(hwnd, IDC_STATIC_LIST, 522, 386, 716, 150);
    g_staticName = make_edit(hwnd, IDC_STATIC_NAME, 522, 572, 250, 30, 0);
    g_staticValue = make_edit(hwnd, IDC_STATIC_VALUE, 784, 572, 150, 30, 0);
    g_staticVar = make_edit(hwnd, IDC_STATIC_VAR, 946, 572, 292, 30, 0);
    make_button(hwnd, L"+  Добавить", IDC_STATIC_ADD, 522, 620, 150, 30);
    make_button(hwnd, L"Взять последний ID", IDC_STATIC_USE_LAST, 684, 620, 180, 30);
    make_button(hwnd, L"Удалить", IDC_STATIC_DELETE, 876, 620, 140, 30);
    make_button(hwnd, L"Копировать {переменную}", IDC_STATIC_COPY_VAR, 1028, 620, 210, 30);
}

static int save_settings_page(void) {
    int old_mode = g_config.report.mode;
    int selected_theme = g_theme
        ? (int)SendMessageW(g_theme, CB_GETCURSEL, 0, 0) : -1;
    int wasRefreshing;
    char *hotkey = get_text_utf8(g_toggleHotkey);
    char normalized[128];
    wchar_t conflict[512];
    if (!input_normalize_hotkey(hotkey, normalized, sizeof(normalized))) {
        ui_set_status(L"Клавиша открытия не распознана.");
        free(hotkey);
        return 0;
    }
    if (hotkey_assignment_conflict(normalized, -1, 1, 0, conflict, 512)) {
        set_text_utf8(g_toggleHotkey, g_config.toggle_hotkey);
        ui_set_status(conflict);
        free(hotkey);
        return 0;
    }
    free(g_config.toggle_hotkey);
    g_config.toggle_hotkey = xstrdup(normalized);
    g_config.restore_clipboard = SendMessageW(g_restoreClip, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (selected_theme >= 0) {
        int theme = selected_theme == 1 ? APP_THEME_LIGHT : APP_THEME_DARK;
        if (theme != g_config.theme) {
            g_config.theme = theme;
            apply_theme();
        }
    }
    if (g_reportModeCombo) {
        g_config.report.mode = SendMessageW(g_reportModeCombo, CB_GETCURSEL, 0, 0) == 0
            ? REPORT_MODE_AUTO : REPORT_MODE_MECH;
    }
    if (g_config.report.mode != old_mode) {
        g_reportMode = 0;
        g_reportManualClosed = 0;
        g_autoGameSeen = 0;
        g_autoRawOpen = 0;
        g_autoClosedSince = 0;
    }
    if (g_uiAnimations) g_config.ui_animations =
        SendMessageW(g_uiAnimations, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (g_startMinimized) g_config.start_minimized =
        SendMessageW(g_startMinimized, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (g_notifications) g_config.notifications =
        SendMessageW(g_notifications, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (g_normWeekday) {
        g_config.report_norm_weekday = read_int_control(g_normWeekday,
            g_config.report_norm_weekday, 0, 999999);
    }
    if (g_normWeekend) {
        g_config.report_norm_weekend = read_int_control(g_normWeekend,
            g_config.report_norm_weekend, 0, 999999);
    }
    wasRefreshing = g_refreshing;
    g_refreshing = 1;
    set_edit_integer(g_normWeekday, g_config.report_norm_weekday);
    set_edit_integer(g_normWeekend, g_config.report_norm_weekend);
    g_refreshing = wasRefreshing;
    save_appearance_controls();
    set_text_utf8(g_toggleHotkey, normalized);
    config_save();
    input_register_hotkeys();
    g_settingsDirty = 0;
    free(hotkey);
    return 1;
}

static void create_settings_page(HWND hwnd) {
    g_buildingPage = 4;
    make_button(hwnd, L"Открыть конфиг", IDC_OPEN_CONFIG, 1022, 88, 232, 32);

    g_toggleHotkey = make_edit(hwnd, IDC_TOGGLE_HOTKEY, 46, 206, 260, 30, 0);
    g_captureToggle = make_button(hwnd, L"Назначить", IDC_CAPTURE_TOGGLE, 318, 206, 180, 30);
    g_restoreClip = make_check(hwnd, L"Восстанавливать буфер обмена после вставки",
        IDC_RESTORE_CLIP, 46, 258, 450, 22);
    g_reportModeCombo = make_combo(hwnd, IDC_REPORT_MODE, 46, 330, 260, 120);
    SendMessageW(g_reportModeCombo, CB_ADDSTRING, 0, (LPARAM)L"AUTO · по окну");
    SendMessageW(g_reportModeCombo, CB_ADDSTRING, 0, (LPARAM)L"MECH · вручную");
    SendMessageW(g_reportModeCombo, CB_SETCURSEL, 1, 0);

    g_theme = make_combo(hwnd, IDC_THEME, 658, 206, 260, 120);
    SendMessageW(g_theme, CB_ADDSTRING, 0, (LPARAM)L"Тёмная тема");
    SendMessageW(g_theme, CB_ADDSTRING, 0, (LPARAM)L"Светлая тема");
    SendMessageW(g_theme, CB_SETCURSEL,
        g_config.theme == APP_THEME_LIGHT ? 1 : 0, 0);
    g_reportOpacity = make_edit(hwnd, IDC_SETTINGS_OPACITY, 658, 282, 150, 30, 0);
    g_reportScale = make_edit(hwnd, IDC_SETTINGS_SCALE, 832, 282, 150, 30, 0);
    g_reportHints = make_check(hwnd, L"Подсказки на кнопках",
        IDC_SETTINGS_HINTS, 658, 334, 260, 22);
    g_reportAutoSend = make_check(hwnd, L"Автоотправка · Enter после вставки",
        IDC_SETTINGS_AUTOSEND, 934, 334, 304, 22);

    make_button(hwnd, L"Экспорт", IDC_EXPORT, 658, 582, 180, 32);
    make_button(hwnd, L"Импорт", IDC_IMPORT, 850, 582, 180, 32);
    make_button(hwnd, L"Папка настроек", IDC_OPEN_CONFIG, 1042, 582, 196, 32);

    g_uiAnimations = make_check(hwnd, L"Плавные переходы интерфейса",
        IDC_UI_ANIMATIONS, 46, 474, 420, 22);
    g_startMinimized = make_check(hwnd, L"Запускать свёрнутым в трей",
        IDC_START_MINIMIZED, 46, 516, 420, 22);
    g_notifications = make_check(hwnd, L"Показывать уведомления Windows",
        IDC_NOTIFICATIONS, 46, 558, 420, 22);
    g_normWeekday = make_edit(hwnd, IDC_NORM_WEEKDAY, 46, 630, 260, 30, 0);
    g_normWeekend = make_edit(hwnd, IDC_NORM_WEEKEND, 330, 630, 274, 30, 0);

    make_button(hwnd, L"Сбросить всё", IDC_RESET_CONFIG, 658, 642, 270, 34);
}

static void create_permanent_controls(HWND hwnd) {
    g_buildingPage = -1;
    make_button(hwnd, L"Обзор", IDC_NAV_HOME, 280, 16, 72, 36);
    make_button(hwnd, L"Бинды", IDC_NAV_BINDS, 358, 16, 68, 36);
    make_button(hwnd, L"Ответы", IDC_NAV_ANSWERS, 432, 16, 86, 36);
    make_button(hwnd, L"Static ID", IDC_NAV_SCAN, 524, 16, 86, 36);
    make_button(hwnd, L"Статистика", IDC_NAV_STATS, 616, 16, 100, 36);
    make_button(hwnd, L"Календарь", IDC_NAV_CALENDAR, 722, 16, 94, 36);
    make_button(hwnd, L"Настройки", IDC_NAV_SETTINGS, 822, 16, 98, 36);
    g_gameStatus = make_label(hwnd, L"●", 938, 25, 26, 18, g_fontCaption);
    make_button(hwnd, L"Сохранить", IDC_GLOBAL_SAVE, 972, 16, 164, 36);
    make_button(hwnd, L"—", IDC_HIDE, 1156, 18, 46, 32);
    make_button(hwnd, L"×", IDC_CLOSE, 1210, 18, 44, 32);
    g_status = make_label(hwnd, g_statusBuffer, CONTENT_X, 758, 1180, 20, g_fontSmall);
    g_buildingPage = -1;
}

static void save_visible_page(void) {
    wchar_t message[512];
    /* Одна кнопка в шапке сохраняет правки всех посещённых разделов.
       Невидимые редакторы тоже хранят последние изменения, поэтому
       переход на другую вкладку больше не сбрасывает их молча. */
    if ((g_currentPage == 1 || g_bindDirty) && g_loadedBind >= 0) {
        if (!save_current_bind()) return;
    }
    if ((g_currentPage == 2 || g_answerDirty) && g_loadedAnswer >= 0) {
        if (!save_current_answer()) return;
    }
    if ((g_currentPage == 3 || g_staticDirty) && g_currentStatic >= 0) {
        if (!save_current_static()) return;
    }
    if ((g_currentPage == 3 || g_scannerDirty) && g_scanHotkey) {
        if (!save_scanner_controls()) return;
    }
    if (g_currentPage == 2 || g_appearanceDirty) {
        save_appearance_controls();
    }
    if (g_currentPage == 4 || g_settingsDirty) {
        if (!save_settings_page()) return;
    }
    if (g_hotkeyConflict) return;
    if (!validation_check(message, 512)) {
        ui_set_status(message);
        return;
    }
    config_save();
    input_register_hotkeys();
    if (g_currentPage == 1 || g_currentPage == 2) ui_refresh_binds();
    ui_set_status(L"Все изменения сохранены.");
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
            int on_top = ctl == g_gameStatus;
            int on_base = ctl == g_status;
            /* NULL_BRUSH + TRANSPARENT оставлял старые символы под новыми:
               получались «двойные» Static ID и наезжающий текст. Стираем
               фон родным цветом карточки/окна перед каждой перерисовкой. */
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, on_top ? COL_SIDEBAR : (on_base ? COL_BG : COL_CARD));
            if (ctl == g_gameStatus) SetTextColor(dc, input_is_game_active() ? COL_OK : COL_MUTED);
            else if (ctl == g_scanValue) SetTextColor(dc, COL_ACCENT_HOT);
            else if (ctl == g_calNormLabel) SetTextColor(dc,
                g_calNormStatus == 2 ? COL_VACATION_TEXT :
                (g_calNormStatus > 0 ? COL_NORM_OK_TEXT :
                (g_calNormStatus < 0 ? COL_NORM_BAD_TEXT : COL_MUTED)));
            else if (font == g_fontSmall || font == g_fontCaption) SetTextColor(dc, COL_MUTED);
            else SetTextColor(dc, COL_TEXT);
            return (LRESULT)(on_top ? g_topBrush : (on_base ? g_bgBrush : g_cardBrush));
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
        case WM_LBUTTONDOWN:
            if (g_currentPage == 6 && calendar_handle_click_point(
                (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam))) return 0;
            break;
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (lParam && !g_refreshing &&
                (code == EN_CHANGE || code == CBN_SELCHANGE || code == BN_CLICKED)) {
                HWND ctl = (HWND)lParam;
                if (ctl == g_name || ctl == g_hotkey || ctl == g_triggers ||
                    ctl == g_value || ctl == g_type || ctl == g_enabled ||
                    ctl == g_sendEnter) g_bindDirty = 1;
                else if (ctl == g_answerName || ctl == g_answerValue || ctl == g_answerTrackStats) g_answerDirty = 1;
                else if (ctl == g_staticName || ctl == g_staticValue || ctl == g_staticVar)
                    g_staticDirty = 1;
                else if (ctl == g_scanHotkey || ctl == g_scanWidth ||
                    ctl == g_scanHeight || ctl == g_scanOffsetX ||
                    ctl == g_scanOffsetY || ctl == g_scanAutoCopy ||
                    ctl == g_scanShape) g_scannerDirty = 1;
                else if (ctl == g_reportOpacity || ctl == g_reportOpacityAnswers ||
                    ctl == g_reportScale || ctl == g_reportScaleAnswers ||
                    ctl == g_reportHints || ctl == g_reportHintsAnswers ||
                    ctl == g_reportAutoSend || ctl == g_reportAutoSendAnswers) {
                    sync_appearance_peer(ctl);
                    g_appearanceDirty = 1;
                    if (ctl == g_reportOpacity || ctl == g_reportScale ||
                        ctl == g_reportHints || ctl == g_reportAutoSend)
                        g_settingsDirty = 1;
                }
                else if (ctl == g_toggleHotkey || ctl == g_restoreClip ||
                    ctl == g_reportModeCombo || ctl == g_uiAnimations ||
                    ctl == g_startMinimized || ctl == g_notifications ||
                    ctl == g_normWeekday || ctl == g_normWeekend ||
                    ctl == g_theme)
                    g_settingsDirty = 1;
            }
            if (id == IDC_THEME && code == CBN_SELCHANGE && !g_refreshing) {
                int theme = SendMessageW(g_theme, CB_GETCURSEL, 0, 0) == 1
                    ? APP_THEME_LIGHT : APP_THEME_DARK;
                if (theme != g_config.theme) {
                    g_config.theme = theme;
                    apply_theme();
                    config_save();
                    ui_set_status(theme == APP_THEME_LIGHT
                        ? L"Включена светлая тема."
                        : L"Включена тёмная тема.");
                }
                return 0;
            }
            if (is_nav_button(id)) {
                switch_page(nav_page_for(id));
                return 0;
            }
            if (g_currentPage == 5 && stats_page_command(id, code)) return 0;
            if (g_currentPage == 6 && calendar_page_command(id)) return 0;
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
                case IDC_GLOBAL_SAVE: save_visible_page(); return 0;
                case IDC_ADD_BIND: add_bind_in_current_category(); return 0;
                case IDC_BIND_DUPLICATE: duplicate_bind_ui(); return 0;
                case IDC_STATIC_ADD: add_static_ui(); return 0;
                case IDC_STATIC_DELETE: delete_static_ui(); return 0;
                case IDC_STATIC_USE_LAST: use_last_static_ui(); return 0;
                case IDC_STATIC_COPY_VAR: copy_static_variable_ui(); return 0;
                case IDC_INSERT_VAR: insert_variable_ui(g_varPicker, g_value); return 0;
                case IDC_ANSWER_INSERT_VAR: insert_variable_ui(g_answerVarPicker, g_answerValue); return 0;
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
                    HWND target = g_currentPage == 2 ? g_answerValue : g_value;
                    if (!target) return 0;
                    SendMessageW(target, EM_REPLACESEL, TRUE, (LPARAM)L"{static}");
                    SetFocus(target);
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
                        set_text_utf8(g_toggleHotkey, normalized);
                        config_save();
                        input_register_hotkeys();
                        ui_set_status(L"Настройки сохранены.");
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    free(hotkey);
                    return 0;
                }
                case IDC_SAVE_APPEARANCE:
                    save_appearance_controls();
                    config_save();
                    ui_refresh_binds();
                    ui_set_status(L"Оформление панели сохранено.");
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
                case IDC_SETTINGS_AUTOSEND:
                    if (code == BN_CLICKED) {
                        g_config.report.auto_send =
                            SendMessageW((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
                        config_save();
                        ui_set_status(g_config.report.auto_send
                            ? L"Автоотправка включена: после вставки будет нажат Enter."
                            : L"Автоотправка выключена: вставка остановится перед Enter.");
                    }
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
            if (id == IDC_BIND_SEARCH && code == EN_CHANGE && !g_refreshing) {
                ui_refresh_binds();
                return 0;
            }
            if (id == IDC_BINDS && code == LBN_SELCHANGE && !g_refreshing) {
                int selected = selected_list_data(g_binds);
                if (selected != g_loadedBind) {
                    if (g_bindDirty && !save_current_bind()) {
                        select_list_data(g_binds, g_loadedBind);
                        return 0;
                    }
                    load_editor(selected);
                }
                return 0;
            }
            if (id == IDC_STATIC_LIST && code == LBN_SELCHANGE && !g_refreshing) {
                int index = selected_list_data(g_staticList);
                if (index != g_currentStatic) {
                    if (g_staticDirty && !save_current_static()) {
                        select_list_data(g_staticList, g_currentStatic);
                        return 0;
                    }
                    select_list_data(g_staticList, index);
                    load_static_editor(index);
                }
                return 0;
            }
            if (id == IDC_STATIC_LIST && code == LBN_DBLCLK) {
                copy_static_variable_ui();
                return 0;
            }
            if (id == IDC_ANSWER_LIST && code == LBN_SELCHANGE && !g_refreshing) {
                int selected = selected_list_data(g_answers);
                if (selected != g_loadedAnswer) {
                    if (g_answerDirty && !save_current_answer()) {
                        select_list_data(g_answers, g_loadedAnswer);
                        return 0;
                    }
                    select_list_data(g_answers, selected);
                    load_answer_editor(selected);
                }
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
                static int lastGameActive = -1;
                int active = input_is_game_active();
                if (active != lastGameActive) {
                    lastGameActive = active;
                    if (g_gameStatus) SetWindowTextW(g_gameStatus, L"●");
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                if (!g_trayAdded) add_tray();
            } else if (wParam == 2) {
                KillTimer(hwnd, 2);
                scanner_hide_overlay();
            } else if (wParam == 3) {
                KillTimer(hwnd, 3);
                input_admin_trigger_timer();
            } else if (wParam == 4) {
                int toggle_down = !g_captureActive && input_hotkey_is_down(g_config.toggle_hotkey);
                if (toggle_down && !g_togglePollDown) {
                    g_togglePollDown = 1;
                    ui_toggle_guarded();
                } else if (!toggle_down) {
                    g_togglePollDown = 0;
                }
                sync_game_presentation();
                if (g_config.report.mode == REPORT_MODE_AUTO) {
                    DWORD now = GetTickCount();
                    int game_active = input_is_game_active();
                    int raw_open = game_active && report_watcher_available()
                        && report_watcher_is_open();
                    if (!game_active) {
                        /* Alt+Tab не считается закрытием обращения. Возвращаемся
                           к прежнему состоянию и не сбрасываем ручное 4 / Esc. */
                        g_autoGameSeen = 0;
                        g_autoRawOpen = 0;
                        g_autoClosedSince = 0;
                        g_reportMode = 0;
                    } else {
                        if (!g_autoGameSeen) {
                            g_autoGameSeen = 1;
                            g_autoRawOpen = raw_open;
                            g_autoClosedSince = raw_open ? 0 : now;
                        } else if (raw_open) {
                            if (!g_autoRawOpen && g_autoClosedSince
                                && now - g_autoClosedSince >= 2500) {
                                /* Окно было устойчиво закрыто — следующее
                                   открытие уже считается новым. */
                                g_reportManualClosed = 0;
                            }
                            g_autoRawOpen = 1;
                            g_autoClosedSince = 0;
                        } else {
                            if (g_autoRawOpen) g_autoClosedSince = now;
                            else if (g_autoClosedSince
                                && now - g_autoClosedSince >= 2500) {
                                g_reportManualClosed = 0;
                            }
                            g_autoRawOpen = 0;
                        }
                        /* В AUTO панель следует за игровым окном, но не
                           открывается повторно после ручного 4 / Esc, пока
                           это же окно остаётся на экране. */
                        g_reportMode = raw_open && !g_reportManualClosed;
                    }
                } else {
                    g_autoGameSeen = 0;
                    g_autoRawOpen = 0;
                    g_autoClosedSince = 0;
                }
                if (report_overlay_is_editing()) {
                    /* Редактор раскладки не должен оставаться поверх окна
                       настроек, но и не выходит из режима редактирования. */
                    report_overlay_sync(!IsWindowVisible(hwnd) && input_is_game_active());
                } else {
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
            } else if (wParam == 8) {
                g_fadeAlpha += 32;
                if (g_fadeAlpha >= g_fadeTarget) {
                    g_fadeAlpha = g_fadeTarget;
                    KillTimer(hwnd, 8);
                }
                SetLayeredWindowAttributes(hwnd, 0, (BYTE)g_fadeAlpha, LWA_ALPHA);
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
            KillTimer(hwnd, 8);
            remove_tray();
            report_overlay_shutdown();
            scanner_shutdown();
            report_watcher_shutdown();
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
    g_topBrush = CreateSolidBrush(COL_SIDEBAR);
    g_font = CreateFontW(-sx(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontSmall = CreateFontW(-sx(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontCaption = CreateFontW(-sx(11), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontBold = CreateFontW(-sx(13), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontTitle = CreateFontW(-sx(22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontLogo = CreateFontW(-sx(22), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontHuge = CreateFontW(-sx(32), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fontMono = CreateFontW(-sx(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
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
    create_stats_page(g_hwnd);
    create_calendar_page(g_hwnd);
    g_buildingPage = -1;
    load_settings_controls();
    refresh_static_controls();
    ui_refresh_categories();
    ui_scan_updated();
    add_tray();
    report_overlay_init();
    switch_page(0);
    SetTimer(g_hwnd, 1, 500, NULL);
    SetTimer(g_hwnd, 4, 50, NULL);
    return 1;
}
