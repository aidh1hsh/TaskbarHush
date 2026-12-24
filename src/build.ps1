$ErrorActionPreference="Stop"
Push-Location $PSScriptRoot
try {
    windres taskbarhush.rc -o "$env:TEMP\taskbarhushRes.o"
    if($LASTEXITCODE){throw "windres failed"}
    g++ main.cpp settings.cpp edge.cpp appearance.cpp "$env:TEMP\taskbarhushRes.o" -Os -s -static -mwindows -lole32 -lcrypt32 -o taskbarhush.new.exe
    if($LASTEXITCODE){throw "g++ failed"}
    Copy-Item -Force taskbarhush.new.exe ..\TaskbarHush.exe
    Remove-Item -LiteralPath .\taskbarhush.new.exe
} finally {Pop-Location}



