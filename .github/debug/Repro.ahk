#Requires AutoHotkey v2.0
OnError LogErr
LogErr(err, mode) {
    FileAppend "UNHANDLED: " . err.Message . "`n" . err.Stack . "`n", A_ScriptDir . "\result.txt"
    ExitApp
}
IsGameHotkeyContext(name := "") {
    return true
}
Test(label, fn) {
    try {
        fn()
        FileAppend label . ": OK`n", A_ScriptDir . "\result.txt"
    } catch as err {
        FileAppend label . ": " . err.Message . "`n", A_ScriptDir . "\result.txt"
    }
}
try FileDelete A_ScriptDir . "\result.txt"
Test("direct name", (*) => HotIf(IsGameHotkeyContext))
Test("Func inline", (*) => HotIf(Func("IsGameHotkeyContext")))
Test("Func var", (*) => (cb := Func("IsGameHotkeyContext"), HotIf(cb)))
Test("string name", (*) => HotIf("IsGameHotkeyContext"))
Test("lambda", (*) => HotIf((*) => true))
Test("expr", (*) => HotIf("WinActive(`"ahk_class Notepad`")"))
HotIf()
ExitApp
