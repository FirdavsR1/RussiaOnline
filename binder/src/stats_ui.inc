/* Statistics and calendar pages. Included by ui.c after the native control
   helpers so all drawing stays in the same graphite/red design system. */

static HWND g_statsTodayValueLabel;
static HWND g_statsMonthValueLabel;
static HWND g_statsTotalValueLabel;
static HWND g_statsVacationValueLabel;
static HWND g_statsDateLabel;
static HWND g_statsAutoLabel;
static HWND g_statsTodayEdit;
static HWND g_statsRecent;
static HWND g_calDateLabel;
static HWND g_calWeekdayLabel;
static HWND g_calReportsLabel;
static HWND g_calNormLabel;
static HWND g_calAutoLabel;
static int g_calNormStatus;

static HWND g_calDayEdit;
static HWND g_calVacation;
static int g_calYear;
static int g_calMonth;
static int g_calDay;
static int g_calVisibleYear;
static int g_calVisibleMonth;
static void refresh_calendar_controls(void);

static const wchar_t *stats_month_genitive(int month) {
    static const wchar_t *names[] = {
        L"января", L"февраля", L"марта", L"апреля", L"мая", L"июня",
        L"июля", L"августа", L"сентября", L"октября", L"ноября", L"декабря"
    };
    return month >= 1 && month <= 12 ? names[month - 1] : L"";
}

static const wchar_t *stats_month_title(int month) {
    static const wchar_t *names[] = {
        L"Январь", L"Февраль", L"Март", L"Апрель", L"Май", L"Июнь",
        L"Июль", L"Август", L"Сентябрь", L"Октябрь", L"Ноябрь", L"Декабрь"
    };
    return month >= 1 && month <= 12 ? names[month - 1] : L"";
}

static const wchar_t *stats_weekday_name(int weekday) {
    static const wchar_t *names[] = {
        L"понедельник", L"вторник", L"среда", L"четверг",
        L"пятница", L"суббота", L"воскресенье"
    };
    return weekday >= 0 && weekday <= 6 ? names[weekday] : L"";
}

static const wchar_t *stats_reports_word(int value) {
    int n = value < 0 ? -value : value;
    int last;
    n %= 100;
    if (n >= 11 && n <= 14) return L"репортов";
    last = n % 10;
    if (last == 1) return L"репорт";
    if (last >= 2 && last <= 4) return L"репорта";
    return L"репортов";
}

static void stats_format_number_text(HWND control, int value, const wchar_t *suffix) {
    wchar_t text[96];
    _snwprintf(text, 96, L"%d%ls%ls", value, suffix ? L" " : L"",
        suffix ? suffix : L"");
    SetWindowTextW(control, text);
}

static void stats_shift_date(int *year, int *month, int *day, int delta) {
    while (delta < 0) {
        (*day)--;
        if (*day < 1) {
            (*month)--;
            if (*month < 1) { *month = 12; (*year)--; }
            *day = stats_days_in_month(*year, *month);
        }
        delta++;
    }
    while (delta > 0) {
        (*day)++;
        if (*day > stats_days_in_month(*year, *month)) {
            *day = 1;
            (*month)++;
            if (*month > 12) { *month = 1; (*year)++; }
        }
        delta--;
    }
}

