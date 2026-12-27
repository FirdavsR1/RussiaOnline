#ifndef APP_H
#define APP_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <ole2.h>
#include <shlobj.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include "stats.h"

#define APP_NAME "Russia Online Binder"
#define APP_VERSION "4.6.1"
#define MAX_CATEGORIES 32
#define MAX_BINDS 512
#define MAX_TRIGGERS 32

#define IDC_CATEGORIES 101
#define IDC_BINDS 102
#define IDC_NAME 103
#define IDC_CATEGORY 104
#define IDC_TYPE 105
#define IDC_CONTEXT 106
#define IDC_HOTKEY 107
#define IDC_TRIGGERS 108
#define IDC_VALUE 109
#define IDC_ENABLED 110
#define IDC_SENDENTER 111
#define IDC_OPENCHAT 112
#define IDC_SAVE 113
#define IDC_TEST 114
#define IDC_ADD_BIND 115
#define IDC_DEL_BIND 116
#define IDC_ADD_CAT 117
#define IDC_REN_CAT 118
#define IDC_DEL_CAT 119
#define IDC_CAPTURE_BIND 120
#define IDC_TOGGLE_HOTKEY 121
#define IDC_CAPTURE_TOGGLE 122
#define IDC_RESTORE_CLIP 123
#define IDC_STATUS 124
#define IDC_CLOSE 125
#define IDC_HIDE 126
#define IDC_NAV_BINDS 127
#define IDC_NAV_SCAN 128
#define IDC_NAV_SETTINGS 129
#define IDC_SCAN_HOTKEY 130
#define IDC_CAPTURE_SCAN 131
#define IDC_SCAN_WIDTH 132
#define IDC_SCAN_HEIGHT 133
#define IDC_SCAN_OFFSET_X 134
#define IDC_SCAN_OFFSET_Y 135
#define IDC_SCAN_AUTOCOPY 136
#define IDC_SCAN_SOUND 137
#define IDC_SCAN_TEST 138
#define IDC_SCAN_COPY 139
#define IDC_SCAN_CLEAR 140
#define IDC_SCAN_MANUAL 141
#define IDC_SCAN_USE_MANUAL 142
#define IDC_SCAN_TEMPLATE 143
#define IDC_SCAN_CREATE_DM 144
#define IDC_SCAN_HISTORY 145
#define IDC_SCAN_VALUE 146
#define IDC_SCAN_STATUS 147
#define IDC_INSERT_STATIC 148
#define IDC_EXPORT 149
#define IDC_IMPORT 150
#define IDC_OPEN_CONFIG 151
#define IDC_RESET_CONFIG 152
#define IDC_TRIGGER_ENTER 153
#define IDC_SCAN_PREVIEW 154
#define IDC_PRESET_DM60 155
#define IDC_PRESET_DM120 156
#define IDC_PRESET_DM180 157
#define IDC_PRESET_ID 158
#define IDC_TRAY_EXIT 159
#define IDC_SAVE_SCAN 160
#define IDC_SAVE_SETTINGS 161
#define IDC_REPORT_BUTTON 162
#define IDC_REPORT_OPACITY 163
#define IDC_REPORT_SCALE 164
#define IDC_SAVE_APPEARANCE 165
#define IDC_NAV_HOME 166
#define IDC_NAV_ANSWERS 167
#define IDC_NEW_TEXT 168
#define IDC_NEW_COMMAND 169
#define IDC_NEW_KEYS 170
#define IDC_NEW_ADMIN 171
#define IDC_ANSWER_LIST 172
#define IDC_ANSWER_EDIT 173
#define IDC_ANSWER_TOGGLE 174
#define IDC_OPEN_GAME 175
#define IDC_ADMIN_LIST 176
#define IDC_ADMIN_EDIT 177
#define IDC_REPORT_HOTKEY 178
#define IDC_CAPTURE_REPORT 179
#define IDC_GAME_STATUS 180
#define IDC_TEST_REPORT 181
#define IDC_REPORT_HINTS 182
#define IDC_NEW_CHARACTER 183
#define IDC_NEW_TASK 184
#define IDC_TRAY_OPEN 185
#define IDC_TRAY_SETTINGS 186
#define IDC_TRAY_COPY_ID 187
#define IDC_GO_ANSWERS 188
#define IDC_GO_SCAN 189
#define IDC_GO_SETTINGS 190
#define IDC_EDIT_LAYOUT 191
#define IDC_RESET_LAYOUT 192
#define IDC_REPORT_TITLE 193
#define IDC_ANSWER_ZONE 194
#define IDC_ANSWER_VALUE 195
#define IDC_ANSWER_ENABLED 196
#define IDC_SAVE_ANSWER 197
#define IDC_ADD_ANSWER 198
#define IDC_DEL_ANSWER 199
#define IDC_REPORT_AUTOSEND 200
#define IDC_GLOBAL_SAVE 201
#define IDC_BIND_DUPLICATE 202
#define IDC_BIND_SEARCH 203
#define IDC_STATIC_LIST 204
#define IDC_STATIC_NAME 205
#define IDC_STATIC_VALUE 206
#define IDC_STATIC_VAR 207
#define IDC_STATIC_ADD 208
#define IDC_STATIC_DELETE 209
#define IDC_STATIC_USE_LAST 210
#define IDC_STATIC_COPY_VAR 211
#define IDC_VAR_PICKER 212
#define IDC_INSERT_VAR 213
#define IDC_ANSWER_VAR_PICKER 214
#define IDC_ANSWER_INSERT_VAR 215
#define IDC_UI_ANIMATIONS 216
#define IDC_START_MINIMIZED 217
#define IDC_NOTIFICATIONS 218
#define IDC_SCAN_SHAPE 219
#define IDC_REPORT_MODE 220
#define IDC_NAV_STATS 221
#define IDC_NAV_CALENDAR 222
#define IDC_GO_CALENDAR 223
#define IDC_STATS_TODAY_VALUE 224
#define IDC_STATS_TODAY_APPLY 225
#define IDC_STATS_TODAY_RESET 226
#define IDC_CAL_PREV 227
#define IDC_CAL_NEXT 228
#define IDC_CAL_TODAY 229
#define IDC_CAL_VACATION 230
#define IDC_CAL_APPLY 231
#define IDC_CAL_RESET 232
#define IDC_CAL_DAY_VALUE 233
#define IDC_STATS_DAY_LIST 234
#define IDC_ANSWER_TRACK_STATS 235
#define IDC_GO_STATS 236
#define IDC_THEME 237
#define IDC_SETTINGS_AUTOSEND 238
#define IDC_SETTINGS_OPACITY 239
#define IDC_SETTINGS_SCALE 240
#define IDC_SETTINGS_HINTS 241
#define IDC_NORM_WEEKDAY 242
#define IDC_NORM_WEEKEND 243

