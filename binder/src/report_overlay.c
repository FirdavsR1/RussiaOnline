#include "app.h"
#include "report_overlay.h"

#define REPORT_OVERLAY_CLASS L"RussiaOnlineBinderReportOverlay"
#define REPORT_MAX_BUTTONS 96
#define REPORT_ZONE_CHARACTER 0
#define REPORT_ZONE_TASK 1
#define REPORT_ZONE_REPORT 2
#define REPORT_ZONE_COUNT 3

#define DRAG_NONE 0
#define DRAG_MOVE 1
#define DRAG_LEFT 2
#define DRAG_RIGHT 3
#define DRAG_TOP 4
#define DRAG_BOTTOM 5
#define DRAG_TOPLEFT 6
#define DRAG_TOPRIGHT 7
#define DRAG_BOTTOMLEFT 8
#define DRAG_BOTTOMRIGHT 9

typedef struct {
    RECT rc;
    int zone;
    int bind_index;
    int visible;
    int custom;
    int custom_x;
    int custom_y;
    int custom_w;
    int custom_h;
    wchar_t name[160];
} ReportButton;

static HWND g_overlay;
static int g_classReady;
static int g_visible;
static int g_editMode;
static int g_hoverIndex = -1;
static int g_pressedIndex = -1;
static int g_selectedIndex = -1;
static int g_dragMode = DRAG_NONE;
static POINT g_dragStart;
static RECT g_dragStartRect;
static ReportButton g_buttons[REPORT_MAX_BUTTONS];
static int g_buttonCount;
static RECT g_gameRect;
static HFONT g_font;
static HFONT g_boldFont;
static HFONT g_hintFont;
static int g_fontPixel;
static int g_trackingMouse;
static int g_appliedOpacity = -1;
static HDC g_backDC;
static HBITMAP g_backBitmap;
static int g_backW;
static int g_backH;
static RECT g_autoPanel;
static int g_autoPanelVisible;
static int g_autoPanelCount;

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
    /* Кнопки обращений — отдельный набор, а не отображение обычных
       чат-биндов. Поэтому случайная клавиша бинда не создаёт кнопку. */
    if (!b->is_answer || !b->enabled || !b->show_in_reports) return 0;
    if (b->type != ACTION_TEXT && b->type != ACTION_COMMAND) return 0;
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
    button->custom = b->report_custom && b->report_w >= 40 && b->report_h >= 20;
    button->custom_x = b->report_x;
    button->custom_y = b->report_y;
    button->custom_w = b->report_w;
    button->custom_h = b->report_h;
    config_bind_short_title(b, button->name, 160);
}

static void clear_fonts(void) {
    if (g_font) DeleteObject(g_font);
    if (g_boldFont) DeleteObject(g_boldFont);
    if (g_hintFont) DeleteObject(g_hintFont);
    g_font = NULL;
    g_boldFont = NULL;
    g_hintFont = NULL;
}

