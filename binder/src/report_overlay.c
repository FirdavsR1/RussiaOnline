#include "app.h"
#include "report_overlay.h"

#define REPORT_OVERLAY_CLASS L"RussiaOnlineBinderReportOverlay"
#define REPORT_MAX_BUTTONS 96
#define REPORT_ZONE_CHARACTER 0
#define REPORT_ZONE_TASK 1
#define REPORT_ZONE_REPORT 2
#define REPORT_ZONE_COUNT 3

typedef struct {
    RECT rc;
    int zone;
    int bind_index;
    int visible;
    wchar_t name[160];
    wchar_t trigger[80];
} ReportButton;

static HWND g_panels[REPORT_ZONE_COUNT];
static RECT g_panelRects[REPORT_ZONE_COUNT];
static int g_panelHasButtons[REPORT_ZONE_COUNT];
static ReportButton g_buttons[REPORT_MAX_BUTTONS];
static int g_buttonCount;
static int g_classReady;
static int g_visible;
static int g_hoverZone = -1;
static int g_hoverIndex = -1;
static int g_pressedZone = -1;
static int g_pressedIndex = -1;
static HFONT g_font;
static HFONT g_boldFont;
static HFONT g_titleFont;
static int g_fontPixel;
static RECT g_lastGameRect;

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int wide_contains(const wchar_t *text, const wchar_t *needle) {
    size_t n;
    size_t i;
    if (!text || !needle || !*needle) return 0;
    n = wcslen(needle);
    for (i = 0; text[i]; i++) {
        size_t j;
        for (j = 0; j < n; j++) {
            wchar_t a = text[i + j];
            wchar_t b = needle[j];
            if (a >= L'A' && a <= L'Z') a += 32;
            if (b >= L'A' && b <= L'Z') b += 32;
            if (a >= 0x0410 && a <= 0x042F) a += 32;
            if (b >= 0x0410 && b <= 0x042F) b += 32;
            if (a == 0x0401) a = 0x0451;
            if (b == 0x0401) b = 0x0451;
            if (!a || a != b) break;
        }
        if (j == n) return 1;
    }
    return 0;
}

static int category_zone(const char *category) {
    wchar_t *w = utf8_to_wide(category ? category : "");
    int zone = REPORT_ZONE_REPORT;
    if (wide_contains(w, L"персон") || wide_contains(w, L"player") || wide_contains(w, L"character")) {
        zone = REPORT_ZONE_CHARACTER;
    } else if (wide_contains(w, L"задан") || wide_contains(w, L"квест") || wide_contains(w, L"task") || wide_contains(w, L"quest")) {
        zone = REPORT_ZONE_TASK;
    }
    free(w);
    return zone;
}

static int report_button_wanted(const Bind *b) {
    if (!b->enabled || !b->show_in_reports) return 0;
    if (b->type == ACTION_KEYS) return 0;
    if (b->context == 2 || b->context == 3) return 0;
    if (!b->value || !*b->value) return 0;
    return 1;
}

static void add_button(int zone, int bind_index, const Bind *b) {
    ReportButton *button;
    if (g_buttonCount >= REPORT_MAX_BUTTONS) return;
    button = &g_buttons[g_buttonCount++];
    memset(button, 0, sizeof(*button));
    button->zone = zone;
    button->bind_index = bind_index;
    button->visible = 1;
    {
        wchar_t *name = utf8_to_wide(b->name ? b->name : "Ответ");
        wcsncpy(button->name, name, 159);
        button->name[159] = 0;
        free(name);
    }
    if (b->trigger_count > 0 && b->triggers[0]) {
        wchar_t *trigger = utf8_to_wide(b->triggers[0]);
        wcsncpy(button->trigger, trigger, 79);
        button->trigger[79] = 0;
        free(trigger);
    }
}

static void clear_fonts(void) {
    if (g_font) DeleteObject(g_font);
    if (g_boldFont) DeleteObject(g_boldFont);
    if (g_titleFont) DeleteObject(g_titleFont);
    g_font = NULL;
    g_boldFont = NULL;
    g_titleFont = NULL;
}

