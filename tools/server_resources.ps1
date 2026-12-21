# Run once per dedicated server world while the server is stopped.
[CmdletBinding(SupportsShouldProcess)]
param([Parameter(Mandatory)][string]$World)
$ErrorActionPreference = 'Stop'
$directory = Get-Item -LiteralPath $World
if (!$directory.PSIsContainer -or !(Test-Path -LiteralPath (Join-Path $directory.FullName 'level.dat') -PathType Leaf)) {
    throw 'Specify the directory of an existing dedicated server world.'
}
$manifest = Get-Content -LiteralPath "$PSScriptRoot/manifest.json" -Raw | ConvertFrom-Json
if ($manifest.platform -ne 'server') { throw 'Use the server package.' }
$file = Join-Path $directory.FullName 'world_resource_packs.json'
$existing = @()
if (Test-Path -LiteralPath $file) {
    $text = [IO.File]::ReadAllText($file)
    if (!$text.TrimStart().StartsWith('[')) { throw 'Expected a JSON array. No changes made.' }
    $existing = @($text | ConvertFrom-Json)
    foreach ($entry in $existing) { if (!$entry.pack_id) { throw 'Invalid pack entry. No changes made.' } }
}
$cfg = Get-Content -LiteralPath "$PSScriptRoot/default-config.json" -Raw | ConvertFrom-Json
if (Test-Path -LiteralPath "$PSScriptRoot/config/config.json") {
    $custom = Get-Content -LiteralPath "$PSScriptRoot/config/config.json" -Raw | ConvertFrom-Json
    foreach ($key in 'enabled','vanillaSkins','tissouTextures','tissouAudio') {
        if ($null -ne $custom.$key) { $cfg.$key = $custom.$key }
    }
}
# LeviLamina registers each mod's resource_packs directory as a source.
# The selected world's stack determines what a connecting client downloads.
$includeVisuals = $cfg.enabled -and !$cfg.vanillaSkins -and $cfg.tissouTextures
$ordered = @()
foreach ($pack in 'ua_visuals','ua_audio','ua_effects') {
    $path = "$PSScriptRoot/resource_packs/$pack/manifest.json"
    if (!(Test-Path -LiteralPath $path)) { $path += '.off' }
    $info = (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json).header
    if (!$info.uuid -or !$info.version) { throw "Invalid manifest for $pack" }
    $existing = @($existing | Where-Object { $_.pack_id -ne $info.uuid })
    if (!$cfg.enabled -or ($pack -ne 'ua_effects' -and !$includeVisuals) -or ($pack -eq 'ua_audio' -and !$cfg.tissouAudio)) { continue }
    $ordered += [ordered]@{ pack_id=$info.uuid; version=$info.version }
}
$result = ConvertTo-Json -InputObject @($ordered + $existing) -Depth 64
if ($result -eq $text) { Write-Output 'Stack already matches.'; return }
if ($PSCmdlet.ShouldProcess($file,'Register bundled resource packs and preserve other entries')) {
    $temp = "$file.$([guid]::NewGuid()).tmp"
    [IO.File]::WriteAllText($temp,$result,[Text.UTF8Encoding]::new($false))
    if (Test-Path -LiteralPath $file) {
        [IO.File]::Replace($temp,$file,"$file.$([guid]::NewGuid()).bak")
    } else { [IO.File]::Move($temp,$file) }
    Write-Output "Registered $($ordered.Count) packs in $file"
}
