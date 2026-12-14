#Requires AutoHotkey v2.0
#SingleInstance Force
#UseHook true
#MaxThreadsPerHotkey 1
Persistent
SendMode "Event"

; Russia Online Helper 2.18.1
helperVersion := "2.18.1"
; Свои SendEvent не должны запускать собственные горячие клавиши и сокращения.
A_SendLevel := 0

chatInputMode := false
reportMode := false
commandRunning := false
cursorFree := false
pasteBusy := false
editorOpen := false
editorDirty := false
gameWasSeen := false
gameMissingChecks := 0
overlayVisible := false
overlayUserHidden := false
chatCapture := 0
configLoadWarning := ""
config := 0
configPath := A_AppData . "\RussiaOnline\GTA_Helper.ini"

overlay := 0
statusMode := 0
statusNum := 0
statusTemplates := 0

editorGui := 0
editorTabs := 0
editorLoading := false
currentTemplate := 0
currentBind := 0
currentAnswer := 0
templateLV := 0
bindLV := 0
answerLV := 0
templateControls := {}
bindControls := {}
answerControls := {}
settingsControls := {}

reportButtonGuis := []
reportButtonsVisible := false
reportButtonsSuppressed := false
reportLayoutMode := false
reportLayoutSignature := ""
layoutToolbar := 0
layoutDrag := 0
lastPasteTick := 0
lastPasteId := ""

DefaultConfig() {
    cfg := {
        version: "2.18.1",
        settings: {
            editorKey: "^!e",
            overlayKey: "^!h",
            overlayGameKey: "Numpad0",
            overlayGameKeyAlt: "NumpadIns",
            reportKey: "4",
            reportKeyAlt: "F2",
            cursorKey: "SC029",
            cursorKeyAlt: "NumpadDiv",
            chatKey: "t",
            submitKey: "Enter",
            chatOpenDelay: 150,
            commandDelay: 180,
            pasteDelay: 200,
            repeatGuard: 600,
            restoreClipboard: 1,
            showHints: 1,
            reportOpacity: 235,
            reportScale: 100,
            reportAutoSend: 0,
            reportHints: 1
        },
        templates: [],
        binds: [],
        answers: []
    }

    templateDefaults := [
        ["ку", "Здравствуйте! Сейчас я займусь вашим обращением."],
        ["все", "Я не увидел от вас ответа, поэтому закрываю обращение."],
        ["могу", "Могу ли я помочь вам ещё чем-нибудь?"],
        ["суть", "Опишите, пожалуйста, суть вашей проблемы."],
        ["необсуж", "Мы не обсуждаем и не оцениваем работу или наказания других администраторов. Такие вопросы нужно обсудить с тем, кто выдал наказание или следил за ситуацией."],
        ["откинут", "Игрок был наказан.`nМогу ли я помочь вам ещё чем-нибудь?"],
        ["жди", "Сейчас я уточню информацию и вернусь к вам с ответом. Пожалуйста, ожидайте."],
        ["несог", "Если вы не согласны с действиями или решениями администрации, то можете оставить жалобу в личном кабинете."],
        ["адмот", "Администрация не делает игрокам откаты от своего имени."],
        ["полсит", "Если у вас есть полная фиксация нарушения, оставьте жалобу в личном кабинете."]
    ]
    answerNames := [
        "Приветствие",
        "Нет ответа",
        "Чем помочь?",
        "Суть проблемы",
        "Не обсуждаем",
        "Откат",
        "Уточню",
        "Несогласие",
        "Админ-откат",
        "Полная фиксация"
    ]

    for i, pair in templateDefaults {
        cfg.templates.Push({
            trigger: pair[1],
            text: pair[2],
            context: "reports",
            spaceBefore: 0,
            spaceAfter: 0,
            eraseTrigger: 1,
            layoutVariants: 1,
            enabled: 1
        })
        cfg.answers.Push({
            name: answerNames[i],
            text: pair[2],
            zone: 0,
            spaceBefore: 0,
            spaceAfter: 0,
            enabled: 1,
            custom: 0,
            x: 0,
            y: 0,
            w: 240,
            h: 52
        })
    }

    bindDefaults := [
        ["Админ крыша · Num1", "Numpad1", "/ctp 2578 -2025 113"],
        ["Админ крыша · NumEnd", "NumpadEnd", "/ctp 2578 -2025 113"],
        ["SPECOFF · Num7", "Numpad7", "/specoff"],
        ["SPECOFF · NumHome", "NumpadHome", "/specoff"],
        ["ESP · Num8", "Numpad8", "/esp 3"],
        ["ESP · NumUp", "NumpadUp", "/esp 3"],
        ["AUTO ESP · Num9", "Numpad9", "/dl"],
        ["AUTO ESP · NumPgUp", "NumpadPgUp", "/dl"]
    ]
    for def in bindDefaults {
        cfg.binds.Push({
            name: def[1],
            type: "command",
            hotkey: def[2],
            chatCommand: "",
            triggers: "",
            value: def[3],
            openChat: 1,
            sendEnter: 1,
            spaceBefore: 0,
            spaceAfter: 0,
            layoutVariants: 1,
            enabled: 1
        })
    }
    return cfg
}

CloneConfig(cfg) {
    ; Сохранение всегда работает с текущим объектом; функция оставлена для
    ; безопасной миграции и импорта.
    return cfg
}

ToInt(value, fallback := 0) {
    try {
        return Integer(value)
    } catch {
        return fallback
    }
}

ClampInt(value, low, high) {
    value := ToInt(value, low)
    if (value < low)
        return low
    if (value > high)
        return high
    return value
}

NormalizeSpaceCount(value) {
    return ClampInt(value, 0, 20)
}

MakeSpaces(count) {
    result := ""
    loop NormalizeSpaceCount(count)
        result .= " "
    return result
}

