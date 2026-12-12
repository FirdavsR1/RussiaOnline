#Requires AutoHotkey v2.0
#SingleInstance Force
#UseHook true
#MaxThreadsPerHotkey 1
Persistent
SendMode "Event"

chatInputMode := false
reportMode := false
commandRunning := false

; title — то, что печатаешь; text — то, что вставляется.
items := [
    {trigger: "/sl", text: "/speedlimit"},
    {trigger: "!ку", text: "Здравствуйте, сейчас займусь вашим обращением."},
    {trigger: "!нетотв", text: "Не увидел от вас ответа, закрываю обращение."},
    {trigger: "!все", text: "Могу ли ещё чем то помочь?"},
    {trigger: "!суть", text: "Изложите пожалуйста суть проблемы."},
    {trigger: "!необсуж", text: "Не обсуждаем и не оцениваем работу/наказания других администраторов, подобные вопросы необходимо обсудить с тем, кто выдал наказание/следил за ситуацией."},
    {trigger: "!наказан", text: "Игрок был наказан.`nМогу ли ещё чем то помочь?"},
    {trigger: "!жди", text: "Сейчас изучу/уточню информацию и вернусь с ответом, ожидайте."},
    {trigger: "!несогл", text: "Если не согласны с действиями/решениями администрации вы можете оставить жалобу в личном кабинете."},
    {trigger: "!адмоткат", text: "Администрация не предоставляет откаты от своего лица игрокам."},
    {trigger: "!полнсит", text: "Если у вас есть полная фиксация с нарушением - оставьте жалобу в личном кабинете."},
    {trigger: "!преднаруш", text: "Приветствую, Вы нарушаете 1.10 ПГО. К сожалению, если данные действия с Вашей стороны не прекратятся, то я вынужден буду выдать наказание. Настоятельно рекомендую ознакомиться с правилами проекта, спасибо за понимание."}
]

EscapeSend(value) {
    result := ""
    Loop Parse, value {
        switch A_LoopField {
            case "``": result .= "````"
            case "{": result .= "{{}"
            case "}": result .= "{}}"
            case "!": result .= "{!}"
            case "^": result .= "{^}"
            case "+": result .= "{+}"
            case "#": result .= "{#}"
            default: result .= A_LoopField
        }
    }
    return result
}

SendTemplate(text, trigger, *) {
    global chatInputMode
    SendEvent "{BS " . StrLen(trigger) . "}"
    Sleep 15
    if chatInputMode
        text := StrReplace(text, "`n", " ")
    SendEvent EscapeSend(text)
}

for item in items
    Hotstring(":B0*:" . item.trigger, SendTemplate.Bind(item.text, item.trigger))

; Игровые бинды. Чат должен быть закрыт перед нажатием.
SetKeyDelay -1, -1

IsGameActive() {
    return WinActive("ahk_class grcWindow") || WinActive("ahk_exe GTA5.exe") || WinActive("ahk_exe GTA5_Enhanced.exe") || WinActive("ahk_exe PlayGTAV.exe") || WinActive("ahk_exe ragemp_v.exe") || WinActive("ahk_exe RAGEMP.exe")
}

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
    global chatInputMode, reportMode
    chatInputMode := false
    reportMode := false
}

MarkChatInput() {
    global chatInputMode, reportMode, commandRunning
    if (commandRunning || reportMode)
        return
    chatInputMode := true
    SetTimer ClearChatInput, -120000
}

ToggleReportMode() {
    global chatInputMode, reportMode
    if (chatInputMode || IsTextInputActive())
        return
    reportMode := !reportMode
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
overlay.MarginX := 10
overlay.MarginY := 10
overlay.SetFont("s10 c64DFCA bold", "Segoe UI")
overlay.Add("Text", "xm ym w306", "ПОДСКАЗКИ · RUSSIA ONLINE")
overlay.SetFont("s8 c94A6BD norm", "Segoe UI")
overlay.Add("Text", "xm y+3 w306", "Печатай команду — текст вставится сам")

for item in items {
    preview := item.text
    if (StrLen(preview) > 27)
        preview := SubStr(preview, 1, 27) . "…"
    overlay.SetFont("s9 cFFC777 bold", "Segoe UI")
    overlay.Add("Text", "xm y+8 w90", item.trigger)
    overlay.SetFont("s9 cEDF4FF norm", "Segoe UI")
    overlay.Add("Text", "x+6 yp w210", preview)
}

bindHints := [
    {trigger: "Num1", text: "Админ крыша"},
    {trigger: "Num7", text: "SPECOFF"},
    {trigger: "Num8", text: "ESP"},
    {trigger: "Num9", text: "AUTO ESP"},
    {trigger: "Num0", text: "Скрыть / показать подсказки"}
]
overlay.SetFont("s9 c64DFCA bold", "Segoe UI")
overlay.Add("Text", "xm y+12 w306", "БИНДЫ В ИГРЕ")
for bind in bindHints {
    overlay.SetFont("s9 cFFC777 bold", "Segoe UI")
    overlay.Add("Text", "xm y+8 w90", bind.trigger)
    overlay.SetFont("s9 cEDF4FF norm", "Segoe UI")
    overlay.Add("Text", "x+6 yp w210", bind.text)
}

overlay.SetFont("s8 c94A6BD norm", "Segoe UI")
overlay.Add("Text", "xm y+12 w306 Center", "T — чат · 4 — обращения: Num отключены")
overlay.Add("Text", "xm y+3 w306 Center", "Ctrl + Alt + H — подсказки вкл/выкл")

ShowOverlay() {
    global overlay, overlayVisible
    MonitorGetWorkArea(, &left, &top, &right, &bottom)
    width := 330
    x := right - width - 18
    y := top + 70
    overlay.Show("x" . x . " y" . y . " w" . width . " NoActivate")
    WinSetTransparent(51, "ahk_id " . overlay.Hwnd)  ; 20% видимости
    WinSetExStyle("+0x20", "ahk_id " . overlay.Hwnd)  ; клики проходят сквозь панель
    overlayVisible := true
}

ToggleOverlay(*) {
    global overlay, overlayVisible
    if overlayVisible {
        overlay.Hide()
        overlayVisible := false
    } else {
        ShowOverlay()
    }
}

^!h::ToggleOverlay()
A_TrayMenu.Add("Подсказки вкл/выкл", ToggleOverlay)
A_IconTip := "Russia Online Helper · 12 команд + бинды"

ShowOverlay()
