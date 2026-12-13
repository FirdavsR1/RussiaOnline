#Requires AutoHotkey v2.0
#SingleInstance Force
#UseHook true
#MaxThreadsPerHotkey 1
Persistent
SendMode "Event"

helperVersion := "2.16"
chatInputMode := false
reportMode := false
commandRunning := false
cursorFree := false
gameWasSeen := false
gameMissingChecks := 0
overlayVisible := false
overlayUserHidden := false

; trigger — то, что печатаешь; text — то, что вставляется.
; Для каждого сокращения дополнительно создаётся вариант для EN-раскладки:
; например, русские физические клавиши ку в EN дают re.
items := [
    {trigger: "ку", text: "Здравствуйте, сейчас займусь вашим обращением."},
    {trigger: "все", text: "Не увидел от вас ответа, закрываю обращение."},
    {trigger: "могу", text: "Могу ли ещё чем то помочь?"},
    {trigger: "мог", text: "Могу ли ещё чем то помочь?"},
    {trigger: "суть", text: "Изложите пожалуйста суть проблемы."},
    {trigger: "необсуж", text: "Не обсуждаем и не оцениваем работу/наказания других администраторов, подобные вопросы необходимо обсудить с тем, кто выдал наказание/следил за ситуацией."},
    {trigger: "откинут", text: "Игрок был наказан.`nМогу ли ещё чем то помочь?"},
    {trigger: "жди", text: "Сейчас изучу/уточню информацию и вернусь с ответом, ожидайте."},
    {trigger: "уточню", text: "Сейчас изучу/уточню информацию и вернусь с ответом, ожидайте."},
    {trigger: "несог", text: "Если не согласны с действиями/решениями администрации вы можете оставить жалобу в личном кабинете."},
    {trigger: "динах", text: "Если не согласны с действиями/решениями администрации вы можете оставить жалобу в личном кабинете."},
    {trigger: "адмот", text: "Администрация не предоставляет откаты от своего лица игрокам."},
    {trigger: "адфикс", text: "Администрация не предоставляет откаты от своего лица игрокам."},
    {trigger: "полсит", text: "Если у вас есть полная фиксация с нарушением - оставьте жалобу в личном кабинете."},
    {trigger: "налк", text: "Если у вас есть полная фиксация с нарушением - оставьте жалобу в личном кабинете."}
]

; Перевод сокращения по физическим клавишам ЙЦУКЕН -> QWERTY.
; Поэтому ку и re вызывают один и тот же ответ.
MakeEnTrigger(trigger) {
    aliases := Map(
        "й", "q", "ц", "w", "у", "e", "к", "r", "е", "t", "н", "y", "г", "u",
        "ш", "i", "щ", "o", "з", "p", "х", "[", "ъ", "]", "ф", "a", "ы", "s",
        "в", "d", "а", "f", "п", "g", "р", "h", "о", "j", "л", "k", "д", "l",
        "ж", ";", "э", "'", "я", "z", "ч", "x", "с", "c", "м", "v", "и", "b",
        "т", "n", "ь", "m", "б", ",", "ю", "."
    )
    for ru, en in aliases
        trigger := StrReplace(trigger, ru, en)
    return trigger
}

PasteTemplate(text, trigger, *) {
    savedClipboard := ClipboardAll()

    ; Сначала готовим чистый текстовый буфер, затем удаляем сокращение.
    A_Clipboard := ""
    Sleep 30
    A_Clipboard := text
    if !ClipWait(1) {
        A_Clipboard := savedClipboard
        return
    }

    SendEvent "{BS " . StrLen(trigger) . "}"
    Sleep 20
    SendEvent "^v"
    Sleep 200
    A_Clipboard := savedClipboard
}

; Игровые бинды. Чат должен быть закрыт перед нажатием.
SetKeyDelay -1, -1