EncodeValue(value) {
    value := String(value)
    value := StrReplace(value, "\", "\\")
    value := StrReplace(value, "`r`n", "\n")
    value := StrReplace(value, "`r", "\n")
    value := StrReplace(value, "`n", "\n")
    value := StrReplace(value, "`t", "\t")
    return value
}

DecodeValue(value) {
    value := String(value)
    result := ""
    i := 1
    length := StrLen(value)
    while (i <= length) {
        char := SubStr(value, i, 1)
        if (char = "\" && i < length) {
            next := SubStr(value, i + 1, 1)
            if (next = "n") {
                result .= "`n"
                i += 2
                continue
            }
            if (next = "r") {
                result .= "`r"
                i += 2
                continue
            }
            if (next = "t") {
                result .= "`t"
                i += 2
                continue
            }
            if (next = "\") {
                result .= "\"
                i += 2
                continue
            }
        }
        result .= char
        i += 1
    }
    return result
}

ReadConfigValue(section, key, fallback := "") {
    global configPath
    try {
        return IniRead(configPath, section, key, fallback)
    } catch {
        return fallback
    }
}

ReadConfigInt(section, key, fallback := 0) {
    return ToInt(ReadConfigValue(section, key, fallback), fallback)
}

LoadConfig() {
    global configPath, configLoadWarning
    cfg := DefaultConfig()
    if !FileExist(configPath)
        return cfg

    try {
        s := cfg.settings
        s.editorKey := NormalizeHotkey(ReadConfigValue("General", "EditorKey", s.editorKey))
        s.overlayKey := NormalizeHotkey(ReadConfigValue("General", "OverlayKey", s.overlayKey))
        s.overlayGameKey := NormalizeHotkey(ReadConfigValue("General", "OverlayGameKey", s.overlayGameKey))
        s.overlayGameKeyAlt := NormalizeHotkey(ReadConfigValue("General", "OverlayGameKeyAlt", s.overlayGameKeyAlt))
        s.reportKey := NormalizeHotkey(ReadConfigValue("General", "ReportKey", s.reportKey))
        s.reportKeyAlt := NormalizeHotkey(ReadConfigValue("General", "ReportKeyAlt", s.reportKeyAlt))
        s.cursorKey := NormalizeHotkey(ReadConfigValue("General", "CursorKey", s.cursorKey))
        s.cursorKeyAlt := NormalizeHotkey(ReadConfigValue("General", "CursorKeyAlt", s.cursorKeyAlt))
        s.chatKey := NormalizeHotkey(ReadConfigValue("General", "ChatKey", s.chatKey))
        s.submitKey := NormalizeHotkey(ReadConfigValue("General", "SubmitKey", s.submitKey))
        s.chatOpenDelay := ClampInt(ReadConfigInt("General", "ChatOpenDelay", s.chatOpenDelay), 30, 2000)
        s.commandDelay := ClampInt(ReadConfigInt("General", "CommandDelay", s.commandDelay), 0, 3000)
        s.pasteDelay := ClampInt(ReadConfigInt("General", "PasteDelay", s.pasteDelay), 50, 2000)
        s.repeatGuard := ClampInt(ReadConfigInt("General", "RepeatGuard", s.repeatGuard), 0, 3000)
        s.restoreClipboard := ReadConfigInt("General", "RestoreClipboard", s.restoreClipboard) ? 1 : 0
        s.showHints := ReadConfigInt("General", "ShowHints", s.showHints) ? 1 : 0
        s.reportOpacity := ClampInt(ReadConfigInt("General", "ReportOpacity", s.reportOpacity), 120, 255)
        s.reportScale := ClampInt(ReadConfigInt("General", "ReportScale", s.reportScale), 80, 140)
        s.reportAutoSend := ReadConfigInt("General", "ReportAutoSend", s.reportAutoSend) ? 1 : 0
        s.reportHints := ReadConfigInt("General", "ReportHints", s.reportHints) ? 1 : 0
    } catch as err {
        configLoadWarning := "Не удалось прочитать часть настроек: " . err.Message
    }

    try {
        count := ReadConfigInt("Templates", "Count", -1)
        if (count >= 0) {
            cfg.templates := []
            loop count {
                i := A_Index
                trigger := DecodeValue(ReadConfigValue("Templates", i . "_Trigger", ""))
                text := DecodeValue(ReadConfigValue("Templates", i . "_Text", ""))
                if (trigger = "" || text = "")
                    continue
                cfg.templates.Push({
                    trigger: trigger,
                    text: text,
                    context: ReadConfigValue("Templates", i . "_Context", "reports"),
                    spaceBefore: NormalizeSpaceCount(ReadConfigInt("Templates", i . "_SpaceBefore", 0)),
                    spaceAfter: NormalizeSpaceCount(ReadConfigInt("Templates", i . "_SpaceAfter", 0)),
                    eraseTrigger: ReadConfigInt("Templates", i . "_EraseTrigger", 1) ? 1 : 0,
                    layoutVariants: ReadConfigInt("Templates", i . "_LayoutVariants", 1) ? 1 : 0,
                    enabled: ReadConfigInt("Templates", i . "_Enabled", 1) ? 1 : 0
                })
            }
        }
    } catch as err {
        configLoadWarning := "Не удалось прочитать сокращения: " . err.Message
    }

    try {
        count := ReadConfigInt("Binds", "Count", -1)
        if (count >= 0) {
            cfg.binds := []
            loop count {
                i := A_Index
                value := DecodeValue(ReadConfigValue("Binds", i . "_Value", ""))
                name := DecodeValue(ReadConfigValue("Binds", i . "_Name", ""))
                if (value = "")
                    continue
                cfg.binds.Push({
                    name: name != "" ? name : "Бинд " . i,
                    type: ReadConfigValue("Binds", i . "_Type", "command"),
                    hotkey: NormalizeHotkey(ReadConfigValue("Binds", i . "_Hotkey", "")),
                    chatCommand: Trim(ReadConfigValue("Binds", i . "_ChatCommand", "")),
                    triggers: DecodeValue(ReadConfigValue("Binds", i . "_Triggers", "")),
                    value: value,
                    openChat: ReadConfigInt("Binds", i . "_OpenChat", 1) ? 1 : 0,
                    sendEnter: ReadConfigInt("Binds", i . "_SendEnter", 1) ? 1 : 0,
                    spaceBefore: NormalizeSpaceCount(ReadConfigInt("Binds", i . "_SpaceBefore", 0)),
                    spaceAfter: NormalizeSpaceCount(ReadConfigInt("Binds", i . "_SpaceAfter", 0)),
                    layoutVariants: ReadConfigInt("Binds", i . "_LayoutVariants", 1) ? 1 : 0,
                    enabled: ReadConfigInt("Binds", i . "_Enabled", 1) ? 1 : 0
                })
            }
        }
    } catch as err {
        configLoadWarning := "Не удалось прочитать бинды: " . err.Message
    }

    try {
        count := ReadConfigInt("Answers", "Count", -1)
        if (count >= 0) {
            cfg.answers := []
            loop count {
                i := A_Index
                text := DecodeValue(ReadConfigValue("Answers", i . "_Text", ""))
                if (text = "")
                    continue
                cfg.answers.Push({
                    name: DecodeValue(ReadConfigValue("Answers", i . "_Name", "Ответ " . i)),
                    text: text,
                    zone: ClampInt(ReadConfigInt("Answers", i . "_Zone", 0), 0, 2),
                    spaceBefore: NormalizeSpaceCount(ReadConfigInt("Answers", i . "_SpaceBefore", 0)),
                    spaceAfter: NormalizeSpaceCount(ReadConfigInt("Answers", i . "_SpaceAfter", 0)),
                    enabled: ReadConfigInt("Answers", i . "_Enabled", 1) ? 1 : 0,
                    custom: ReadConfigInt("Answers", i . "_Custom", 0) ? 1 : 0,
                    x: ReadConfigInt("Answers", i . "_X", 0),
                    y: ReadConfigInt("Answers", i . "_Y", 0),
                    w: ClampInt(ReadConfigInt("Answers", i . "_W", 240), 80, 1600),
                    h: ClampInt(ReadConfigInt("Answers", i . "_H", 52), 30, 400)
                })
            }
        }
    } catch as err {
        configLoadWarning := "Не удалось прочитать кнопки обращений: " . err.Message
    }
    return cfg
}

NormalizeConfig(cfg) {
    if !IsObject(cfg)
        return DefaultConfig()
    if !cfg.HasOwnProp("settings")
        cfg.settings := DefaultConfig().settings
    if !cfg.HasOwnProp("templates") || !IsObject(cfg.templates)
        cfg.templates := []
    if !cfg.HasOwnProp("binds") || !IsObject(cfg.binds)
        cfg.binds := []
    if !cfg.HasOwnProp("answers") || !IsObject(cfg.answers)
        cfg.answers := []
    return cfg
}

SaveConfig(cfg) {
    global configPath, helperVersion
    cfg := NormalizeConfig(cfg)
    SplitPath(configPath, , &directory)
    if (directory != "")
        DirCreate(directory)
    if FileExist(configPath) {
        try FileCopy(configPath, configPath . ".bak", 1)
    }

    s := cfg.settings
    IniWrite(helperVersion, configPath, "General", "Version")
    IniWrite(EncodeValue(s.editorKey), configPath, "General", "EditorKey")
    IniWrite(EncodeValue(s.overlayKey), configPath, "General", "OverlayKey")
    IniWrite(EncodeValue(s.overlayGameKey), configPath, "General", "OverlayGameKey")
    IniWrite(EncodeValue(s.overlayGameKeyAlt), configPath, "General", "OverlayGameKeyAlt")
    IniWrite(EncodeValue(s.reportKey), configPath, "General", "ReportKey")
    IniWrite(EncodeValue(s.reportKeyAlt), configPath, "General", "ReportKeyAlt")
    IniWrite(EncodeValue(s.cursorKey), configPath, "General", "CursorKey")
    IniWrite(EncodeValue(s.cursorKeyAlt), configPath, "General", "CursorKeyAlt")
    IniWrite(EncodeValue(s.chatKey), configPath, "General", "ChatKey")
    IniWrite(EncodeValue(s.submitKey), configPath, "General", "SubmitKey")
    IniWrite(s.chatOpenDelay, configPath, "General", "ChatOpenDelay")
    IniWrite(s.commandDelay, configPath, "General", "CommandDelay")
    IniWrite(s.pasteDelay, configPath, "General", "PasteDelay")
    IniWrite(s.repeatGuard, configPath, "General", "RepeatGuard")
    IniWrite(s.restoreClipboard, configPath, "General", "RestoreClipboard")
    IniWrite(s.showHints, configPath, "General", "ShowHints")
    IniWrite(s.reportOpacity, configPath, "General", "ReportOpacity")
    IniWrite(s.reportScale, configPath, "General", "ReportScale")
    IniWrite(s.reportAutoSend, configPath, "General", "ReportAutoSend")
    IniWrite(s.reportHints, configPath, "General", "ReportHints")

    try IniDelete(configPath, "Templates")
    IniWrite(cfg.templates.Length, configPath, "Templates", "Count")
    for i, item in cfg.templates {
        IniWrite(EncodeValue(item.trigger), configPath, "Templates", i . "_Trigger")
        IniWrite(EncodeValue(item.text), configPath, "Templates", i . "_Text")
        IniWrite(EncodeValue(item.context), configPath, "Templates", i . "_Context")
        IniWrite(item.spaceBefore, configPath, "Templates", i . "_SpaceBefore")
        IniWrite(item.spaceAfter, configPath, "Templates", i . "_SpaceAfter")
        IniWrite(item.eraseTrigger, configPath, "Templates", i . "_EraseTrigger")
        IniWrite(item.layoutVariants, configPath, "Templates", i . "_LayoutVariants")
        IniWrite(item.enabled, configPath, "Templates", i . "_Enabled")
    }

    try IniDelete(configPath, "Binds")
    IniWrite(cfg.binds.Length, configPath, "Binds", "Count")
    for i, bind in cfg.binds {
        IniWrite(EncodeValue(bind.name), configPath, "Binds", i . "_Name")
        IniWrite(EncodeValue(bind.type), configPath, "Binds", i . "_Type")
        IniWrite(EncodeValue(bind.hotkey), configPath, "Binds", i . "_Hotkey")
        IniWrite(EncodeValue(bind.chatCommand), configPath, "Binds", i . "_ChatCommand")
        IniWrite(EncodeValue(bind.triggers), configPath, "Binds", i . "_Triggers")
        IniWrite(EncodeValue(bind.value), configPath, "Binds", i . "_Value")
        IniWrite(bind.openChat, configPath, "Binds", i . "_OpenChat")
        IniWrite(bind.sendEnter, configPath, "Binds", i . "_SendEnter")
        IniWrite(bind.spaceBefore, configPath, "Binds", i . "_SpaceBefore")
        IniWrite(bind.spaceAfter, configPath, "Binds", i . "_SpaceAfter")
        IniWrite(bind.layoutVariants, configPath, "Binds", i . "_LayoutVariants")
        IniWrite(bind.enabled, configPath, "Binds", i . "_Enabled")
    }

    try IniDelete(configPath, "Answers")
    IniWrite(cfg.answers.Length, configPath, "Answers", "Count")
    for i, answer in cfg.answers {
        IniWrite(EncodeValue(answer.name), configPath, "Answers", i . "_Name")
        IniWrite(EncodeValue(answer.text), configPath, "Answers", i . "_Text")
        IniWrite(answer.zone, configPath, "Answers", i . "_Zone")
        IniWrite(answer.spaceBefore, configPath, "Answers", i . "_SpaceBefore")
        IniWrite(answer.spaceAfter, configPath, "Answers", i . "_SpaceAfter")
        IniWrite(answer.enabled, configPath, "Answers", i . "_Enabled")
        IniWrite(answer.custom, configPath, "Answers", i . "_Custom")
        IniWrite(answer.x, configPath, "Answers", i . "_X")
        IniWrite(answer.y, configPath, "Answers", i . "_Y")
        IniWrite(answer.w, configPath, "Answers", i . "_W")
        IniWrite(answer.h, configPath, "Answers", i . "_H")
    }
}

NormalizeHotkey(key) {
    key := Trim(String(key))
    key := StrReplace(key, " ", "")
    while (key != "" && InStr("~*$", SubStr(key, 1, 1)))
        key := SubStr(key, 2)
    return key
}

HotkeyModifiers(key) {
    modifiers := ""
    Loop Parse, key {
        char := A_LoopField
        if (char = "^" || char = "!" || char = "+" || char = "#")
            modifiers .= char
        else
            break
    }
    return modifiers
}

HotkeyBase(key) {
    key := NormalizeHotkey(key)
    while (key != "" && InStr("^!+#", SubStr(key, 1, 1)))
        key := SubStr(key, 2)
    return key
}

IsKnownKeyName(key) {
    if (key = "")
        return false
    if (StrLen(key) = 1)
        return true
    if RegExMatch(key, "i)^(SC[0-9A-F]{3}|vk[0-9A-F]+)$")
        return true
    if RegExMatch(key, "i)^F([1-9]|1[0-9]|2[0-4])$")
        return true
    if RegExMatch(key, "i)^Numpad([0-9]|Dot|Del|Enter|Add|Sub|Mult|Div|Ins|End|Down|PgDn|Left|Clear|Right|Home|Up|PgUp)$")
        return true
    known := [
        "Enter", "Escape", "Esc", "Space", "Tab", "Backspace", "BS",
        "Delete", "Del", "Insert", "Ins", "Home", "End", "PgUp", "PgDn",
        "Up", "Down", "Left", "Right", "PrintScreen", "Pause", "CapsLock",
        "NumLock", "ScrollLock", "AppsKey", "LWin", "RWin", "LControl",
        "RControl", "LShift", "RShift", "LAlt", "RAlt", "Browser_Back",
        "Browser_Forward", "Browser_Refresh", "Volume_Mute", "Volume_Down",
        "Volume_Up", "Media_Next", "Media_Prev", "Media_Stop", "Media_Play_Pause",
        "LButton", "RButton", "MButton", "XButton1", "XButton2", "WheelUp",
        "WheelDown", "WheelLeft", "WheelRight"
    ]
    for name in known {
        if (key = name)
            return true
    }
    return false
}

IsValidHotkey(key, allowEmpty := false) {
    key := NormalizeHotkey(key)
    if (key = "")
        return allowEmpty
    return IsKnownKeyName(HotkeyBase(key))
}

HasHotkeyModifier(key) {
    return HotkeyModifiers(key) != ""
}

IsSimpleSendKey(key) {
    key := NormalizeHotkey(key)
    return key != "" && !HasHotkeyModifier(key) && IsKnownKeyName(key)
}

HotkeyToAhk(key) {
    return NormalizeHotkey(key)
}

MakeEnTrigger(trigger) {
    aliases := Map(
        "й", "q", "ц", "w", "у", "e", "к", "r", "е", "t", "н", "y", "г", "u",
        "ш", "i", "щ", "o", "з", "p", "х", "[", "ъ", "]", "ф", "a", "ы", "s",
        "в", "d", "а", "f", "п", "g", "р", "h", "о", "j", "л", "k", "д", "l",
        "ж", ";", "э", "'", "я", "z", "ч", "x", "с", "c", "м", "v", "и", "b",
        "т", "n", "ь", "m", "б", ",", "ю", ".", "ё", "``"
    )
    for ru, en in aliases
        trigger := StrReplace(trigger, ru, en)
    return trigger
}

MakeRuTrigger(trigger) {
    aliases := Map(
        "q", "й", "w", "ц", "e", "у", "r", "к", "t", "е", "y", "н", "u", "г",
        "i", "ш", "o", "щ", "p", "з", "[", "х", "]", "ъ", "a", "ф", "s", "ы",
        "d", "в", "f", "а", "g", "п", "h", "р", "j", "о", "k", "л", "l", "д",
        ";", "ж", "'", "э", "z", "я", "x", "ч", "c", "с", "v", "м", "b", "и",
        "n", "т", "m", "ь", ",", "б", ".", "ю", "``", "ё"
    )
    for en, ru in aliases
        trigger := StrReplace(trigger, en, ru)
    return trigger
}

MakeEnLetters(trigger) {
    letters := Map(
        "й", "q", "ц", "w", "у", "e", "к", "r", "е", "t", "н", "y", "г", "u",
        "ш", "i", "щ", "o", "з", "p", "ф", "a", "ы", "s", "в", "d", "а", "f",
        "п", "g", "р", "h", "о", "j", "л", "k", "д", "l", "я", "z", "ч", "x",
        "с", "c", "м", "v", "и", "b", "т", "n", "ь", "m"
    )
    for ru, en in letters
        trigger := StrReplace(trigger, ru, en)
    return trigger
}

MakeRuLetters(trigger) {
    letters := Map(
        "q", "й", "w", "ц", "e", "у", "r", "к", "t", "е", "y", "н", "u", "г",
        "i", "ш", "o", "щ", "p", "з", "a", "ф", "s", "ы", "d", "в", "f", "а",
        "g", "п", "h", "р", "j", "о", "k", "л", "l", "д", "z", "я", "x", "ч",
        "c", "с", "v", "м", "b", "и", "n", "т", "m", "ь"
    )
    for en, ru in letters
        trigger := StrReplace(trigger, en, ru)
    return trigger
}

TriggerVariants(trigger) {
    result := [trigger]
    candidates := [MakeEnTrigger(trigger), MakeRuTrigger(trigger), MakeEnLetters(trigger), MakeRuLetters(trigger)]
    for candidate in candidates {
        if (candidate = "")
            continue
        exists := false
        for existing in result {
            if (existing = candidate) {
                exists := true
                break
            }
        }
        if (!exists)
            result.Push(candidate)
    }
    return result
}

SplitTriggers(value) {
    result := []
    for part in StrSplit(value, [",", ";", "`n", "`r"]) {
        part := Trim(part)
        if (part != "")
            result.Push(part)
    }
    return result
}

IsGameActive() {
    return WinActive("ahk_class grcWindow")
        || WinActive("ahk_exe GTA5.exe")
        || WinActive("ahk_exe GTA5_Enhanced.exe")
        || WinActive("ahk_exe PlayGTAV.exe")
        || WinActive("ahk_exe ragemp_v.exe")
        || WinActive("ahk_exe RAGEMP.exe")
}

IsGameRunning() {
    return WinExist("ahk_class grcWindow")
        || ProcessExist("GTA5.exe")
        || ProcessExist("GTA5_Enhanced.exe")
        || ProcessExist("PlayGTAV.exe")
        || ProcessExist("ragemp_v.exe")
        || ProcessExist("RAGEMP.exe")
}

IsEditorBlocking() {
    global editorOpen, reportLayoutMode
    return editorOpen || reportLayoutMode
}

IsGameHotkeyContext(hotkeyName := "") {
    return IsGameActive() && !IsEditorBlocking()
}

IsGameBindContext(hotkeyName := "") {
    global chatInputMode, reportMode
    ; Бинды не должны перехватывать обычный ввод в чате, обращениях и полях.
    return IsGameHotkeyContext(hotkeyName) && !chatInputMode && !reportMode && !IsTextInputActive()
}

IsChatSubmitContext(hotkeyName := "") {
    global chatInputMode, commandRunning
    return IsGameActive() && !IsEditorBlocking() && chatInputMode && !commandRunning
}

IsReportInputActive(hotkeyName := "") {
    global reportMode, cursorFree, chatInputMode, commandRunning, pasteBusy
    return IsGameActive() && !IsEditorBlocking() && reportMode && !cursorFree
        && !chatInputMode && !commandRunning && !pasteBusy
}

IsReportTemplateContext(hotkeyName := "") {
    return IsReportInputActive()
}

IsChatTemplateContext(hotkeyName := "") {
    global chatInputMode, commandRunning
    return IsGameActive() && !IsEditorBlocking() && chatInputMode && !commandRunning
}

IsAnyTemplateContext(hotkeyName := "") {
    return IsReportTemplateContext() || IsChatTemplateContext()
}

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
    StopChatCapture()
}

ClearAllModes(*) {
    global chatInputMode, reportMode, cursorFree
    chatInputMode := false
    reportMode := false
    cursorFree := false
    StopChatCapture()
    Hotstring("Reset")
    HideReportButtons()
}

ResetHotstrings(*) {
    Hotstring("Reset")
}

MarkChatInput(*) {
    global chatInputMode, reportMode, commandRunning, editorOpen, reportLayoutMode
    if (commandRunning || reportMode || editorOpen || reportLayoutMode)
        return
    if (!chatInputMode) {
        chatInputMode := true
        StartChatCapture()
    }
    SetTimer ClearChatInput, -120000
}

ToggleCursorFree(*) {
    global cursorFree, chatInputMode, reportMode
    if (chatInputMode || reportMode)
        return
    cursorFree := !cursorFree
    Hotstring("Reset")
}

ToggleReportMode(*) {
    global chatInputMode, reportMode, cursorFree
    if (chatInputMode || IsTextInputActive())
        return
    if (cursorFree) {
        ShowBlockedTip("Свободный курсор: сначала нажми ё")
        return
    }
    reportMode := !reportMode
    Hotstring("Reset")
    if (!reportMode)
        HideReportButtons()
    RefreshReportButtons(true)
}

