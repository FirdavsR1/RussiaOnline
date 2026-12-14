#Requires AutoHotkey v2.0
OnError LogErr
LogErr(err, mode) {
    FileAppend "UNHANDLED: " . err.Message . "`n" . err.Stack . "`n", A_ScriptDir . "\result.txt"
    ExitApp
}
IsGameHotkeyContext(name := "") {
    return true
}
try {
    HotIf(Func("IsGameHotkeyContext"))
    FileAppend "STEP1 OK", A_ScriptDir . "\result.txt"
    HotIf()
    FileAppend "`nALL OK", A_ScriptDir . "\result.txt"
} catch as err {
    FileAppend "CAUGHT: " . err.Message . "`n" . err.Stack . "`n", A_ScriptDir . "\result.txt"
}
ExitApp