static int stats_parse_nonnegative(HWND edit, int *value) {
    wchar_t text[64];
    wchar_t *end;
    long number;
    int i;
    if (!edit) return 0;
    GetWindowTextW(edit, text, 64);
    for (i = 0; text[i] == L' ' || text[i] == L'\t'; i++) {}
    if (!text[i]) return 0;
    number = wcstol(text + i, &end, 10);
    while (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n') end++;
    if (*end || number < 0 || number > 999999) return 0;
    *value = (int)number;
    return 1;
}

static int calendar_date_is_future(int year, int month, int day) {
    int todayY, todayM, todayD;
    stats_today(&todayY, &todayM, &todayD);
    if (year != todayY) return year > todayY;
    if (month != todayM) return month > todayM;
    return day > todayD;
}

static void calendar_ensure_selection(void) {
    int y, m, d;
    stats_today(&y, &m, &d);
    if (!stats_valid_date(g_calYear, g_calMonth, g_calDay)) {
        g_calYear = y;
        g_calMonth = m;
        g_calDay = d;
    }
    if (!stats_valid_date(g_calVisibleYear, g_calVisibleMonth, 1)) {
        g_calVisibleYear = g_calYear;
        g_calVisibleMonth = g_calMonth;
    }
}

static void calendar_select_date(int year, int month, int day, int change_month) {
    if (!stats_valid_date(year, month, day)) return;
    g_calYear = year;
    g_calMonth = month;
    g_calDay = day;
    if (change_month) {
        g_calVisibleYear = year;
        g_calVisibleMonth = month;
    }
    refresh_calendar_controls();
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
}

static void create_stats_page(HWND hwnd) {
    g_buildingPage = 5;
    make_button(hwnd, L"Открыть календарь", IDC_GO_CALENDAR, 1022, 88, 232, 32);

    g_statsTodayValueLabel = make_label(hwnd, L"0", 42, 190, 260, 48, g_fontHuge);
    g_statsMonthValueLabel = make_label(hwnd, L"0", 352, 190, 260, 48, g_fontHuge);
    g_statsTotalValueLabel = make_label(hwnd, L"0", 662, 190, 260, 48, g_fontHuge);
    g_statsVacationValueLabel = make_label(hwnd, L"0", 972, 190, 260, 48, g_fontHuge);

    g_statsDateLabel = make_label(hwnd, L"", 850, 338, 370, 24, g_fontBold);
    make_label(hwnd, L"ИТОГ ПО АДМИН-ПАНЕЛИ", 850, 378, 370, 18, g_fontCaption);
    g_statsTodayEdit = make_edit(hwnd, IDC_STATS_TODAY_VALUE, 850, 406, 180, 34, 0);
    make_button(hwnd, L"Применить", IDC_STATS_TODAY_APPLY, 1042, 406, 190, 34);
    make_button(hwnd, L"Вернуть автоматический счёт", IDC_STATS_TODAY_RESET,
        850, 454, 382, 32);
    g_statsAutoLabel = make_label(hwnd, L"", 850, 500, 382, 22, g_fontSmall);
    make_label(hwnd, L"Следующие нажатия добавятся к этому числу.",
        850, 528, 382, 20, g_fontSmall);

    g_statsRecent = make_list(hwnd, IDC_STATS_DAY_LIST, 42, 610, 1212, 102);
    SendMessageW(g_statsRecent, LB_SETITEMHEIGHT, 0, sx(32));
}

static void create_calendar_page(HWND hwnd) {
    g_buildingPage = 6;
    make_button(hwnd, L"←", IDC_CAL_PREV, 42, 164, 44, 32);
    make_button(hwnd, L"→", IDC_CAL_NEXT, 94, 164, 44, 32);
    make_button(hwnd, L"Сегодня", IDC_CAL_TODAY, 744, 164, 138, 32);
    make_button(hwnd, L"Статистика", IDC_GO_STATS, 1022, 88, 232, 32);

    g_calDateLabel = make_label(hwnd, L"", 946, 182, 292, 32, g_fontTitle);
    g_calWeekdayLabel = make_label(hwnd, L"", 946, 220, 292, 22, g_fontSmall);
    g_calReportsLabel = make_label(hwnd, L"", 946, 258, 292, 44, g_fontHuge);
    g_calNormLabel = make_label(hwnd, L"", 946, 310, 292, 20, g_fontSmall);
    make_label(hwnd, L"ПО АДМИН-ПАНЕЛИ", 946, 338, 292, 18, g_fontCaption);
    g_calDayEdit = make_edit(hwnd, IDC_CAL_DAY_VALUE, 946, 364, 140, 34, 0);
    make_button(hwnd, L"Применить", IDC_CAL_APPLY, 1100, 364, 138, 34);
    make_button(hwnd, L"Вернуть автоматический счёт", IDC_CAL_RESET,
        946, 412, 292, 32);
    g_calAutoLabel = make_label(hwnd, L"", 946, 458, 292, 22, g_fontSmall);
    g_calVacation = make_check(hwnd, L"Отпуск · жёлтый день", IDC_CAL_VACATION,
        946, 496, 292, 24);
    make_label(hwnd, L"Отпуск применяется сразу, число — кнопкой.", 946, 544, 292, 20, g_fontSmall);
    make_label(hwnd, L"После сверки новые нажатия прибавляются.", 946, 570, 292, 20, g_fontSmall);
    make_label(hwnd, L"В отпуске репорты считаются, а норма не важна.", 946, 596, 292, 38, g_fontSmall);
}

static void refresh_stats_controls(void) {
    StatsSummary summary;
    StatsDay day;
    wchar_t text[160];
    int y, m, d, i, count;
    StatsDay recent[31];
    if (!g_statsTodayValueLabel) return;
    stats_summary(&summary);
    stats_today(&y, &m, &d);
    stats_get_day(y, m, d, &day);
    stats_format_number_text(g_statsTodayValueLabel, summary.today_reports, NULL);
    stats_format_number_text(g_statsMonthValueLabel, summary.month_reports, NULL);
    stats_format_number_text(g_statsTotalValueLabel, summary.total_reports, NULL);
    stats_format_number_text(g_statsVacationValueLabel, summary.month_vacation_days, NULL);
    _snwprintf(text, 160, L"Сегодня · %d %ls %d", d, stats_month_genitive(m), y);
    SetWindowTextW(g_statsDateLabel, text);
    if (g_statsTodayEdit && GetFocus() != g_statsTodayEdit) {
        stats_format_number_text(g_statsTodayEdit, stats_day_reports(&day), NULL);
    }
    _snwprintf(text, 160, L"Нажатий кнопки: %d · в календаре: %d%ls",
        summary.today_clicks, stats_day_reports(&day),
        day.manual_set ? L" · сверено" : L"");
    SetWindowTextW(g_statsAutoLabel, text);

    if (!g_statsRecent) return;
    g_refreshing = 1;
    SendMessageW(g_statsRecent, LB_RESETCONTENT, 0, 0);
    count = stats_recent_days(recent, 31);
    for (i = 0; i < count; i++) {
        int ry, rm, rd;
        if (sscanf(recent[i].date, "%d-%d-%d", &ry, &rm, &rd) != 3) continue;
        if (recent[i].vacation) {
            _snwprintf(text, 160, L"%02d.%02d.%04d    ·    %d %ls    ·    отпуск    ·    нажатий: %d%ls",
                rd, rm, ry, stats_day_reports(&recent[i]),
                stats_reports_word(stats_day_reports(&recent[i])),
                recent[i].auto_reports, recent[i].manual_set ? L"    ·    сверено" : L"");
        } else {
            _snwprintf(text, 160, L"%02d.%02d.%04d    ·    %d %ls    ·    нажатий: %d%ls",
                rd, rm, ry, stats_day_reports(&recent[i]),
                stats_reports_word(stats_day_reports(&recent[i])),
                recent[i].auto_reports, recent[i].manual_set ? L"    ·    сверено" : L"");
        }
        SendMessageW(g_statsRecent, LB_ADDSTRING, 0, (LPARAM)text);
    }
    g_refreshing = 0;
}

static void refresh_calendar_controls(void) {
    StatsDay day;
    wchar_t text[192];
    int todayY, todayM, todayD;
    if (!g_calDateLabel) return;
    calendar_ensure_selection();
    stats_get_day(g_calYear, g_calMonth, g_calDay, &day);
    stats_today(&todayY, &todayM, &todayD);
    _snwprintf(text, 192, L"%d %ls %d", g_calDay,
        stats_month_genitive(g_calMonth), g_calYear);
    SetWindowTextW(g_calDateLabel, text);
    _snwprintf(text, 192, L"%ls%ls%ls", stats_weekday_name(
        stats_day_of_week(g_calYear, g_calMonth, g_calDay)),
        (g_calYear == todayY && g_calMonth == todayM && g_calDay == todayD)
            ? L" · сегодня" : L"",
        day.vacation ? L" · отпуск" : L"");
    SetWindowTextW(g_calWeekdayLabel, text);
    _snwprintf(text, 192, L"%d %ls", stats_day_reports(&day),
        stats_reports_word(stats_day_reports(&day)));
    SetWindowTextW(g_calReportsLabel, text);
    if (g_calDayEdit && GetFocus() != g_calDayEdit) {
        stats_format_number_text(g_calDayEdit, stats_day_reports(&day), NULL);
    }
    _snwprintf(text, 192, L"Автоматически: %d · %ls",
        day.auto_reports, day.manual_set ? L"сверено" : L"без сверки");
    SetWindowTextW(g_calAutoLabel, text);
    if (g_calVacation) {
        SendMessageW(g_calVacation, BM_SETCHECK,
            day.vacation ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    if (g_calNormLabel) {
        int norm = stats_report_norm(g_calYear, g_calMonth, g_calDay,
            g_config.report_norm_weekday, g_config.report_norm_weekend);
        int future = calendar_date_is_future(g_calYear, g_calMonth, g_calDay);
        int reports = stats_day_reports(&day);
        g_calNormStatus = 0;
        if (day.vacation) {
            g_calNormStatus = 2;
            if (norm > 0) {
                _snwprintf(text, 192, L"Отпуск · норма %d не обязательна", norm);
                SetWindowTextW(g_calNormLabel, text);
            } else {
                SetWindowTextW(g_calNormLabel, L"Отпуск · жёлтый день без нормы");
            }
        } else if (norm <= 0) {
            SetWindowTextW(g_calNormLabel, L"Норма не задана · подсветка выключена");
        } else if (future) {
            _snwprintf(text, 192, L"Норма: %d · день ещё не наступил", norm);
            SetWindowTextW(g_calNormLabel, text);
        } else if (stats_norm_met(&day, norm)) {
            g_calNormStatus = 1;
            _snwprintf(text, 192, L"Норма: %d · выполнена", norm);
            SetWindowTextW(g_calNormLabel, text);
        } else {
            g_calNormStatus = -1;
            _snwprintf(text, 192, L"Норма: %d · осталось %d", norm, norm - reports);
            SetWindowTextW(g_calNormLabel, text);
        }
    }
}

static int stats_page_command(int id, int code) {
    int y, m, d, value, ok;
    StatsDay day;
    if (id == IDC_GO_CALENDAR) {
        stats_today(&y, &m, &d);
        calendar_select_date(y, m, d, 1);
        switch_page(6);
        return 1;
    }
    if (id == IDC_STATS_TODAY_APPLY) {
        stats_today(&y, &m, &d);
        if (!stats_parse_nonnegative(g_statsTodayEdit, &value)) {
            ui_set_status(L"Введите целое число репортов от 0 до 999999.");
            SetFocus(g_statsTodayEdit);
            return 1;
        }
        stats_get_day(y, m, d, &day);
        ok = stats_set_manual(y, m, d, value, day.vacation);
        refresh_stats_controls();
        ui_set_status(ok ? L"Сверка за сегодня сохранена в календаре."
            : L"Не удалось сохранить статистику.");
        return 1;
    }
    if (id == IDC_STATS_TODAY_RESET) {
        stats_today(&y, &m, &d);
        ok = stats_clear_manual(y, m, d);
        refresh_stats_controls();
        ui_set_status(ok ? L"Для сегодняшнего дня снова используется автоматический счёт."
            : L"Не удалось сохранить статистику.");
        return 1;
    }
    if (id == IDC_STATS_DAY_LIST && code == LBN_DBLCLK) {
        int sel = (int)SendMessageW(g_statsRecent, LB_GETCURSEL, 0, 0);
        StatsDay recent[31];
        int count = stats_recent_days(recent, 31);
        if (sel >= 0 && sel < count
            && sscanf(recent[sel].date, "%d-%d-%d", &y, &m, &d) == 3) {
            calendar_select_date(y, m, d, 1);
            switch_page(6);
        }
        return 1;
    }
    return 0;
}

static int calendar_page_command(int id) {
    int value;
    calendar_ensure_selection();
    if (id == IDC_GO_STATS) {
        switch_page(5);
        return 1;
    }
    if (id == IDC_CAL_PREV || id == IDC_CAL_NEXT) {
        int delta = id == IDC_CAL_NEXT ? 1 : -1;
        g_calVisibleMonth += delta;
        if (g_calVisibleMonth < 1) { g_calVisibleMonth = 12; g_calVisibleYear--; }
        if (g_calVisibleMonth > 12) { g_calVisibleMonth = 1; g_calVisibleYear++; }
        g_calDay = g_calDay < stats_days_in_month(g_calVisibleYear, g_calVisibleMonth)
            ? g_calDay : stats_days_in_month(g_calVisibleYear, g_calVisibleMonth);
        g_calYear = g_calVisibleYear;
        g_calMonth = g_calVisibleMonth;
        refresh_calendar_controls();
        InvalidateRect(g_hwnd, NULL, FALSE);
        return 1;
    }
    if (id == IDC_CAL_TODAY) {
        int y, m, d;
        stats_today(&y, &m, &d);
        calendar_select_date(y, m, d, 1);
        return 1;
    }
    if (id == IDC_CAL_VACATION) {
        int vacation = SendMessageW(g_calVacation, BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (!stats_set_vacation(g_calYear, g_calMonth, g_calDay, vacation)) {
            ui_set_status(L"Не удалось сохранить отпуск.");
            return 1;
        }
        refresh_calendar_controls();
        ui_set_status(vacation ? L"День отмечен как отпуск."
            : L"Отпуск снят, репорты сохранены.");
        InvalidateRect(g_hwnd, NULL, FALSE);
        return 1;
    }
    if (id == IDC_CAL_APPLY) {
        int vacation = SendMessageW(g_calVacation, BM_GETCHECK, 0, 0) == BST_CHECKED;
        wchar_t message[192];
        if (!stats_parse_nonnegative(g_calDayEdit, &value)) {
            ui_set_status(L"Введите целое число репортов от 0 до 999999.");
            SetFocus(g_calDayEdit);
            return 1;
        }
        if (!stats_set_manual(g_calYear, g_calMonth, g_calDay, value, vacation)) {
            ui_set_status(L"Не удалось сохранить день календаря.");
            return 1;
        }
        refresh_calendar_controls();
        _snwprintf(message, 192, L"Сохранено: %d.%02d.%04d · %d %ls%ls",
            g_calDay, g_calMonth, g_calYear, value, stats_reports_word(value),
            vacation ? L" · отпуск" : L"");
        ui_set_status(message);
        InvalidateRect(g_hwnd, NULL, FALSE);
        return 1;
    }
    if (id == IDC_CAL_RESET) {
        if (stats_clear_manual(g_calYear, g_calMonth, g_calDay)) {
            refresh_calendar_controls();
            ui_set_status(L"Для выбранного дня восстановлен автоматический счёт.");
            InvalidateRect(g_hwnd, NULL, FALSE);
        } else {
            ui_set_status(L"Не удалось сохранить день календаря.");
        }
        return 1;
    }
    return 0;
}

static int calendar_handle_click_point(int px, int py) {
    int first, days, cell;
    if (g_currentPage != 6) return 0;
    calendar_ensure_selection();
    first = stats_day_of_week(g_calVisibleYear, g_calVisibleMonth, 1);
    days = stats_days_in_month(g_calVisibleYear, g_calVisibleMonth);
    for (cell = 0; cell < 42; cell++) {
        int day = cell - first + 1;
        int col = cell % 7;
        int row = cell / 7;
        int l, t, r, b;
        if (day < 1 || day > days) continue;
        l = sx(42 + col * 120);
        t = sx(232 + row * 72);
        r = sx(42 + col * 120 + 116);
        b = sx(232 + row * 72 + 68);
        if (px >= l && px < r && py >= t && py < b) {
            calendar_select_date(g_calVisibleYear, g_calVisibleMonth, day, 0);
            return 1;
        }
    }
    return 0;
}

static void paint_stats_page(HDC dc, const StatsSummary *summary) {
    int y, m, d, i, max_value = 5;
    int values[14];
    int chart_left = 48, chart_right = 790, chart_bottom = 500;
    int cell_w = (chart_right - chart_left) / 14;
    wchar_t text[64];

    paint_card(dc, 26, 146, 320, 276, L"СЕГОДНЯ");
    paint_card(dc, 336, 146, 630, 276, L"ТЕКУЩИЙ МЕСЯЦ");
    paint_card(dc, 646, 146, 940, 276, L"ВСЕГО ПО КАЛЕНДАРЮ");
    paint_card(dc, 956, 146, 1250, 276, L"ОТПУСК В ЭТОМ МЕСЯЦЕ");
    draw_text(dc, L"репортов по сверке", 42, 240, 300, 260,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"сумма по всем дням", 352, 240, 610, 260,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"включая отпуска", 662, 240, 920, 260,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"отмечено в календаре", 972, 240, 1230, 260,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    paint_card(dc, 26, 292, 814, 560, L"ПОСЛЕДНИЕ 14 ДНЕЙ");
    paint_card(dc, 830, 292, 1254, 560, L"СВЕРКА С АДМИН-ПАНЕЛЬЮ");
    paint_card(dc, 26, 576, 1254, 724, L"ИСТОРИЯ · ДВОЙНОЙ КЛИК ОТКРЫВАЕТ ДЕНЬ");

    stats_today(&y, &m, &d);
    stats_shift_date(&y, &m, &d, -13);
    for (i = 0; i < 14; i++) {
        StatsDay day;
        stats_get_day(y, m, d, &day);
        values[i] = stats_day_counted_reports(&day);
        if (values[i] > max_value) max_value = values[i];
        stats_shift_date(&y, &m, &d, 1);
    }
    fill_round(dc, chart_left, chart_bottom, chart_right, chart_bottom + 1, 1,
        COL_BORDER, COL_BORDER);
    stats_today(&y, &m, &d);
    stats_shift_date(&y, &m, &d, -13);
    for (i = 0; i < 14; i++) {
        int x = chart_left + i * cell_w + 7;
        int bar_w = cell_w - 14;
        int bar_h = values[i] > 0 ? values[i] * 142 / max_value : 0;
        if (values[i] > 0 && bar_h < 4) bar_h = 4;
        if (bar_h > 0) {
            fill_round(dc, x, chart_bottom - bar_h, x + bar_w, chart_bottom, 6,
                COL_ACCENT, COL_ACCENT);
            _snwprintf(text, 64, L"%d", values[i]);
            draw_text(dc, text, x - 4, chart_bottom - bar_h - 24, x + bar_w + 4,
                chart_bottom - bar_h - 2, g_fontCaption, COL_TEXT,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        _snwprintf(text, 64, L"%02d", d);
        draw_text(dc, text, x - 4, chart_bottom + 8, x + bar_w + 4, chart_bottom + 28,
            g_fontCaption, COL_MUTED, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        stats_shift_date(&y, &m, &d, 1);
    }
    if (summary->total_reports == 0) {
        draw_text(dc, L"Нажмите «Приветствие» в GTA или внесите сверку вручную",
            180, 356, 660, 392, g_fontSmall, COL_MUTED,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void paint_calendar_page(HDC dc) {
    static const wchar_t *weekdays[] = {
        L"ПН", L"ВТ", L"СР", L"ЧТ", L"ПТ", L"СБ", L"ВС"
    };
    int first, days, cell, col;
    int todayY, todayM, todayD;
    wchar_t title[128];
    wchar_t text[96];
    calendar_ensure_selection();
    stats_today(&todayY, &todayM, &todayD);
    paint_card(dc, 26, 146, 900, 724, L"КАЛЕНДАРЬ РЕПОРТОВ");
    paint_card(dc, 926, 146, 1254, 724, L"ДЕНЬ");

    _snwprintf(title, 128, L"%ls %d", stats_month_title(g_calVisibleMonth),
        g_calVisibleYear);
    draw_text(dc, title, 154, 164, 710, 196, g_fontTitle, COL_TEXT,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    for (col = 0; col < 7; col++) {
        draw_text(dc, weekdays[col], 42 + col * 120, 204, 42 + col * 120 + 116, 224,
            g_fontCaption, col >= 5 ? COL_ACCENT_HOT : COL_MUTED,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    first = stats_day_of_week(g_calVisibleYear, g_calVisibleMonth, 1);
    days = stats_days_in_month(g_calVisibleYear, g_calVisibleMonth);
    for (cell = 0; cell < 42; cell++) {
        int day = cell - first + 1;
        int x = 42 + (cell % 7) * 120;
        int y = 232 + (cell / 7) * 72;
        StatsDay item;
        int selected, today, weekend, future, norm, normState;
        COLORREF fill = COL_FIELD, border = COL_BORDER, dayColor;
        if (day < 1 || day > days) {
            fill_round(dc, x, y, x + 116, y + 68, 10, COL_CARD, COL_CARD);
            continue;
        }
        stats_get_day(g_calVisibleYear, g_calVisibleMonth, day, &item);
        selected = g_calYear == g_calVisibleYear && g_calMonth == g_calVisibleMonth
            && g_calDay == day;
        today = todayY == g_calVisibleYear && todayM == g_calVisibleMonth && todayD == day;
        weekend = cell % 7 >= 5;
        future = calendar_date_is_future(g_calVisibleYear, g_calVisibleMonth, day);
        norm = stats_report_norm(g_calVisibleYear, g_calVisibleMonth, day,
            g_config.report_norm_weekday, g_config.report_norm_weekend);
        normState = 0;
        if (item.vacation) {
            fill = COL_VACATION_BG;
            border = COL_VACATION_BORDER;
        } else if (!future && norm > 0) {
            if (stats_norm_met(&item, norm)) {
                fill = COL_NORM_OK_BG;
                border = COL_NORM_OK_BORDER;
                normState = 1;
            } else {
                fill = COL_NORM_BAD_BG;
                border = COL_NORM_BAD_BORDER;
                normState = -1;
            }
        }
        if (today) {
            if (!item.vacation && !normState) fill = COL_FIELD_ALT;
            border = COL_ACCENT_HOT;
        }
        if (selected) {
            if (item.vacation) fill = COL_VACATION_SELECTED;
            else if (!normState) fill = COL_ACCENT_DIM;
            border = COL_ACCENT_HOT;
        }
        if (item.vacation) dayColor = COL_VACATION_TEXT;
        else if (normState > 0) dayColor = COL_NORM_OK_TEXT;
        else if (normState < 0) dayColor = COL_NORM_BAD_TEXT;
        else if (today || selected || weekend) dayColor = COL_ACCENT_HOT;
        else dayColor = COL_TEXT;
        fill_round(dc, x, y, x + 116, y + 68, 10, fill, border);
        _snwprintf(text, 96, L"%d", day);
        draw_text(dc, text, x + 10, y + 7, x + 54, y + 30, g_fontBold,
            dayColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (item.manual_set) {
            COLORREF dot = item.vacation ? COL_VACATION_TEXT
                : (normState < 0 ? COL_TEXT : COL_ACCENT_HOT);
            fill_round(dc, x + 96, y + 12, x + 104, y + 20, 4, dot, dot);
        }
        if (item.vacation) {
            _snwprintf(text, 96, L"%d · отпуск", stats_day_reports(&item));
            draw_text(dc, text, x + 10, y + 36, x + 106, y + 58,
                g_fontCaption, COL_VACATION_TEXT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else if (normState > 0) {
            _snwprintf(text, 96, L"%d · норма", stats_day_reports(&item));
            draw_text(dc, text, x + 10, y + 36, x + 106, y + 58,
                g_fontCaption, COL_NORM_OK_TEXT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else if (normState < 0) {
            _snwprintf(text, 96, L"%d из %d", stats_day_reports(&item), norm);
            draw_text(dc, text, x + 10, y + 36, x + 106, y + 58,
                g_fontCaption, COL_NORM_BAD_TEXT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else if (future) {
            if (norm > 0) {
                _snwprintf(text, 96, L"норма %d", norm);
                draw_text(dc, text, x + 10, y + 36, x + 106, y + 58,
                    g_fontCaption, COL_MUTED,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        } else {
            _snwprintf(text, 96, L"%d %ls", stats_day_reports(&item),
                stats_reports_word(stats_day_reports(&item)));
            draw_text(dc, text, x + 10, y + 36, x + 106, y + 58,
                g_fontCaption, stats_day_reports(&item) ? COL_TEXT : COL_MUTED,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }
    fill_round(dc, 44, 680, 52, 688, 4, COL_NORM_OK_BORDER, COL_NORM_OK_BORDER);
    draw_text(dc, L"норма", 60, 672, 142, 698,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fill_round(dc, 152, 680, 160, 688, 4, COL_NORM_BAD_BORDER, COL_NORM_BAD_BORDER);
    draw_text(dc, L"без нормы", 168, 672, 286, 698,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fill_round(dc, 298, 680, 306, 688, 4, COL_VACATION_BORDER, COL_VACATION_BORDER);
    draw_text(dc, L"отпуск", 322, 672, 402, 698,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fill_round(dc, 414, 680, 422, 688, 4, COL_ACCENT_HOT, COL_ACCENT_HOT);
    draw_text(dc, L"сверка", 430, 672, 522, 698,
        g_fontSmall, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(dc, L"Клик по дню — изменить значение", 548, 672, 884, 698,
        g_fontSmall, COL_MUTED, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}
