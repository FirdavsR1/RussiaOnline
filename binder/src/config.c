#include "app.h"
#include "../third_party/cjson/cJSON.h"
#include "default_config.h"

#ifndef CP_UTF8
#define CP_UTF8 65001
#endif

static int g_reference_loading;

char *xstrdup(const char *s) {
    size_t n;
    char *p;
    if (!s) return NULL;
    n = strlen(s) + 1;
    p = (char *)xmalloc(n);
    memcpy(p, s, n);
    return p;
}

void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) ExitProcess(1);
    return p;
}

void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) ExitProcess(1);
    return q;
}

char *wide_to_utf8_n(const wchar_t *w, int len) {
    int n;
    char *out;
    if (!w) return xstrdup("");
    n = WideCharToMultiByte(CP_UTF8, 0, w, len, NULL, 0, NULL, NULL);
    out = (char *)xmalloc((size_t)n + 1);
    WideCharToMultiByte(CP_UTF8, 0, w, len, out, n, NULL, NULL);
    out[n] = 0;
    return out;
}

char *wide_to_utf8(const wchar_t *w) {
    return wide_to_utf8_n(w, -1);
}

wchar_t *utf8_to_wide_n(const char *s, int len) {
    int n;
    wchar_t *out;
    if (!s) s = "";
    n = MultiByteToWideChar(CP_UTF8, 0, s, len, NULL, 0);
    out = (wchar_t *)xmalloc(((size_t)n + 1) * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, len, out, n);
    out[n] = 0;
    return out;
}

wchar_t *utf8_to_wide(const char *s) {
    return utf8_to_wide_n(s, -1);
}

static void free_bind(Bind *b) {
    int i;
    if (!b) return;
    free(b->name);
    free(b->category);
    free(b->hotkey);
    free(b->value);
    free(b->report_title);
    for (i = 0; i < b->trigger_count; i++) free(b->triggers[i]);
    free(b->triggers);
    memset(b, 0, sizeof(*b));
}

void config_free(void) {
    int i;
    free(g_config.toggle_hotkey);
    g_config.toggle_hotkey = NULL;
    free(g_config.scanner.hotkey);
    g_config.scanner.hotkey = NULL;
    free(g_config.scanner.last_static);
    g_config.scanner.last_static = NULL;
    for (i = 0; i < g_config.scanner.history_count; i++) free(g_config.scanner.history[i]);
    free(g_config.scanner.history);
    g_config.scanner.history = NULL;
    g_config.scanner.history_count = 0;
    for (i = 0; i < g_config.category_count; i++) free(g_config.categories[i]);
    free(g_config.categories);
    g_config.categories = NULL;
    g_config.category_count = 0;
    for (i = 0; i < g_config.bind_count; i++) free_bind(&g_config.binds[i]);
    free(g_config.binds);
    g_config.binds = NULL;
    g_config.bind_count = 0;
    for (i = 0; i < g_config.static_count; i++) {
        free(g_config.statics[i].name);
        free(g_config.statics[i].value);
        free(g_config.statics[i].variable);
    }
    free(g_config.statics);
    g_config.statics = NULL;
    g_config.static_count = 0;
    g_config.ui_animations = 1;
    g_config.start_minimized = 0;
    g_config.notifications = 1;
    g_config.theme = APP_THEME_DARK;
    g_config.report_norm_weekday = 90;
    g_config.report_norm_weekend = 120;
}

static void add_category_raw(const char *name) {
    if (g_config.category_count >= MAX_CATEGORIES) return;
    g_config.categories = (char **)xrealloc(g_config.categories, sizeof(char *) * (g_config.category_count + 1));
    g_config.categories[g_config.category_count++] = xstrdup(name);
}

static Bind *new_bind(const char *category, const char *name, int type, const char *value) {
    Bind *b;
    if (g_config.bind_count >= MAX_BINDS) return NULL;
    g_config.binds = (Bind *)xrealloc(g_config.binds, sizeof(Bind) * (g_config.bind_count + 1));
    b = &g_config.binds[g_config.bind_count++];
    memset(b, 0, sizeof(*b));
    b->name = xstrdup(name);
    b->category = xstrdup(category);
    b->is_answer = 0;
    b->hotkey = xstrdup("");
    b->value = xstrdup(value ? value : "");
    b->type = type;
    b->enabled = 1;
    b->only_reports = 0;
    b->context = (type == ACTION_TEXT || type == ACTION_ADMIN_STATIC) ? 2
        : ((type == ACTION_COMMAND) ? 3 : 0);
    b->open_chat = (type != ACTION_KEYS);
    b->send_enter = (type == ACTION_COMMAND || type == ACTION_ADMIN_STATIC);
    b->trigger_enter = 0;
    b->show_in_reports = 0;
    b->track_reports = 0;
    return b;
}

static void add_triggers(Bind *b, const char **triggers, int count) {
    int i;
    if (!b) return;
    for (i = 0; i < count && b->trigger_count < MAX_TRIGGERS; i++) {
        b->triggers = (char **)xrealloc(b->triggers, sizeof(char *) * (b->trigger_count + 1));
        b->triggers[b->trigger_count++] = xstrdup(triggers[i]);
    }
}

static void add_quick_to(const char *category, const char *name, const char *value, const char **triggers, int count) {
    Bind *b = new_bind(category, name, ACTION_TEXT, value);
    if (!b) return;
    /* Кнопка обращения живёт отдельно. Если у быстрого ответа было
       сокращение, для него создаётся отдельный чат-бинд. */
    b->is_answer = 1;
    b->show_in_reports = 1;
    b->track_reports = strcmp(name, "Приветствие") == 0
        && value && strstr(value, "Здравствуйте, сейчас займусь вашим обращением.") == value;
    b->context = 2;
    b->open_chat = 0;
    b->send_enter = 0;
    b->trigger_enter = 0;
    if (count > 0) {
        Bind *chat = new_bind("Чат", name, ACTION_TEXT, value);
        if (chat) {
            chat->context = 3;
            chat->show_in_reports = 0;
            chat->send_enter = 0;
            add_triggers(chat, triggers, count);
        }
    }
}

static void add_quick(const char *name, const char *value, const char **triggers, int count) {
    add_quick_to("Быстрые ответы", name, value, triggers, count);
}

static void add_command(const char *name, const char *hotkey, const char *command) {
    Bind *b = new_bind("Игровые команды", name, ACTION_COMMAND, command);
    if (!b) return;
    free(b->hotkey);
    b->hotkey = xstrdup(hotkey);
}