IsGameActive() {
    return WinActive("ahk_class grcWindow") || WinActive("ahk_exe GTA5.exe") || WinActive("ahk_exe GTA5_Enhanced.exe") || WinActive("ahk_exe PlayGTAV.exe") || WinActive("ahk_exe ragemp_v.exe") || WinActive("ahk_exe RAGEMP.exe")
}

IsGameRunning() {
    return WinExist("ahk_class grcWindow")
        || ProcessExist("GTA5.exe")
        || ProcessExist("GTA5_Enhanced.exe")
        || ProcessExist("PlayGTAV.exe")
        || ProcessExist("ragemp_v.exe")
        || ProcessExist("RAGEMP.exe")
}

; Если помощник запущен до игры, он сначала ждёт появления GTA.
; После первого обнаружения игры три проверки без GTA означают выход.
WatchGTA(*) {
    global gameWasSeen, gameMissingChecks

    if IsGameRunning() {
        gameWasSeen := true
        gameMissingChecks := 0
        return
    }

    if !gameWasSeen
        return

    gameMissingChecks += 1
    if (gameMissingChecks >= 3)
        ExitApp
}

IsReportInputActive(*) {
    global reportMode, cursorFree
    return reportMode && !cursorFree && IsGameActive()
}

HotIf IsReportInputActive
for item in items {
    ; Нужен только пробел после сокращения: "ку ", "откинут ".
    ; Без ? замена не срабатывает внутри обычных слов.
    ; * — сразу после пробела, Z — сброс распознавателя после вставки.
    triggerWithSpace := item.trigger . " "
    Hotstring(":ZB0*:" . triggerWithSpace, PasteTemplate.Bind(item.text, triggerWithSpace))

    enTrigger := MakeEnTrigger(item.trigger)
    if (enTrigger != item.trigger) {
        enTriggerWithSpace := enTrigger . " "
        Hotstring(":ZB0*:" . enTriggerWithSpace, PasteTemplate.Bind(item.text, enTriggerWithSpace))
    }
}
HotIf

SendChatCommand(command) {
    SendEvent "{t}"
    Sleep 150
    SendEvent command
    Sleep 20
    SendEvent "{Enter}"
}

IsTextInputActive() {
    try {
        if CaretGetPos(&caretX, &caretY)
            return true
    }
    try {
        focused := ControlGetFocus("A")
        if (focused ~= "i)(Edit|RichEdit|Scintilla)")
            return true
    } catch {
        return false
    }
    return false
}

ShowBlockedTip(message) {
    ToolTip message
    SetTimer HideToolTip, -1200
}

HideToolTip() {
    ToolTip
}

ClearChatInput() {
    global chatInputMode
    chatInputMode := false
}

ClearAllModes() {
    global chatInputMode, reportMode, cursorFree
    chatInputMode := false
    reportMode := false
    cursorFree := false
    Hotstring("Reset")
}

MarkChatInput() {
    global chatInputMode, reportMode, commandRunning
    if (commandRunning || reportMode)
        return
    chatInputMode := true
    SetTimer ClearChatInput, -120000
}

