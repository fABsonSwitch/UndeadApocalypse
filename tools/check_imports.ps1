param([Parameter(Mandatory)][string]$Instance)
$ErrorActionPreference='Stop'
$dll="bin/fABsUndeadApocalypse/fABsUndeadApocalypse.dll"
$exports=dumpbin /exports $dll
if (!($exports -match '\bll_mod_load\b')) {throw "Missing LeviLamina entry point"}
$imports=dumpbin /imports $dll | Out-String
if ($imports -notmatch '(?s)delay load imports:.*tacz\.dll') {throw 'Expected delay-loaded TACZ'}
foreach ($name in 'LeviLamina','tacz') {
    $provided=dumpbin /exports "$Instance/mods/$name/$name.dll" | ForEach-Object {
        if ($_ -match '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(\S+)') {$Matches[1]}
    }
    $used=@(dumpbin "/imports:$name.dll" $dll | ForEach-Object {
        if ($_ -match '^\s+(?:[0-9A-F]{16}\s+)?[0-9A-F]+\s+(\?\S+)') {$Matches[1]}
    })
    if (!$used.Count) {throw "No named imports found for $name"}
    foreach ($symbol in $used) {
        if ($symbol -cnotin $provided) {throw "Missing export in $name.dll - $symbol"}
    }
    Write-Output "Matched $($used.Count) decorated $name imports"
}
