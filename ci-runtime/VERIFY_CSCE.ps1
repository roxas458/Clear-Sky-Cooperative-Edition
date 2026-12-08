# Run in the extracted package BEFORE installing. Read-only verification.
$ErrorActionPreference = 'Stop'
try {
    $root = $PSScriptRoot
    $manifest = Get-Content -LiteralPath (Join-Path $root 'CSCE_MANIFEST.json') -Raw | ConvertFrom-Json
    if ($manifest.version -ne '0.30.0' -or $manifest.channel -ne 'experimental') { throw 'Wrong package version' }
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
    Write-Host "OK: $count manifest files verified. This is not a gameplay test."
    exit 0
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
}