CanRunBindHotkey() {
    global chatInputMode, reportMode, editorOpen, reportLayoutMode
    if (editorOpen || reportLayoutMode) {
        ShowBlockedTip("Закрой редактор настроек")
        return false
    }
    if (reportMode) {
        ShowBlockedTip("В обращениях бинды отключены")
        return false
    }
    if (chatInputMode) {
        ShowBlockedTip("Чат открыт — бинды отключены")
        return false
    }
    if (IsTextInputActive()) {
        ShowBlockedTip("Активно поле ввода — бинды отключены")
        return false
    }
    if (!IsGameActive())
        return false
    return true
}

ExpandPlaceholders(text) {
    text := String(text)
    if InStr(text, "{clipboard}") {
        clip := A_Clipboard
        text := StrReplace(text, "{clipboard}", clip)
    }
    if InStr(text, "{time}")
        text := StrReplace(text, "{time}", FormatTime(, "HH:mm"))
    if InStr(text, "{date}")
        text := StrReplace(text, "{date}", FormatTime(, "dd.MM.yyyy"))
    return text
}

SendKeyName(key) {
    key := NormalizeHotkey(key)
    if (key = "")
        return
    if (key = "Space") {
        SendEvent "{Space}"
        return
    }
    if (StrLen(key) = 1) {
        SendEvent "{Text}" . key
        return
    }
    SendEvent "{" . key . "}"
}

NormalizeActionHotkey(action) {
    action := Trim(String(action))
    while (SubStr(action, 1, 1) = "@")
        action := Trim(SubStr(action, 2))
    if (action = "")
        return ""
    if RegExMatch(action, "^[\^!+#]")
        return action
    if !RegExMatch(action, "i)(^|\+)(ctrl|alt|shift|win)\+")
        return action

    modifiers := ""
    key := ""
    for rawPart in StrSplit(action, "+") {
        part := Trim(rawPart)
        lower := StrLower(part)
        if (lower = "ctrl" || lower = "control")
            modifiers .= "^"
        else if (lower = "alt")
            modifiers .= "!"
        else if (lower = "shift")
            modifiers .= "+"
        else if (lower = "win" || lower = "windows")
            modifiers .= "#"
        else
            key .= part
    }
    return modifiers . key
}

ActionHotkeyToSend(action) {
    action := NormalizeActionHotkey(action)
    if (action = "")
        return ""
    if (SubStr(action, 1, 1) = "{" && SubStr(action, -1) = "}")
        return action
    modifiers := HotkeyModifiers(action)
    base := HotkeyBase(action)
    if (base = "")
        return ""
    if (SubStr(base, 1, 1) = "{" && SubStr(base, -1) = "}")
        return modifiers . base
    if (StrLen(base) = 1)
        return modifiers . base
    return modifiers . "{" . base . "}"
}

SendActionHotkey(action) {
    send := ActionHotkeyToSend(action)
    if (send != "")
        SendEvent send
}

ReliableEnter() {
    SendEvent "{SC01C down}"
    Sleep 60
    SendEvent "{SC01C up}"
    Sleep 30
}

OpenChatForSend() {
    global config
    SendKeyName(config.settings.chatKey)
    Sleep config.settings.chatOpenDelay
}

CanPasteNow(id := "") {
    global lastPasteTick, lastPasteId, config
    now := A_TickCount
    guard := config.settings.repeatGuard
    if (lastPasteTick && guard > 0 && now - lastPasteTick < guard)
        return false
    return true
}

PasteText(text, spaceBefore := 0, spaceAfter := 0, id := "", useGuard := false) {
    global pasteBusy, config, lastPasteTick, lastPasteId
    if (pasteBusy)
        return false
    if (useGuard && !CanPasteNow(id))
        return false

    pasteBusy := true
    restore := config.settings.restoreClipboard
    savedClipboard := ClipboardAll()
    output := MakeSpaces(spaceBefore) . ExpandPlaceholders(text) . MakeSpaces(spaceAfter)
    ok := false
    try {
        A_Clipboard := ""
        Sleep 20
        A_Clipboard := output
        if !ClipWait(1)
            return false
        SendEvent "^v"
        Sleep config.settings.pasteDelay
        ok := true
    } catch {
        ok := false
    } finally {
        if restore {
            try A_Clipboard := savedClipboard
        }
        pasteBusy := false
    }
    if (ok) {
        lastPasteTick := A_TickCount
        lastPasteId := id
    }
    return ok
}

TemplateContextNow(context) {
    global chatInputMode, reportMode
    if (context = "chat")
        return chatInputMode
    if (context = "both")
        return chatInputMode || reportMode
    return reportMode
}

PasteTemplate(text, typedTrigger, spaceBefore, spaceAfter, context, eraseTrigger, *)
{
    global reportMode, chatInputMode, config, pasteBusy
    if (!TemplateContextNow(context) || pasteBusy)
        return
    id := "template:" . typedTrigger
    if (!CanPasteNow(id))
        return
    if (eraseTrigger) {
        SendEvent "{BS " . StrLen(typedTrigger) . "}"
        Sleep 20
    }
    if (!PasteText(text, spaceBefore, spaceAfter, id, true))
        return
    wasReport := reportMode && !chatInputMode
    if (chatInputMode)
        ResetChatCapture()
    if (wasReport && config.settings.reportAutoSend) {
        Sleep 120
        ReliableEnter()
    }
}

PasteBindTrigger(index, typedTrigger, spaceBefore, spaceAfter, *)
{
    global config, chatInputMode, pasteBusy
    if (!chatInputMode || pasteBusy || index < 1 || index > config.binds.Length)
        return
    bind := config.binds[index]
    if (!bind.enabled)
        return
    id := "bind-trigger:" . index
    if (!CanPasteNow(id))
        return
    SendEvent "{BS " . StrLen(typedTrigger) . "}"
    Sleep 20
    if (PasteText(bind.value, spaceBefore, spaceAfter, id, true))
        ResetChatCapture()
}

SendChatPayload(text, spaceBefore, spaceAfter, openChat, sendEnter) {
    if (openChat)
        OpenChatForSend()
    if (!PasteText(text, spaceBefore, spaceAfter))
        return false
    if (sendEnter) {
        Sleep 120
        ReliableEnter()
    }
    return true
}

ExecuteSequence(value) {
    global config
    normalized := StrReplace(value, "`r`n", "`n")
    normalized := StrReplace(normalized, "`r", "`n")
    for rawLine in StrSplit(normalized, "`n") {
        line := Trim(rawLine)
        if (line = "")
            continue
        if (SubStr(line, 1, 1) = "@") {
            action := Trim(SubStr(line, 2))
            if (action != "")
                SendActionHotkey(action)
        } else {
            if (!SendChatPayload(line, 0, 0, true, true))
                break
        }
        Sleep config.settings.commandDelay
    }
}

ExecuteBind(bind) {
    if (!IsObject(bind))
        return
    type := bind.type
    value := ExpandPlaceholders(bind.value)
    if (type = "keys") {
        SendActionHotkey(value)
    } else if (type = "sequence") {
        ExecuteSequence(value)
    } else if (type = "text") {
        SendChatPayload(value, bind.spaceBefore, bind.spaceAfter, bind.openChat, bind.sendEnter)
    } else {
        SendChatPayload(value, 0, 0, true, true)
    }
}

RunBindByIndex(index, fromChatCommand := false) {
    global config, commandRunning, chatInputMode, reportMode
    if (commandRunning || index < 1 || index > config.binds.Length)
        return
    bind := config.binds[index]
    if (!bind.enabled)
        return
    if (!fromChatCommand && !CanRunBindHotkey())
        return

    commandRunning := true
    chatInputMode := false
    StopChatCapture()
    leaveChatOpen := false
    try {
        ExecuteBind(bind)
        leaveChatOpen := bind.type = "text" && bind.openChat && !bind.sendEnter && IsGameActive()
    } finally {
        commandRunning := false
        chatInputMode := leaveChatOpen
        if (leaveChatOpen) {
            StartChatCapture()
            SetTimer ClearChatInput, -120000
        } else {
            StopChatCapture()
            SetTimer ClearChatInput, 0
        }
    }
}

RunBindHotkey(index, *) {
    RunBindByIndex(index, false)
}

FindChatCommand(text) {
    global config
    needle := StrLower(Trim(text))
    if (needle = "")
        return 0
    for i, bind in config.binds {
        if (!bind.enabled || bind.chatCommand = "")
            continue
        for variant in TriggerVariants(bind.chatCommand) {
            if (StrLower(variant) = needle)
                return i
        }
    }
    return 0
}

StartChatCapture() {
    global chatCapture
    StopChatCapture()
    try {
        chatCapture := InputHook("I2V")
        chatCapture.BackspaceIsUndo := true
        chatCapture.Start()
    } catch {
        chatCapture := 0
    }
}

StopChatCapture() {
    global chatCapture
    if IsObject(chatCapture) {
        try chatCapture.Stop()
    }
    chatCapture := 0
}

ResetChatCapture() {
    global chatInputMode, commandRunning
    if (chatInputMode && !commandRunning)
        StartChatCapture()
}

HandleSubmitHotkey(*) {
    global chatInputMode, commandRunning, chatCapture, config
    if (!chatInputMode || commandRunning || !IsGameActive()) {
        SendKeyName(config.settings.submitKey)
        return
    }

    text := ""
    if IsObject(chatCapture) {
        try text := chatCapture.Input
    }
    matchText := text
    chatKey := config.settings.chatKey
    if (chatKey != "" && StrLen(matchText) > StrLen(chatKey)
        && StrLower(SubStr(matchText, 1, StrLen(chatKey))) = StrLower(chatKey))
        matchText := SubStr(matchText, StrLen(chatKey) + 1)
    index := FindChatCommand(matchText)
    StopChatCapture()
    chatInputMode := false
    SetTimer ClearChatInput, 0

    if (index) {
        length := StrLen(matchText)
        if (length > 0) {
            SendEvent "{BS " . length . "}"
            Sleep 25
        }
        SendEvent "{Escape}"
        Sleep 100
        RunBindByIndex(index, true)
    } else {
        SendKeyName(config.settings.submitKey)
    }
}

RegisterHotkey(key, callback, passthrough := false) {
    key := NormalizeHotkey(key)
    if (key = "")
        return ""
    prefix := "$" . (passthrough ? "~" : "")
    try {
        Hotkey(prefix . key, callback, "On")
        return ""
    } catch as err {
        return key . ": " . err.Message
    }
}

RegisterAllHotkeys() {
    global config
    errors := []
    s := config.settings

    HotIf()
    if (s.editorKey != "") {
        err := RegisterHotkey(s.editorKey, ToggleEditorHotkey)
        if (err != "")
            errors.Push("Редактор: " . err)
    }
    if (s.overlayKey != "") {
        err := RegisterHotkey(s.overlayKey, ToggleOverlay)
        if (err != "")
            errors.Push("Подсказки: " . err)
    }

    HotIf(Func("IsGameHotkeyContext"))
    gameKeys := [
        [s.reportKey, ToggleReportMode, true, "Обращения"],
        [s.reportKeyAlt, ToggleReportMode, true, "Обращения (доп.)"],
        [s.cursorKey, ToggleCursorFree, true, "Свободный курсор"],
        [s.cursorKeyAlt, ToggleCursorFree, true, "Свободный курсор (доп.)"]
    ]
    for item in gameKeys {
        if (item[1] = "")
            continue
        err := RegisterHotkey(item[1], item[2], item[3])
        if (err != "")
            errors.Push(item[4] . ": " . err)
    }

    ; Игровые бинды и клавиша подсказок не перехватывают ввод в чате,
    ; обращениях и других текстовых полях.
    HotIf(Func("IsGameBindContext"))
    overlayGameKeys := [
        [s.overlayGameKey, "Подсказки в игре"],
        [s.overlayGameKeyAlt, "Подсказки в игре (доп.)"]
    ]
    for item in overlayGameKeys {
        if (item[1] = "")
            continue
        err := RegisterHotkey(item[1], ToggleOverlayGuarded, false)
        if (err != "")
            errors.Push(item[2] . ": " . err)
    }
    for i, bind in config.binds {
        if (!bind.enabled || bind.hotkey = "")
            continue
        err := RegisterHotkey(bind.hotkey, RunBindHotkey.Bind(i), false)
        if (err != "")
            errors.Push("Бинд «" . bind.name . "»: " . err)
    }
    HotIf(Func("IsGameHotkeyContext"))
    if (s.chatKey != "") {
        err := RegisterHotkey(s.chatKey, MarkChatInput, true)
        if (err != "")
            errors.Push("Чат: " . err)
    }
    if (IsValidHotkey("Escape"))
        RegisterHotkey("Escape", ClearAllModes, true)
    RegisterHotkey("LButton", ResetHotstrings, true)

    HotIf(Func("IsChatSubmitContext"))
    if (s.submitKey != "") {
        err := RegisterHotkey(s.submitKey, HandleSubmitHotkey, false)
        if (err != "")
            errors.Push("Отправка: " . err)
    }
    HotIf()

    result := ""
    for err in errors
        result .= (result = "" ? "" : "`n") . err
    return result
}

RegisterAllHotstrings() {
    global config
    errors := []

    for i, item in config.templates {
        if (!item.enabled || item.trigger = "")
            continue
        context := item.context
        if (context = "chat")
            HotIf(Func("IsChatTemplateContext"))
        else if (context = "both")
            HotIf(Func("IsAnyTemplateContext"))
        else
            HotIf(Func("IsReportTemplateContext"))
        variants := item.layoutVariants ? TriggerVariants(item.trigger) : [item.trigger]
        for variant in variants {
            typed := variant . " "
            try {
                Hotstring(":ZB0*:" . typed, PasteTemplate.Bind(item.text, typed, item.spaceBefore, item.spaceAfter, context, item.eraseTrigger))
            } catch as err {
                errors.Push("Сокращение " . variant . ": " . err.Message)
            }
        }
    }

    HotIf(Func("IsChatTemplateContext"))
    for i, bind in config.binds {
        if (!bind.enabled || bind.type != "text" || bind.triggers = "")
            continue
        for trigger in SplitTriggers(bind.triggers) {
            variants := bind.layoutVariants ? TriggerVariants(trigger) : [trigger]
            for variant in variants {
                typed := variant . " "
                try {
                    Hotstring(":ZB0*:" . typed, PasteBindTrigger.Bind(i, typed, bind.spaceBefore, bind.spaceAfter))
                } catch as err {
                    errors.Push("Бинд «" . bind.name . "»: " . err.Message)
                }
            }
        }
    }
    HotIf()

    result := ""
    for err in errors
        result .= (result = "" ? "" : "`n") . err
    return result
}