ToggleCursorFree(*) {
    global cursorFree, chatInputMode, reportMode
    ; Во время ввода текста та же клавиша является обычным символом ё/`.
    if (chatInputMode || reportMode)
        return
    cursorFree := !cursorFree
    Hotstring("Reset")
}

ToggleReportMode() {
    global chatInputMode, reportMode, cursorFree
    if (chatInputMode || IsTextInputActive())
        return
    if (cursorFree) {
        ShowBlockedTip("Свободный курсор: сначала нажми ё")
        return
    }
    reportMode := !reportMode
    Hotstring("Reset")
}

RunGuarded(command) {
    global chatInputMode, reportMode, commandRunning
    if reportMode {
        ShowBlockedTip("В обращениях Num-бинды отключены")
        return
    }
    if chatInputMode {
        ShowBlockedTip("Чат открыт — Num-бинды отключены")
        return
    }
    if IsTextInputActive() {
        ShowBlockedTip("Активно поле ввода — Num-бинды отключены")
        return
    }
    commandRunning := true
    chatInputMode := true
    SendChatCommand(command)
    chatInputMode := false
    commandRunning := false
    SetTimer ClearChatInput, 0
}

ToggleOverlayGuarded() {
    global chatInputMode, reportMode
    if (chatInputMode || reportMode || IsTextInputActive()) {
        ShowBlockedTip("Подсказки: Ctrl + Alt + H")
        return
    }
    ToggleOverlay()
}

#HotIf IsGameActive()
~t::MarkChatInput()
~Enter::ClearChatInput()
~4::ToggleReportMode()
~F2::ToggleReportMode()
~Escape::ClearAllModes()
~LButton::Hotstring("Reset")
~SC029::ToggleCursorFree()

Numpad1::RunGuarded("/ctp 2578 -2025 113")
NumpadEnd::RunGuarded("/ctp 2578 -2025 113")

Numpad7::RunGuarded("/specoff")
NumpadHome::RunGuarded("/specoff")

Numpad8::RunGuarded("/esp 3")
NumpadUp::RunGuarded("/esp 3")

Numpad9::RunGuarded("/dl")
NumpadPgUp::RunGuarded("/dl")

Numpad0::ToggleOverlayGuarded()
NumpadIns::ToggleOverlayGuarded()
#HotIf

; Полупрозрачная панель подсказок справа.
overlay := Gui("+AlwaysOnTop +ToolWindow -Caption +E0x08000000", "Russia Online Helper")
overlay.BackColor := "10151D"
overlay.MarginX := 8
overlay.MarginY := 8
overlay.SetFont("s8 c64DFCA bold", "Segoe UI")
overlay.Add("Text", "xm ym w280", "ПОДСКАЗКИ · RUSSIA ONLINE · v" . helperVersion)
overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
overlay.Add("Text", "xm y+2 w280", "Клик в ответ: ку / re · RU/EN")
overlay.Add("Text", "xm y+2 w280", "Пробел нужен только после сокращения")

overlay.SetFont("s8 cFFC777 bold", "Segoe UI")
statusMode := overlay.Add("Text", "xm y+5 w280", "РЕЖИМ: —")
overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
statusNum := overlay.Add("Text", "xm y+3 w280", "● NUM: —")
statusTemplates := overlay.Add("Text", "xm y+2 w280", "● Шаблоны: —")

for item in items {
    preview := item.text
    if (StrLen(preview) > 27)
        preview := SubStr(preview, 1, 27) . "…"
    overlay.SetFont("s8 cFFC777 bold", "Segoe UI")
    overlay.Add("Text", "xm y+6 w82", item.trigger)
    overlay.SetFont("s8 cEDF4FF norm", "Segoe UI")
    overlay.Add("Text", "x+4 yp w194", preview)
}

bindHints := [
    {trigger: "Num1", text: "Админ крыша"},
    {trigger: "Num7", text: "SPECOFF"},
    {trigger: "Num8", text: "ESP"},
    {trigger: "Num9", text: "AUTO ESP"},
    {trigger: "Num0", text: "Скрыть / показать подсказки"}
]
overlay.SetFont("s8 c64DFCA bold", "Segoe UI")
overlay.Add("Text", "xm y+9 w280", "БИНДЫ В ИГРЕ")
for bind in bindHints {
    overlay.SetFont("s8 cFFC777 bold", "Segoe UI")
    overlay.Add("Text", "xm y+6 w82", bind.trigger)
    overlay.SetFont("s8 cEDF4FF norm", "Segoe UI")
    overlay.Add("Text", "x+4 yp w194", bind.text)
}

overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
overlay.Add("Text", "xm y+9 w280 Center", "T — чат · 4 — обращения: Num отключены")
overlay.Add("Text", "xm y+2 w280 Center", "ё — курсор: в этом режиме 4 не работает")
overlay.Add("Text", "xm y+2 w280 Center", "Ctrl + Alt + H — подсказки · выход вместе с GTA")

CloseOldCopies() {
    currentPid := DllCall("GetCurrentProcessId", "UInt")
    DetectHiddenWindows true
    for hwnd in WinGetList("ahk_class AutoHotkey") {
        try {
            pid := WinGetPID("ahk_id " . hwnd)
            title := WinGetTitle("ahk_id " . hwnd)
            if (pid != currentPid && InStr(title, "GTA_Helper"))
                ProcessClose pid
        }
    }
    DetectHiddenWindows false
}

ShowOverlay() {
    global overlay, overlayVisible, overlayUserHidden

    ; Панель существует только в активном окне GTA.
    if (overlayUserHidden || !IsGameActive()) {
        overlay.Hide()
        overlayVisible := false
        return
    }

    MonitorGetWorkArea(, &left, &top, &right, &bottom)
    width := 300
    x := right - width - 18
    overlay.Show("x" . x . " y" . (top + 70) . " w" . width . " NoActivate")
    overlay.GetPos(, , , &height)
    overlay.Move(x, bottom - height - 18)
    WinSetTransparent(115, "ahk_id " . overlay.Hwnd)  ; 45% видимости
    WinSetExStyle("+0x20", "ahk_id " . overlay.Hwnd)  ; клики проходят сквозь панель
    overlayVisible := true
}

ToggleOverlay(*) {
    global overlay, overlayVisible, overlayUserHidden

    if !IsGameActive() {
        if overlayVisible {
            overlay.Hide()
            overlayVisible := false
        }
        return
    }

    if overlayVisible {
        overlay.Hide()
        overlayVisible := false
        overlayUserHidden := true
    } else {
        overlayUserHidden := false
        ShowOverlay()
    }
}

RefreshOverlay(*) {
    global statusMode, statusNum, statusTemplates, chatInputMode, reportMode, cursorFree
    global overlay, overlayVisible, overlayUserHidden
    inGame := IsGameActive()

    ; Автоматически показываем в игре и прячем на рабочем столе.
    if (!inGame) {
        if (overlayVisible) {
            overlay.Hide()
            overlayVisible := false
        }
    } else if (!overlayVisible && !overlayUserHidden) {
        ShowOverlay()
    }

    typing := IsTextInputActive()

    if (reportMode && inGame)
        mode := "ОБРАЩЕНИЯ"
    else if (chatInputMode && inGame)
        mode := "ЧАТ"
    else if (cursorFree && inGame)
        mode := "ИГРА · КУРСОР"
    else if inGame
        mode := "ИГРА"
    else
        mode := "ВНЕ ИГРЫ"
    statusMode.Text := "РЕЖИМ: " . mode

    if !inGame {
        statusNum.Text := "● NUM: вне игры"
        statusNum.Opt("c94A6BD")
    } else if (chatInputMode || reportMode || typing) {
        statusNum.Text := "● NUM: заблокированы"
        statusNum.Opt("cFF9EAE")
    } else {
        statusNum.Text := "● NUM: активны"
        statusNum.Opt("c91E7AD")
    }

    if (reportMode && inGame) {
        statusTemplates.Text := "● Шаблоны: активны"
        statusTemplates.Opt("c91E7AD")
    } else {
        statusTemplates.Text := "● Шаблоны: только в обращениях"
        statusTemplates.Opt("c94A6BD")
    }
}

^!h::ToggleOverlay()
A_TrayMenu.Add("Подсказки вкл/выкл", ToggleOverlay)
A_IconTip := "Russia Online Helper v" . helperVersion

CloseOldCopies()
RefreshOverlay()
SetTimer RefreshOverlay, 250
WatchGTA()
SetTimer WatchGTA, 1000
TrayTip("GTA Helper v" . helperVersion . " запущен", A_ScriptFullPath, 1)
