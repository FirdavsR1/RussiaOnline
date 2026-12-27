#include "app.h"
#include "stats.h"
#include "../third_party/cjson/cJSON.h"

static StatsDay *g_statsDays;
static int g_statsCount;

static int clamp_reports(int value) {
    if (value < 0) return 0;
    if (value > 999999) return 999999;
    return value;
}

int stats_days_in_month(int year, int month) {
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month < 1 || month > 12) return 0;
    if (month == 2) {
        int leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        return leap ? 29 : 28;
    }
    return days[month - 1];
}

int stats_valid_date(int year, int month, int day) {
    return year >= 2000 && year <= 2100 && month >= 1 && month <= 12
        && day >= 1 && day <= stats_days_in_month(year, month);
}

void stats_today(int *year, int *month, int *day) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    if (year) *year = st.wYear;
    if (month) *month = st.wMonth;
    if (day) *day = st.wDay;
}

/* Monday = 0, Sunday = 6. */
int stats_day_of_week(int year, int month, int day) {
    static const int offset[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int sunday0;
    if (month < 3) year--;
    sunday0 = (year + year / 4 - year / 100 + year / 400
        + offset[month - 1] + day) % 7;
    return (sunday0 + 6) % 7;
}

static void stats_make_date(char out[11], int year, int month, int day) {
    _snprintf(out, 11, "%04d-%02d-%02d", year, month, day);
}

static int stats_parse_date(const char *date, int *year, int *month, int *day) {
    int y, m, d;
    if (!date || strlen(date) != 10 || date[4] != '-' || date[7] != '-') return 0;
    if (sscanf(date, "%d-%d-%d", &y, &m, &d) != 3) return 0;
    if (!stats_valid_date(y, m, d)) return 0;
    if (year) *year = y;
    if (month) *month = m;
    if (day) *day = d;
    return 1;
}

static void stats_file_path(wchar_t *out, size_t cap, int temporary) {
    wchar_t appdata[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
        _snwprintf(out, cap, L"%ls\\RussiaOnlineBinder", appdata);
        CreateDirectoryW(out, NULL);
        _snwprintf(out, cap, L"%ls\\RussiaOnlineBinder\\stats%ls",
            appdata, temporary ? L".tmp" : L".json");
    } else {
        _snwprintf(out, cap, temporary ? L"binder_stats.tmp" : L"binder_stats.json");
    }
}

static char *stats_read_file(const wchar_t *path) {
    FILE *f = _wfopen(path, L"rb");
    long size;
    char *buf;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 0) size = 0;
    buf = (char *)xmalloc((size_t)size + 1);
    if (size > 0) fread(buf, 1, (size_t)size, f);
    buf[size] = 0;
    fclose(f);
    return buf;
}

static int stats_write_file(const wchar_t *path, const char *data) {
    FILE *f = _wfopen(path, L"wb");
    size_t len = strlen(data);
    if (!f) return 0;
    if (len && fwrite(data, 1, len, f) != len) {
        fclose(f);
        return 0;
    }
    if (fclose(f) != 0) return 0;
    return 1;
}

static int stats_find_index(const char date[11]) {
    int i;
    for (i = 0; i < g_statsCount; i++) {
        if (strcmp(g_statsDays[i].date, date) == 0) return i;
    }
    return -1;
}

static int stats_ensure_day(int year, int month, int day) {
    char date[11];
    int index;
    StatsDay *resized;
    stats_make_date(date, year, month, day);
    index = stats_find_index(date);
    if (index >= 0) return index;
    resized = (StatsDay *)realloc(g_statsDays,
        sizeof(StatsDay) * (size_t)(g_statsCount + 1));
    if (!resized) return -1;
    g_statsDays = resized;
    index = g_statsCount++;
    memset(&g_statsDays[index], 0, sizeof(StatsDay));
    memcpy(g_statsDays[index].date, date, sizeof(date));
    return index;
}

int stats_day_reports(const StatsDay *day) {
    int value;
    if (!day) return 0;
    if (!day->manual_set) return clamp_reports(day->auto_reports);
    value = day->manual_reports + day->auto_reports - day->manual_base;
    return clamp_reports(value);
}

int stats_day_counted_reports(const StatsDay *day) {
    /* Отпуск меняет только цвет дня в календаре: сделанные в отпуске
       репорты по-прежнему входят во все суммы статистики. */
    return stats_day_reports(day);
}