static void ensure_fonts(int pixel) {
    if (pixel < 13) pixel = 13;
    if (pixel > 30) pixel = 30;
    if (g_font && g_fontPixel == pixel) return;
    clear_fonts();
    g_fontPixel = pixel;
    g_font = CreateFontW(-pixel, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_boldFont = CreateFontW(-pixel, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_hintFont = CreateFontW(-(pixel > 14 ? pixel - 4 : pixel), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static int scale_y(void) {
    int ch = g_gameRect.bottom - g_gameRect.top;
    int sy = ch * g_config.report.scale / 100;
    if (sy < 320) sy = 320;
    return sy;
}

static RECT custom_to_screen(const ReportButton *button) {
    RECT rc;
    int sy = scale_y();
    rc.left = g_gameRect.left + button->custom_x * sy / 1080;
    rc.top = g_gameRect.top + button->custom_y * sy / 1080;
    rc.right = rc.left + button->custom_w * sy / 1080;
    rc.bottom = rc.top + button->custom_h * sy / 1080;
    if (rc.right - rc.left < 70) rc.right = rc.left + 70;
    if (rc.bottom - rc.top < 26) rc.bottom = rc.top + 26;
    return rc;
}

static void screen_to_custom(const RECT *screen, int *x, int *y, int *w, int *h) {
    int sy = scale_y();
    if (sy < 1) sy = 1;
    *x = (screen->left - g_gameRect.left) * 1080 / sy;
    *y = (screen->top - g_gameRect.top) * 1080 / sy;
    *w = (screen->right - screen->left) * 1080 / sy;
    *h = (screen->bottom - screen->top) * 1080 / sy;
    if (*w < 80) *w = 80;
    if (*h < 30) *h = 30;
    if (*w > 1600) *w = 1600;
    if (*h > 400) *h = 400;
}

static int zone_auto_count(int zone) {
    int i;
    int count = 0;
    for (i = 0; i < g_buttonCount; i++) {
        if (g_buttons[i].zone == zone && !g_buttons[i].custom) count++;
    }
    return count;
}

static int zone_bottom(int zone, int fallback) {
    int i;
    int bottom = fallback;
    for (i = 0; i < g_buttonCount; i++) {
        if (g_buttons[i].zone == zone && g_buttons[i].visible && g_buttons[i].rc.bottom > bottom) {
            bottom = g_buttons[i].rc.bottom;
        }
    }
    return bottom;
}

static void layout_auto_zone(int zone, int start_x, int start_y, int button_w,
    int button_h, int gap, int columns, int max_bottom) {
    int i;
    int row = 0;
    int col = 0;
    int rows;
    int shown = 0;
    int count = zone_auto_count(zone);
    if (count <= 0) return;
    if (columns < 1) columns = 1;
    if (max_bottom > start_y + button_h) {
        int fit_rows = (max_bottom - start_y - 8 + gap) / (button_h + gap);
        int max_cols = (g_gameRect.right - start_x - 16 + gap) / (button_w + gap);
        if (fit_rows < 1) fit_rows = 1;
        if (max_cols < 1) max_cols = 1;
        if (g_editMode) {
            /* В режиме редактирования нельзя оставлять скрытые кнопки:
               иначе они внезапно появляются стопкой при переносе в custom. */
            int needed = (count + fit_rows - 1) / fit_rows;
            if (needed > columns) columns = needed < max_cols ? needed : max_cols;
        }
        rows = (count + columns - 1) / columns;
        if (!g_editMode && rows > fit_rows) rows = fit_rows;
    } else {
        rows = (count + columns - 1) / columns;
    }
    for (i = 0; i < g_buttonCount; i++) {
        ReportButton *b = &g_buttons[i];
        if (b->zone != zone || b->custom) continue;
        b->visible = 0;
        if (shown >= columns * rows) continue;
        b->rc.left = start_x + col * (button_w + gap);
        b->rc.top = start_y + row * (button_h + gap);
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
    int i;
    int sy = scale_y();
    int button_h = clamp_int(46 * sy / 1080, 34, 64);
    int gap = clamp_int(8 * sy / 1080, 4, 16);
    int button_w = clamp_int(260 * sy / 1080, 190, 340);
    int menu_x = g_gameRect.left + 202 * sy / 1080;
    int list_y = g_gameRect.top + 100 * sy / 1080;
    int bottom = g_gameRect.bottom - 8;
    int report_count;
    int fit_rows;
    int target_rows;
    int columns;
    int max_w;

    if (menu_x > g_gameRect.right - 156) menu_x = g_gameRect.right - 156;
    if (menu_x < g_gameRect.left + 8) menu_x = g_gameRect.left + 8;
    /* Верхняя панель редактора не должна наезжать на заголовок ответов. */
    if (g_editMode && list_y < 112) list_y = 112;
    ensure_fonts(clamp_int(17 * sy / 1080, 13, 30));
    g_buttonCount = 0;
    g_autoPanelVisible = 0;
    g_autoPanelCount = 0;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        if (!report_button_wanted(b)) continue;
        /* С версии 4.3.0 кнопки обращений — единый список без зон
           «Персонаж / Задания / Обращение». Пользовательские координаты
           сохраняются, автоматическая раскладка строится одним блоком. */
        add_button(REPORT_ZONE_REPORT, i, b);
    }
    for (i = 0; i < g_buttonCount; i++) {
        if (!g_buttons[i].custom) continue;
        g_buttons[i].rc = custom_to_screen(&g_buttons[i]);
        g_buttons[i].visible = 1;
    }

    report_count = zone_auto_count(REPORT_ZONE_REPORT);
    if (report_count > 0) {
        /* Сначала ограничиваем ширину по игровому окну и только потом
           строим сетку. Раньше кнопка могла уйти за правый край. */
        max_w = g_gameRect.right - menu_x - 16;
        if (max_w < 140) max_w = 140;
        if (button_w > max_w) button_w = max_w;
        fit_rows = (bottom - list_y - 8 + gap) / (button_h + gap);
        if (fit_rows < 1) fit_rows = 1;
        target_rows = fit_rows < 10 ? fit_rows : 10;
        columns = (report_count + target_rows - 1) / target_rows;
        if (columns < 1) columns = 1;
        layout_auto_zone(REPORT_ZONE_REPORT, menu_x, list_y, button_w, button_h,
            gap, columns, bottom);
    }

    /* Единая панель получает спокойную подложку и заголовок. Это только
       автоматически расставленные кнопки; ручную раскладку не двигаем. */
    for (i = 0; i < g_buttonCount; i++) {
        RECT rc;
        if (g_buttons[i].custom || !g_buttons[i].visible) continue;
        rc = g_buttons[i].rc;
        if (g_autoPanelCount == 0) {
            g_autoPanel = rc;
        } else {
            if (rc.left < g_autoPanel.left) g_autoPanel.left = rc.left;
            if (rc.top < g_autoPanel.top) g_autoPanel.top = rc.top;
            if (rc.right > g_autoPanel.right) g_autoPanel.right = rc.right;
            if (rc.bottom > g_autoPanel.bottom) g_autoPanel.bottom = rc.bottom;
        }
        g_autoPanelCount++;
    }
    if (g_autoPanelCount > 0) {
        int header_h = clamp_int(34 * sy / 1080, 28, 48);
        g_autoPanel.left -= 8;
        g_autoPanel.right += 8;
        g_autoPanel.top -= header_h;
        g_autoPanel.bottom += 8;
        g_autoPanelVisible = 1;
    }
}

static ReportButton *button_at(POINT screen_pt) {
    int i;
    for (i = g_buttonCount - 1; i >= 0; i--) {
        if (!g_buttons[i].visible) continue;
        if (PtInRect(&g_buttons[i].rc, screen_pt)) return &g_buttons[i];
    }
    return NULL;
}

int report_overlay_is_button_point(int x, int y) {
    POINT pt;
    if (!g_visible) return 0;
    pt.x = x;
    pt.y = y;
    return button_at(pt) != NULL;
}

static int button_index(ReportButton *button) {
    if (!button) return -1;
    return (int)(button - g_buttons);
}

static RECT button_local_rect(int index) {
    RECT rc = g_buttons[index].rc;
    rc.left -= g_gameRect.left;
    rc.right -= g_gameRect.left;
    rc.top -= g_gameRect.top;
    rc.bottom -= g_gameRect.top;
    return rc;
}

static RECT toolbar_rect(void) {
    RECT rc;
    int width = 760;
    int height = 54;
    int cx = (g_gameRect.left + g_gameRect.right) / 2;
    rc.left = cx - width / 2;
    rc.right = cx + width / 2;
    rc.top = g_gameRect.top + 14;
    rc.bottom = rc.top + height;
    return rc;
}

static RECT toolbar_button_rect(int id) {
    RECT bar = toolbar_rect();
    RECT rc;
    int top = bar.top + 9;
    int bottom = bar.bottom - 9;
    if (id == 1) {
        rc.left = bar.right - 132;
        rc.right = bar.right - 10;
    } else if (id == 2) {
        rc.left = bar.left + 10;
        rc.right = bar.left + 140;
    } else {
        rc.left = bar.left + 150;
        rc.right = bar.left + 280;
    }
    rc.top = top;
    rc.bottom = bottom;
    return rc;
}

static int toolbar_hit(POINT pt) {
    int i;
    if (!g_editMode) return 0;
    for (i = 1; i <= 3; i++) {
        RECT rc = toolbar_button_rect(i);
        if (PtInRect(&rc, pt)) return i;
    }
    return 0;
}

static int drag_mode_at(const ReportButton *button, POINT pt) {
    RECT rc;
    int edge = 8;
    int left, right, top, bottom;
    if (!button) return DRAG_NONE;
    rc = button->rc;
    if (!PtInRect(&rc, pt)) return DRAG_NONE;
    left = pt.x - rc.left <= edge;
    right = rc.right - pt.x <= edge;
    top = pt.y - rc.top <= edge;
    bottom = rc.bottom - pt.y <= edge;
    if (left && top) return DRAG_TOPLEFT;
    if (right && top) return DRAG_TOPRIGHT;
    if (left && bottom) return DRAG_BOTTOMLEFT;
    if (right && bottom) return DRAG_BOTTOMRIGHT;
    if (left) return DRAG_LEFT;
    if (right) return DRAG_RIGHT;
    if (top) return DRAG_TOP;
    if (bottom) return DRAG_BOTTOM;
    return DRAG_MOVE;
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

static void draw_handle(HDC dc, int x, int y) {
    RECT rc = {x - 3, y - 3, x + 4, y + 4};
    HBRUSH brush = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(dc, &rc, brush);
    DeleteObject(brush);
}

static void draw_button(HDC dc, int index) {
    ReportButton *b = &g_buttons[index];
    RECT rc = button_local_rect(index);
    int hover = index == g_hoverIndex;
    int selected = index == g_selectedIndex;
    int pressed = index == g_pressedIndex;
    COLORREF fill = pressed ? RGB(112, 24, 38) : (hover ? RGB(62, 24, 33) : RGB(23, 23, 29));
    COLORREF border = selected ? RGB(255, 255, 255) : (hover ? RGB(255, 61, 85) : RGB(80, 40, 50));
    if (g_editMode) fill = selected ? RGB(73, 28, 38) : RGB(27, 27, 34);
    draw_round(dc, &rc, fill, border, 9);
    {
        RECT bar = {rc.left + 5, rc.top + 8, rc.left + 8, rc.bottom - 8};
        HBRUSH accent = CreateSolidBrush(hover || selected ? RGB(255, 61, 85) : RGB(227, 38, 61));
        FillRect(dc, &bar, accent);
        DeleteObject(accent);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(246, 241, 243));
    SelectObject(dc, g_boldFont);
    {
        int show_hint = g_config.report.show_hints && hover && !g_editMode;
        RECT name_rc = {rc.left + 15, rc.top + 2, rc.right - 8,
            g_editMode ? rc.top + 25 : (show_hint ? rc.bottom - 18 : rc.bottom - 2)};
        DrawTextW(dc, b->name, -1, &name_rc,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (show_hint) {
            RECT hint_rc = {rc.left + 15, rc.bottom - 18, rc.right - 8, rc.bottom - 3};
            const wchar_t *hint = g_config.report.auto_send
                ? L"клик · вставить и отправить" : L"клик · вставить в ответ";
            SetTextColor(dc, RGB(226, 160, 172));
            SelectObject(dc, g_hintFont);
            DrawTextW(dc, hint, -1, &hint_rc,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
    }
    if (g_editMode) {
        wchar_t size[64];
        RECT size_rc = {rc.left + 15, rc.top + 24, rc.right - 8, rc.bottom - 2};
        _snwprintf(size, 64, L"%d × %d", rc.right - rc.left, rc.bottom - rc.top);
        SetTextColor(dc, RGB(193, 156, 166));
        SelectObject(dc, g_font);
        DrawTextW(dc, size, -1, &size_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        draw_handle(dc, rc.left, rc.top);
        draw_handle(dc, rc.right - 1, rc.top);
        draw_handle(dc, rc.left, rc.bottom - 1);
        draw_handle(dc, rc.right - 1, rc.bottom - 1);
    }
}

static void paint_toolbar(HDC dc) {
    RECT bar = toolbar_rect();
    RECT local = bar;
    int i;
    local.left -= g_gameRect.left;
    local.right -= g_gameRect.left;
    local.top -= g_gameRect.top;
    local.bottom -= g_gameRect.top;
    draw_round(dc, &local, RGB(16, 16, 21), RGB(116, 39, 52), 12);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g_boldFont);
    SetTextColor(dc, RGB(246, 236, 239));
    for (i = 1; i <= 3; i++) {
        RECT rc = toolbar_button_rect(i);
        const wchar_t *text = i == 1 ? L"Готово" : (i == 2 ? L"Сбросить" : L"Текст");
        rc.left -= g_gameRect.left;
        rc.right -= g_gameRect.left;
        rc.top -= g_gameRect.top;
        rc.bottom -= g_gameRect.top;
        draw_round(dc, &rc, i == 1 ? RGB(227, 38, 61) : RGB(40, 35, 43),
            i == 1 ? RGB(255, 61, 85) : RGB(83, 53, 64), 7);
        SetTextColor(dc, RGB(255, 255, 255));
        SelectObject(dc, g_font);
        DrawTextW(dc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    {
        RECT hint = {local.left + 296, local.top + 4, local.right - 142, local.bottom - 4};
        SetTextColor(dc, RGB(182, 156, 166));
        SelectObject(dc, g_font);
        DrawTextW(dc, L"Тяните · край — размер · 2×клик — текст",
            -1, &hint, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}

static void paint_auto_panel(HDC dc) {
    RECT rc = g_autoPanel;
    wchar_t count[32];
    if (!g_autoPanelVisible) return;
    rc.left -= g_gameRect.left;
    rc.right -= g_gameRect.left;
    rc.top -= g_gameRect.top;
    rc.bottom -= g_gameRect.top;
    draw_round(dc, &rc, RGB(18, 18, 22), RGB(72, 34, 42), 12);
    {
        RECT title = {rc.left + 13, rc.top + 3, rc.right - 56, rc.top + 30};
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(246, 236, 239));
        SelectObject(dc, g_boldFont);
        DrawTextW(dc, g_editMode ? L"РАСКЛАДКА ОТВЕТОВ" : L"БЫСТРЫЕ ОТВЕТЫ", -1, &title,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    {
        RECT badge = {rc.right - 45, rc.top + 6, rc.right - 10, rc.top + 27};
        _snwprintf(count, 32, L"%d", g_autoPanelCount);
        draw_round(dc, &badge, RGB(62, 28, 35), RGB(93, 43, 53), 7);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 174, 184));
        SelectObject(dc, g_font);
        DrawTextW(dc, count, -1, &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
}

static void paint_overlay_content(HDC dc, const RECT *client) {
    HBRUSH transparent = CreateSolidBrush(RGB(255, 0, 255));
    int i;
    FillRect(dc, client, transparent);
    DeleteObject(transparent);
    paint_auto_panel(dc);
    for (i = 0; i < g_buttonCount; i++) {
        if (g_buttons[i].visible) draw_button(dc, i);
    }
    if (g_editMode) paint_toolbar(dc);
}

static void clear_back_buffer(void) {
    if (g_backDC) {
        if (g_backBitmap) SelectObject(g_backDC, (HBITMAP)NULL);
        DeleteDC(g_backDC);
    }
    if (g_backBitmap) DeleteObject(g_backBitmap);
    g_backDC = NULL;
    g_backBitmap = NULL;
    g_backW = 0;
    g_backH = 0;
}

static void paint_overlay(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC paint_dc = BeginPaint(hwnd, &ps);
    RECT client;
    int w, h;
    GetClientRect(hwnd, &client);
    w = client.right - client.left;
    h = client.bottom - client.top;
    if (w <= 0 || h <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }
    if (g_backDC && (g_backW != w || g_backH != h)) clear_back_buffer();
    if (!g_backDC) {
        g_backDC = CreateCompatibleDC(paint_dc);
        if (g_backDC) {
            g_backBitmap = CreateCompatibleBitmap(paint_dc, w, h);
            if (!g_backBitmap) {
                clear_back_buffer();
            } else {
                SelectObject(g_backDC, g_backBitmap);
                g_backW = w;
                g_backH = h;
            }
        }
    }
    if (!g_backDC || !g_backBitmap) {
        paint_overlay_content(paint_dc, &client);
        EndPaint(hwnd, &ps);
        return;
    }
    paint_overlay_content(g_backDC, &client);
    BitBlt(paint_dc, 0, 0, w, h, g_backDC, 0, 0, SRCCOPY);
    EndPaint(hwnd, &ps);
}

static void commit_button_layout(int index) {
    Bind *b;
    if (index < 0 || index >= g_buttonCount) return;
    b = config_bind_at(g_buttons[index].bind_index);
    if (!b) return;
    screen_to_custom(&g_buttons[index].rc, &b->report_x, &b->report_y, &b->report_w, &b->report_h);
    b->report_custom = 1;
    g_buttons[index].custom = 1;
    g_buttons[index].custom_x = b->report_x;
    g_buttons[index].custom_y = b->report_y;
    g_buttons[index].custom_w = b->report_w;
    g_buttons[index].custom_h = b->report_h;
    config_save();
}

static void open_bind_from_overlay(int index) {
    if (index < 0 || index >= g_buttonCount) return;
    index = g_buttons[index].bind_index;
    report_overlay_edit_mode(0);
    ui_edit_bind(index);
}

static LRESULT CALLBACK report_overlay_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    (void)lparam;
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_NCHITTEST: {
            POINT pt;
            if (g_editMode) return HTCLIENT;
            GetCursorPos(&pt);
            return button_at(pt) ? HTCLIENT : HTTRANSPARENT;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint_overlay(hwnd);
            return 0;
        case WM_MOUSELEAVE:
            g_trackingMouse = 0;
            g_hoverIndex = -1;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt;
            GetCursorPos(&pt);
            if (g_editMode && g_dragMode != DRAG_NONE && g_selectedIndex >= 0) {
                ReportButton *button = &g_buttons[g_selectedIndex];
                RECT rc = g_dragStartRect;
                int dx = pt.x - g_dragStart.x;
                int dy = pt.y - g_dragStart.y;
                int min_w = 80;
                int min_h = 30;
                if (g_dragMode == DRAG_MOVE) {
                    OffsetRect(&rc, dx, dy);
                    if (rc.left < g_gameRect.left) OffsetRect(&rc, g_gameRect.left - rc.left, 0);
                    if (rc.top < g_gameRect.top) OffsetRect(&rc, 0, g_gameRect.top - rc.top);
                    if (rc.right > g_gameRect.right) OffsetRect(&rc, g_gameRect.right - rc.right, 0);
                    if (rc.bottom > g_gameRect.bottom) OffsetRect(&rc, 0, g_gameRect.bottom - rc.bottom);
                } else {
                    if (g_dragMode == DRAG_LEFT || g_dragMode == DRAG_TOPLEFT || g_dragMode == DRAG_BOTTOMLEFT) {
                        rc.left += dx;
                        if (rc.left > rc.right - min_w) rc.left = rc.right - min_w;
                        if (rc.left < g_gameRect.left) rc.left = g_gameRect.left;
                    }
                    if (g_dragMode == DRAG_RIGHT || g_dragMode == DRAG_TOPRIGHT || g_dragMode == DRAG_BOTTOMRIGHT) {
                        rc.right += dx;
                        if (rc.right < rc.left + min_w) rc.right = rc.left + min_w;
                        if (rc.right > g_gameRect.right) rc.right = g_gameRect.right;
                    }
                    if (g_dragMode == DRAG_TOP || g_dragMode == DRAG_TOPLEFT || g_dragMode == DRAG_TOPRIGHT) {
                        rc.top += dy;
                        if (rc.top > rc.bottom - min_h) rc.top = rc.bottom - min_h;
                        if (rc.top < g_gameRect.top) rc.top = g_gameRect.top;
                    }
                    if (g_dragMode == DRAG_BOTTOM || g_dragMode == DRAG_BOTTOMLEFT || g_dragMode == DRAG_BOTTOMRIGHT) {
                        rc.bottom += dy;
                        if (rc.bottom < rc.top + min_h) rc.bottom = rc.top + min_h;
                        if (rc.bottom > g_gameRect.bottom) rc.bottom = g_gameRect.bottom;
                    }
                }
                button->rc = rc;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (!g_editMode) {
                ReportButton *button = button_at(pt);
                int index = button_index(button);
                if (g_hoverIndex != index) {
                    g_hoverIndex = index;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            } else {
                ReportButton *button = button_at(pt);
                int index = button_index(button);
                if (g_hoverIndex != index) {
                    g_hoverIndex = index;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme;
                memset(&tme, 0, sizeof(tme));
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                g_trackingMouse = 1;
            }
            return 0;
        }
        case WM_SETCURSOR: {
            POINT pt;
            ReportButton *button;
            int mode;
            if (!g_editMode) break;
            GetCursorPos(&pt);
            button = button_at(pt);
            mode = drag_mode_at(button, pt);
            if (mode == DRAG_TOPLEFT || mode == DRAG_BOTTOMRIGHT) SetCursor(LoadCursor(NULL, IDC_SIZENWSE));
            else if (mode == DRAG_TOPRIGHT || mode == DRAG_BOTTOMLEFT) SetCursor(LoadCursor(NULL, IDC_SIZENESW));
            else if (mode == DRAG_LEFT || mode == DRAG_RIGHT) SetCursor(LoadCursor(NULL, IDC_SIZEWE));
            else if (mode == DRAG_TOP || mode == DRAG_BOTTOM) SetCursor(LoadCursor(NULL, IDC_SIZENS));
            else if (mode == DRAG_MOVE) SetCursor(LoadCursor(NULL, IDC_SIZEALL));
            else SetCursor(LoadCursor(NULL, IDC_ARROW));
            return TRUE;
        }
        case WM_LBUTTONDOWN: {
            POINT pt;
            ReportButton *button;
            GetCursorPos(&pt);
            if (g_editMode) {
                int tool = toolbar_hit(pt);
                if (tool == 1) {
                    report_overlay_edit_mode(0);
                    return 0;
                }
                if (tool == 2) {
                    report_overlay_reset_layout();
                    return 0;
                }
                if (tool == 3) {
                    if (g_selectedIndex >= 0) open_bind_from_overlay(g_selectedIndex);
                    return 0;
                }
                button = button_at(pt);
                if (button) {
                    int index = button_index(button);
                    g_selectedIndex = index;
                    g_dragMode = drag_mode_at(button, pt);
                    g_dragStart = pt;
                    g_dragStartRect = button->rc;
                    SetCapture(hwnd);
                } else {
                    g_selectedIndex = -1;
                    g_dragMode = DRAG_NONE;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            button = button_at(pt);
            if (button) {
                g_pressedIndex = button_index(button);
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt;
            GetCursorPos(&pt);
            if (g_editMode) {
                if (g_dragMode != DRAG_NONE && g_selectedIndex >= 0) {
                    commit_button_layout(g_selectedIndex);
                }
                g_dragMode = DRAG_NONE;
                ReleaseCapture();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_pressedIndex >= 0 && g_pressedIndex < g_buttonCount) {
                ReportButton *button = &g_buttons[g_pressedIndex];
                if (button->visible && PtInRect(&button->rc, pt)) {
                    input_execute_report_bind(button->bind_index);
                }
            }
            g_pressedIndex = -1;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            POINT pt;
            ReportButton *button;
            if (!g_editMode) return 0;
            GetCursorPos(&pt);
            button = button_at(pt);
            if (button) {
                g_selectedIndex = button_index(button);
                open_bind_from_overlay(g_selectedIndex);
            }
            return 0;
        }
        case WM_RBUTTONUP:
            if (g_editMode) report_overlay_edit_mode(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static void ensure_window(void) {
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
    if (g_overlay && IsWindow(g_overlay)) return;
    g_overlay = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        REPORT_OVERLAY_CLASS, L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hInst, NULL);
    if (g_overlay) {
        g_appliedOpacity = -1;
        SetLayeredWindowAttributes(g_overlay, RGB(255, 0, 255),
            (BYTE)g_config.report.opacity, LWA_COLORKEY | LWA_ALPHA);
        /* Кнопки не должны попадать в OCR-кадр Static ID. */
        SetWindowDisplayAffinity(g_overlay, 0x00000011 /* WDA_EXCLUDEFROMCAPTURE */);
    }
}

void report_overlay_init(void) {
    g_buttonCount = 0;
    g_visible = 0;
    g_editMode = 0;
}

void report_overlay_hide(void) {
    g_visible = 0;
    g_hoverIndex = -1;
    g_pressedIndex = -1;
    g_dragMode = DRAG_NONE;
    if (g_overlay && IsWindow(g_overlay) && IsWindowVisible(g_overlay)) {
        ShowWindow(g_overlay, SW_HIDE);
    }
}

void report_overlay_sync(int enabled) {
    HWND game;
    RECT client;
    POINT origin = {0, 0};
    int changed = 0;
    int was_shown;
    int opacity;
    if (g_editMode && enabled) enabled = 1;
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
    ensure_window();
    if (!g_overlay) return;
    was_shown = g_visible && IsWindowVisible(g_overlay);
    if (!was_shown || memcmp(&client, &g_gameRect, sizeof(RECT)) != 0) {
        g_gameRect = client;
        g_visible = 1;
        changed = 1;
    }
    if (changed) build_layout();
    if (!g_editMode && g_buttonCount == 0) {
        if (IsWindowVisible(g_overlay)) ShowWindow(g_overlay, SW_HIDE);
        g_visible = 0;
        return;
    }
    opacity = g_editMode ? 245 : g_config.report.opacity;
    if (g_appliedOpacity != opacity) {
        SetLayeredWindowAttributes(g_overlay, RGB(255, 0, 255),
            (BYTE)opacity, LWA_COLORKEY | LWA_ALPHA);
        g_appliedOpacity = opacity;
    }
    /* Повторный SetWindowPos(... TOPMOST ... SWP_SHOWWINDOW) каждые 50 мс
       конфликтует с borderless-окном игры: картинка мерцает, а overlay то
       пропадает, то появляется. Позиционируем только при изменении. */
    if (!was_shown || changed) {
        SetWindowPos(g_overlay, HWND_TOPMOST,
            client.left, client.top, client.right - client.left, client.bottom - client.top,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_overlay, NULL, FALSE);
    }
}

int report_overlay_is_editing(void) {
    return g_editMode;
}

int report_overlay_edit_mode(int enable) {
    if (!enable) {
        if (!g_editMode) return 1;
        g_editMode = 0;
        g_dragMode = DRAG_NONE;
        g_selectedIndex = -1;
        report_overlay_hide();
        config_save();
        return 1;
    }
    if (!input_game_window()) return 0;
    g_editMode = 1;
    g_reportManualClosed = 0;
    g_reportMode = 1;
    g_chatMode = 0;
    g_cursorFree = 0;
    g_selectedIndex = -1;
    g_dragMode = DRAG_NONE;
    g_visible = 0;
    report_overlay_sync(1);
    return 1;
}

void report_overlay_reset_layout(void) {
    int i;
    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        b->report_custom = 0;
        b->report_x = 0;
        b->report_y = 0;
        b->report_w = 0;
        b->report_h = 0;
    }
    config_save();
    if (g_editMode) {
        g_visible = 0;
        report_overlay_sync(1);
    }
}

void report_overlay_shutdown(void) {
    report_overlay_hide();
    if (g_overlay && IsWindow(g_overlay)) DestroyWindow(g_overlay);
    g_overlay = NULL;
    clear_back_buffer();
    clear_fonts();
}

void report_overlay_show_preview(void) {
    if (!input_game_window()) return;
    report_overlay_sync(1);
}