FormatHotkey(key) {
    key := NormalizeHotkey(key)
    if (key = "")
        return "—"
    modifiers := HotkeyModifiers(key)
    base := HotkeyBase(key)
    result := ""
    if InStr(modifiers, "^")
        result .= "Ctrl+"
    if InStr(modifiers, "!")
        result .= "Alt+"
    if InStr(modifiers, "+")
        result .= "Shift+"
    if InStr(modifiers, "#")
        result .= "Win+"

    names := Map(
        "SC029", "ё",
        "NumpadDiv", "Num/",
        "NumpadMult", "Num*",
        "NumpadAdd", "Num+",
        "NumpadSub", "Num-",
        "NumpadDot", "Num.",
        "NumpadEnter", "NumEnter",
        "NumpadIns", "Num0",
        "NumpadEnd", "Num1",
        "NumpadDown", "Num2",
        "NumpadPgDn", "Num3",
        "NumpadLeft", "Num4",
        "NumpadClear", "Num5",
        "NumpadRight", "Num6",
        "NumpadHome", "Num7",
        "NumpadUp", "Num8",
        "NumpadPgUp", "Num9",
        "Escape", "Esc",
        "LButton", "ЛКМ",
        "RButton", "ПКМ"
    )
    if names.Has(base)
        base := names[base]
    else if (StrLen(base) = 1)
        base := StrUpper(base)
    return result . base
}

BindTypeName(type) {
    if (type = "text")
        return "Текст"
    if (type = "keys")
        return "Клавиши"
    if (type = "sequence")
        return "Цепочка"
    return "Команда"
}

BuildOverlay() {
    global overlay, statusMode, statusNum, statusTemplates, config, helperVersion
    if IsObject(overlay) {
        try overlay.Destroy()
    }

    overlay := Gui("+AlwaysOnTop +ToolWindow -Caption +E0x08000000", "Russia Online Helper")
    overlay.BackColor := "10151D"
    overlay.MarginX := 8
    overlay.MarginY := 8
    overlay.SetFont("s8 c64DFCA bold", "Segoe UI")
    overlay.Add("Text", "xm ym w292", "ПОДСКАЗКИ · RUSSIA ONLINE · v" . helperVersion)
    overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
    overlay.Add("Text", "xm y+2 w292", "Редактор: " . FormatHotkey(config.settings.editorKey) . " · все настройки внутри")
    overlay.Add("Text", "xm y+2 w292", "Сокращение + пробел · RU/EN раскладки")

    overlay.SetFont("s8 cFFC777 bold", "Segoe UI")
    statusMode := overlay.Add("Text", "xm y+5 w292", "РЕЖИМ: —")
    overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
    statusNum := overlay.Add("Text", "xm y+3 w292", "● NUM: —")
    statusTemplates := overlay.Add("Text", "xm y+2 w292", "● Шаблоны: —")

    shown := 0
    totalTemplates := 0
    for item in config.templates {
        if (!item.enabled)
            continue
        totalTemplates += 1
        if (shown >= 10)
            continue
        shown += 1
        preview := item.text
        if (StrLen(preview) > 28)
            preview := SubStr(preview, 1, 28) . "…"
        overlay.SetFont("s8 cFFC777 bold", "Segoe UI")
        overlay.Add("Text", "xm y+5 w88", item.trigger)
        overlay.SetFont("s8 cEDF4FF norm", "Segoe UI")
        overlay.Add("Text", "x+4 yp w200", preview)
    }
    if (totalTemplates > shown) {
        overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
        overlay.Add("Text", "xm y+4 w292", "… ещё сокращений: " . (totalTemplates - shown))
    }

    overlay.SetFont("s8 c64DFCA bold", "Segoe UI")
    overlay.Add("Text", "xm y+8 w292", "БИНДЫ В ИГРЕ")
    shownBinds := 0
    totalBinds := 0
    for bind in config.binds {
        if (!bind.enabled)
            continue
        totalBinds += 1
        if (shownBinds >= 8)
            continue
        shownBinds += 1
        overlay.SetFont("s8 cFFC777 bold", "Segoe UI")
        overlay.Add("Text", "xm y+5 w104", FormatHotkey(bind.hotkey))
        overlay.SetFont("s8 cEDF4FF norm", "Segoe UI")
        preview := bind.name
        if (StrLen(preview) > 23)
            preview := SubStr(preview, 1, 23) . "…"
        overlay.Add("Text", "x+4 yp w184", preview)
    }
    if (totalBinds > shownBinds) {
        overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
        overlay.Add("Text", "xm y+4 w292", "… ещё биндов: " . (totalBinds - shownBinds))
    }

    overlay.SetFont("s8 c64DFCA bold", "Segoe UI")
    overlay.Add("Text", "xm y+8 w292", "ОБРАЩЕНИЯ")
    overlay.SetFont("s7 c94A6BD norm", "Segoe UI")
    answerCount := 0
    for answer in config.answers {
        if (answer.enabled)
            answerCount += 1
    }
    overlay.Add("Text", "xm y+3 w292", "Кнопок: " . answerCount . " · автоотправка: " . (config.settings.reportAutoSend ? "вкл" : "выкл"))
    overlay.Add("Text", "xm y+6 w292 Center", "4 / F2 — обращения · ё — курсор")
    overlay.Add("Text", "xm y+2 w292 Center", FormatHotkey(config.settings.editorKey) . " — редактор · " . FormatHotkey(config.settings.overlayKey) . " — подсказки")
}

ShowOverlay() {
    global overlay, overlayVisible, overlayUserHidden, editorOpen, reportLayoutMode
    if (!IsObject(overlay))
        return
    if (overlayUserHidden || !IsGameActive() || editorOpen || reportLayoutMode) {
        if (overlayVisible) {
            overlay.Hide()
            overlayVisible := false
        }
        return
    }

    MonitorGetWorkArea(, &left, &top, &right, &bottom)
    width := 310
    x := right - width - 18
    overlay.Show("x" . x . " y" . (top + 70) . " w" . width . " NoActivate")
    overlay.GetPos(, , , &height)
    if (top + 70 + height > bottom - 12)
        overlay.Move(x, bottom - height - 12)
    else
        overlay.Move(x, bottom - height - 18)
    try WinSetTransparent(115, "ahk_id " . overlay.Hwnd)
    try WinSetExStyle("+0x20", "ahk_id " . overlay.Hwnd)
    overlayVisible := true
}

ToggleOverlay(*) {
    global overlay, overlayVisible, overlayUserHidden
    if (!IsGameActive()) {
        if (overlayVisible && IsObject(overlay)) {
            overlay.Hide()
            overlayVisible := false
        }
        return
    }
    if (overlayVisible) {
        overlay.Hide()
        overlayVisible := false
        overlayUserHidden := true
    } else {
        overlayUserHidden := false
        ShowOverlay()
    }
}

ToggleOverlayGuarded(*) {
    global chatInputMode, reportMode, editorOpen, reportLayoutMode, config
    if (editorOpen || reportLayoutMode || chatInputMode || reportMode || IsTextInputActive()) {
        ShowBlockedTip("Подсказки: " . FormatHotkey(config.settings.overlayKey))
        return
    }
    ToggleOverlay()
}

