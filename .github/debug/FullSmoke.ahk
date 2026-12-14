#Requires AutoHotkey v2.0
#SingleInstance Off
OnError FullSmokeError

FullSmokeError(err, mode) {
    FileAppend "UNHANDLED: " . err.Message . "`n" . err.Stack . "`n", A_ScriptDir . "\full-result.txt"
    ExitApp
}
try FileDelete A_ScriptDir . "\full-result.txt"
#Include "..\..\GTA_Helper.ahk"
FileAppend "STARTUP OK`n", A_ScriptDir . "\full-result.txt"
FileAppend "hotkeys: " . registrationErrors . "`nhotstrings: " . hotstringErrors . "`n", A_ScriptDir . "\full-result.txt"
try {
    BuildEditor()
    FileAppend "EDITOR OK`n", A_ScriptDir . "\full-result.txt"
    beforeTemplates := config.templates.Length
    AddTemplate()
    beforeBinds := config.binds.Length
    AddBindOfType("text")
    if (config.templates.Length != beforeTemplates + 1 || config.binds.Length != beforeBinds + 1)
        throw Error("Add controls failed")
    CommitEditorAll()
    FileAppend "EDITOR ACTIONS OK`n", A_ScriptDir . "\full-result.txt"
    editorGui.Destroy()
    editorGui := 0
    editorOpen := false
} catch as err {
    FileAppend "EDITOR ERROR: " . err.Message . "`n" . err.Stack . "`n", A_ScriptDir . "\full-result.txt"
}
configPath := A_Temp . "\GTA_Helper_full_smoke.ini"
try FileDelete configPath
cfg := DefaultConfig()
cfg.templates[1].spaceBefore := 2
cfg.binds[1].hotkey := "^+F1"
cfg.binds[1].chatCommand := ".roof"
cfg.answers[1].spaceAfter := 3
SaveConfig(cfg)
loaded := LoadConfig()
if (loaded.templates[1].spaceBefore != 2 || loaded.binds[1].hotkey != "^+F1" || loaded.binds[1].chatCommand != ".roof" || loaded.answers[1].spaceAfter != 3)
    FileAppend "PERSISTENCE ERROR`n", A_ScriptDir . "\full-result.txt"
else
    FileAppend "PERSISTENCE OK`n", A_ScriptDir . "\full-result.txt"
FileAppend "DONE`n", A_ScriptDir . "\full-result.txt"
SetTimer () => ExitApp(), -300
