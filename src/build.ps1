param([string]$Version)

$ErrorActionPreference = 'Stop'
$flags = '0'
if (-not $PSBoundParameters.ContainsKey('Version')) {
    $Version = '0.0.0'
    $flags = 'VS_FF_PRERELEASE'
}
if ($Version -cnotmatch '^v?(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\z') {
    throw 'Expected a version like v1.2.3 or 1.2.3'
}
$major, $minor, $patch = $Version.TrimStart('v').Split('.')
foreach ($part in $major, $minor, $patch) {
    if ([int]$part -gt 65535) { throw 'Version components must be in 0..65535' }
}

Push-Location $PSScriptRoot
try {
    windres "-DVER_MAJOR=$major" "-DVER_MINOR=$minor" "-DVER_PATCH=$patch" "-DVER_FLAGS=$flags" taskbarhush.rc -o taskbarhushRes.o
    if ($LASTEXITCODE) { throw 'windres failed' }
    g++ main.cpp settings.cpp edge.cpp appearance.cpp taskbarhushRes.o -Os -s -static -mwindows -lole32 -lcrypt32 -o taskbarhush.new.exe
    if ($LASTEXITCODE) { throw 'g++ failed' }
    Copy-Item -Force taskbarhush.new.exe ..\TaskbarHush.exe
} finally {
    Remove-Item -LiteralPath .\taskbarhushRes.o, .\taskbarhush.new.exe -ErrorAction SilentlyContinue
    Pop-Location
}
