# scripts/check-upstream-drift.ps1 -- compare shared layers with the upstream MyProt tree.
#
# Only the layers that are expected to stay close to upstream are compared:
# core libraries, the management plane and the built-in protocol definitions.
# Product-layer forks (App, webui, scripts, docs) are intentionally excluded.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File scripts\check-upstream-drift.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\check-upstream-drift.ps1 -Upstream D:\workSpaces\c++\MyProt-master
#
# Exit codes: 0 = no drift, 1 = drift detected (CI can use this as a reminder).

param(
    [string]$Upstream = "",
    [string[]]$Paths = @(
        "src\Core",
        "src\Engine",
        "src\Transport",
        "src\Gateway",
        "src\Polling",
        "src\Service",
        "src\WebApi",
        "configs\protocols"
    )
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($Upstream)) {
    $Upstream = Join-Path (Split-Path -Parent $root) "MyProt-master"
}

if (-not (Test-Path $Upstream)) {
    Write-Host ("[drift] upstream not found: " + $Upstream) -ForegroundColor Red
    exit 1
}

$allowed = @(".hpp", ".h", ".cpp", ".json", ".txt")

# Line endings (CRLF vs LF) and a UTF-8 BOM are checkout artifacts, not drift.
function Get-NormalizedHash([string]$path) {
    $bytes = [System.IO.File]::ReadAllBytes($path)
    if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
        $bytes = $bytes[3..($bytes.Length - 1)]
    }
    $text = [System.Text.Encoding]::UTF8.GetString($bytes)
    $text = $text -replace "`r`n", "`n"
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $hash = $sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($text))
    } finally {
        $sha.Dispose()
    }
    return ([System.BitConverter]::ToString($hash) -replace "-", "")
}

function Get-HashTable([string]$base, [string]$rel) {
    $table = @{}
    $dir = Join-Path $base $rel
    if (-not (Test-Path $dir)) { return $table }
    Get-ChildItem -Path $dir -Recurse -File -ErrorAction SilentlyContinue |
        Where-Object {
            ($allowed -contains $_.Extension) -and
            ($_.FullName -notmatch '[\\/]build[\\/]') -and
            ($_.FullName -notmatch '[\\/]node_modules[\\/]')
        } |
        ForEach-Object {
            $r = $_.FullName.Substring($dir.Length).TrimStart('\', '/')
            $table[$r] = (Get-NormalizedHash -Path $_.FullName)
        }
    return $table
}

Write-Host ""
Write-Host ("[drift] fork     : " + $root)
Write-Host ("[drift] upstream : " + $Upstream)
Write-Host ""

$totalChanged = 0

foreach ($rel in $Paths) {
    $fork = Get-HashTable $root $rel
    $up = Get-HashTable $Upstream $rel

    $changed = @()
    $forkOnly = @()
    $upOnly = @()

    foreach ($k in $fork.Keys) {
        if ($up.ContainsKey($k)) {
            if ($fork[$k] -ne $up[$k]) { $changed += $k }
        } else {
            $forkOnly += $k
        }
    }
    foreach ($k in $up.Keys) {
        if (-not $fork.ContainsKey($k)) { $upOnly += $k }
    }

    $same = $fork.Keys.Count - $changed.Count - $forkOnly.Count
    $drift = $changed.Count + $forkOnly.Count + $upOnly.Count
    $totalChanged += $drift

    $color = if ($drift -eq 0) { "Green" } else { "Yellow" }
    Write-Host ("{0,-26} same={1,-3} changed={2,-3} forkOnly={3,-3} upstreamOnly={4,-3}" -f `
        $rel, $same, $changed.Count, $forkOnly.Count, $upOnly.Count) -ForegroundColor $color

    foreach ($k in ($changed | Sort-Object)) { Write-Host ("   CHANGED       " + $k) }
    foreach ($k in ($forkOnly | Sort-Object)) { Write-Host ("   FORK-ONLY     " + $k) }
    foreach ($k in ($upOnly | Sort-Object)) { Write-Host ("   UPSTREAM-ONLY " + $k) }
}

Write-Host ""
if ($totalChanged -eq 0) {
    Write-Host "[drift] no drift in shared layers" -ForegroundColor Green
    exit 0
}

Write-Host ("[drift] " + $totalChanged + " differing file(s) -- review before syncing") -ForegroundColor Yellow
exit 1
