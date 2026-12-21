param([Parameter(Mandatory)][string]$TaczSource, [string]$Python='python',
    [ValidateSet('client','server')][string]$TargetType='client')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
$TaczSource=(Resolve-Path -LiteralPath $TaczSource).Path
Push-Location "$PSScriptRoot/.."
try {
    & $Python tools/sdk.py $TaczSource
    & $Python tools/menu.py
    llvm-lib /machine:x64 /def:tools/tacz.def /out:build/tacz.lib
    xmake f -a x64 -m release -p windows --target_type=$TargetType -y
    xmake -y
    & $Python tools/package.py
    $platform = (Get-Culture).TextInfo.ToTitleCase($TargetType.ToLowerInvariant())
    & $Python tools/check_package.py "dist/fABs-Undead-Apocalypse-$platform-x64-Windows.zip"
} finally {
    Pop-Location
}