static void ensure_fonts(int pixel) {
    if (pixel < 13) pixel = 13;
    if (pixel > 26) pixel = 26;
    if (g_font && g_fontPixel == pixel) return;
    clear_fonts();
    g_fontPixel = pixel;
    g_font = CreateFontW(-pixel, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_boldFont = CreateFontW(-pixel, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_titleFont = CreateFontW(-(pixel - 2), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static int zone_button_count(int zone) {
    int i, count = 0;
    for (i = 0; i < g_buttonCount; i++) if (g_buttons[i].zone == zone) count++;
    return count;
}

static void set_panel_rect(int zone, int x, int y, int w, int h) {
    g_panelRects[zone].left = x;
    g_panelRects[zone].top = y;
    g_panelRects[zone].right = x + w;
    g_panelRects[zone].bottom = y + h;
}

static void layout_zone(int zone, int start_x, int start_y, int button_w, int button_h, int gap,
    int header_h, int columns, int max_bottom) {
    int i, row = 0, col = 0;
    int rows, width, height, shown = 0;
    int count = zone_button_count(zone);
    if (count <= 0) {
        g_panelHasButtons[zone] = 0;
        return;
    }
    if (columns < 1) columns = 1;
    rows = (count + columns - 1) / columns;
    if (max_bottom > start_y + header_h + button_h) {
        int fit_rows = (max_bottom - start_y - header_h - 14 + gap) / (button_h + gap);
        if (fit_rows < 1) fit_rows = 1;
        if (rows > fit_rows) rows = fit_rows;
    }
    width = columns * button_w + (columns - 1) * gap + 16;
    height = header_h + rows * button_h + (rows - 1) * gap + 14;
    set_panel_rect(zone, start_x, start_y, width, height);
    g_panelHasButtons[zone] = 1;
    for (i = 0; i < g_buttonCount; i++) {
        ReportButton *b = &g_buttons[i];
        if (b->zone != zone) continue;
        b->visible = 0;
        if (shown >= columns * rows) continue;
        b->rc.left = start_x + 8 + col * (button_w + gap);
        b->rc.top = start_y + header_h + row * (button_h + gap);
        b->rc.right = b->rc.left + button_w;
        b->rc.bottom = b->rc.top + button_h;
        b->visible = 1;
        shown++;
        col++;
        if (col >= columns) {
            col = 0;
            row++;
        }
    }
}

static void build_layout(void) {
    HWND game = input_game_window();
    RECT client;
    POINT origin = {0, 0};
    int cw, ch, scale_y, font_pixel;
    int i;
    int char_bottom;
    if (!game || !IsWindow(game) || !GetClientRect(game, &client)) return;
    ClientToScreen(game, &origin);
    cw = client.right - client.left;
    ch = client.bottom - client.top;
    if (cw < 320 || ch < 240) return;
    g_buttonCount = 0;
    g_panelHasButtons[0] = g_panelHasButtons[1] = g_panelHasButtons[2] = 0;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!report_button_wanted(b)) continue;
        add_button(category_zone(b->category), i, b);
    }
    /* Меню «4» на скриншотах 1920x1080: «Персонаж» y≈94,
       «Задания» y≈197, «Обращение» y≈296; правый край меню x≈190.
       Масштабируем по высоте, как игровой HUD, поэтому на широких
       мониторах панели не уезжают к центру экрана. */
    scale_y = ch * g_config.report.scale / 100;
    font_pixel = clamp_int((17 * scale_y) / 1080, 13, 28);
    ensure_fonts(font_pixel);
    {
        int button_h = clamp_int((42 * scale_y) / 1080, 34, 60);
        int gap = clamp_int((6 * scale_y) / 1080, 4, 12);
        int header = clamp_int((30 * scale_y) / 1080, 26, 42);
        int button_w = clamp_int((204 * scale_y) / 1080, 168, 286);
        int menu_x = origin.x + (202 * scale_y) / 1080;
        int char_y = origin.y + (66 * scale_y) / 1080;
        int task_y = origin.y + (168 * scale_y) / 1080;
        int report_y = origin.y + (268 * scale_y) / 1080;
        int bottom = origin.y + ch - 8;
        int char_count = zone_button_count(REPORT_ZONE_CHARACTER);
        int task_count = zone_button_count(REPORT_ZONE_TASK);
        int report_count = zone_button_count(REPORT_ZONE_REPORT);
        int char_columns = char_count > 1 ? 2 : 1;
        int task_columns = task_count > 1 ? 2 : 1;
        int report_columns = report_count > 12 ? 3 : (report_count > 4 ? 2 : 1);
        if (menu_x + button_w + 16 > origin.x + cw - 8) {
            button_w = (origin.x + cw - 8 - menu_x) - 16;
            if (button_w < 120) button_w = 120;
        }
        layout_zone(REPORT_ZONE_CHARACTER, menu_x, char_y, button_w, button_h, gap, header,
            char_columns, bottom);
        char_bottom = g_panelHasButtons[REPORT_ZONE_CHARACTER]
            ? g_panelRects[REPORT_ZONE_CHARACTER].bottom : char_y;
        if (task_y < char_bottom + 8) task_y = char_bottom + 8;
        layout_zone(REPORT_ZONE_TASK, menu_x, task_y, button_w, button_h, gap, header,
            task_columns, bottom);
        if (g_panelHasButtons[REPORT_ZONE_TASK] && report_y < g_panelRects[REPORT_ZONE_TASK].bottom + 8) {
            report_y = g_panelRects[REPORT_ZONE_TASK].bottom + 8;
        }
        layout_zone(REPORT_ZONE_REPORT, menu_x, report_y, button_w, button_h, gap,
            header + 18, report_columns, bottom);
        for (i = 0; i < REPORT_ZONE_COUNT; i++) {
            if (!g_panels[i] || !IsWindow(g_panels[i])) continue;
            if (g_panelHasButtons[i]) {
                SetWindowPos(g_panels[i], HWND_TOPMOST,
                    g_panelRects[i].left, g_panelRects[i].top,
                    g_panelRects[i].right - g_panelRects[i].left,
                    g_panelRects[i].bottom - g_panelRects[i].top,
                    SWP_NOACTIVATE | SWP_SHOWWINDOW);
            } else {
                ShowWindow(g_panels[i], SW_HIDE);
            }
        }
    }
}

static ReportButton *button_at(int zone, POINT screen_pt) {
    int i;
    for (i = 0; i < g_buttonCount; i++) {
        if (g_buttons[i].zone != zone || !g_buttons[i].visible) continue;
        if (PtInRect(&g_buttons[i].rc, screen_pt)) return &g_buttons[i];
    }
    return NULL;
}

static int button_index(ReportButton *button) {
    if (!button) return -1;
    return (int)(button - g_buttons);
}

static void draw_round(HDC dc, const RECT *rc, COLORREF fill, COLORREF border, int radius) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rc->left, rc->top, rc->right, rc->bottom, radius, radius);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void paint_panel(HWND hwnd, int zone) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client;
    HBRUSH transparent;
    RECT panel;
    int i;
    const wchar_t *title = zone == REPORT_ZONE_CHARACTER ? L"ПЕРСОНАЖ"
        : (zone == REPORT_ZONE_TASK ? L"ЗАДАНИЯ" : L"ОБРАЩЕНИЕ · ОТВЕТЫ");
    GetClientRect(hwnd, &client);
    transparent = CreateSolidBrush(RGB(255, 0, 255));
    FillRect(dc, &client, transparent);
    DeleteObject(transparent);
    panel = client;
    draw_round(dc, &panel, RGB(15, 15, 20), RGB(66, 30, 39), 12);
    {
        RECT top = {panel.left + 1, panel.top + 1, panel.right - 1, panel.top + 5};
        HBRUSH accent = CreateSolidBrush(RGB(227, 38, 61));
        FillRect(dc, &top, accent);
        DeleteObject(accent);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 104, 122));
    SelectObject(dc, g_titleFont);
    {
        RECT title_rc = {12, 7, client.right - 12, 27};
        DrawTextW(dc, title, -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    if (zone == REPORT_ZONE_REPORT && g_config.report.show_hints) {
        RECT hint_rc = {12, 25, client.right - 12, 40};
        SetTextColor(dc, RGB(160, 145, 152));
        SelectObject(dc, g_font);
        DrawTextW(dc, L"Нажатие вставит ответ в выбранное поле игры", -1, &hint_rc,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    for (i = 0; i < g_buttonCount; i++) {
        ReportButton *b = &g_buttons[i];
        RECT rc;
        int hover, pressed;
        if (b->zone != zone || !b->visible) continue;
        rc = b->rc;
        rc.left -= g_panelRects[zone].left;
        rc.right -= g_panelRects[zone].left;
        rc.top -= g_panelRects[zone].top;
        rc.bottom -= g_panelRects[zone].top;
        hover = g_hoverZone == zone && g_hoverIndex == i;
        pressed = g_pressedZone == zone && g_pressedIndex == i;
        draw_round(dc, &rc, pressed ? RGB(105, 21, 34) : (hover ? RGB(62, 24, 33) : RGB(28, 28, 35)),
            hover ? RGB(255, 61, 85) : RGB(55, 44, 52), 8);
        {
            RECT bar = {rc.left + 4, rc.top + 8, rc.left + 7, rc.bottom - 8};
            HBRUSH accent = CreateSolidBrush(hover ? RGB(255, 61, 85) : RGB(227, 38, 61));
            FillRect(dc, &bar, accent);
            DeleteObject(accent);
        }
        {
            RECT name_rc = {rc.left + 13, rc.top + 3, rc.right - 7, b->trigger[0] ? rc.top + 23 : rc.bottom - 3};
            SetTextColor(dc, RGB(244, 240, 242));
            SelectObject(dc, g_boldFont);
            DrawTextW(dc, b->name, -1, &name_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        if (b->trigger[0]) {
            RECT trigger_rc = {rc.left + 13, rc.top + 22, rc.right - 7, rc.bottom - 2};
            SetTextColor(dc, RGB(190, 150, 161));
            SelectObject(dc, g_font);
            DrawTextW(dc, b->trigger, -1, &trigger_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK report_overlay_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    int zone = (int)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    (void)lparam;
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_NCHITTEST: {
            POINT pt;
            GetCursorPos(&pt);
            return button_at(zone, pt) ? HTCLIENT : HTTRANSPARENT;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint_panel(hwnd, zone);
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt;
            ReportButton *button;
            int index;
            GetCursorPos(&pt);
            button = button_at(zone, pt);
            index = button_index(button);
            if (g_hoverZone != zone || g_hoverIndex != index) {
                g_hoverZone = zone;
                g_hoverIndex = index;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            POINT pt;
            ReportButton *button;
            GetCursorPos(&pt);
            button = button_at(zone, pt);
            if (button) {
                g_pressedZone = zone;
                g_pressedIndex = button_index(button);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt;
            ReportButton *button;
            int should_execute = 0;
            int bind_index = -1;
            GetCursorPos(&pt);
            button = button_at(zone, pt);
            if (button && g_pressedZone == zone && g_pressedIndex == button_index(button)) {
                should_execute = 1;
                bind_index = button->bind_index;
            }
            g_pressedZone = -1;
            g_pressedIndex = -1;
            InvalidateRect(hwnd, NULL, FALSE);
            if (should_execute && bind_index >= 0) input_execute_report_bind(bind_index);
            return 0;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static void ensure_window(int zone) {
    if (!g_classReady) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = report_overlay_proc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = REPORT_OVERLAY_CLASS;
        wc.hCursor = LoadCursor(NULL, IDC_HAND);
        RegisterClassW(&wc);
        g_classReady = 1;
    }
    if (g_panels[zone] && IsWindow(g_panels[zone])) return;
    g_panels[zone] = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        REPORT_OVERLAY_CLASS, L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hInst, NULL);
    if (g_panels[zone]) {
        SetWindowLongPtrW(g_panels[zone], GWLP_USERDATA, (LONG_PTR)zone);
        SetLayeredWindowAttributes(g_panels[zone], RGB(255, 0, 255),
            (BYTE)g_config.report.opacity, LWA_COLORKEY | LWA_ALPHA);
    }
}

void report_overlay_init(void) {
    g_buttonCount = 0;
    g_visible = 0;
}

void report_overlay_hide(void) {
    int i;
    g_visible = 0;
    g_hoverZone = -1;
    g_hoverIndex = -1;
    g_pressedZone = -1;
    g_pressedIndex = -1;
    for (i = 0; i < REPORT_ZONE_COUNT; i++) {
        if (g_panels[i] && IsWindow(g_panels[i])) ShowWindow(g_panels[i], SW_HIDE);
    }
}

void report_overlay_sync(int enabled) {
    HWND game;
    RECT client;
    POINT origin = {0, 0};
    int changed = 0;
    int i;
    if (!enabled) {
        if (g_visible) report_overlay_hide();
        return;
    }
    game = input_game_window();
    if (!game || !IsWindow(game) || !GetClientRect(game, &client)) {
        if (g_visible) report_overlay_hide();
        return;
    }
    ClientToScreen(game, &origin);
    client.left += origin.x;
    client.right += origin.x;
    client.top += origin.y;
    client.bottom += origin.y;
    if (!g_visible) {
        g_visible = 1;
        for (i = 0; i < REPORT_ZONE_COUNT; i++) ensure_window(i);
        build_layout();
        g_lastGameRect = client;
    } else if (memcmp(&client, &g_lastGameRect, sizeof(RECT)) != 0) {
        g_lastGameRect = client;
        changed = 1;
    }
    if (changed) build_layout();
    for (i = 0; i < REPORT_ZONE_COUNT; i++) {
        if (g_panels[i] && IsWindow(g_panels[i]) && g_panelHasButtons[i]) {
            SetLayeredWindowAttributes(g_panels[i], RGB(255, 0, 255),
                (BYTE)g_config.report.opacity, LWA_COLORKEY | LWA_ALPHA);
            SetWindowPos(g_panels[i], HWND_TOPMOST,
                g_panelRects[i].left, g_panelRects[i].top,
                g_panelRects[i].right - g_panelRects[i].left,
                g_panelRects[i].bottom - g_panelRects[i].top,
                SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }
}

void report_overlay_shutdown(void) {
    int i;
    report_overlay_hide();
    for (i = 0; i < REPORT_ZONE_COUNT; i++) {
        if (g_panels[i] && IsWindow(g_panels[i])) DestroyWindow(g_panels[i]);
        g_panels[i] = NULL;
    }
    clear_fonts();
}

void report_overlay_show_preview(void) {
    if (!input_game_window()) return;
    /* sync создаст окна при первом показе. Если заранее выставить
       g_visible, создание окон пропускается и превью остаётся пустым. */
    report_overlay_sync(1);
}