static void add_admin_static(const char *name, const char *trigger, const char *layout_trigger, const char *command, int context) {
    Bind *b = new_bind("Админ · Static ID", name, ACTION_ADMIN_STATIC, command);
    if (!b) return;
    (void)context;
    b->context = 3;
    b->open_chat = 1;
    b->send_enter = 0;
    b->trigger_enter = 0;
    if (trigger && *trigger) add_triggers(b, &trigger, 1);
    if (layout_trigger && *layout_trigger) add_triggers(b, &layout_trigger, 1);
}

static void scanner_defaults(void) {
    free(g_config.scanner.hotkey);
    g_config.scanner.hotkey = xstrdup("Ctrl+Alt+S");
    g_config.scanner.shape = SCAN_SHAPE_ELLIPSE;
    g_config.scanner.width = 540;
    g_config.scanner.height = 280;
    g_config.scanner.offset_x = 0;
    g_config.scanner.offset_y = 0;
    g_config.scanner.auto_copy = 1;
    g_config.scanner.sound = 0;
    g_config.scanner.last_confidence = 0;
}

void config_defaults(void) {
    static const char *t_ku[] = {"ку ", "re "};
    static const char *t_vse[] = {"все ", "dct "};
    static const char *t_mogu[] = {"могу ", "мог ", "vjue ", "vju "};
    static const char *t_sut[] = {"суть ", "cenm "};
    static const char *t_neobs[] = {"необсуж ", "ytj,ce; "};
    static const char *t_otkinut[] = {"откинут ", "jnrbyen "};
    static const char *t_zhdi[] = {"жди ", "уточню ", ";lb ", "enjxy. "};
    static const char *t_nesog[] = {"несог ", "динах ", "ytcju ", "lbyf[ "};
    static const char *t_admot[] = {"адмот ", "адфикс ", "flvjn ", "flabrc "};
    static const char *t_polsit[] = {"полсит ", "налк ", "gjkcbn ", "yfkr "};
    static const char *t_warning[] = {"преднаруш ", "ghtlyfhei "};

    config_free();
    g_config.toggle_hotkey = xstrdup("Alt+E");
    g_config.restore_clipboard = 1;
    g_config.ui_animations = 1;
    g_config.start_minimized = 0;
    g_config.notifications = 1;
    g_config.theme = APP_THEME_DARK;
    g_config.report_norm_weekday = 90;
    g_config.report_norm_weekend = 120;
    scanner_defaults();
    g_config.report.opacity = 232;
    g_config.report.scale = 100;
    g_config.report.show_hints = 1;
    g_config.report.auto_send = 0;
    g_config.report.mode = REPORT_MODE_MECH;
    g_config.config_version = 15;
    g_config.statics = (StaticVariable *)xrealloc(g_config.statics, sizeof(StaticVariable));
    memset(g_config.statics, 0, sizeof(StaticVariable));
    g_config.statics[0].name = xstrdup("Мой Static ID");
    g_config.statics[0].value = xstrdup("106762");
    g_config.statics[0].variable = xstrdup("myStatic");
    g_config.static_count = 1;
    add_category_raw("Быстрые ответы");
    add_category_raw("Чат");
    add_category_raw("Персонаж");
    add_category_raw("Задания");
    add_category_raw("Игровые команды");
    add_category_raw("Админ · Static ID");
    add_category_raw("Свои бинды");

    add_quick("Приветствие", "Здравствуйте, сейчас займусь вашим обращением.", t_ku, 2);
    add_quick("Нет ответа", "Не увидел от вас ответа, закрываю обращение.", t_vse, 2);
    add_quick("Чем ещё помочь?", "Могу ли ещё чем то помочь?", t_mogu, 4);
    add_quick("Суть проблемы", "Изложите пожалуйста суть проблемы.", t_sut, 2);
    add_quick("Чужое наказание", "Не обсуждаем и не оцениваем работу/наказания других администраторов, подобные вопросы необходимо обсудить с тем, кто выдал наказание/следил за ситуацией.", t_neobs, 2);
    add_quick("Ответ о наказании", "Игрок был наказан.\nМогу ли ещё чем то помочь?", t_otkinut, 2);
    add_quick("Уточняю", "Сейчас изучу/уточню информацию и вернусь с ответом, ожидайте.", t_zhdi, 4);
    add_quick("Несогласие", "Если не согласны с действиями/решениями администрации вы можете оставить жалобу в личном кабинете.", t_nesog, 4);
    add_quick("Откат", "Администрация не предоставляет откаты от своего лица игрокам.", t_admot, 4);
    add_quick("Полная ситуация", "Если у вас есть полная фиксация с нарушением - оставьте жалобу в личном кабинете.", t_polsit, 4);
    add_quick("Предупреждение 1.10", "Приветствую, Вы нарушаете 1.10 ПГО. К сожалению, если данные действия с Вашей стороны не прекратятся, то я вынужден буду выдать наказание. Настоятельно рекомендую ознакомиться с правилами проекта, спасибо за понимание.", t_warning, 2);

    add_quick_to("Персонаж", "Проверка", "Сейчас проверю информацию по вашему персонажу, ожидайте.", NULL, 0);
    add_quick_to("Задания", "Проверка", "Сейчас проверю ваше задание, ожидайте.", NULL, 0);

    add_command("Админ крыша", "Numpad1", "/ctp 2578 -2025 113");
    add_command("SPECOFF", "Numpad7", "/specoff");
    add_command("ESP", "Numpad8", "/esp 3");
    add_command("AUTO ESP", "Numpad9", "/dl");

    add_admin_static("DM · 120 минут", "!dm ", "!вь ", "/ajail {static} 120 DM", 2);
    add_admin_static("DM · 60 минут", "!dm60 ", "!вь60 ", "/ajail {static} 60 DM", 2);
    add_admin_static("DM · 180 минут", "!dm180 ", "!вь180 ", "/ajail {static} 180 DM", 2);
    add_admin_static("Вставить Static ID", "!id ", "!шв ", "{static}", 2);
}

static char *read_whole_file(const wchar_t *path) {
    FILE *f = _wfopen(path, L"rb");
    long size;
    char *buf;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (char *)xmalloc((size_t)size + 1);
    if (size > 0) fread(buf, 1, (size_t)size, f);
    buf[size] = 0;
    fclose(f);
    return buf;
}

static int write_whole_file(const wchar_t *path, const char *data) {
    FILE *f = _wfopen(path, L"wb");
    if (!f) return 0;
    fwrite(data, 1, strlen(data), f);
    fclose(f);
    return 1;
}

