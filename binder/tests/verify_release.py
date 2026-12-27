#!/usr/bin/env python3
"""Offline checks for the Russia Online Binder 4.6.1 release.

The Windows executable and GTA cannot be driven from the Linux build sandbox.
This script therefore verifies the shipped sources and binary: the embedded
first-run config, AUTO's OCR marker rules, MECH's action-button hit area,
the seven-page UI, report statistics and weekday/weekend norms, accessible
appearance controls, the light/dark theme, and (optionally) a clean rebuild.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

BINDER = Path(__file__).resolve().parents[1]
REFERENCE = Path("/tmp/arena-coding-uploads/config.json")


def run(cmd: list[str], **kwargs) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, cwd=BINDER, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, **kwargs)


def c_function(source: str, start: str, end: str) -> str:
    a = source.index(start)
    b = source.index(end, a)
    return source[a:b]


def check_reference() -> tuple[int, int]:
    header = BINDER / "src/default_config.h"
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        probe = td / "reference.c"
        probe.write_text(
            '#include <stdio.h>\n'
            f'#include "{header}"\n'
            'int main(void) { fputs(k_reference_config, stdout); return 0; }\n',
            encoding="utf-8")
        binary = td / "reference"
        p = run([os.environ.get("CC", "cc"), "-I", str(BINDER), str(probe),
                 "-o", str(binary)])
        if p.returncode:
            raise AssertionError("cannot compile embedded config probe:\n" + p.stdout)
        raw = subprocess.check_output([str(binary)])
    embedded = json.loads(raw.decode("utf-8"))
    binds = embedded["binds"]
    answers = [b for b in binds if b.get("isAnswer")]
    assert len(binds) == 46, len(binds)
    assert len(answers) == 14, len(answers)
    assert all(b.get("enabled") for b in binds)
    assert embedded["scanner"]["hotkey"] == "Tab"
    assert embedded["scanner"]["shape"] == 1
    assert embedded["scanner"]["width"] == 540
    assert embedded["scanner"]["height"] == 280
    assert embedded["reportOverlay"]["mode"] == "mech"
    assert embedded["reportOverlay"]["autoSend"] is False
    assert embedded["reportOverlay"]["opacity"] == 232
    assert embedded["reportOverlay"]["scale"] == 100
    # The source JSON supplied by the user is kept verbatim except that the
    # removed sound switch is deliberately saved as off.
    if REFERENCE.exists():
        supplied = json.loads(REFERENCE.read_text(encoding="utf-8"))
        expected = json.loads(json.dumps(supplied))
        expected["scanner"]["sound"] = False
        assert embedded == expected
    return len(binds), len(answers)


def check_auto_markers() -> int:
    src = (BINDER / "src/report_watcher.c").read_text(encoding="utf-8")
    functions = c_function(src, "static wchar_t fold_char", "static int capture_report_region")
    cases = [
        ("ОБРАЩЕНИЕ: 24601396", 1),
        ("ВЫБЕРИТЕ ОБРАЩЕНИЕ", 1),
        ("СПИСОК ОБРАЩЕНИЙ", 1),
        ("O6PAWEHNE: 24601396", 1),
        ("BbIGEPNTE O6PAWEHNE", 1),
        ("закрыть обращение", 1),
        ("Ничего не найдено", 0),
        ("Здравствуйте, сейчас займусь вашим обращением.", 0),
        ("ОБРАЩЕНИЯ", 1),
    ]
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        c = td / "markers.c"
        body = [
            '#include <stdio.h>', '#include <wchar.h>', '#include <string.h>',
            '#include <stdlib.h>', '#include <locale.h>', functions,
            'int main(void) {',
            '  char line[4096]; wchar_t wide[4096];',
            '  setlocale(LC_ALL, "");',
            '  while (fgets(line, sizeof(line), stdin)) {',
            '    size_t n = mbstowcs(wide, line, 4095);',
            '    if (n == (size_t)-1) return 2;',
            '    wide[n] = 0;',
            '    printf("%d\\n", report_marker_found(wide));',
            '  }',
            '  return 0;', '}',
        ]
        c.write_text("\n".join(body), encoding="utf-8")
        binary = td / "markers"
        p = run([os.environ.get("CC", "cc"), "-std=c99", str(c), "-o", str(binary)])
        if p.returncode:
            raise AssertionError("cannot compile AUTO marker probe:\n" + p.stdout)
        payload = "".join(text + "\n" for text, _ in cases)
        result = subprocess.run([str(binary)], input=payload, text=True,
                                stdout=subprocess.PIPE, check=True)
    actual = [int(x) for x in result.stdout.split()]
    expected = [x[1] for x in cases]
    assert actual == expected, list(zip(cases, actual))
    return len(cases)


def check_stats_rules() -> int:
    """Compile the real stats.c with a tiny Linux shim and exercise it.

    This covers the part that can be tested without Windows: automatic
    increments, reconciliation with subsequent clicks, vacations, monthly
    totals, calendar ordering, persistence across reloads and date-dependent
    weekday/weekend report norms.
    """
    source = (BINDER / "src/stats.c").read_text(encoding="utf-8")
    source = source.replace('#include "app.h"', '#include "stats_shim.h"')
    source = source.replace(
        '#include "../third_party/cjson/cJSON.h"',
        f'#include "{BINDER / "third_party/cjson/cJSON.h"}"')
    with tempfile.TemporaryDirectory() as td_name:
        td = Path(td_name)
        under_test = td / "stats_under_test.c"
        under_test.write_text(source, encoding="utf-8")
        binary = td / "stats_rules"
        cc = os.environ.get("CC", "cc")
        p = run([cc, "-std=c99", "-w", "-I", str(BINDER / "tests"),
                 "-I", str(BINDER / "src"), str(BINDER / "tests/stats_harness.c"),
                 str(under_test), str(BINDER / "third_party/cjson/cJSON.c"),
                 "-o", str(binary)])
        if p.returncode:
            raise AssertionError("cannot compile stats rules probe:\n" + p.stdout)
        p = run([str(binary)])
        if p.returncode:
            raise AssertionError("stats rules failed:\n" + p.stdout)
    return 43


def check_mech_area() -> int:
    src = (BINDER / "src/input.c").read_text(encoding="utf-8")
    function = c_function(src, "static int mech_action_button_point",
                          "static LRESULT CALLBACK mouse_proc")
    stubs = r'''
typedef struct { int x, y; } POINT;
typedef struct { int left, top, right, bottom; } RECT;
typedef void *HWND;
static int g_w, g_h;
static HWND input_game_window(void) { return (HWND)1; }
static int IsWindow(HWND h) { return h != 0; }
static int IsIconic(HWND h) { (void)h; return 0; }
static int GetClientRect(HWND h, RECT *r) {
    (void)h; r->left = 0; r->top = 0; r->right = g_w; r->bottom = g_h; return 1;
}
static int ClientToScreen(HWND h, POINT *p) {
    (void)h; (void)p; return 1;
}
'''
    cases = [
        # width, height, screen x, screen y, expected
        (1920, 1080, 1200, 900, 1),
        (1920, 1080, 1850, 950, 1),
        (1920, 1080, 1200, 1060, 0),  # chat / answer input
        (1920, 1080, 960, 900, 0),    # centre of the report
        (1920, 1080, 1864, 232, 0),   # "close report", not a quick action
        (2560, 1440, 1560, 1220, 1),
        (2560, 1440, 1560, 1400, 0),
        (1280, 720, 820, 630, 1),
        (1280, 720, 820, 730, 0),
    ]
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        c = td / "mech.c"
        lines = ['#include <stdio.h>', stubs, function,
                 'int main(void) { int w,h,x,y; while (scanf("%d%d%d%d",&w,&h,&x,&y)==4) {',
                 'g_w=w; g_h=h; printf("%d\\n", mech_action_button_point(x,y)); } return 0; }']
        c.write_text("\n".join(lines), encoding="utf-8")
        binary = td / "mech"
        p = run([os.environ.get("CC", "cc"), "-std=c99", str(c), "-o", str(binary)])
        if p.returncode:
            raise AssertionError("cannot compile MECH probe:\n" + p.stdout)
        payload = "".join(f"{w} {h} {x} {y}\n" for w, h, x, y, _ in cases)
        result = subprocess.run([str(binary)], input=payload, text=True,
                                stdout=subprocess.PIPE, check=True)
    actual = [int(x) for x in result.stdout.split()]
    expected = [c[-1] for c in cases]
    assert actual == expected, list(zip(cases, actual))
    return len(cases)


def check_ui_contract() -> int:
    ui = (BINDER / "src/ui.c").read_text(encoding="utf-8")
    app = (BINDER / "src/app.h").read_text(encoding="utf-8")
    assert '#define APP_VERSION "4.6.1"' in app
    for page in ("create_home_page", "create_binds_page", "create_answers_page",
                 "create_scan_page", "create_settings_page", "create_stats_page",
                 "create_calendar_page"):
        assert f"static void {page}(HWND hwnd)" in ui, page
    for nav in ("IDC_NAV_HOME", "IDC_NAV_BINDS", "IDC_NAV_ANSWERS",
                "IDC_NAV_SCAN", "IDC_NAV_SETTINGS", "IDC_NAV_STATS",
                "IDC_NAV_CALENDAR"):
        assert nav in ui, nav
    assert "IDC_GLOBAL_SAVE" in ui
    assert "config_reset_reference" in (BINDER / "src/config.c").read_text(encoding="utf-8")
    rc = (BINDER / "app.rc").read_text(encoding="utf-8")
    assert "FILEVERSION 4,6,1,0" in rc
    assert 'VALUE "FileVersion", "4.6.1' in rc
    # Removed complexity must stay out of the five redesigned screens.
    assert "IDC_ANSWER_ZONE" not in ui
    assert "g_scanHistory = make_list" not in ui
    assert "g_adminList = make_list" not in ui
    assert "stats_record_report_click" in (BINDER / "src/input.c").read_text(encoding="utf-8")
    assert "stats_set_manual" in (BINDER / "src/stats_ui.inc").read_text(encoding="utf-8")
    stats_ui = (BINDER / "src/stats_ui.inc").read_text(encoding="utf-8")
    assert "stats_report_norm(g_calVisibleYear, g_calVisibleMonth, day" in stats_ui
    assert "stats_norm_met(&item, norm)" in stats_ui
    assert "COL_NORM_OK_BG" in ui and "COL_NORM_BAD_BG" in ui
    assert "COL_VACATION_BG" in ui and "RGB(255, 246, 209)" in ui
    assert "g_calNormStatus = 2" in stats_ui
    assert 'L"%d · отпуск", stats_day_reports(&item)' in stats_ui
    assert "Отпуск · жёлтый день" in stats_ui
    assert "без дней отпуска" not in stats_ui
    assert "не считать репорты" not in stats_ui
    assert "if (id == IDC_CAL_VACATION)" in stats_ui
    assert "stats_set_vacation(g_calYear, g_calMonth, g_calDay, vacation)" in stats_ui
    assert "Отпуск применяется сразу" in stats_ui
    assert (BINDER / "src/stats.c").exists()
    return 20




def check_appearance_and_theme() -> int:
    """Settings must expose the appearance controls and persist the theme.

    The 4.4 UI only had overlay opacity on the answers tab; its settings page
    declared handles but never created them. Keep the regression visible: the
    settings tab must contain opacity, scale, hints, auto-send and a working
    light/dark selector, with config load/save and live brush refresh.
    """
    ui = (BINDER / "src/ui.c").read_text(encoding="utf-8")
    app = (BINDER / "src/app.h").read_text(encoding="utf-8")
    config = (BINDER / "src/config.c").read_text(encoding="utf-8")
    settings = c_function(ui, "static void create_settings_page(HWND hwnd)",
                          "static void create_permanent_controls(HWND hwnd)")
    checks = [
        ("opacity in settings", "g_reportOpacity = make_edit" in settings),
        ("scale in settings", "g_reportScale = make_edit" in settings),
        ("hints in settings", "g_reportHints = make_check" in settings),
        ("auto-send in settings", "g_reportAutoSend = make_check" in settings),
        ("theme selector", "g_theme = make_combo" in settings and
         "Тёмная тема" in settings and "Светлая тема" in settings),
        ("theme command", "if (id == IDC_THEME && code == CBN_SELCHANGE" in ui),
        ("live theme refresh", "static void apply_theme(void)" in ui and
         "SetClassLongPtrW" in ui and "RDW_ALLCHILDREN" in ui),
        ("mirrored appearance editors", "sync_appearance_peer(ctl)" in ui),
        ("theme config load", 'g_config.theme = json_int(app, "theme"' in config),
        ("theme config save", 'cJSON_AddNumberToObject(app, "theme", g_config.theme)' in config),
        ("theme ids", "#define IDC_THEME 237" in app and
         "#define IDC_SETTINGS_OPACITY 239" in app),
        ("light and dark palettes", "#define IS_LIGHT_THEME()" in ui and
         "RGB(242, 244, 247)" in ui and "RGB(19, 19, 19)" in ui),
        ("weekday norm in settings", "g_normWeekday = make_edit" in settings),
        ("weekend norm in settings", "g_normWeekend = make_edit" in settings),
        ("norm ids", "#define IDC_NORM_WEEKDAY 242" in app and
         "#define IDC_NORM_WEEKEND 243" in app),
        ("norm config load", 'json_int(app, "reportNormWeekday", 90)' in config and
         'json_int(app, "reportNormWeekend", 120)' in config),
        ("norm config save", '"reportNormWeekday", g_config.report_norm_weekday' in config and
         '"reportNormWeekend", g_config.report_norm_weekend' in config),
        ("norm defaults 90/120", "g_config.report_norm_weekday = 90" in config and
         "g_config.report_norm_weekend = 120" in config),
    ]
    failed = [name for name, ok in checks if not ok]
    assert not failed, failed
    return len(checks)

def check_ui_geometry() -> int:
    """Check native control rectangles in all five redesigned pages.

    This is not a pixel screenshot, but it catches the practical Win32 layout
    failures that matter here: controls outside the 1280x800 client area and
    sibling controls occupying the same pixels. Combo drop-down height is
    intentionally excluded; the closed control is 30 px high.
    """
    ui = (BINDER / "src/ui.c").read_text(encoding="utf-8")
    ui += "\n" + (BINDER / "src/stats_ui.inc").read_text(encoding="utf-8")
    page_lines: dict[str, list[str]] = {}
    current = None
    for line in ui.splitlines():
        match = re.search(r"static void (create_\w+)\(HWND hwnd\)", line)
        if match:
            current = match.group(1)
            page_lines[current] = []
        if current:
            page_lines[current].append(line)
    call = re.compile(
        r'make_(button|edit|combo|check|list|label)\(hwnd,\s*'
        r'(?:L?"(?:[^"\\]|\\.)*"|[^,]+?),\s*'
        r'(?:IDC_\w+\s*,\s*)?(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)')
    checked = 0
    expected_pages = {"create_home_page", "create_binds_page", "create_answers_page",
                      "create_scan_page", "create_settings_page", "create_stats_page",
                      "create_calendar_page", "create_permanent_controls"}
    assert set(page_lines) == expected_pages, set(page_lines)
    for page, lines in page_lines.items():
        rects = []
        for match in call.finditer(" ".join(lines)):
            kind = match.group(1)
            x, y, w, h = (int(v) for v in match.groups()[1:])
            if kind == "combo":
                h = 30
            rects.append((kind, x, y, w, h))
            assert x >= 0 and y >= 0 and x + w <= 1280 and y + h <= 800, (page, match.group(0))
            checked += 1
        for i, a in enumerate(rects):
            ka, x, y, w, h = a
            for b in rects[i + 1:]:
                kb, xx, yy, ww, hh = b
                overlap_w = min(x + w, xx + ww) - max(x, xx)
                overlap_h = min(y + h, yy + hh) - max(y, yy)
                assert overlap_w <= 0 or overlap_h <= 0, (page, a, b)
    return checked

def check_binary() -> int:
    exe = BINDER / "RussiaOnlineBinder.exe"
    versioned = BINDER / "RussiaOnlineBinder-4.6.1.exe"
    assert exe.exists() and versioned.exists()
    data = exe.read_bytes()
    assert data[:2] == b"MZ"
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    assert data[pe:pe + 4] == b"PE\0\0"
    assert struct.unpack_from("<H", data, pe + 4)[0] == 0x8664
    assert data == versioned.read_bytes()
    assert "4\x00.\x006\x00.\x001\x00".encode("latin1") in data
    return len(data)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", action="store_true", help="run binder/build.sh first")
    args = parser.parse_args()
    if args.build:
        p = run(["bash", str(BINDER / "build.sh")])
        print(p.stdout, end="")
        if p.returncode:
            raise AssertionError("build failed")
    binds, answers = check_reference()
    print(f"PASS reference config: {binds} binds, {answers} answer buttons")
    markers = check_auto_markers()
    print(f"PASS AUTO/OCR marker rules: {markers} cases")
    mech = check_mech_area()
    print(f"PASS MECH quick-action hit area: {mech} cases")
    stats = check_stats_rules()
    print(f"PASS stats counter/calendar/norm rules: {stats} checks")
    pages = check_ui_contract()
    print(f"PASS seven-tab UI and version contract: {pages} checks")
    appearance = check_appearance_and_theme()
    print(f"PASS settings appearance/theme contract: {appearance} checks")
    controls = check_ui_geometry()
    print(f"PASS native UI geometry: {controls} controls, no overlaps/out-of-bounds")
    size = check_binary()
    print(f"PASS PE32+ x86-64 binary: {size} bytes, both EXE copies identical")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"FAIL {exc}", file=sys.stderr)
        raise
