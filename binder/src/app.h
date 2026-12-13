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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#define APP_NAME "Russia Online Binder"
#define APP_VERSION "1.0.1"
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

#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_EXECUTE (WM_APP + 2)
#define WM_APP_HOTKEY_CAPTURED (WM_APP + 3)
#define WM_APP_SHOW (WM_APP + 4)

#define HOTKEY_TOGGLE_ID 1
#define HOTKEY_BIND_BASE 100

typedef enum {
    ACTION_TEXT = 0,
    ACTION_COMMAND = 1,
    ACTION_KEYS = 2
} ActionType;

typedef struct {
    char *name;
    char *category;
    char *hotkey;
    char **triggers;
    int trigger_count;
    char *value;
    int type;
    int enabled;
    int only_reports;      /* legacy: kept for config compatibility */
    int context;           /* 0 = anywhere in game, 1 = reports only, 2 = chat only */
    int open_chat;
    int send_enter;
} Bind;

typedef struct {
    char *toggle_hotkey;
    int restore_clipboard;
    char **categories;
    int category_count;
    Bind *binds;
    int bind_count;
} Config;

extern HINSTANCE g_hInst;
extern HWND g_hwnd;
extern Config g_config;
extern int g_reportMode;
extern int g_chatMode;
extern int g_cursorFree;
extern int g_captureActive;
extern int g_captureTarget;

/* memory / utf */
char *xstrdup(const char *s);
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *wide_to_utf8(const wchar_t *w);
char *wide_to_utf8_n(const wchar_t *w, int len);
wchar_t *utf8_to_wide(const char *s);
wchar_t *utf8_to_wide_n(const char *s, int len);

/* config */
void config_defaults(void);
void config_free(void);
int config_load(void);
int config_save(void);
void config_path(wchar_t *out, size_t cap);
int config_add_category(const char *name);
int config_rename_category(int index, const char *name);
void config_delete_category(int index);
int config_add_bind(const char *category);
void config_delete_bind(int index);
Bind *config_bind_at(int index);

/* input */
void input_init(void);
void input_shutdown(void);
void input_register_hotkeys(void);
void input_unregister_hotkeys(void);
void input_capture_hotkey(int target);
void input_execute_bind(int index);
void input_execute_from_message(WPARAM wParam, LPARAM lParam);
int input_is_game_active(void);
int input_can_execute_bind(int index);
HWND input_game_window(void);
int input_validate_hotkey(const char *text);
const wchar_t *input_game_mode(void);

/* ui */
int ui_init(int nCmdShow);
void ui_show(void);
void ui_hide(void);
void ui_toggle(void);
void ui_refresh_categories(void);
void ui_refresh_binds(void);
void ui_set_status(const wchar_t *text);
void ui_tray_balloon(const wchar_t *title, const wchar_t *text);

#endif