#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_EXECUTE (WM_APP + 2)
#define WM_APP_HOTKEY_CAPTURED (WM_APP + 3)
#define WM_APP_SHOW (WM_APP + 4)
#define WM_APP_SCAN_UPDATE (WM_APP + 5)
#define WM_APP_NOTIFY (WM_APP + 6)
#define WM_APP_TOGGLE (WM_APP + 7)

typedef struct {
    wchar_t status[256];
    wchar_t title[64];
    wchar_t text[256];
} UiNotification;

#define HOTKEY_TOGGLE_ID 1
#define HOTKEY_SCAN_ID 2
#define HOTKEY_REPORT_ID 3
#define HOTKEY_BIND_BASE 100

#define CAPTURE_TOGGLE 1
#define CAPTURE_BIND 2
#define CAPTURE_SCANNER 3
#define CAPTURE_REPORT 4

typedef enum {
    ACTION_TEXT = 0,
    ACTION_COMMAND = 1,
    ACTION_KEYS = 2,
    ACTION_ADMIN_STATIC = 3,
    ACTION_SEQUENCE = 4
} ActionType;

typedef struct {
    char *name;
    char *category;
    int is_answer;
    char *hotkey;
    char **triggers;
    int trigger_count;
    char *value;
    int type;
    int enabled;
    int only_reports;
    int context;
    int open_chat;
    int send_enter;
    int trigger_enter;
    int show_in_reports;
    int track_reports;
    int report_custom;
    int report_x;
    int report_y;
    int report_w;
    int report_h;
    char *report_title;
} Bind;

#define SCAN_SHAPE_RECTANGLE 0
#define SCAN_SHAPE_ELLIPSE 1

#define REPORT_MODE_AUTO 0
#define REPORT_MODE_MECH 1

#define APP_THEME_DARK 0
#define APP_THEME_LIGHT 1

typedef struct {
    char *name;
    char *value;
    char *variable;
} StaticVariable;

