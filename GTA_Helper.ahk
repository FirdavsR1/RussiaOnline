#Requires AutoHotkey v2.0
#SingleInstance Force
Persistent
SendMode "Input"

; title — то, что печатаешь; text — то, что вставляется.
items := [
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

for item in items
    Hotstring(":T*:" . item.trigger, item.text)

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

overlay.SetFont("s8 c94A6BD norm", "Segoe UI")
overlay.Add("Text", "xm y+12 w306 Center", "Ctrl + Alt + H — скрыть / показать")

ShowOverlay() {
    global overlay, overlayVisible
    MonitorGetWorkArea(, &left, &top, &right, &bottom)
    width := 330
    x := right - width - 18
    y := top + 70
    overlay.Show("x" . x . " y" . y . " w" . width . " NoActivate")
    WinSetTransparent(220, "ahk_id " . overlay.Hwnd)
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
A_IconTip := "Russia Online Helper · 11 команд"

ShowOverlay()
