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
    & $Python tools/check_package.py dist/UndeadApocalypse-0.1.0-dev-client-windows-x64.zip
} finally {
    Pop-Location
}