typedef struct {
    char *hotkey;
    int shape;
    int width;
    int height;
    int offset_x;
    int offset_y;
    int auto_copy;
    int sound;
    int last_confidence;
    char *last_static;
    char **history;
    int history_count;
} ScannerConfig;

typedef struct {
    int opacity;
    int scale;
    int show_hints;
    int auto_send;
    int mode;
} ReportConfig;

typedef struct {
    char *toggle_hotkey;
    int restore_clipboard;
    int ui_animations;
    int start_minimized;
    int notifications;
    int theme;
    int report_norm_weekday;
    int report_norm_weekend;
    char **categories;
    int category_count;
    Bind *binds;
    int bind_count;
    StaticVariable *statics;
    int static_count;
    ScannerConfig scanner;
    ReportConfig report;
    int config_version;
} Config;

extern HINSTANCE g_hInst;
extern HWND g_hwnd;
extern Config g_config;
extern int g_reportMode;
extern int g_reportManualClosed;
extern int g_chatMode;
extern int g_cursorFree;
extern int g_captureActive;
extern int g_captureTarget;

char *xstrdup(const char *s);
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *wide_to_utf8(const wchar_t *w);
char *wide_to_utf8_n(const wchar_t *w, int len);
wchar_t *utf8_to_wide(const char *s);
wchar_t *utf8_to_wide_n(const char *s, int len);

void config_defaults(void);
void config_free(void);
int config_load(void);
int config_save(void);
int config_reset_reference(void);
void config_path(wchar_t *out, size_t cap);
int config_add_category(const char *name);
int config_rename_category(int index, const char *name);
void config_delete_category(int index);
int config_add_bind(const char *category);
void config_delete_bind(int index);
Bind *config_bind_at(int index);
int config_create_bind(int type, const char *category);
int config_create_answer(int zone);
int config_duplicate_bind(int index);
int config_add_static_variable(const char *name, const char *value, const char *variable);
void config_delete_static_variable(int index);
int config_static_variable_index(const char *variable);

void config_bind_short_title(const Bind *b, wchar_t *out, size_t cap);

void input_init(void);
void input_shutdown(void);
void input_register_hotkeys(void);
void input_unregister_hotkeys(void);
void input_capture_hotkey(int target);
void input_execute_bind(int index);
void input_execute_report_bind(int index);
void input_execute_from_message(WPARAM wParam, LPARAM lParam);
void input_admin_trigger_timer(void);
int input_is_game_active(void);
int input_can_execute_bind(int index);
HWND input_game_window(void);
int input_validate_hotkey(const char *text);
int input_hotkey_is_down(const char *text);
int input_hotkey_equal(const char *a, const char *b);
int input_normalize_hotkey(const char *text, char *out, size_t cap);
const wchar_t *input_game_mode(void);

void scanner_init(void);
void scanner_shutdown(void);
int scanner_hotkey_pressed(void);
void scanner_scan_once(void);
int scanner_is_active(void);
const wchar_t *scanner_status_text(void);
int scanner_copy_last_id(void);
void scanner_clear_last_id(void);
void scanner_clear_history(void);
void scanner_set_last_id(const char *id, int confidence);
int scanner_get_last_id(char *out, size_t cap, int *confidence);
int scanner_consume_completion(void);
int scanner_last_result_ok(void);
void scanner_show_preview(void);
void scanner_hide_overlay(void);

void report_overlay_init(void);
void report_overlay_shutdown(void);
void report_overlay_sync(int enabled);
void report_overlay_hide(void);
void report_overlay_show_preview(void);
int report_overlay_is_button_point(int x, int y);
int report_overlay_edit_mode(int enable);
void report_overlay_reset_layout(void);
int report_overlay_is_editing(void);

int winrt_ocr_is_available(void);
int winrt_ocr_engine_available(void);

void report_watcher_init(void);
void report_watcher_shutdown(void);
int report_watcher_available(void);
int report_watcher_is_open(void);
const wchar_t *report_watcher_status(void);

int ui_init(int nCmdShow);
void ui_show(void);
void ui_hide(void);
void ui_toggle(void);
void ui_refresh_categories(void);
void ui_refresh_binds(void);
void ui_set_status(const wchar_t *text);
void ui_tray_balloon(const wchar_t *title, const wchar_t *text);
void ui_scan_updated(void);
void ui_report_updated(void);
void ui_edit_bind(int index);

#endif