int config_reset_reference(void) {
    wchar_t path[MAX_PATH];
    config_path(path, MAX_PATH);
    if (!write_whole_file(path, k_reference_config)) return 0;
    return config_load();
}

static char *json_string(cJSON *obj, const char *key, const char *fallback) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsString(v) && v->valuestring) return xstrdup(v->valuestring);
    return xstrdup(fallback ? fallback : "");
}

static int json_int(cJSON *obj, const char *key, int fallback) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsNumber(v)) return v->valueint;
    if (cJSON_IsBool(v)) return cJSON_IsTrue(v) ? 1 : 0;
    return fallback;
}

static void parse_bind(cJSON *obj) {
    Bind *b;
    cJSON *triggers;
    const char *category = "";
    const char *name = "Бинд";
    cJSON *v;
    int i;

    v = cJSON_GetObjectItemCaseSensitive(obj, "category");
    if (cJSON_IsString(v)) category = v->valuestring;
    v = cJSON_GetObjectItemCaseSensitive(obj, "name");
    if (cJSON_IsString(v)) name = v->valuestring;
    b = new_bind(category, name, ACTION_TEXT, "");
    if (!b) return;
    free(b->hotkey);
    b->hotkey = json_string(obj, "hotkey", "");
    b->type = json_int(obj, "type", ACTION_TEXT);
    b->enabled = json_int(obj, "enabled", 1);
    b->only_reports = json_int(obj, "onlyReports", b->type == ACTION_TEXT);
    b->context = json_int(obj, "context", b->only_reports ? 1 : 0);
    b->open_chat = json_int(obj, "openChat", b->type != ACTION_KEYS);
    b->send_enter = json_int(obj, "sendEnter", b->type == ACTION_COMMAND || b->type == ACTION_ADMIN_STATIC);
    b->trigger_enter = json_int(obj, "triggerEnter", 0);
    b->show_in_reports = json_int(obj, "showInReports", b->type == ACTION_TEXT || b->type == ACTION_COMMAND);
    b->is_answer = json_int(obj, "isAnswer", b->show_in_reports || b->context == 1);
    b->track_reports = json_int(obj, "trackReports", 0);
    b->report_custom = json_int(obj, "reportCustom", 0);
    b->report_x = json_int(obj, "reportX", 0);
    b->report_y = json_int(obj, "reportY", 0);
    b->report_w = json_int(obj, "reportW", 0);
    b->report_h = json_int(obj, "reportH", 0);
    if (b->report_w < 40 || b->report_h < 20) b->report_custom = 0;
    b->report_title = json_string(obj, "reportTitle", "");
    free(b->value);
    b->value = json_string(obj, "value", "");
    triggers = cJSON_GetObjectItemCaseSensitive(obj, "triggers");
    if (cJSON_IsArray(triggers)) {
        for (i = 0; i < cJSON_GetArraySize(triggers) && b->trigger_count < MAX_TRIGGERS; i++) {
            cJSON *t = cJSON_GetArrayItem(triggers, i);
            if (cJSON_IsString(t)) {
                b->triggers = (char **)xrealloc(b->triggers, sizeof(char *) * (b->trigger_count + 1));
                b->triggers[b->trigger_count++] = xstrdup(t->valuestring);
            }
        }
    }
}

/* Старые быстрые ответы могли одновременно быть кнопкой и чат-сокращением.
   Разделяем их на две независимые записи, чтобы клавиши и сокращения
   остались доступны в разделе «Бинды», а не были спрятаны в кнопке. */
static void split_answer_chat(int index) {
    Bind *answer = &g_config.binds[index];
    char *name;
    char *value;
    char *hotkey;
    char **triggers = NULL;
    int trigger_count = 0;
    int type;
    int i;
    Bind *chat;
    if (!answer->is_answer) return;
    if ((!answer->hotkey || !*answer->hotkey) && answer->trigger_count == 0) return;
    name = xstrdup(answer->name ? answer->name : "Чат");
    value = xstrdup(answer->value ? answer->value : "");
    hotkey = xstrdup(answer->hotkey ? answer->hotkey : "");
    type = answer->type;
    for (i = 0; i < answer->trigger_count; i++) {
        triggers = (char **)xrealloc(triggers, sizeof(char *) * (trigger_count + 1));
        triggers[trigger_count++] = xstrdup(answer->triggers[i]);
    }
    chat = new_bind("Чат", name, type, value);
    if (chat) {
        chat->is_answer = 0;
        chat->context = 3;
        chat->show_in_reports = 0;
        chat->open_chat = type != ACTION_KEYS;
        chat->send_enter = type == ACTION_COMMAND || type == ACTION_ADMIN_STATIC;
        chat->trigger_enter = 0;
        free(chat->hotkey);
        chat->hotkey = hotkey;
        hotkey = NULL;
        chat->triggers = triggers;
        chat->trigger_count = trigger_count;
        triggers = NULL;
        trigger_count = 0;
    }
    if (!chat) {
        free(name);
        free(value);
        free(hotkey);
        for (i = 0; i < trigger_count; i++) free(triggers[i]);
        free(triggers);
        return;
    }
    free(name);
    free(value);
    answer = &g_config.binds[index];
    free(answer->hotkey);
    answer->hotkey = xstrdup("");
    for (i = 0; i < answer->trigger_count; i++) free(answer->triggers[i]);
    free(answer->triggers);
    answer->triggers = NULL;
    answer->trigger_count = 0;
    answer->open_chat = 0;
    answer->send_enter = 0;
    answer->trigger_enter = 0;
}