int stats_report_norm(int year, int month, int day, int weekday_norm, int weekend_norm) {
    int norm = stats_day_of_week(year, month, day) >= 5 ? weekend_norm : weekday_norm;
    if (norm < 0) return 0;
    if (norm > 999999) return 999999;
    return norm;
}

int stats_norm_met(const StatsDay *day, int norm) {
    if (!day || norm <= 0) return 0;
    return stats_day_reports(day) >= norm;
}

static int stats_json_int(cJSON *obj, const char *key, int fallback) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsNumber(v)) return v->valueint;
    if (cJSON_IsBool(v)) return cJSON_IsTrue(v) ? 1 : 0;
    return fallback;
}

int stats_save(void) {
    cJSON *root = cJSON_CreateObject();
    cJSON *days = cJSON_CreateArray();
    wchar_t path[MAX_PATH], tmp[MAX_PATH];
    char *printed;
    int i, ok;
    cJSON_AddNumberToObject(root, "version", 1);
    for (i = 0; i < g_statsCount; i++) {
        StatsDay *day = &g_statsDays[i];
        cJSON *entry = cJSON_CreateObject();
        cJSON_AddStringToObject(entry, "date", day->date);
        cJSON_AddNumberToObject(entry, "auto", day->auto_reports);
        cJSON_AddBoolToObject(entry, "manualSet", day->manual_set);
        cJSON_AddNumberToObject(entry, "manual", day->manual_reports);
        cJSON_AddNumberToObject(entry, "manualBase", day->manual_base);
        cJSON_AddBoolToObject(entry, "vacation", day->vacation);
        cJSON_AddItemToArray(days, entry);
    }
    cJSON_AddItemToObject(root, "days", days);
    printed = cJSON_Print(root);
    cJSON_Delete(root);
    if (!printed) return 0;
    stats_file_path(path, MAX_PATH, 0);
    stats_file_path(tmp, MAX_PATH, 1);
    ok = stats_write_file(tmp, printed);
    if (ok) {
        if (!MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            ok = stats_write_file(path, printed);
            DeleteFileW(tmp);
        }
    }
    cJSON_free(printed);
    return ok;
}

static void stats_load(void) {
    wchar_t path[MAX_PATH];
    char *data;
    cJSON *root, *days;
    int i;
    stats_file_path(path, MAX_PATH, 0);
    data = stats_read_file(path);
    if (!data) return;
    root = cJSON_Parse(data);
    free(data);
    if (!root) return;
    days = cJSON_GetObjectItemCaseSensitive(root, "days");
    if (cJSON_IsArray(days)) {
        int count = cJSON_GetArraySize(days);
        for (i = 0; i < count; i++) {
            cJSON *entry = cJSON_GetArrayItem(days, i);
            cJSON *date;
            int y, m, d, index;
            StatsDay loaded;
            if (!cJSON_IsObject(entry)) continue;
            date = cJSON_GetObjectItemCaseSensitive(entry, "date");
            if (!cJSON_IsString(date) || !stats_parse_date(date->valuestring, &y, &m, &d)) continue;
            if (stats_find_index(date->valuestring) >= 0) continue;
            memset(&loaded, 0, sizeof(loaded));
            memcpy(loaded.date, date->valuestring, 10);
            loaded.date[10] = 0;
            loaded.auto_reports = clamp_reports(stats_json_int(entry, "auto", 0));
            loaded.manual_set = stats_json_int(entry, "manualSet", 0) ? 1 : 0;
            loaded.manual_reports = clamp_reports(stats_json_int(entry, "manual", 0));
            loaded.manual_base = clamp_reports(stats_json_int(entry, "manualBase", 0));
            loaded.vacation = stats_json_int(entry, "vacation", 0) ? 1 : 0;
            index = stats_ensure_day(y, m, d);
            if (index >= 0) g_statsDays[index] = loaded;
        }
    }
    cJSON_Delete(root);
}

void stats_init(void) {
    free(g_statsDays);
    g_statsDays = NULL;
    g_statsCount = 0;
    stats_load();
}

void stats_shutdown(void) {
    stats_save();
    free(g_statsDays);
    g_statsDays = NULL;
    g_statsCount = 0;
}

