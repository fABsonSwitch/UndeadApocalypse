param([Parameter(Mandatory)][string]$TaczSource, [string]$Python='python')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
$TaczSource=(Resolve-Path -LiteralPath $TaczSource).Path
Push-Location "$PSScriptRoot/.."
try {
    & $Python tools/sdk.py $TaczSource
    & $Python tools/menu.py
    llvm-lib /machine:x64 /def:tools/tacz.def /out:build/tacz.lib
    xmake f -a x64 -m release -p windows --target_type=client -y
    xmake -y
    & $Python tools/package.py
    $zip = Get-ChildItem dist/*-dev.*-windows-x64.zip | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    & $Python tools/check_package.py $zip.FullName
} finally {
    Pop-Location
}