int config_load(void) {
    wchar_t path[MAX_PATH];
    char *data;
    cJSON *root = NULL;
    cJSON *cats, *binds, *item;
    int i;

    config_path(path, MAX_PATH);
    data = read_whole_file(path);
    if (!data) {
        /* Первый запуск: устанавливаем эталонный конфиг пользователя.
           Защита от рекурсии нужна только на случай ошибки чтения/записи. */
        if (!g_reference_loading) {
            int ok;
            g_reference_loading = 1;
            ok = write_whole_file(path, k_reference_config) ? config_load() : 0;
            g_reference_loading = 0;
            if (ok) return 1;
        }
        config_defaults();
        config_save();
        return 1;
    }
    root = cJSON_Parse(data);
    free(data);
    if (!root) {
        config_defaults();
        return 0;
    }

    config_free();
    g_config.toggle_hotkey = json_string(root, "toggleHotkey", "Alt+E");
    g_config.restore_clipboard = json_int(root, "restoreClipboard", 1);
    g_config.ui_animations = 1;
    g_config.start_minimized = 0;
    g_config.notifications = 1;
    g_config.theme = APP_THEME_DARK;
    g_config.report_norm_weekday = 90;
    g_config.report_norm_weekend = 120;
    {
        cJSON *app = cJSON_GetObjectItemCaseSensitive(root, "app");
        if (cJSON_IsObject(app)) {
            g_config.ui_animations = json_int(app, "animations", 1);
            g_config.start_minimized = json_int(app, "startMinimized", 0);
            g_config.notifications = json_int(app, "notifications", 1);
            g_config.theme = json_int(app, "theme", APP_THEME_DARK);
            if (g_config.theme != APP_THEME_LIGHT) g_config.theme = APP_THEME_DARK;
            g_config.report_norm_weekday = json_int(app, "reportNormWeekday", 90);
            g_config.report_norm_weekend = json_int(app, "reportNormWeekend", 120);
            if (g_config.report_norm_weekday < 0) g_config.report_norm_weekday = 0;
            if (g_config.report_norm_weekday > 999999) g_config.report_norm_weekday = 999999;
            if (g_config.report_norm_weekend < 0) g_config.report_norm_weekend = 0;
            if (g_config.report_norm_weekend > 999999) g_config.report_norm_weekend = 999999;
        }
    }
    g_config.config_version = json_int(root, "version", 1);
    scanner_defaults();
    g_config.report.opacity = 232;
    g_config.report.scale = 100;
    g_config.report.show_hints = 1;
    g_config.report.auto_send = 0;
    g_config.report.mode = REPORT_MODE_MECH;
    {
        cJSON *report = cJSON_GetObjectItemCaseSensitive(root, "reportOverlay");
        if (cJSON_IsObject(report)) {
            char *mode;
            g_config.report.opacity = json_int(report, "opacity", 232);
            g_config.report.scale = json_int(report, "scale", 100);
            g_config.report.show_hints = json_int(report, "showHints", 1);
            g_config.report.auto_send = json_int(report, "autoSend", 0);
            mode = json_string(report, "mode", "mech");
            g_config.report.mode = strcmp(mode, "auto") == 0 ? REPORT_MODE_AUTO : REPORT_MODE_MECH;
            free(mode);
        }
    }
    if (g_config.report.opacity < 140) g_config.report.opacity = 140;
    if (g_config.report.opacity > 255) g_config.report.opacity = 255;
    if (g_config.report.scale < 80) g_config.report.scale = 80;
    if (g_config.report.scale > 140) g_config.report.scale = 140;
    free(g_config.scanner.last_static);
    g_config.scanner.last_static = xstrdup("");
    {
        cJSON *scan = cJSON_GetObjectItemCaseSensitive(root, "scanner");
        if (cJSON_IsObject(scan)) {
            cJSON *history;
            char *s = json_string(scan, "hotkey", "Ctrl+Alt+S");
            free(g_config.scanner.hotkey);
            g_config.scanner.hotkey = s;
            g_config.scanner.shape = json_int(scan, "shape", SCAN_SHAPE_RECTANGLE);
            if (g_config.scanner.shape != SCAN_SHAPE_ELLIPSE) g_config.scanner.shape = SCAN_SHAPE_RECTANGLE;
            g_config.scanner.width = json_int(scan, "width", 720);
            g_config.scanner.height = json_int(scan, "height", 240);
            g_config.scanner.offset_x = json_int(scan, "offsetX", 0);
            g_config.scanner.offset_y = json_int(scan, "offsetY", 0);
            g_config.scanner.auto_copy = json_int(scan, "autoCopy", 1);
            g_config.scanner.sound = json_int(scan, "sound", 0);
            g_config.scanner.last_confidence = json_int(scan, "lastConfidence", 0);
            free(g_config.scanner.last_static);
            g_config.scanner.last_static = json_string(scan, "lastStatic", "");
            history = cJSON_GetObjectItemCaseSensitive(scan, "history");
            if (cJSON_IsArray(history)) {
                int hi;
                for (hi = 0; hi < cJSON_GetArraySize(history) && hi < 10; hi++) {
                    cJSON *hv = cJSON_GetArrayItem(history, hi);
                    if (cJSON_IsString(hv)) {
                        g_config.scanner.history = (char **)xrealloc(g_config.scanner.history, sizeof(char *) * (g_config.scanner.history_count + 1));
                        g_config.scanner.history[g_config.scanner.history_count++] = xstrdup(hv->valuestring);
                    }
                }
            }
        }
    }
    if (g_config.scanner.width < 120) g_config.scanner.width = 120;
    if (g_config.scanner.width > 1800) g_config.scanner.width = 1800;
    if (g_config.scanner.height < 60) g_config.scanner.height = 60;
    if (g_config.scanner.height > 900) g_config.scanner.height = 900;
    if (g_config.scanner.offset_x < -1200) g_config.scanner.offset_x = -1200;
    if (g_config.scanner.offset_x > 1200) g_config.scanner.offset_x = 1200;
    if (g_config.scanner.offset_y < -800) g_config.scanner.offset_y = -800;
    if (g_config.scanner.offset_y > 800) g_config.scanner.offset_y = 800;

    {
        cJSON *statics = cJSON_GetObjectItemCaseSensitive(root, "statics");
        if (cJSON_IsArray(statics)) {
            int si;
            for (si = 0; si < cJSON_GetArraySize(statics); si++) {
                cJSON *entry = cJSON_GetArrayItem(statics, si);
                if (!cJSON_IsObject(entry)) continue;
                {
                    char *name = json_string(entry, "name", "Static ID");
                    char *value = json_string(entry, "value", "");
                    char *variable = json_string(entry, "variable", "");
                    if (*variable) config_add_static_variable(name, value, variable);
                    free(name); free(value); free(variable);
                }
            }
        }
        if (g_config.static_count == 0) {
            config_add_static_variable("Мой Static ID", "106762", "myStatic");
        }
    }

    cats = cJSON_GetObjectItemCaseSensitive(root, "categories");
    if (cJSON_IsArray(cats)) {
        for (i = 0; i < cJSON_GetArraySize(cats); i++) {
            item = cJSON_GetArrayItem(cats, i);
            if (cJSON_IsString(item)) add_category_raw(item->valuestring);
        }
    }
    if (g_config.category_count == 0) {
        add_category_raw("Быстрые ответы");
        add_category_raw("Игровые команды");
        add_category_raw("Свои бинды");
    }

    binds = cJSON_GetObjectItemCaseSensitive(root, "binds");
    if (cJSON_IsArray(binds)) {
        for (i = 0; i < cJSON_GetArraySize(binds); i++) {
            item = cJSON_GetArrayItem(binds, i);
            if (cJSON_IsObject(item)) parse_bind(item);
        }
    }
    if (g_config.config_version < 2) {
        int has_admin = 0;
        for (i = 0; i < g_config.category_count; i++) {
            if (strcmp(g_config.categories[i], "Админ · Static ID") == 0) has_admin = 1;
        }
        if (!has_admin) add_category_raw("Админ · Static ID");
        add_admin_static("DM · 120 минут", "!dm ", "!вь ", "/ajail {static} 120 DM", 2);
        add_admin_static("DM · 60 минут", "!dm60 ", "!вь60 ", "/ajail {static} 60 DM", 2);
        add_admin_static("DM · 180 минут", "!dm180 ", "!вь180 ", "/ajail {static} 180 DM", 2);
        add_admin_static("Вставить Static ID", "!id ", "!шв ", "{static}", 2);
        g_config.config_version = 2;
    }
    if (g_config.config_version < 3) {
        int has_character = 0, has_task = 0;
        for (i = 0; i < g_config.category_count; i++) {
            wchar_t *w = utf8_to_wide(g_config.categories[i]);
            if (wcscmp(w, L"Персонаж") == 0) has_character = 1;
            if (wcscmp(w, L"Задание") == 0 || wcscmp(w, L"Задания") == 0) has_task = 1;
            free(w);
        }
        if (!has_character) {
            add_category_raw("Персонаж");
            add_quick_to("Персонаж", "Проверка", "Сейчас проверю информацию по вашему персонажу, ожидайте.", NULL, 0);
        }
        if (!has_task) {
            add_category_raw("Задания");
            add_quick_to("Задания", "Проверка", "Сейчас проверю ваше задание, ожидайте.", NULL, 0);
        }
        g_config.config_version = 3;
        config_save();
    }
    if (g_config.config_version < 4) {
        int old_center = g_config.scanner.width == 640 && g_config.scanner.height == 180
            && g_config.scanner.offset_x == 0 && g_config.scanner.offset_y == 0;
        int old_above = g_config.scanner.width == 560 && g_config.scanner.height == 270
            && g_config.scanner.offset_x == 0 && g_config.scanner.offset_y == -135;
        if (old_center || old_above) {
            g_config.scanner.width = 720;
            g_config.scanner.height = 240;
            g_config.scanner.offset_x = 0;
            g_config.scanner.offset_y = 0;
        }
        g_config.config_version = 4;
        config_save();
    }
    if (g_config.config_version < 5) {
        int bi;
        for (bi = 0; bi < g_config.bind_count; bi++) {
            Bind *b = &g_config.binds[bi];
            b->show_in_reports = (b->type == ACTION_TEXT || b->type == ACTION_COMMAND)
                && b->context != 2 && b->context != 3;
        }
        g_config.config_version = 5;
        config_save();
    }
    if (g_config.config_version < 6) {
        int found = 0;
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            int ti;
            for (ti = 0; ti < b->trigger_count; ti++) {
                if (b->triggers[ti] && strncmp(b->triggers[ti], "преднаруш", strlen("преднаруш")) == 0) found = 1;
            }
        }
        if (!found) {
            const char *warning[] = {"преднаруш ", "ghtlyfhei "};
            int has_answers = 0;
            for (i = 0; i < g_config.category_count; i++) {
                if (strcmp(g_config.categories[i], "Быстрые ответы") == 0) has_answers = 1;
            }
            if (!has_answers) add_category_raw("Быстрые ответы");
            add_quick("Предупреждение 1.10",
                "Приветствую, Вы нарушаете 1.10 ПГО. К сожалению, если данные действия с Вашей стороны не прекратятся, то я вынужден буду выдать наказание. Настоятельно рекомендую ознакомиться с правилами проекта, спасибо за понимание.",
                warning, 2);
        }
        g_config.config_version = 6;
        config_save();
    }
    if (g_config.config_version < 7) {
        /* Админ-команды со Static ID относятся к чату: в тексте обращения
           «!dm» не должен неожиданно превращаться в /ajail. При желании
           контекст каждого бинда можно снова изменить в редакторе. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            if (b->type == ACTION_ADMIN_STATIC && b->context == 0) b->context = 2;
        }
        g_config.config_version = 7;
        config_save();
    }
    if (g_config.config_version < 8) {
        /* Дописки и подстановки нужны в чате, а в обращениях остаются только
           отдельные кнопки. Старые текстовые бинды переводим на чат. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            if (b->type == ACTION_TEXT && (b->context == 0 || b->context == 1)) {
                b->context = 2;
                b->only_reports = 0;
            }
        }
        g_config.scanner.sound = 0;
        g_config.config_version = 8;
        config_save();
    }
    if (g_config.config_version < 9) {
        /* В 4.0.1 редактор превращал все кнопки в custom, включая скрытые.
           Скрытые получали аварийные координаты и оказывались друг на друге.
           Один раз возвращаем автоматическую раскладку; дальше позиция
           сохраняется только для кнопки, которую пользователь действительно
           переместил или растянул. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            b->report_custom = 0;
            b->report_x = 0;
            b->report_y = 0;
            b->report_w = 0;
            b->report_h = 0;
        }
        g_config.config_version = 9;
        config_save();
    }
    if (g_config.config_version < 10) {
        /* Бинды и кнопки обращений теперь разделены. Старые записи,
           которые были выведены на панель, становятся кнопками; обычные
           бинды больше не появляются в обращениях. */
        int original_count = g_config.bind_count;
        int has_chat_category = 0;
        for (i = 0; i < g_config.category_count; i++) {
            if (strcmp(g_config.categories[i], "Чат") == 0) has_chat_category = 1;
        }
        if (!has_chat_category) add_category_raw("Чат");
        for (i = 0; i < original_count; i++) {
            Bind *b = &g_config.binds[i];
            if (b->is_answer) {
                b->context = 2;
                b->open_chat = 0;
                b->send_enter = 0;
                b->trigger_enter = 0;
                split_answer_chat(i);
            } else {
                b->show_in_reports = 0;
                /* В новом редакторе нет переключателя контекста: горячая
                   клавиша чат-бинда работает из игры, а сокращения по-
                   прежнему обрабатываются только внутри чата. */
                if (b->type == ACTION_TEXT || b->type == ACTION_ADMIN_STATIC) b->context = 3;
            }
        }
        g_config.config_version = 10;
        config_save();
    }
    if (g_config.config_version < 11) {
        /* Единый список кнопок обращений. Категории и лишний переключатель
           «включена» больше не участвуют в интерфейсе, но JSON остаётся
           совместимым со старыми сборками. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            if (!b->is_answer) continue;
            if (b->report_title && *b->report_title) {
                free(b->name);
                b->name = xstrdup(b->report_title);
            }
            free(b->report_title);
            b->report_title = xstrdup(b->name ? b->name : "Ответ");
            free(b->category);
            b->category = xstrdup("Быстрые ответы");
            b->enabled = 1;
            b->show_in_reports = 1;
        }
        g_config.config_version = 11;
        config_save();
    }
    if (g_config.config_version < 12) {
        /* В 4.3.0 список ответов единый: видимость кнопки больше не
           настраивается отдельно. Не нужна — удаляется. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            if (!b->is_answer) continue;
            b->enabled = 1;
            b->show_in_reports = 1;
        }
        g_config.config_version = 12;
        config_save();
    }
    if (g_config.config_version < 13) {
        /* Старые координаты относились к трём зонам «Персонаж / Задания /
           Обращение». В 4.3.0 кнопки собираются в одну аккуратную панель,
           поэтому один раз возвращаем им автоматическую раскладку. Дальше
           пользователь может снова двигать и растягивать каждую кнопку. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            if (!b->is_answer) continue;
            b->report_custom = 0;
            b->report_x = 0;
            b->report_y = 0;
            b->report_w = 0;
            b->report_h = 0;
        }
        g_config.config_version = 13;
        config_save();
    }
    if (g_config.config_version < 14) {
        /* В 4.4.0 появилась статистика репортов. По умолчанию считаем
           нажатия только кнопки приветствия; для любой другой кнопки
           учёт включается отдельной галочкой в редакторе. */
        for (i = 0; i < g_config.bind_count; i++) {
            Bind *b = &g_config.binds[i];
            if (!b->is_answer) continue;
            if ((b->name && strcmp(b->name, "Приветствие") == 0)
                || (b->value && strcmp(b->value,
                    "Здравствуйте, сейчас займусь вашим обращением.") == 0)) {
                b->track_reports = 1;
            }
        }
        g_config.config_version = 14;
        config_save();
    }
    if (g_config.config_version < 15) {
        /* В 4.6.0 появились отдельные нормы для будней и выходных. */
        g_config.config_version = 15;
        config_save();
    }
    cJSON_Delete(root);
    return 1;
}