int stats_record_report_click(void) {
    int y, m, d, index;
    stats_today(&y, &m, &d);
    index = stats_ensure_day(y, m, d);
    if (index < 0) return 0;
    g_statsDays[index].auto_reports = clamp_reports(g_statsDays[index].auto_reports + 1);
    return stats_save();
}

int stats_get_day(int year, int month, int day, StatsDay *out) {
    char date[11];
    int index;
    if (!stats_valid_date(year, month, day)) return 0;
    if (out) {
        memset(out, 0, sizeof(*out));
        stats_make_date(out->date, year, month, day);
    }
    stats_make_date(date, year, month, day);
    index = stats_find_index(date);
    if (index < 0) return 0;
    if (out) *out = g_statsDays[index];
    return 1;
}

int stats_set_manual(int year, int month, int day, int reports, int vacation) {
    int index;
    if (!stats_valid_date(year, month, day)) return 0;
    index = stats_ensure_day(year, month, day);
    if (index < 0) return 0;
    g_statsDays[index].manual_set = 1;
    g_statsDays[index].manual_reports = clamp_reports(reports);
    g_statsDays[index].manual_base = g_statsDays[index].auto_reports;
    g_statsDays[index].vacation = vacation ? 1 : 0;
    return stats_save();
}

int stats_clear_manual(int year, int month, int day) {
    int index;
    char date[11];
    if (!stats_valid_date(year, month, day)) return 0;
    stats_make_date(date, year, month, day);
    index = stats_find_index(date);
    if (index < 0) return 1;
    g_statsDays[index].manual_set = 0;
    g_statsDays[index].manual_reports = 0;
    g_statsDays[index].manual_base = 0;
    return stats_save();
}

int stats_set_vacation(int year, int month, int day, int vacation) {
    int index;
    if (!stats_valid_date(year, month, day)) return 0;
    index = stats_ensure_day(year, month, day);
    if (index < 0) return 0;
    g_statsDays[index].vacation = vacation ? 1 : 0;
    return stats_save();
}

void stats_month_totals(int year, int month, int *reports, int *vacation_days) {
    int i, total = 0, vacations = 0;
    for (i = 0; i < g_statsCount; i++) {
        int y, m, d;
        if (!stats_parse_date(g_statsDays[i].date, &y, &m, &d)) continue;
        if (y != year || m != month) continue;
        total += stats_day_counted_reports(&g_statsDays[i]);
        if (g_statsDays[i].vacation) vacations++;
    }
    if (reports) *reports = total;
    if (vacation_days) *vacation_days = vacations;
}

void stats_summary(StatsSummary *out) {
    int y, m, d, i;
    StatsSummary sum;
    if (!out) return;
    memset(&sum, 0, sizeof(sum));
    stats_today(&y, &m, &d);
    stats_month_totals(y, m, &sum.month_reports, &sum.month_vacation_days);
    for (i = 0; i < g_statsCount; i++) {
        int dy, dm, dd;
        int counted = stats_day_counted_reports(&g_statsDays[i]);
        sum.total_reports += counted;
        sum.total_clicks += g_statsDays[i].auto_reports;
        if (g_statsDays[i].vacation) sum.total_vacation_days++;
        if (!stats_parse_date(g_statsDays[i].date, &dy, &dm, &dd)) continue;
        if (dy == y && dm == m && dd == d) {
            sum.today_reports = counted;
            sum.today_clicks = g_statsDays[i].auto_reports;
        }
    }
    *out = sum;
}

static int stats_compare_desc(const void *a, const void *b) {
    const StatsDay *da = (const StatsDay *)a;
    const StatsDay *db = (const StatsDay *)b;
    return strcmp(db->date, da->date);
}

int stats_recent_days(StatsDay *out, int max_count) {
    StatsDay *copy;
    int count, i;
    if (!out || max_count <= 0 || g_statsCount <= 0) return 0;
    count = g_statsCount < max_count ? g_statsCount : max_count;
    copy = (StatsDay *)xmalloc(sizeof(StatsDay) * (size_t)g_statsCount);
    memcpy(copy, g_statsDays, sizeof(StatsDay) * (size_t)g_statsCount);
    qsort(copy, (size_t)g_statsCount, sizeof(StatsDay), stats_compare_desc);
    for (i = 0; i < count; i++) out[i] = copy[i];
    free(copy);
    return count;
}