RefreshOverlay(*) {
    global statusMode, statusNum, statusTemplates, chatInputMode, reportMode, cursorFree
    global overlay, overlayVisible, config, editorOpen, reportLayoutMode, overlayUserHidden
    inGame := IsGameActive()

    if (!inGame || editorOpen || reportLayoutMode) {
        if (overlayVisible && IsObject(overlay)) {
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
    if IsObject(statusMode)
        statusMode.Text := "РЕЖИМ: " . mode

    if IsObject(statusNum) {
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
    }

    if IsObject(statusTemplates) {
        if (reportMode && inGame) {
            statusTemplates.Text := "● Шаблоны: активны"
            statusTemplates.Opt("c91E7AD")
        } else if (chatInputMode && inGame) {
            statusTemplates.Text := "● Сокращения: активны в чате"
            statusTemplates.Opt("c91E7AD")
        } else {
            statusTemplates.Text := "● Шаблоны: чат / обращения"
            statusTemplates.Opt("c94A6BD")
        }
    }
    RefreshReportButtons()
}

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

GetGameClientRect() {
    if (!IsGameActive())
        return 0
    hwnd := WinExist("A")
    if (!hwnd)
        return 0
    rect := Buffer(16, 0)
    if (!DllCall("GetClientRect", "Ptr", hwnd, "Ptr", rect))
        return 0
    width := NumGet(rect, 8, "Int")
    height := NumGet(rect, 12, "Int")
    point := Buffer(8, 0)
    if (!DllCall("ClientToScreen", "Ptr", hwnd, "Ptr", point))
        return 0
    return {
        hwnd: hwnd,
        x: NumGet(point, 0, "Int"),
        y: NumGet(point, 4, "Int"),
        w: width,
        h: height
    }
}

GetCursorScreenPos() {
    point := Buffer(8, 0)
    DllCall("GetCursorPos", "Ptr", point)
    return {x: NumGet(point, 0, "Int"), y: NumGet(point, 4, "Int")}
}

ClampLayoutValue(value, low, high) {
    if (value < low)
        return low
    if (value > high)
        return high
    return value
}

ComputeAnswerLayouts() {
    global config
    rect := GetGameClientRect()
    if (!IsObject(rect) || rect.w < 320 || rect.h < 200)
        return []
    scale := config.settings.reportScale
    sy := rect.h * scale / 100
    if (sy < 320)
        sy := 320
    buttonH := ClampLayoutValue(Round(42 * sy / 1080), 32, 68)
    gap := ClampLayoutValue(Round(8 * sy / 1080), 4, 16)
    buttonW := ClampLayoutValue(Round(218 * sy / 1080), 160, 320)
    menuX := rect.x + Round(202 * sy / 1080)
    if (menuX + buttonW > rect.x + rect.w - 12)
        buttonW := Max(130, rect.x + rect.w - 12 - menuX)
    baseY := [rect.y + Round(96 * sy / 1080), rect.y + Round(198 * sy / 1080), rect.y + Round(316 * sy / 1080)]
    bottom := rect.y + rect.h - 8
    layouts := []

    for answer in config.answers {
        if (!answer.enabled || !answer.custom)
            continue
        x := rect.x + Round(answer.x * sy / 1080)
        y := rect.y + Round(answer.y * sy / 1080)
        w := ClampLayoutValue(Round(answer.w * sy / 1080), 110, rect.w)
        h := ClampLayoutValue(Round(answer.h * sy / 1080), 30, 220)
        layouts.Push({answerIndex: A_Index, x: x, y: y, w: w, h: h, custom: 1})
    }

    nextY := baseY[1]
    zoneOrder := [1, 2, 0]
    for zone in zoneOrder {
        indices := []
        for answer in config.answers {
            if (answer.enabled && !answer.custom && answer.zone = zone)
                indices.Push(A_Index)
        }
        count := indices.Length
        if (count = 0)
            continue
        startY := baseY[zone = 0 ? 3 : zone]
        if (startY < nextY)
            startY := nextY
        columns := count > 12 ? 3 : (count > 4 ? 2 : 1)
        col := 0
        row := 0
        shown := 0
        for answerIndex in indices {
            x := menuX + col * (buttonW + gap)
            y := startY + row * (buttonH + gap)
            if (y + buttonH <= bottom) {
                layouts.Push({answerIndex: answerIndex, x: x, y: y, w: buttonW, h: buttonH, custom: 0})
                shown += 1
            }
            col += 1
            if (col >= columns) {
                col := 0
                row += 1
            }
        }
        rowsUsed := shown > 0 ? Ceil(shown / columns) : 0
        nextY := startY + rowsUsed * (buttonH + gap) + gap
    }
    return layouts
}

DestroyReportButtons() {
    global reportButtonGuis, reportButtonsVisible
    for entry in reportButtonGuis {
        try entry.gui.Destroy()
    }
    reportButtonGuis := []
    reportButtonsVisible := false
}

HideReportButtons() {
    DestroyReportButtons()
}

BuildReportButtons() {
    global config, reportButtonGuis, reportButtonsVisible, reportLayoutMode
    DestroyReportButtons()
    if (!IsGameActive())
        return
    layouts := ComputeAnswerLayouts()
    if (layouts.Length = 0)
        return
    scale := config.settings.reportScale
    fontSize := ClampLayoutValue(Round(10 * scale / 100), 8, 16)
    opacity := config.settings.reportOpacity
    for layout in layouts {
        index := layout.answerIndex
        if (index < 1 || index > config.answers.Length)
            continue
        answer := config.answers[index]
        title := answer.name
        if (reportLayoutMode)
            title .= "  [" . layout.w . "×" . layout.h . "]"
        g := Gui("+AlwaysOnTop +ToolWindow -Caption +E0x08000000", "GTA Helper Answer")
        g.BackColor := "20202A"
        g.MarginX := 0
        g.MarginY := 0
        g.SetFont("s" . fontSize . " cF6F1F3", "Segoe UI")
        button := g.Add("Button", "x0 y0 w" . layout.w . " h" . layout.h, title)
        button.OnEvent("Click", AnswerButtonClicked.Bind(index))
        if (config.settings.reportHints)
        g.Show("x" . layout.x . " y" . layout.y . " w" . layout.w . " h" . layout.h . " NoActivate")
        try WinSetTransparent(opacity, "ahk_id " . g.Hwnd)
        reportButtonGuis.Push({gui: g, button: button, answerIndex: index, w: layout.w, h: layout.h})
    }
    reportButtonsVisible := reportButtonGuis.Length > 0
}

RefreshReportButtons(force := false) {
    global config, reportMode, chatInputMode, cursorFree, editorOpen, reportLayoutMode
    global reportButtonGuis, reportButtonsVisible, reportButtonsSuppressed, reportLayoutSignature
    rect := GetGameClientRect()
    canShow := IsObject(rect) && reportMode && !editorOpen && !chatInputMode && !cursorFree && !reportButtonsSuppressed
    if (!canShow) {
        if (reportButtonsVisible)
            DestroyReportButtons()
        return
    }
    signature := rect.x ":" rect.y ":" rect.w ":" rect.h ":" config.settings.reportScale ":" reportLayoutMode
    if (force || !reportButtonsVisible || signature != reportLayoutSignature) {
        reportLayoutSignature := signature
        BuildReportButtons()
    }
}

ClickReportField() {
    rect := GetGameClientRect()
    if (!IsObject(rect))
        return false
    x := rect.x + Round(rect.w * 79 / 100)
    y := rect.y + Round(rect.h * 96 / 100)
    if (!DllCall("SetCursorPos", "Int", x, "Int", y))
        return false
    Sleep 45
    SendEvent "{LButton}"
    return true
}

ExecuteAnswer(index) {
    global config, commandRunning, reportButtonsSuppressed, reportMode, editorOpen, reportLayoutMode
    if (editorOpen || reportLayoutMode || commandRunning || index < 1 || index > config.answers.Length)
        return
    answer := config.answers[index]
    if (!answer.enabled || !IsGameActive())
        return
    commandRunning := true
    reportButtonsSuppressed := true
    HideReportButtons()
    try {
        if (!ClickReportField())
            return
        Sleep 140
        if (!PasteText(answer.text, answer.spaceBefore, answer.spaceAfter, "answer:" . index, false))
            return
        if (config.settings.reportAutoSend) {
            Sleep 120
            ReliableEnter()
        }
    } finally {
        commandRunning := false
        reportButtonsSuppressed := false
        RefreshReportButtons(true)
    }
}

AnswerButtonClicked(index, *) {
    global reportLayoutMode
    if (!reportLayoutMode)
        ExecuteAnswer(index)
}

ReportButtonEntryByHwnd(hwnd) {
    global reportButtonGuis
    for entry in reportButtonGuis {
        if (entry.gui.Hwnd = hwnd || entry.button.Hwnd = hwnd)
            return entry
    }
    return 0
}

BuildLayoutToolbar() {
    global layoutToolbar, config
    if IsObject(layoutToolbar) {
        try layoutToolbar.Destroy()
    }
    rect := GetGameClientRect()
    if (!IsObject(rect))
        return
    width := 720
    height := 58
    x := rect.x + Round((rect.w - width) / 2)
    y := rect.y + 14
    layoutToolbar := Gui("+AlwaysOnTop +ToolWindow -Caption", "GTA Helper Layout")
    layoutToolbar.BackColor := "15151C"
    layoutToolbar.MarginX := 8
    layoutToolbar.MarginY := 8
    layoutToolbar.SetFont("s9 cF6F1F3", "Segoe UI")
    done := layoutToolbar.Add("Button", "x8 y8 w120 h38", "Готово")
    done.OnEvent("Click", StopLayoutEditor)
    reset := layoutToolbar.Add("Button", "x+8 yp w150 h38", "Сбросить позиции")
    reset.OnEvent("Click", ResetAnswerLayout)
    layoutToolbar.SetFont("s8 cC19CA6", "Segoe UI")
    layoutToolbar.Add("Text", "x+14 yp+4 w390 h32", "Тяни кнопку - место. За правый/нижний край - размер. Двойной клик - редактор.")
    layoutToolbar.Show("x" . x . " y" . y . " w" . width . " h" . height . " NoActivate")
}

StartLayoutEditor(*) {
    global config, editorGui, editorOpen, reportMode, reportLayoutMode, cursorFree, chatInputMode, editorDirty
    if (!CommitEditorAll())
        return
    if (!IsGameRunning()) {
        MsgBox("Для раскладки кнопок запусти GTA и открой раздел обращений.", "GTA Helper", "Icon!")
        return
    }
    SaveConfig(config)
    editorDirty := false
    if (IsObject(editorGui))
        editorGui.Hide()
    editorOpen := false
    if (!IsGameActive()) {
        try WinActivate("ahk_class grcWindow")
        Sleep 250
    }
    reportLayoutMode := true
    reportMode := true
    cursorFree := false
    chatInputMode := false
    StopChatCapture()
    BuildLayoutToolbar()
    RefreshReportButtons(true)
}

StopLayoutEditor(*) {
    global reportLayoutMode, layoutToolbar, config
    reportLayoutMode := false
    SetTimer LayoutDragTick, 0
    if IsObject(layoutToolbar) {
        try layoutToolbar.Destroy()
    }
    layoutToolbar := 0
    SaveConfig(config)
    RefreshReportButtons(true)
}

ResetAnswerLayout(*) {
    global config
    for answer in config.answers
        answer.custom := 0
    SaveConfig(config)
    RefreshReportButtons(true)
}

ReportLayoutMouseDown(wParam, lParam, msg, hwnd) {
    global reportLayoutMode, layoutDrag
    if (!reportLayoutMode)
        return
    entry := ReportButtonEntryByHwnd(hwnd)
    if (!IsObject(entry))
        return
    entry.gui.GetPos(&gx, &gy, &gw, &gh)
    clientX := lParam & 0xFFFF
    clientY := (lParam >> 16) & 0xFFFF
    right := clientX >= gw - 14
    bottom := clientY >= gh - 14
    mode := right || bottom ? (right && bottom ? "resize" : (right ? "resizeW" : "resizeH")) : "move"
    cursor := GetCursorScreenPos()
    layoutDrag := {
        entry: entry,
        mode: mode,
        startX: cursor.x,
        startY: cursor.y,
        guiX: gx,
        guiY: gy,
        guiW: gw,
        guiH: gh,
        moved: false
    }
    SetTimer LayoutDragTick, 10
    return 1
}

LayoutDragTick() {
    global layoutDrag
    if (!IsObject(layoutDrag))
        return
    if (!GetKeyState("LButton", "P")) {
        SetTimer LayoutDragTick, 0
        moved := layoutDrag.moved
        finishedDrag := layoutDrag
        layoutDrag := 0
        if (moved)
            SaveAnswerPosition(finishedDrag)
        return
    }
    cursor := GetCursorScreenPos()
    dx := cursor.x - layoutDrag.startX
    dy := cursor.y - layoutDrag.startY
    if (Abs(dx) > 2 || Abs(dy) > 2)
        layoutDrag.moved := true
    if (layoutDrag.mode = "move") {
        layoutDrag.entry.gui.Move(layoutDrag.guiX + dx, layoutDrag.guiY + dy)
    } else {
        width := layoutDrag.guiW
        height := layoutDrag.guiH
        if (layoutDrag.mode = "resize" || layoutDrag.mode = "resizeW")
            width := Max(110, layoutDrag.guiW + dx)
        if (layoutDrag.mode = "resize" || layoutDrag.mode = "resizeH")
            height := Max(30, layoutDrag.guiH + dy)
        layoutDrag.entry.gui.Move(layoutDrag.guiX, layoutDrag.guiY, width, height)
    }
}

SaveAnswerPosition(drag) {
    global config
    if (!IsObject(drag))
        return
    entry := drag.entry
    if (entry.answerIndex < 1 || entry.answerIndex > config.answers.Length)
        return
    entry.gui.GetPos(&x, &y, &w, &h)
    rect := GetGameClientRect()
    if (!IsObject(rect))
        return
    sy := rect.h * config.settings.reportScale / 100
    if (sy < 1)
        return
    answer := config.answers[entry.answerIndex]
    answer.custom := 1
    answer.x := Round((x - rect.x) * 1080 / sy)
    answer.y := Round((y - rect.y) * 1080 / sy)
    answer.w := ClampLayoutValue(Round(w * 1080 / sy), 80, 1600)
    answer.h := ClampLayoutValue(Round(h * 1080 / sy), 30, 400)
    SaveConfig(config)
}

ReportLayoutDoubleClick(wParam, lParam, msg, hwnd) {
    global reportLayoutMode
    if (!reportLayoutMode)
        return
    entry := ReportButtonEntryByHwnd(hwnd)
    if (!IsObject(entry))
        return
    index := entry.answerIndex
    StopLayoutEditor()
    ShowEditorAt(3, index)
}

KeyCaptureChanged(edit, ctrl, *) {
    if (ctrl.Value != "")
        edit.Value := ctrl.Value
}

ActionCaptureChanged(ctrl, *) {
    global bindControls
    if (ctrl.Value = "")
        return
    typeIndex := bindControls.type.Value
    if (typeIndex = 3) {
        bindControls.value.Value := ctrl.Value
    } else if (typeIndex = 4) {
        prefix := bindControls.value.Value = "" ? "" : "`n"
        bindControls.value.Value .= prefix . "@" . ctrl.Value
    }
}

AddKeyCapture(parent, x, y, editWidth, value) {
    edit := parent.Add("Edit", "x" . x . " y" . y . " w" . editWidth, value)
    capture := parent.Add("Hotkey", "x+6 yp w155", value)
    capture.OnEvent("Change", KeyCaptureChanged.Bind(edit))
    return edit
}

AddLabel(parent, text, x, y, width := 160) {
    return parent.Add("Text", "x" . x . " y" . y . " w" . width, text)
}

AddSmallLabel(parent, text, x, y, width := 220) {
    parent.SetFont("s8 c666666", "Segoe UI")
    ctrl := parent.Add("Text", "x" . x . " y" . y . " w" . width, text)
    parent.SetFont("s9 cDefault", "Segoe UI")
    return ctrl
}

BuildEditor() {
    global editorGui, editorTabs, templateLV, bindLV, answerLV
    global templateControls, bindControls, answerControls, settingsControls, config, configPath, helperVersion
    global currentTemplate, currentBind, currentAnswer

    editorGui := Gui("+MinSize1020x680", "GTA Helper v" . helperVersion . " — редактор")
    editorGui.SetFont("s9", "Segoe UI")
    editorGui.BackColor := "F3F3F3"
    editorTabs := editorGui.Add("Tab3", "x6 y6 w1006 h610", ["Сокращения", "Бинды", "Кнопки обращений", "Настройки"])

    ; ---------- Сокращения ----------
    editorTabs.UseTab(1)
    templateLV := editorGui.Add("ListView", "x16 y46 w420 h492 Grid", ["Сокращение", "Режим", "Вкл", "Текст"])
    templateLV.ModifyCol(1, 100)
    templateLV.ModifyCol(2, 82)
    templateLV.ModifyCol(3, 42)
    templateLV.ModifyCol(4, 180)
    templateLV.OnEvent("ItemFocus", TemplateFocused)
    addTemplate := editorGui.Add("Button", "x16 y546 w110 h30", "+ Добавить")
    addTemplate.OnEvent("Click", AddTemplate)
    deleteTemplate := editorGui.Add("Button", "x+8 yp w100 h30", "Удалить")
    deleteTemplate.OnEvent("Click", DeleteTemplate)
    upTemplate := editorGui.Add("Button", "x+8 yp w80 h30", "Выше")
    upTemplate.OnEvent("Click", MoveTemplateUp)
    downTemplate := editorGui.Add("Button", "x+8 yp w80 h30", "Ниже")
    downTemplate.OnEvent("Click", MoveTemplateDown)

    templateControls := {}
    templateControls.enabled := editorGui.Add("CheckBox", "x452 y48 w260", "Сокращение включено")
    AddLabel(editorGui, "Сокращение", 452, 82, 200)
    templateControls.trigger := editorGui.Add("Edit", "x452 y102 w220")
    AddLabel(editorGui, "Где работает", 690, 82, 220)
    templateControls.context := editorGui.Add("DropDownList", "x690 y100 w230", ["Только обращения", "Только чат", "Чат и обращения"])
    AddLabel(editorGui, "Текст вставки", 452, 136, 300)
    templateControls.text := editorGui.Add("Edit", "x452 y156 w498 h174 Multi WantTab", "")
    AddLabel(editorGui, "Пробел перед", 452, 344, 130)
    templateControls.spaceBefore := editorGui.Add("Edit", "x452 y364 w64 Number", "0")
    editorGui.Add("UpDown", "Range0-20", 0)
    AddLabel(editorGui, "Пробел после", 542, 344, 130)
    templateControls.spaceAfter := editorGui.Add("Edit", "x542 y364 w64 Number", "0")
    editorGui.Add("UpDown", "Range0-20", 0)
    templateControls.erase := editorGui.Add("CheckBox", "x452 y400 w230", "Удалять набранное сокращение")
    templateControls.layout := editorGui.Add("CheckBox", "x690 y400 w240", "RU/EN по физическим клавишам")
    AddSmallLabel(editorGui, "Сокращение завершается пробелом: введи его и нажми пробел. Текст вставится один раз, без автоматического Enter. Для чата и обращений можно выбрать разные режимы. Плейсхолдеры: {clipboard}, {time}, {date}.", 452, 436, 498)

    ; ---------- Бинды ----------
    editorTabs.UseTab(2)
    bindLV := editorGui.Add("ListView", "x16 y46 w420 h474 Grid", ["Название", "Клавиша", "Тип", "Чат"])
    bindLV.ModifyCol(1, 150)
    bindLV.ModifyCol(2, 88)
    bindLV.ModifyCol(3, 82)
    bindLV.ModifyCol(4, 82)
    bindLV.OnEvent("ItemFocus", BindFocused)
    addText := editorGui.Add("Button", "x16 y528 w98 h30", "+ Текст")
    addText.OnEvent("Click", AddTextBind)
    addCommand := editorGui.Add("Button", "x+6 yp w98 h30", "+ Команда")
    addCommand.OnEvent("Click", AddCommandBind)
    addKeys := editorGui.Add("Button", "x+6 yp w98 h30", "+ Клавиши")
    addKeys.OnEvent("Click", AddKeysBind)
    addSequence := editorGui.Add("Button", "x+6 yp w98 h30", "+ Цепочка")
    addSequence.OnEvent("Click", AddSequenceBind)
    deleteBind := editorGui.Add("Button", "x16 y564 w100 h30", "Удалить")
    deleteBind.OnEvent("Click", DeleteBind)
    testBind := editorGui.Add("Button", "x+8 yp w100 h30", "Проверить")
    testBind.OnEvent("Click", TestCurrentBind)
    upBind := editorGui.Add("Button", "x+8 yp w80 h30", "Выше")
    upBind.OnEvent("Click", MoveBindUp)
    downBind := editorGui.Add("Button", "x+8 yp w80 h30", "Ниже")
    downBind.OnEvent("Click", MoveBindDown)

    bindControls := {}
    bindControls.enabled := editorGui.Add("CheckBox", "x452 y48 w260", "Бинд включён")
    AddLabel(editorGui, "Название", 452, 82, 260)
    bindControls.name := editorGui.Add("Edit", "x452 y102 w300")
    AddLabel(editorGui, "Тип действия", 770, 82, 180)
    bindControls.type := editorGui.Add("DropDownList", "x770 y100 w180", ["Текст в чат", "Игровая команда", "Клавиши", "Цепочка"])
    bindControls.type.OnEvent("Change", UpdateBindHelp)
    AddLabel(editorGui, "Горячая клавиша", 452, 136, 260)
    bindControls.hotkey := AddKeyCapture(editorGui, 452, 156, 150, "")
    AddLabel(editorGui, "Чат-команда", 452, 190, 260)
    bindControls.chatCommand := editorGui.Add("Edit", "x452 y210 w190")
    AddLabel(editorGui, "Сокращения текста (через запятую)", 660, 190, 290)
    bindControls.triggers := editorGui.Add("Edit", "x660 y210 w290")
    AddLabel(editorGui, "Текст / команда / клавиши / цепочка", 452, 244, 350)
    bindControls.actionCapture := editorGui.Add("Hotkey", "x830 y240 w120")
    bindControls.actionCapture.OnEvent("Change", ActionCaptureChanged)
    bindControls.value := editorGui.Add("Edit", "x452 y264 w498 h156 Multi WantTab", "")
    bindControls.openChat := editorGui.Add("CheckBox", "x452 y430 w200", "Сначала открыть чат")
    bindControls.sendEnter := editorGui.Add("CheckBox", "x660 y430 w230", "Нажать Enter после вставки")
    bindControls.layout := editorGui.Add("CheckBox", "x452 y458 w240", "RU/EN для сокращений")
    AddLabel(editorGui, "Пробел до", 710, 458, 80)
    bindControls.spaceBefore := editorGui.Add("Edit", "x790 y454 w48 Number", "0")
    editorGui.Add("UpDown", "Range0-20", 0)
    AddLabel(editorGui, "после", 848, 458, 50)
    bindControls.spaceAfter := editorGui.Add("Edit", "x900 y454 w50 Number", "0")
    editorGui.Add("UpDown", "Range0-20", 0)
    bindControls.help := AddSmallLabel(editorGui, "", 452, 490, 498)

    ; ---------- Кнопки обращений ----------
    editorTabs.UseTab(3)
    answerLV := editorGui.Add("ListView", "x16 y46 w420 h474 Grid", ["Название", "Зона", "Вкл", "Текст"])
    answerLV.ModifyCol(1, 138)
    answerLV.ModifyCol(2, 86)
    answerLV.ModifyCol(3, 42)
    answerLV.ModifyCol(4, 138)
    answerLV.OnEvent("ItemFocus", AnswerFocused)
    addAnswer := editorGui.Add("Button", "x16 y528 w160 h30", "+ Кнопка обращения")
    addAnswer.OnEvent("Click", AddAnswer)
    deleteAnswer := editorGui.Add("Button", "x+8 yp w100 h30", "Удалить")
    deleteAnswer.OnEvent("Click", DeleteAnswer)
    layoutAnswer := editorGui.Add("Button", "x+8 yp w150 h30", "Двигать / размер")
    layoutAnswer.OnEvent("Click", StartLayoutEditor)
    resetAnswerPos := editorGui.Add("Button", "x16 y564 w170 h30", "Сбросить позицию")
    resetAnswerPos.OnEvent("Click", ResetCurrentAnswerPosition)
    upAnswer := editorGui.Add("Button", "x+8 yp w80 h30", "Выше")
    upAnswer.OnEvent("Click", MoveAnswerUp)
    downAnswer := editorGui.Add("Button", "x+8 yp w80 h30", "Ниже")
    downAnswer.OnEvent("Click", MoveAnswerDown)

    answerControls := {}
    answerControls.enabled := editorGui.Add("CheckBox", "x452 y48 w260", "Кнопка включена")
    AddLabel(editorGui, "Название на кнопке", 452, 82, 260)
    answerControls.name := editorGui.Add("Edit", "x452 y102 w300")
    AddLabel(editorGui, "Зона показа", 770, 82, 180)
    answerControls.zone := editorGui.Add("DropDownList", "x770 y100 w180", ["Обращение", "Персонаж", "Задания"])
    AddLabel(editorGui, "Текст ответа", 452, 136, 300)
    answerControls.text := editorGui.Add("Edit", "x452 y156 w498 h174 Multi WantTab", "")
    AddLabel(editorGui, "Пробел перед", 452, 344, 130)
    answerControls.spaceBefore := editorGui.Add("Edit", "x452 y364 w64 Number", "0")
    editorGui.Add("UpDown", "Range0-20", 0)
    AddLabel(editorGui, "Пробел после", 542, 344, 130)
    answerControls.spaceAfter := editorGui.Add("Edit", "x542 y364 w64 Number", "0")
    editorGui.Add("UpDown", "Range0-20", 0)
    answerControls.autoSend := editorGui.Add("CheckBox", "x452 y404 w300", "Автоотправка: Enter после вставки")
    answerControls.autoSend.OnEvent("Click", AnswerAutoSendChanged)
    answerControls.position := AddSmallLabel(editorGui, "Позиция: автоматически", 452, 438, 498)
    AddSmallLabel(editorGui, "Кнопка работает только в режиме обращений. Сначала клик по полю ответа на 96% высоты, затем вставка. Без автоотправки Enter не нажимается. В режиме раскладки кнопки можно перетаскивать и растягивать.", 452, 472, 498)

    BuildSettingsTab()

    editorTabs.UseTab()
    save := editorGui.Add("Button", "x16 y626 w220 h34 Default", "Сохранить и применить")
    save.OnEvent("Click", SaveEditorAndReload)
    close := editorGui.Add("Button", "x+10 yp w140 h34", "Закрыть")
    close.OnEvent("Click", CloseEditor)
    editorGui.SetFont("s8 c666666", "Segoe UI")
    editorGui.Add("Text", "x390 y634 w620", "Файл настроек: " . configPath)
    editorGui.OnEvent("Close", CloseEditor)
    editorGui.OnEvent("Escape", CloseEditor)

    currentTemplate := config.templates.Length > 0 ? 1 : 0
    currentBind := config.binds.Length > 0 ? 1 : 0
    currentAnswer := config.answers.Length > 0 ? 1 : 0
    RefreshTemplateList(currentTemplate)
    RefreshBindList(currentBind)
    RefreshAnswerList(currentAnswer)
    LoadTemplateDetails()
    LoadBindDetails()
    LoadAnswerDetails()
}

BuildSettingsTab() {
    global editorGui, editorTabs, settingsControls, config
    editorTabs.UseTab(4)
    editorGui.SetFont("s9 bold", "Segoe UI")
    editorGui.Add("GroupBox", "x16 y42 w496 h286", "Основные клавиши")
    editorGui.Add("GroupBox", "x528 y42 w496 h286", "Панель и чат")
    editorGui.Add("GroupBox", "x16 y340 w496 h206", "Вставка и задержки")
    editorGui.Add("GroupBox", "x528 y340 w496 h206", "Панель обращений")
    editorGui.SetFont("s9 norm", "Segoe UI")

    AddLabel(editorGui, "Редактор", 28, 72, 140)
    settingsControls.editorKey := AddKeyCapture(editorGui, 168, 68, 110, config.settings.editorKey)
    AddLabel(editorGui, "Обращения", 28, 108, 140)
    settingsControls.reportKey := AddKeyCapture(editorGui, 168, 104, 110, config.settings.reportKey)
    AddLabel(editorGui, "Обращения, доп.", 28, 144, 140)
    settingsControls.reportKeyAlt := AddKeyCapture(editorGui, 168, 140, 110, config.settings.reportKeyAlt)
    AddLabel(editorGui, "Свободный курсор", 28, 180, 140)
    settingsControls.cursorKey := AddKeyCapture(editorGui, 168, 176, 110, config.settings.cursorKey)
    AddLabel(editorGui, "Курсор, доп.", 28, 216, 140)
    settingsControls.cursorKeyAlt := AddKeyCapture(editorGui, 168, 212, 110, config.settings.cursorKeyAlt)
    AddSmallLabel(editorGui, "Нажми в поле справа и зажми сочетание. ^ Ctrl, ! Alt, + Shift, # Win.", 28, 258, 460)

    AddLabel(editorGui, "Подсказки, глобально", 540, 72, 160)
    settingsControls.overlayKey := AddKeyCapture(editorGui, 700, 68, 100, config.settings.overlayKey)
    AddLabel(editorGui, "Подсказки в игре", 540, 108, 160)
    settingsControls.overlayGameKey := AddKeyCapture(editorGui, 700, 104, 100, config.settings.overlayGameKey)
    AddLabel(editorGui, "Подсказки, доп.", 540, 144, 160)
    settingsControls.overlayGameKeyAlt := AddKeyCapture(editorGui, 700, 140, 100, config.settings.overlayGameKeyAlt)
    AddLabel(editorGui, "Открыть чат", 540, 180, 160)
    settingsControls.chatKey := AddKeyCapture(editorGui, 700, 176, 100, config.settings.chatKey)
    AddLabel(editorGui, "Отправить / Enter", 540, 216, 160)
    settingsControls.submitKey := AddKeyCapture(editorGui, 700, 212, 100, config.settings.submitKey)
    AddSmallLabel(editorGui, "Глобальные клавиши требуют Ctrl, Alt, Shift или Win. Игровые клавиши работают только в GTA и не мешают браузеру.", 540, 258, 460)

    AddLabel(editorGui, "Пауза открытия чата, мс", 28, 372, 220)
    settingsControls.chatOpenDelay := editorGui.Add("Edit", "x270 y368 w80 Number", config.settings.chatOpenDelay)
    editorGui.Add("UpDown", "Range30-2000", config.settings.chatOpenDelay)
    AddLabel(editorGui, "Пауза между шагами, мс", 28, 408, 220)
    settingsControls.commandDelay := editorGui.Add("Edit", "x270 y404 w80 Number", config.settings.commandDelay)
    editorGui.Add("UpDown", "Range0-3000", config.settings.commandDelay)
    AddLabel(editorGui, "Пауза после вставки, мс", 28, 444, 220)
    settingsControls.pasteDelay := editorGui.Add("Edit", "x270 y440 w80 Number", config.settings.pasteDelay)
    editorGui.Add("UpDown", "Range50-2000", config.settings.pasteDelay)
    AddLabel(editorGui, "Защита от повтора, мс", 28, 480, 220)
    settingsControls.repeatGuard := editorGui.Add("Edit", "x270 y476 w80 Number", config.settings.repeatGuard)
    editorGui.Add("UpDown", "Range0-3000", config.settings.repeatGuard)
    settingsControls.restoreClipboard := editorGui.Add("CheckBox", "x28 y512 w400", "Восстанавливать буфер обмена после вставки")
    settingsControls.restoreClipboard.Value := config.settings.restoreClipboard

    AddLabel(editorGui, "Прозрачность (120-255)", 540, 372, 220)
    settingsControls.reportOpacity := editorGui.Add("Edit", "x780 y368 w70 Number", config.settings.reportOpacity)
    editorGui.Add("UpDown", "Range120-255", config.settings.reportOpacity)
    AddLabel(editorGui, "Масштаб, %", 540, 408, 220)
    settingsControls.reportScale := editorGui.Add("Edit", "x780 y404 w70 Number", config.settings.reportScale)
    editorGui.Add("UpDown", "Range80-140", config.settings.reportScale)
    settingsControls.reportAutoSend := editorGui.Add("CheckBox", "x540 y442 w400", "Автоотправка: Enter после вставки в обращениях")
    settingsControls.reportAutoSend.Value := config.settings.reportAutoSend
    settingsControls.reportAutoSend.OnEvent("Click", SettingsAutoSendChanged)
    settingsControls.showHints := editorGui.Add("CheckBox", "x540 y472 w400", "Показывать панель подсказок в игре")
    settingsControls.showHints.Value := config.settings.showHints
    settingsControls.reportHints := editorGui.Add("CheckBox", "x540 y502 w400", "Подсказки у кнопок обращений")
    settingsControls.reportHints.Value := config.settings.reportHints

    reset := editorGui.Add("Button", "x528 y558 w150 h30", "Сбросить всё")
    reset.OnEvent("Click", ResetAll)
    openFolder := editorGui.Add("Button", "x+8 yp w170 h30", "Папка настроек")
    openFolder.OnEvent("Click", OpenConfigFolder)
    exportButton := editorGui.Add("Button", "x+8 yp w150 h30", "Экспорт / импорт")
    exportButton.OnEvent("Click", ExportImportSettings)
}

PreviewText(text, limit := 60) {
    text := StrReplace(text, "`r", " ")
    text := StrReplace(text, "`n", " ")
    if (StrLen(text) > limit)
        return SubStr(text, 1, limit) . "…"
    return text
}

TemplateContextName(context) {
    if (context = "chat")
        return "Чат"
    if (context = "both")
        return "Чат + обращения"
    return "Обращения"
}

TemplateContextCode(index) {
    if (index = 2)
        return "chat"
    if (index = 3)
        return "both"
    return "reports"
}

TemplateContextIndex(context) {
    if (context = "chat")
        return 2
    if (context = "both")
        return 3
    return 1
}

RefreshTemplateList(select := 0) {
    global templateLV, config, editorLoading
    if (!IsObject(templateLV))
        return
    editorLoading := true
    templateLV.Delete()
    for item in config.templates {
        templateLV.Add("", item.trigger, TemplateContextName(item.context), item.enabled ? "Да" : "Нет", PreviewText(item.text, 45))
    }
    if (select > 0 && select <= config.templates.Length)
        templateLV.Modify(select, "Select Focus Vis")
    editorLoading := false
}

UpdateTemplateRow(index) {
    global templateLV, config
    if (!IsObject(templateLV) || index < 1 || index > config.templates.Length)
        return
    item := config.templates[index]
    templateLV.Modify(index, "", item.trigger, TemplateContextName(item.context), item.enabled ? "Да" : "Нет", PreviewText(item.text, 45))
}

TemplateFocused(ctrl, index) {
    global currentTemplate, editorLoading
    if (editorLoading || index <= 0)
        return
    if (index != currentTemplate) {
        CommitTemplateDetails()
        currentTemplate := index
        LoadTemplateDetails()
    }
}

LoadTemplateDetails() {
    global config, templateControls, currentTemplate, editorLoading
    if (!IsObject(templateControls) || currentTemplate < 1 || currentTemplate > config.templates.Length)
        return
    item := config.templates[currentTemplate]
    editorLoading := true
    templateControls.enabled.Value := item.enabled
    templateControls.trigger.Value := item.trigger
    templateControls.context.Value := TemplateContextIndex(item.context)
    templateControls.text.Value := item.text
    templateControls.spaceBefore.Value := item.spaceBefore
    templateControls.spaceAfter.Value := item.spaceAfter
    templateControls.erase.Value := item.eraseTrigger
    templateControls.layout.Value := item.layoutVariants
    editorLoading := false
}

CommitTemplateDetails() {
    global config, templateControls, currentTemplate, editorDirty
    if (!IsObject(templateControls) || currentTemplate < 1 || currentTemplate > config.templates.Length)
        return
    item := config.templates[currentTemplate]
    item.enabled := templateControls.enabled.Value ? 1 : 0
    item.trigger := Trim(templateControls.trigger.Value)
    item.context := TemplateContextCode(templateControls.context.Value)
    item.text := templateControls.text.Value
    item.spaceBefore := NormalizeSpaceCount(templateControls.spaceBefore.Value)
    item.spaceAfter := NormalizeSpaceCount(templateControls.spaceAfter.Value)
    item.eraseTrigger := templateControls.erase.Value ? 1 : 0
    item.layoutVariants := templateControls.layout.Value ? 1 : 0
    editorDirty := true
    UpdateTemplateRow(currentTemplate)
}

AddTemplate(*) {
    global config, currentTemplate, templateControls
    CommitTemplateDetails()
    config.templates.Push({
        trigger: "нов",
        text: "Новый текст ответа.",
        context: "reports",
        spaceBefore: 0,
        spaceAfter: 0,
        eraseTrigger: 1,
        layoutVariants: 1,
        enabled: 1
    })
    currentTemplate := config.templates.Length
    RefreshTemplateList(currentTemplate)
    LoadTemplateDetails()
    templateControls.trigger.Focus()
}

DeleteTemplate(*) {
    global config, currentTemplate
    if (currentTemplate < 1 || currentTemplate > config.templates.Length)
        return
    if (MsgBox("Удалить выбранное сокращение?", "GTA Helper", "YesNo Icon?") != "Yes")
        return
    config.templates.RemoveAt(currentTemplate)
    if (currentTemplate > config.templates.Length)
        currentTemplate := config.templates.Length
    RefreshTemplateList(currentTemplate)
    LoadTemplateDetails()
}

MoveTemplateUp(*) {
    MoveTemplate(-1)
}

MoveTemplateDown(*) {
    MoveTemplate(1)
}

MoveTemplate(direction) {
    global config, currentTemplate
    index := currentTemplate
    target := index + direction
    if (index < 1 || index > config.templates.Length || target < 1 || target > config.templates.Length)
        return
    CommitTemplateDetails()
    item := config.templates[index]
    config.templates.RemoveAt(index)
    config.templates.InsertAt(target, item)
    currentTemplate := target
    RefreshTemplateList(target)
    LoadTemplateDetails()
}

BindTypeIndex(type) {
    if (type = "text")
        return 1
    if (type = "keys")
        return 3
    if (type = "sequence")
        return 4
    return 2
}

BindTypeCode(index) {
    if (index = 1)
        return "text"
    if (index = 3)
        return "keys"
    if (index = 4)
        return "sequence"
    return "command"
}

RefreshBindList(select := 0) {
    global bindLV, config, editorLoading
    if (!IsObject(bindLV))
        return
    editorLoading := true
    bindLV.Delete()
    for bind in config.binds {
        bindLV.Add("", bind.name, FormatHotkey(bind.hotkey), BindTypeName(bind.type), bind.chatCommand)
    }
    if (select > 0 && select <= config.binds.Length)
        bindLV.Modify(select, "Select Focus Vis")
    editorLoading := false
}

UpdateBindRow(index) {
    global bindLV, config
    if (!IsObject(bindLV) || index < 1 || index > config.binds.Length)
        return
    bind := config.binds[index]
    bindLV.Modify(index, "", bind.name, FormatHotkey(bind.hotkey), BindTypeName(bind.type), bind.chatCommand)
}

BindFocused(ctrl, index) {
    global currentBind, editorLoading
    if (editorLoading || index <= 0)
        return
    if (index != currentBind) {
        CommitBindDetails()
        currentBind := index
        LoadBindDetails()
    }
}

LoadBindDetails() {
    global config, bindControls, currentBind, editorLoading
    if (!IsObject(bindControls) || currentBind < 1 || currentBind > config.binds.Length)
        return
    bind := config.binds[currentBind]
    editorLoading := true
    bindControls.enabled.Value := bind.enabled
    bindControls.name.Value := bind.name
    bindControls.type.Value := BindTypeIndex(bind.type)
    bindControls.hotkey.Value := bind.hotkey
    bindControls.chatCommand.Value := bind.chatCommand
    bindControls.triggers.Value := bind.triggers
    bindControls.value.Value := bind.value
    bindControls.openChat.Value := bind.openChat
    bindControls.sendEnter.Value := bind.sendEnter
    bindControls.layout.Value := bind.layoutVariants
    bindControls.spaceBefore.Value := bind.spaceBefore
    bindControls.spaceAfter.Value := bind.spaceAfter
    try bindControls.actionCapture.Value := bind.type = "keys" ? bind.value : ""
    UpdateBindHelp()
    editorLoading := false
}

CommitBindDetails() {
    global config, bindControls, currentBind, editorDirty
    if (!IsObject(bindControls) || currentBind < 1 || currentBind > config.binds.Length)
        return
    bind := config.binds[currentBind]
    bind.enabled := bindControls.enabled.Value ? 1 : 0
    bind.name := Trim(bindControls.name.Value)
    bind.type := BindTypeCode(bindControls.type.Value)
    bind.hotkey := NormalizeHotkey(bindControls.hotkey.Value)
    bind.chatCommand := Trim(bindControls.chatCommand.Value)
    bind.triggers := Trim(bindControls.triggers.Value)
    bind.value := bindControls.value.Value
    bind.openChat := bindControls.openChat.Value ? 1 : 0
    bind.sendEnter := bindControls.sendEnter.Value ? 1 : 0
    bind.layoutVariants := bindControls.layout.Value ? 1 : 0
    bind.spaceBefore := NormalizeSpaceCount(bindControls.spaceBefore.Value)
    bind.spaceAfter := NormalizeSpaceCount(bindControls.spaceAfter.Value)
    editorDirty := true
    UpdateBindRow(currentBind)
}

UpdateBindHelp(*) {
    global bindControls
    if (!IsObject(bindControls) || !bindControls.HasOwnProp("help"))
        return
    type := BindTypeCode(bindControls.type.Value)
    if (type = "text")
        text := "Текст вставляется в чат. Сокращения срабатывают в чате по пробелу. {clipboard}, {time}, {date} подставляются автоматически."
    else if (type = "keys")
        text := "Бинд нажимает указанное сочетание. Нажми клавиши в поле справа или впиши: ^ Ctrl, ! Alt, + Shift, # Win. Пример: ^!F1."
    else if (type = "sequence")
        text := "Каждая строка выполняется сверху вниз. /команда или обычный текст отправляются в чат с Enter. @^!F1 нажимает клавиши. Пример: @Ctrl+Shift+F1."
    else
        text := "Команда выполняется через чат и Enter, например /specoff. Чат-команда запускает этот же бинд после ввода в чат, например .spec."
    bindControls.help.Text := "Клавиша: нажми в поле захвата или впиши вручную (^ Ctrl, ! Alt, + Shift, # Win). " . text
}

AddBindOfType(type) {
    global config, currentBind, bindControls
    CommitBindDetails()
    if (type = "text") {
        bind := {name: "Новый текст", type: "text", hotkey: "", chatCommand: "", triggers: "", value: "Текст сообщения", openChat: 1, sendEnter: 0, spaceBefore: 0, spaceAfter: 0, layoutVariants: 1, enabled: 1}
    } else if (type = "keys") {
        bind := {name: "Новое сочетание", type: "keys", hotkey: "", chatCommand: "", triggers: "", value: "^!F1", openChat: 0, sendEnter: 0, spaceBefore: 0, spaceAfter: 0, layoutVariants: 1, enabled: 1}
    } else if (type = "sequence") {
        bind := {name: "Новая цепочка", type: "sequence", hotkey: "", chatCommand: ".start", triggers: "", value: "/command`nТекст сообщения`n@^!F1", openChat: 1, sendEnter: 1, spaceBefore: 0, spaceAfter: 0, layoutVariants: 1, enabled: 1}
    } else {
        bind := {name: "Новая команда", type: "command", hotkey: "", chatCommand: "", triggers: "", value: "/specoff", openChat: 1, sendEnter: 1, spaceBefore: 0, spaceAfter: 0, layoutVariants: 1, enabled: 1}
    }
    config.binds.Push(bind)
    currentBind := config.binds.Length
    RefreshBindList(currentBind)
    LoadBindDetails()
    bindControls.name.Focus()
}

AddTextBind(*) {
    AddBindOfType("text")
}

AddCommandBind(*) {
    AddBindOfType("command")
}

AddKeysBind(*) {
    AddBindOfType("keys")
}

AddSequenceBind(*) {
    AddBindOfType("sequence")
}

DeleteBind(*) {
    global config, currentBind
    if (currentBind < 1 || currentBind > config.binds.Length)
        return
    if (MsgBox("Удалить выбранный бинд?", "GTA Helper", "YesNo Icon?") != "Yes")
        return
    config.binds.RemoveAt(currentBind)
    if (currentBind > config.binds.Length)
        currentBind := config.binds.Length
    RefreshBindList(currentBind)
    LoadBindDetails()
}

MoveBindUp(*) {
    MoveBind(-1)
}

MoveBindDown(*) {
    MoveBind(1)
}

MoveBind(direction) {
    global config, currentBind
    index := currentBind
    target := index + direction
    if (index < 1 || index > config.binds.Length || target < 1 || target > config.binds.Length)
        return
    CommitBindDetails()
    bind := config.binds[index]
    config.binds.RemoveAt(index)
    config.binds.InsertAt(target, bind)
    currentBind := target
    RefreshBindList(target)
    LoadBindDetails()
}

TestCurrentBind(*) {
    global config, currentBind, editorGui, editorOpen
    if (currentBind < 1 || currentBind > config.binds.Length)
        return
    CommitBindDetails()
    if (!IsGameRunning()) {
        MsgBox("Запусти GTA, чтобы проверить бинд.", "GTA Helper", "Icon!")
        return
    }
    if (IsObject(editorGui))
        editorGui.Hide()
    editorOpen := false
    try WinActivate("ahk_class grcWindow")
    Sleep 300
    RunBindByIndex(currentBind, false)
}

ZoneName(zone) {
    if (zone = 1)
        return "Персонаж"
    if (zone = 2)
        return "Задания"
    return "Обращение"
}

RefreshAnswerList(select := 0) {
    global answerLV, config, editorLoading
    if (!IsObject(answerLV))
        return
    editorLoading := true
    answerLV.Delete()
    for answer in config.answers {
        answerLV.Add("", answer.name, ZoneName(answer.zone), answer.enabled ? "Да" : "Нет", PreviewText(answer.text, 40))
    }
    if (select > 0 && select <= config.answers.Length)
        answerLV.Modify(select, "Select Focus Vis")
    editorLoading := false
}

UpdateAnswerRow(index) {
    global answerLV, config
    if (!IsObject(answerLV) || index < 1 || index > config.answers.Length)
        return
    answer := config.answers[index]
    answerLV.Modify(index, "", answer.name, ZoneName(answer.zone), answer.enabled ? "Да" : "Нет", PreviewText(answer.text, 40))
}

AnswerFocused(ctrl, index) {
    global currentAnswer, editorLoading
    if (editorLoading || index <= 0)
        return
    if (index != currentAnswer) {
        CommitAnswerDetails()
        currentAnswer := index
        LoadAnswerDetails()
    }
}

LoadAnswerDetails() {
    global config, answerControls, currentAnswer, editorLoading
    if (!IsObject(answerControls) || currentAnswer < 1 || currentAnswer > config.answers.Length)
        return
    answer := config.answers[currentAnswer]
    editorLoading := true
    answerControls.enabled.Value := answer.enabled
    answerControls.name.Value := answer.name
    answerControls.zone.Value := answer.zone + 1
    answerControls.text.Value := answer.text
    answerControls.spaceBefore.Value := answer.spaceBefore
    answerControls.spaceAfter.Value := answer.spaceAfter
    answerControls.autoSend.Value := config.settings.reportAutoSend
    answerControls.position.Text := answer.custom
        ? "Позиция: вручную (" . answer.x . ", " . answer.y . ", " . answer.w . "×" . answer.h . ")"
        : "Позиция: автоматически"
    editorLoading := false
}

CommitAnswerDetails() {
    global config, answerControls, currentAnswer, editorDirty
    if (!IsObject(answerControls) || currentAnswer < 1 || currentAnswer > config.answers.Length)
        return
    answer := config.answers[currentAnswer]
    answer.enabled := answerControls.enabled.Value ? 1 : 0
    answer.name := Trim(answerControls.name.Value)
    answer.zone := ClampInt(answerControls.zone.Value - 1, 0, 2)
    answer.text := answerControls.text.Value
    answer.spaceBefore := NormalizeSpaceCount(answerControls.spaceBefore.Value)
    answer.spaceAfter := NormalizeSpaceCount(answerControls.spaceAfter.Value)
    editorDirty := true
    UpdateAnswerRow(currentAnswer)
}

AddAnswer(*) {
    global config, currentAnswer, answerControls
    CommitAnswerDetails()
    config.answers.Push({
        name: "Новый ответ",
        text: "Текст ответа для обращения.",
        zone: 0,
        spaceBefore: 0,
        spaceAfter: 0,
        enabled: 1,
        custom: 0,
        x: 0,
        y: 0,
        w: 240,
        h: 52
    })
    currentAnswer := config.answers.Length
    RefreshAnswerList(currentAnswer)
    LoadAnswerDetails()
    answerControls.name.Focus()
}

DeleteAnswer(*) {
    global config, currentAnswer
    if (currentAnswer < 1 || currentAnswer > config.answers.Length)
        return
    if (MsgBox("Удалить выбранную кнопку обращения?", "GTA Helper", "YesNo Icon?") != "Yes")
        return
    config.answers.RemoveAt(currentAnswer)
    if (currentAnswer > config.answers.Length)
        currentAnswer := config.answers.Length
    RefreshAnswerList(currentAnswer)
    LoadAnswerDetails()
}

MoveAnswerUp(*) {
    MoveAnswer(-1)
}

MoveAnswerDown(*) {
    MoveAnswer(1)
}

MoveAnswer(direction) {
    global config, currentAnswer
    index := currentAnswer
    target := index + direction
    if (index < 1 || index > config.answers.Length || target < 1 || target > config.answers.Length)
        return
    CommitAnswerDetails()
    answer := config.answers[index]
    config.answers.RemoveAt(index)
    config.answers.InsertAt(target, answer)
    currentAnswer := target
    RefreshAnswerList(target)
    LoadAnswerDetails()
}

ResetCurrentAnswerPosition(*) {
    global config, currentAnswer
    if (currentAnswer < 1 || currentAnswer > config.answers.Length)
        return
    config.answers[currentAnswer].custom := 0
    LoadAnswerDetails()
    RefreshReportButtons(true)
}

AnswerAutoSendChanged(ctrl, *) {
    global config, settingsControls
    config.settings.reportAutoSend := ctrl.Value ? 1 : 0
    if (IsObject(settingsControls) && settingsControls.HasOwnProp("reportAutoSend"))
        settingsControls.reportAutoSend.Value := config.settings.reportAutoSend
    SaveConfig(config)
}

SettingsAutoSendChanged(ctrl, *) {
    global config, answerControls
    config.settings.reportAutoSend := ctrl.Value ? 1 : 0
    if (IsObject(answerControls) && answerControls.HasOwnProp("autoSend"))
        answerControls.autoSend.Value := config.settings.reportAutoSend
    SaveConfig(config)
}

CommitSettings() {
    global config, settingsControls
    if (!IsObject(settingsControls))
        return
    s := config.settings
    s.editorKey := NormalizeHotkey(settingsControls.editorKey.Value)
    s.reportKey := NormalizeHotkey(settingsControls.reportKey.Value)
    s.reportKeyAlt := NormalizeHotkey(settingsControls.reportKeyAlt.Value)
    s.cursorKey := NormalizeHotkey(settingsControls.cursorKey.Value)
    s.cursorKeyAlt := NormalizeHotkey(settingsControls.cursorKeyAlt.Value)
    s.overlayKey := NormalizeHotkey(settingsControls.overlayKey.Value)
    s.overlayGameKey := NormalizeHotkey(settingsControls.overlayGameKey.Value)
    s.overlayGameKeyAlt := NormalizeHotkey(settingsControls.overlayGameKeyAlt.Value)
    s.chatKey := NormalizeHotkey(settingsControls.chatKey.Value)
    s.submitKey := NormalizeHotkey(settingsControls.submitKey.Value)
    s.chatOpenDelay := ClampInt(settingsControls.chatOpenDelay.Value, 30, 2000)
    s.commandDelay := ClampInt(settingsControls.commandDelay.Value, 0, 3000)
    s.pasteDelay := ClampInt(settingsControls.pasteDelay.Value, 50, 2000)
    s.repeatGuard := ClampInt(settingsControls.repeatGuard.Value, 0, 3000)
    s.restoreClipboard := settingsControls.restoreClipboard.Value ? 1 : 0
    s.reportOpacity := ClampInt(settingsControls.reportOpacity.Value, 120, 255)
    s.reportScale := ClampInt(settingsControls.reportScale.Value, 80, 140)
    s.reportAutoSend := settingsControls.reportAutoSend.Value ? 1 : 0
    s.showHints := settingsControls.showHints.Value ? 1 : 0
    s.reportHints := settingsControls.reportHints.Value ? 1 : 0
}

CommitEditorAll() {
    global editorGui
    if (!IsObject(editorGui))
        return true
    CommitTemplateDetails()
    CommitBindDetails()
    CommitAnswerDetails()
    CommitSettings()
    return true
}

ClaimValidationKey(map, key, label) {
    if (key = "")
        return ""
    if (map.Has(key))
        return label . " конфликтует с: " . map[key] . " (" . FormatHotkey(key) . ")."
    map[key] := label
    return ""
}

ValidateConfigForSave(cfg) {
    errors := []
    s := cfg.settings

    if (!IsValidHotkey(s.editorKey) || !HasHotkeyModifier(s.editorKey))
        errors.Push("Клавиша редактора должна быть сочетанием, например ^!e.")
    if (!IsValidHotkey(s.overlayKey) || !HasHotkeyModifier(s.overlayKey))
        errors.Push("Глобальная клавиша подсказок должна быть сочетанием, например ^!h.")
    if (NormalizeHotkey(s.editorKey) != "" && NormalizeHotkey(s.editorKey) = NormalizeHotkey(s.overlayKey))
        errors.Push("Клавиша редактора и глобальные подсказки не должны совпадать.")
    if (!IsSimpleSendKey(s.chatKey))
        errors.Push("Клавиша чата должна быть одной клавишей без Ctrl/Alt/Shift, например t.")
    if (!IsSimpleSendKey(s.submitKey))
        errors.Push("Клавиша отправки должна быть одной клавишей без Ctrl/Alt/Shift, например Enter.")

    globalKeys := Map()
    if (s.editorKey != "") {
        err := ClaimValidationKey(globalKeys, NormalizeHotkey(s.editorKey), "Редактор")
        if (err != "")
            errors.Push(err)
    }
    if (s.overlayKey != "") {
        err := ClaimValidationKey(globalKeys, NormalizeHotkey(s.overlayKey), "Глобальные подсказки")
        if (err != "")
            errors.Push(err)
    }

    gameKeys := Map()
    systemGameKeys := [
        [s.reportKey, "Обращения"],
        [s.reportKeyAlt, "Обращения (доп.)"],
        [s.cursorKey, "Свободный курсор"],
        [s.cursorKeyAlt, "Свободный курсор (доп.)"],
        [s.overlayGameKey, "Подсказки в игре"],
        [s.overlayGameKeyAlt, "Подсказки в игре (доп.)"],
        [s.chatKey, "Открытие чата"],
        [s.submitKey, "Отправка"],
        ["Escape", "Закрытие режима"],
        ["LButton", "Сброс распознавателя"]
    ]
    for item in systemGameKeys {
        key := NormalizeHotkey(item[1])
        if (key = "")
            continue
        if (!IsValidHotkey(key)) {
            errors.Push(item[2] . ": не распознана клавиша " . key . ".")
            continue
        }
        err := ClaimValidationKey(gameKeys, key, item[2])
        if (err != "")
            errors.Push(err)
    }

    templateKeys := Map()
    for i, item in cfg.templates {
        if (!item.enabled)
            continue
        trigger := Trim(item.trigger)
        if (trigger = "" || RegExMatch(trigger, "\s") || InStr(trigger, ":"))
            errors.Push("Сокращение №" . i . ": нужно одно слово без пробелов и двоеточия.")
        if (Trim(item.text) = "")
            errors.Push("Сокращение №" . i . ": пустой текст.")
        if (item.context != "reports" && item.context != "chat" && item.context != "both")
            errors.Push("Сокращение №" . i . ": неверный режим.")
        if (trigger = "")
            continue
        variants := item.layoutVariants ? TriggerVariants(trigger) : [trigger]
        contexts := item.context = "both" ? ["chat", "reports"] : [item.context]
        for variant in variants {
            for context in contexts {
                key := context . "|" . StrLower(variant)
                if (templateKeys.Has(key))
                    errors.Push("Повтор сокращения «" . variant . "» в режиме «" . TemplateContextName(context) . "».")
                else
                    templateKeys[key] := "Сокращение №" . i
            }
        }
    }

    chatCommands := Map()
    for i, bind in cfg.binds {
        if (!bind.enabled)
            continue
        if (Trim(bind.name) = "")
            errors.Push("Бинд №" . i . ": пустое название.")
        if (Trim(bind.value) = "")
            errors.Push("Бинд №" . i . ": пустое действие.")
        if (bind.hotkey != "") {
            if (!IsValidHotkey(bind.hotkey)) {
                errors.Push("Бинд «" . bind.name . "»: не распознана клавиша " . bind.hotkey . ".")
            } else {
                err := ClaimValidationKey(gameKeys, NormalizeHotkey(bind.hotkey), "Бинд «" . bind.name . "»")
                if (err != "")
                    errors.Push(err)
            }
        }
        if (bind.chatCommand != "") {
            if (RegExMatch(bind.chatCommand, "\s"))
                errors.Push("Бинд «" . bind.name . "»: чат-команда не должна содержать пробелы.")
            for variant in TriggerVariants(bind.chatCommand) {
                key := StrLower(variant)
                if (chatCommands.Has(key))
                    errors.Push("Чат-команда «" . bind.chatCommand . "» повторяется.")
                else
                    chatCommands[key] := bind.name
            }
        }
        if (bind.type != "text" && bind.type != "command" && bind.type != "keys" && bind.type != "sequence")
            errors.Push("Бинд «" . bind.name . "»: неизвестный тип действия.")
        if (bind.type = "keys") {
            action := NormalizeActionHotkey(bind.value)
            if (action = "" || (SubStr(action, 1, 1) != "{" && !IsValidHotkey(action)))
                errors.Push("Бинд «" . bind.name . "»: не распознано действие клавишами " . bind.value . ".")
        }
        if (bind.type = "text") {
            for trigger in SplitTriggers(bind.triggers) {
                if (RegExMatch(trigger, "\s") || InStr(trigger, ":")) {
                    errors.Push("Бинд «" . bind.name . "»: сокращение «" . trigger . "» должно быть без пробелов и двоеточия.")
                    continue
                }
                variants := bind.layoutVariants ? TriggerVariants(trigger) : [trigger]
                for variant in variants {
                    key := "chat|" . StrLower(variant)
                    if (templateKeys.Has(key))
                        errors.Push("Сокращение «" . variant . "» бинда «" . bind.name . "» уже используется.")
                    else
                        templateKeys[key] := bind.name
                }
            }
        }
    }

    for key, label in gameKeys {
        if (!globalKeys.Has(key))
            continue
        errors.Push("Глобальная клавиша " . FormatHotkey(key) . " совпадает с игровой: " . label . ".")
    }

    for i, answer in cfg.answers {
        if (!answer.enabled)
            continue
        if (Trim(answer.name) = "")
            errors.Push("Кнопка обращения №" . i . ": пустое название.")
        if (Trim(answer.text) = "")
            errors.Push("Кнопка обращения №" . i . ": пустой текст.")
        if (answer.zone < 0 || answer.zone > 2)
            errors.Push("Кнопка обращения №" . i . ": неверная зона.")
    }

    if (errors.Length) {
        message := ""
        for i, error in errors {
            if (i > 12)
                break
            message .= "• " . error . "`n"
        }
        if (errors.Length > 12)
            message .= "… и ещё ошибок: " . (errors.Length - 12)
        MsgBox(message, "GTA Helper — проверь настройки", "Icon!")
        return false
    }
    return true
}

SaveEditorAndReload(*) {
    global config
    if (!CommitEditorAll())
        return
    if (!ValidateConfigForSave(config))
        return
    SaveConfig(config)
    Reload()
}

ShowEditorAt(tabIndex := 1, itemIndex := 0) {
    global editorGui, editorTabs, answerLV, currentAnswer, editorLoading, config
    ShowEditor()
    if (!IsObject(editorGui))
        return
    if (IsObject(editorTabs))
        editorTabs.Value := tabIndex
    if (tabIndex = 3 && itemIndex > 0 && itemIndex <= config.answers.Length) {
        editorLoading := true
        currentAnswer := itemIndex
        answerLV.Modify(itemIndex, "Select Focus Vis")
        LoadAnswerDetails()
        editorLoading := false
    }
}

ShowEditor(*) {
    global editorGui, editorOpen, overlayVisible, overlay, reportLayoutMode
    if (reportLayoutMode)
        StopLayoutEditor()
    if (IsObject(editorGui)) {
        editorGui.Show()
        editorOpen := true
        return
    }
    BuildEditor()
    editorOpen := true
    if (overlayVisible && IsObject(overlay)) {
        overlay.Hide()
        overlayVisible := false
    }
    editorGui.Show("w1020 h680")
    try WinActivate("ahk_id " . editorGui.Hwnd)
    LoadTemplateDetails()
    LoadBindDetails()
    LoadAnswerDetails()
}

ToggleEditorHotkey(*) {
    global editorGui, editorOpen
    if (IsObject(editorGui) && editorOpen) {
        CloseEditor()
    } else {
        ShowEditor()
    }
}

CloseEditor(*) {
    global editorGui, editorOpen, editorDirty, currentTemplate, currentBind, currentAnswer, config
    if (editorDirty) {
        answer := MsgBox("Закрыть редактор? Несохранённые изменения будут потеряны.", "GTA Helper", "YesNo Icon?")
        if (answer != "Yes")
            return
        config := LoadConfig()
    }
    if IsObject(editorGui) {
        try editorGui.Destroy()
    }
    editorGui := 0
    editorOpen := false
    editorDirty := false
    currentTemplate := 0
    currentBind := 0
    currentAnswer := 0
    RefreshReportButtons(true)
}

ResetAll(*) {
    global config
    if (MsgBox("Вернуть все сокращения, бинды, кнопки и клавиши к исходным?", "Сброс", "YesNo Icon?") != "Yes")
        return
    config := DefaultConfig()
    SaveConfig(config)
    Reload()
}

OpenConfigFolder(*) {
    global configPath
    if FileExist(configPath)
        Run("explorer.exe /select,`"" . configPath . "`"")
    else {
        SplitPath(configPath, , &directory)
        Run("explorer.exe `"" . directory . "`"")
    }
}

ExportImportSettings(*) {
    global config, configPath
    choice := MsgBox("Да — экспортировать настройки в файл.`nНет — импортировать настройки из файла.", "GTA Helper", "YesNoCancel Icon?")
    if (choice = "Cancel")
        return
    if (choice = "Yes") {
        CommitEditorAll()
        SaveConfig(config)
        target := FileSelect("S16", A_Desktop . "\GTA_Helper-backup.ini", "Экспорт настроек", "INI (*.ini)")
        if (target != "") {
            FileCopy(configPath, target, 1)
            TrayTip("Настройки экспортированы", target, 1)
        }
    } else {
        source := FileSelect(1, A_Desktop, "Импорт настроек", "INI (*.ini)")
        if (source = "" || !FileExist(source))
            return
        if (IniRead(source, "General", "Version", "") = "") {
            MsgBox("Это не похоже на файл настроек GTA Helper.", "GTA Helper", "Icon!")
            return
        }
        if (MsgBox("Заменить текущие настройки выбранным файлом?", "GTA Helper", "YesNo Icon?") != "Yes")
            return
        FileCopy(source, configPath, 1)
        Reload()
    }
}

config := LoadConfig()
if !FileExist(configPath)
    SaveConfig(config)

overlayUserHidden := !config.settings.showHints
CloseOldCopies()
BuildOverlay()

registrationErrors := RegisterAllHotkeys()
hotstringErrors := RegisterAllHotstrings()
OnMessage(0x201, ReportLayoutMouseDown)
OnMessage(0x203, ReportLayoutDoubleClick)

A_TrayMenu.Add("Редактор / клавиши", ShowEditor)
A_TrayMenu.Add("Подсказки вкл/выкл", ToggleOverlay)
A_TrayMenu.Add("Папка настроек", OpenConfigFolder)
A_TrayMenu.Add("Выход", (*) => ExitApp())
A_TrayMenu.Default := "Редактор / клавиши"
A_IconTip := "Russia Online Helper v" . helperVersion

RefreshOverlay()
SetTimer RefreshOverlay, 250
WatchGTA()
SetTimer WatchGTA, 1000

startupMessage := "Редактор: " . FormatHotkey(config.settings.editorKey) . " или меню в трее"
startupErrors := ""
if (configLoadWarning != "")
    startupErrors .= configLoadWarning
if (registrationErrors != "")
    startupErrors .= (startupErrors = "" ? "" : "`n") . registrationErrors
if (hotstringErrors != "")
    startupErrors .= (startupErrors = "" ? "" : "`n") . hotstringErrors
if (startupErrors != "")
    TrayTip("GTA Helper: есть ошибки", startupErrors, 3)
else
    TrayTip("GTA Helper v" . helperVersion . " запущен", startupMessage, 1)