int config_save(void) {
    cJSON *root = cJSON_CreateObject();
    cJSON *cats = cJSON_CreateArray();
    cJSON *binds = cJSON_CreateArray();
    wchar_t path[MAX_PATH];
    char *printed;
    int ok, i, j;

    cJSON_AddNumberToObject(root, "version", g_config.config_version ? g_config.config_version : 2);
    cJSON_AddStringToObject(root, "toggleHotkey", g_config.toggle_hotkey ? g_config.toggle_hotkey : "Alt+E");
    cJSON_AddBoolToObject(root, "restoreClipboard", g_config.restore_clipboard);
    {
        cJSON *app = cJSON_CreateObject();
        cJSON_AddBoolToObject(app, "animations", g_config.ui_animations);
        cJSON_AddBoolToObject(app, "startMinimized", g_config.start_minimized);
        cJSON_AddBoolToObject(app, "notifications", g_config.notifications);
        cJSON_AddNumberToObject(app, "theme", g_config.theme);
        cJSON_AddNumberToObject(app, "reportNormWeekday", g_config.report_norm_weekday);
        cJSON_AddNumberToObject(app, "reportNormWeekend", g_config.report_norm_weekend);
        cJSON_AddItemToObject(root, "app", app);
    }
    {
        cJSON *report = cJSON_CreateObject();
        cJSON_AddNumberToObject(report, "opacity", g_config.report.opacity);
        cJSON_AddNumberToObject(report, "scale", g_config.report.scale);
        cJSON_AddBoolToObject(report, "showHints", g_config.report.show_hints);
        cJSON_AddBoolToObject(report, "autoSend", g_config.report.auto_send);
        cJSON_AddStringToObject(report, "mode", g_config.report.mode == REPORT_MODE_AUTO ? "auto" : "mech");
        cJSON_AddItemToObject(root, "reportOverlay", report);
    }
    {
        cJSON *scan = cJSON_CreateObject();
        cJSON *history = cJSON_CreateArray();
        int hi;
        cJSON_AddStringToObject(scan, "hotkey", g_config.scanner.hotkey ? g_config.scanner.hotkey : "Ctrl+Alt+S");
        cJSON_AddNumberToObject(scan, "shape", g_config.scanner.shape);
        cJSON_AddNumberToObject(scan, "width", g_config.scanner.width);
        cJSON_AddNumberToObject(scan, "height", g_config.scanner.height);
        cJSON_AddNumberToObject(scan, "offsetX", g_config.scanner.offset_x);
        cJSON_AddNumberToObject(scan, "offsetY", g_config.scanner.offset_y);
        cJSON_AddBoolToObject(scan, "autoCopy", g_config.scanner.auto_copy);
        cJSON_AddBoolToObject(scan, "sound", g_config.scanner.sound);
        cJSON_AddNumberToObject(scan, "lastConfidence", g_config.scanner.last_confidence);
        cJSON_AddStringToObject(scan, "lastStatic", g_config.scanner.last_static ? g_config.scanner.last_static : "");
        for (hi = 0; hi < g_config.scanner.history_count; hi++) {
            cJSON_AddItemToArray(history, cJSON_CreateString(g_config.scanner.history[hi]));
        }
        cJSON_AddItemToObject(scan, "history", history);
        cJSON_AddItemToObject(root, "scanner", scan);
    }
    {
        cJSON *statics = cJSON_CreateArray();
        for (i = 0; i < g_config.static_count; i++) {
            cJSON *entry = cJSON_CreateObject();
            cJSON_AddStringToObject(entry, "name", g_config.statics[i].name ? g_config.statics[i].name : "");
            cJSON_AddStringToObject(entry, "value", g_config.statics[i].value ? g_config.statics[i].value : "");
            cJSON_AddStringToObject(entry, "variable", g_config.statics[i].variable ? g_config.statics[i].variable : "");
            cJSON_AddItemToArray(statics, entry);
        }
        cJSON_AddItemToObject(root, "statics", statics);
    }
    for (i = 0; i < g_config.category_count; i++) {
        cJSON_AddItemToArray(cats, cJSON_CreateString(g_config.categories[i]));
    }
    cJSON_AddItemToObject(root, "categories", cats);

    for (i = 0; i < g_config.bind_count; i++) {
        Bind *b = &g_config.binds[i];
        cJSON *obj = cJSON_CreateObject();
        cJSON *trigs = cJSON_CreateArray();
        cJSON_AddStringToObject(obj, "name", b->name ? b->name : "");
        cJSON_AddStringToObject(obj, "category", b->category ? b->category : "");
        cJSON_AddStringToObject(obj, "hotkey", b->hotkey ? b->hotkey : "");
        cJSON_AddNumberToObject(obj, "type", b->type);
        cJSON_AddBoolToObject(obj, "enabled", b->enabled);
        cJSON_AddBoolToObject(obj, "onlyReports", b->context == 1);
        cJSON_AddNumberToObject(obj, "context", b->context);
        cJSON_AddBoolToObject(obj, "openChat", b->open_chat);
        cJSON_AddBoolToObject(obj, "sendEnter", b->send_enter);
        cJSON_AddBoolToObject(obj, "triggerEnter", b->trigger_enter);
        cJSON_AddBoolToObject(obj, "showInReports", b->show_in_reports);
        cJSON_AddBoolToObject(obj, "isAnswer", b->is_answer);
        cJSON_AddBoolToObject(obj, "trackReports", b->track_reports);
        cJSON_AddBoolToObject(obj, "reportCustom", b->report_custom);
        cJSON_AddNumberToObject(obj, "reportX", b->report_x);
        cJSON_AddNumberToObject(obj, "reportY", b->report_y);
        cJSON_AddNumberToObject(obj, "reportW", b->report_w);
        cJSON_AddNumberToObject(obj, "reportH", b->report_h);
        cJSON_AddStringToObject(obj, "reportTitle", b->report_title ? b->report_title : "");
        cJSON_AddStringToObject(obj, "value", b->value ? b->value : "");
        for (j = 0; j < b->trigger_count; j++) {
            cJSON_AddItemToArray(trigs, cJSON_CreateString(b->triggers[j]));
        }
        cJSON_AddItemToObject(obj, "triggers", trigs);
        cJSON_AddItemToArray(binds, obj);
    }
    cJSON_AddItemToObject(root, "binds", binds);
    printed = cJSON_Print(root);
    config_path(path, MAX_PATH);
    ok = write_whole_file(path, printed);
    cJSON_free(printed);
    cJSON_Delete(root);
    return ok;
}

