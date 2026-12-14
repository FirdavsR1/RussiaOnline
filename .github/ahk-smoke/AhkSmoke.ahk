#Requires AutoHotkey v2.0
#SingleInstance Off
OnError AhkSmokeError

AhkSmokeError(err, mode) {
    FileAppend "RUNTIME ERROR: " . err.Message . "`n" . err.Stack . "`n", "*"
    ExitApp 90
}

#Include "..\..\GTA_Helper.ahk"

FileAppend "LOADED templates=" . config.templates.Length . " binds=" . config.binds.Length . " answers=" . config.answers.Length . "`n", "*"
if (config.templates.Length != 10 || config.binds.Length != 8 || config.answers.Length != 10)
    ExitApp 10
if (registrationErrors != "") {
    FileAppend "HOTKEY ERRORS: " . registrationErrors . "`n", "*"
    ExitApp 11
}
if (hotstringErrors != "") {
    FileAppend "HOTSTRING ERRORS: " . hotstringErrors . "`n", "*"
    ExitApp 12
}

configPath := A_Temp . "\GTA_Helper_smoke.ini"
try FileDelete configPath
cfg := DefaultConfig()
cfg.templates[1].trigger := "тест"
cfg.templates[1].spaceBefore := 2
cfg.templates[1].spaceAfter := 3
cfg.binds[1].hotkey := "^+F1"
cfg.binds[1].chatCommand := ".roof"
cfg.binds[1].spaceBefore := 4
cfg.binds[1].spaceAfter := 5
cfg.answers[1].spaceAfter := 6
SaveConfig(cfg)
loaded := LoadConfig()
if (loaded.templates[1].trigger != "тест" || loaded.templates[1].spaceBefore != 2 || loaded.templates[1].spaceAfter != 3)
    ExitApp 20
if (loaded.binds[1].hotkey != "^+F1" || loaded.binds[1].chatCommand != ".roof" || loaded.binds[1].spaceBefore != 4 || loaded.binds[1].spaceAfter != 5)
    ExitApp 21
if (loaded.answers[1].spaceAfter != 6)
    ExitApp 22
if (!ValidateConfigForSave(DefaultConfig()))
    ExitApp 23

try {
    BuildEditor()
    FileAppend "EDITOR built templates=" . config.templates.Length . " binds=" . config.binds.Length . "`n", "*"
    if (!IsObject(editorGui) || !IsObject(bindControls.hotkey) || !IsObject(templateControls.trigger))
        ExitApp 30
    if (bindControls.hotkey.Value != config.binds[1].hotkey)
        ExitApp 31
    beforeTemplates := config.templates.Length
    AddTemplate()
    if (config.templates.Length != beforeTemplates + 1)
        ExitApp 32
    beforeBinds := config.binds.Length
    AddBindOfType("text")
    if (config.binds.Length != beforeBinds + 1)
        ExitApp 33
    CommitEditorAll()
    editorGui.Destroy()
    editorGui := 0
    editorOpen := false
    editorDirty := false
} catch as err {
    FileAppend "EDITOR ERROR: " . err.Message . "`n" . err.Stack . "`n", "*"
    ExitApp 34
}

FileAppend "SMOKE OK`n", "*"
SetTimer () => ExitApp(0), -500
