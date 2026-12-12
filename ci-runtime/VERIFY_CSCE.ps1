# Run in the extracted package BEFORE installing. Read-only verification.
$ErrorActionPreference = 'Stop'
try {
    $root = $PSScriptRoot
    $manifest = Get-Content -LiteralPath (Join-Path $root 'CSCE_MANIFEST.json') -Raw | ConvertFrom-Json
    if ($manifest.version -ne '0.79.0' -or $manifest.channel -ne 'experimental' -or
        $manifest.milestone -ne 'cooperative_beta_candidate' -or $manifest.gameplay_validated -ne $false) {
        throw 'Unexpected CSCE package identity'
    }
    $upstream = (Get-Content -LiteralPath (Join-Path $root 'OPENXRAY_COMMIT.txt') -Raw).Trim()
    if ($upstream -ne 'e973013044fd9afcfa4eb214a811988d14b71a0d' -or
        $upstream -ne $manifest.openxray_commit -or $manifest.source_commit -notmatch '^[a-f0-9]{40}$') {
        throw 'Unexpected source revision'
    }
    foreach ($required in @('bin/xrEngine.exe','bin/xrGame.dll','bin/csce_bridge.dll','bin/csce_server.exe',
                           'bin/csce_launcher.exe','bin/csce_coop_menu.exe','bin/csce_client.exe',
                           'csce_playtest.py','PLAYTEST_RU.md','OPENXRAY_COMMIT.txt')) {
        if (-not $manifest.files.PSObject.Properties[$required]) { throw "Missing file in manifest: $required" }
    }
    $base = [IO.Path]::GetFullPath($root).TrimEnd('\') + '\'
    $count = 0
    foreach ($entry in $manifest.files.PSObject.Properties) {
        $name = $entry.Name
        if ([IO.Path]::IsPathRooted($name) -or $name -match '(^|/)\.\.(/|$)|\\|:') { throw "Invalid manifest path: $name" }
        $path = [IO.Path]::GetFullPath((Join-Path $base $name))
        if (!$path.StartsWith($base,[StringComparison]::OrdinalIgnoreCase)) { throw "Outside package: $name" }
        $file = Get-Item -LiteralPath $path
        if ($file.PSIsContainer -or $file.Length -ne $entry.Value.size) { throw "Size mismatch: $name" }
        $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
        if ($hash -ne $entry.Value.sha256) { throw "SHA256 mismatch: $name" }
        $count++
    }
    if ($count -eq 0) { throw 'Empty manifest' }
    Write-Host "Verified $count files for CSCE $($manifest.version) at $($manifest.source_commit)"
    exit 0
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
}