void config_path(wchar_t *out, size_t cap) {
    wchar_t appdata[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
        _snwprintf(out, cap, L"%ls\\RussiaOnlineBinder", appdata);
        CreateDirectoryW(out, NULL);
        _snwprintf(out, cap, L"%ls\\RussiaOnlineBinder\\config.json", appdata);
    } else {
        _snwprintf(out, cap, L"binder_config.json");
    }
}

int config_add_category(const char *name) {
    int i;
    if (!name || !*name) return -1;
    for (i = 0; i < g_config.category_count; i++) {
        if (strcmp(g_config.categories[i], name) == 0) return i;
    }
    if (g_config.category_count >= MAX_CATEGORIES) return -1;
    add_category_raw(name);
    config_save();
    return g_config.category_count - 1;
}

int config_rename_category(int index, const char *name) {
    int i;
    char *old;
    if (index < 0 || index >= g_config.category_count || !name || !*name) return 0;
    old = g_config.categories[index];
    g_config.categories[index] = xstrdup(name);
    for (i = 0; i < g_config.bind_count; i++) {
        if (g_config.binds[i].category && strcmp(g_config.binds[i].category, old) == 0) {
            free(g_config.binds[i].category);
            g_config.binds[i].category = xstrdup(name);
        }
    }
    free(old);
    config_save();
    return 1;
}

void config_delete_category(int index) {
    int i;
    char *name;
    if (index < 0 || index >= g_config.category_count) return;
    name = xstrdup(g_config.categories[index]);
    for (i = g_config.bind_count - 1; i >= 0; i--) {
        if (g_config.binds[i].category && strcmp(g_config.binds[i].category, name) == 0) {
            config_delete_bind(i);
        }
    }
    free(g_config.categories[index]);
    for (i = index; i < g_config.category_count - 1; i++) {
        g_config.categories[i] = g_config.categories[i + 1];
    }
    g_config.category_count--;
    free(name);
    config_save();
}


void config_bind_short_title(const Bind *b, wchar_t *out, size_t cap) {
    const char *source;
    wchar_t *wide;
    wchar_t *line;
    wchar_t *end;
    size_t len = 0;
    int auto_title;
    if (!out || cap == 0) return;
    out[0] = 0;
    if (!b) return;
    /* В 4.3.0 у кнопки обращения одно название: оно же является
       текстом на кнопке. Для старых записей reportTitle остаётся
       резервным источником, чтобы раскладка не потеряла подписи. */
    auto_title = b->is_answer ? !(b->name && *b->name) : !(b->report_title && *b->report_title);
    if (!auto_title) {
        source = b->is_answer ? b->name : b->report_title;
    } else {
        source = b->value ? b->value : "";
    }
    wide = utf8_to_wide(source);
    line = wide;
    /* Название по умолчанию — первая непустая строка готового текста.
       Явно заданное reportTitle имеет приоритет и сохраняется отдельно. */
    while (*line) {
        while (*line == L'\r' || *line == L'\n' || *line == L' ' || *line == L'\t') line++;
        end = line;
        while (*end && *end != L'\r' && *end != L'\n') end++;
        len = (size_t)(end - line);
        while (len && (line[len - 1] == L' ' || line[len - 1] == L'\t')) len--;
        if (len) break;
        line = end;
    }
    if (!len) {
        free(wide);
        wide = utf8_to_wide(b->name && *b->name ? b->name : "Ответ");
        line = wide;
        len = wcslen(line);
    }
    if (auto_title && len > 48) {
        size_t cut = 48;
        while (cut > 24 && line[cut] != L' ' && line[cut] != L'\t') cut--;
        if (cut <= 24) cut = 48;
        len = cut;
        while (len && (line[len - 1] == L' ' || line[len - 1] == L'\t' || line[len - 1] == L',' || line[len - 1] == L'.')) len--;
    }
    if (len >= cap) len = cap - 1;
    if (len) wmemcpy(out, line, len);
    out[len] = 0;
    free(wide);
}

int config_add_bind(const char *category) {
    Bind *b;
    if (g_config.bind_count >= MAX_BINDS) return -1;
    b = new_bind(category && *category ? category : (g_config.category_count ? g_config.categories[0] : ""), "Новый бинд", ACTION_TEXT, "");
    if (!b) return -1;
    b->only_reports = 0;
    b->context = 2;
    config_save();
    return g_config.bind_count - 1;
}

void config_delete_bind(int index) {
    int i;
    if (index < 0 || index >= g_config.bind_count) return;
    free_bind(&g_config.binds[index]);
    for (i = index; i < g_config.bind_count - 1; i++) {
        g_config.binds[i] = g_config.binds[i + 1];
    }
    g_config.bind_count--;
    config_save();
}

Bind *config_bind_at(int index) {
    if (index < 0 || index >= g_config.bind_count) return NULL;
    return &g_config.binds[index];
}

int config_create_bind(int type, const char *category) {
    const char *name = "Новый бинд";
    const char *value = "";
    Bind *b;
    int index;
    if (type == ACTION_COMMAND) {
        name = "Новая команда";
        value = "/";
    } else if (type == ACTION_KEYS) {
        name = "Новое действие";
        value = "Ctrl+Shift+F1";
    } else if (type == ACTION_ADMIN_STATIC) {
        name = "Наказание · Static ID";
        value = "/ajail {static} 60 DM";
    } else if (type == ACTION_SEQUENCE) {
        name = "Новая цепочка";
        value = "/me первая команда\n@Ctrl+Shift+F1\n/me вторая команда";
    } else {
        name = "Текст в чат";
    }
    if (!category || !*category) {
        category = (type == ACTION_ADMIN_STATIC) ? "Админ · Static ID"
            : (type == ACTION_TEXT ? "Чат"
            : (type == ACTION_KEYS ? "Действия"
            : (type == ACTION_SEQUENCE ? "Цепочки" : "Игровые команды")));
    }
    if (config_add_category(category) < 0) return -1;
    index = config_add_bind(category);
    if (index < 0) return -1;
    b = config_bind_at(index);
    free(b->name);
    free(b->value);
    b->name = xstrdup(name);
    b->value = xstrdup(value);
    b->type = type;
    b->is_answer = 0;
    b->context = 3;
    b->open_chat = type != ACTION_KEYS;
    b->send_enter = type == ACTION_COMMAND || type == ACTION_ADMIN_STATIC;
    b->trigger_enter = 0;
    b->show_in_reports = 0;
    config_save();
    return index;
}

int config_create_answer(int zone) {
    const char *category = zone == 1 ? "Персонаж" : (zone == 2 ? "Задания" : "Быстрые ответы");
    int index = config_create_bind(ACTION_TEXT, category);
    Bind *b;
    if (index < 0) return -1;
    b = config_bind_at(index);
    b->is_answer = 1;
    b->show_in_reports = 1;
    b->track_reports = 0;
    b->context = 2;
    b->open_chat = 0;
    b->send_enter = 0;
    b->trigger_enter = 0;
    free(b->name);
    b->name = xstrdup("Новый ответ");
    free(b->value);
    b->value = xstrdup("");
    free(b->report_title);
    b->report_title = xstrdup("Новый ответ");
    config_save();
    return index;
}

int config_duplicate_bind(int index) {
    Bind *src = config_bind_at(index);
    Bind copy;
    int i;
    if (!src || src->is_answer || g_config.bind_count >= MAX_BINDS) return -1;
    memset(&copy, 0, sizeof(copy));
    copy.name = xstrdup(src->name ? src->name : "Бинд");
    copy.category = xstrdup(src->category ? src->category : "");
    copy.is_answer = 0;
    copy.hotkey = xstrdup("");
    copy.value = xstrdup(src->value ? src->value : "");
    copy.type = src->type;
    copy.enabled = src->enabled;
    copy.only_reports = src->only_reports;
    copy.context = src->context;
    copy.open_chat = src->open_chat;
    copy.send_enter = src->send_enter;
    copy.trigger_enter = src->trigger_enter;
    copy.show_in_reports = 0;
    copy.report_custom = src->report_custom;
    copy.report_x = src->report_x;
    copy.report_y = src->report_y;
    copy.report_w = src->report_w;
    copy.report_h = src->report_h;
    copy.report_title = xstrdup(src->report_title ? src->report_title : "");
    for (i = 0; i < src->trigger_count; i++) {
        copy.triggers = (char **)xrealloc(copy.triggers, sizeof(char *) * (copy.trigger_count + 1));
        copy.triggers[copy.trigger_count++] = xstrdup(src->triggers[i]);
    }
    {
        size_t n = strlen(copy.name) + 16;
        char *with_copy = (char *)xmalloc(n);
        _snprintf(with_copy, n, "%s · копия", copy.name);
        free(copy.name);
        copy.name = with_copy;
    }
    g_config.binds = (Bind *)xrealloc(g_config.binds, sizeof(Bind) * (g_config.bind_count + 1));
    g_config.binds[g_config.bind_count] = copy;
    g_config.bind_count++;
    config_save();
    return g_config.bind_count - 1;
}

int config_add_static_variable(const char *name, const char *value, const char *variable) {
    StaticVariable *item;
    g_config.statics = (StaticVariable *)xrealloc(g_config.statics,
        sizeof(StaticVariable) * (g_config.static_count + 1));
    item = &g_config.statics[g_config.static_count];
    memset(item, 0, sizeof(*item));
    item->name = xstrdup(name && *name ? name : "Новый Static ID");
    item->value = xstrdup(value ? value : "");
    item->variable = xstrdup(variable && *variable ? variable : "staticVar");
    g_config.static_count++;
    return g_config.static_count - 1;
}

void config_delete_static_variable(int index) {
    int i;
    if (index < 0 || index >= g_config.static_count) return;
    free(g_config.statics[index].name);
    free(g_config.statics[index].value);
    free(g_config.statics[index].variable);
    for (i = index; i < g_config.static_count - 1; i++) {
        g_config.statics[i] = g_config.statics[i + 1];
    }
    g_config.static_count--;
    if (g_config.static_count == 0) {
        free(g_config.statics);
        g_config.statics = NULL;
    }
}

int config_static_variable_index(const char *variable) {
    int i;
    if (!variable || !*variable) return -1;
    for (i = 0; i < g_config.static_count; i++) {
        const char *v = g_config.statics[i].variable;
        if (v && _stricmp(v, variable) == 0) return i;
    }
    return -1;
}
