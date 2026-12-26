# scripts/smoke.ps1 -- lite-edition API smoke test.
#
# Starts the packaged gateway on a temporary config copy and asserts the
# edition contract over HTTP:
#   /health                                -> edition=lite, protocolsReadOnly=true
#   GET    /api/config/protocols           -> 200
#   PUT    /api/config/protocols/<name>    -> 403 (built-in protocols are read-only)
#   DELETE /api/config/protocols/<name>    -> 403
#   POST   /api/config/protocols/<name>/backups/<tag>/restore -> 403
#   PUT    /api/config/tags/<name>         -> 200 (devices/tags stay editable)
#
# Optional variables-only mode (UNIPROTOGATE_VARIABLES_ONLY=1, see README.zh.md):
#   /health variablesOnly=true; PUT/DELETE /api/config/tags/* and tags restore -> 403;
#   GET/PUT /api/variables maintains the tags array only (engineering fields untouched).
#
# The temp config directory is deleted afterwards, so the repository configs
# are never modified. Exit codes: 0 = pass, 1 = failure.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File scripts\smoke.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\smoke.ps1 -Config Debug -Platform Win32

param(
    [string]$Config = "Release",
    [string]$Platform = "x64",
    [int]$Port = 0,
    [int]$StartupTimeoutSec = 20
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root ("build\{0}\{1}\bin\UniProtoGate.exe" -f $Config, $Platform)

function Write-Head([string]$text) {
    Write-Host ""
    Write-Host "============================================================"
    Write-Host " $text"
    Write-Host "============================================================"
}

if (-not (Test-Path $exe)) {
    Write-Host ("[smoke] missing binary: " + $exe) -ForegroundColor Red
    exit 1
}

function Test-PortFree([int]$p) {
    $listener = $null
    try {
        $listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Loopback, $p)
        $listener.Start()
        return $true
    } catch {
        return $false
    } finally {
        if ($listener -ne $null) { try { $listener.Stop() } catch { } }
    }
}

if ($Port -eq 0) {
    $Port = 18080
    while (-not (Test-PortFree $Port) -and $Port -lt 18100) { $Port++ }
}
$base = "http://127.0.0.1:" + $Port

$failures = 0
function Check([string]$name, [bool]$ok, [string]$detail) {
    if ($ok) {
        Write-Host ("  PASS  " + $name)
    } else {
        $script:failures++
        Write-Host ("  FAIL  " + $name + "   [" + $detail + "]") -ForegroundColor Red
    }
}

function Invoke-Api([string]$method, [string]$path, [string]$body) {
    $params = @{
        Uri         = ($script:base + $path)
        Method      = $method
        UseBasicParsing = $true
        TimeoutSec  = 10
    }
    if ($body -ne $null -and $body -ne "") {
        $params.Body = $body
        $params.ContentType = "application/json"
    }
    try {
        $r = Invoke-WebRequest @params
        return [pscustomobject]@{ Code = [int]$r.StatusCode; Body = [string]$r.Content }
    } catch {
        $resp = $_.Exception.Response
        if ($resp -ne $null) {
            return [pscustomobject]@{ Code = [int]$resp.StatusCode; Body = "" }
        }
        return [pscustomobject]@{ Code = -1; Body = [string]$_.Exception.Message }
    }
}

$workRoot = Join-Path $root "build"
$work = Join-Path $workRoot ("smoke-" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$cfg = Join-Path $work "configs"
$outLog = Join-Path $work "stdout.log"
$errLog = Join-Path $work "stderr.log"
$proc = $null

New-Item -ItemType Directory -Path $workRoot -Force | Out-Null
New-Item -ItemType Directory -Path $work -Force | Out-Null
Copy-Item -Path (Join-Path $root "configs") -Destination $cfg -Recurse

try {
    Write-Head ("START UniProtoGate  config=" + $Config + "|" + $Platform + "  port=" + $Port)
    Write-Host ("  exe: " + $exe)
    $cliArgs = @("--config", $cfg, "--port", "$Port")
    $proc = Start-Process -FilePath $exe -ArgumentList $cliArgs -PassThru `
        -RedirectStandardOutput $outLog -RedirectStandardError $errLog

    $health = $null
    $deadline = (Get-Date).AddSeconds($StartupTimeoutSec)
    while ((Get-Date) -lt $deadline) {
        if ($proc.HasExited) { break }
        try {
            $r = Invoke-WebRequest -Uri ($base + "/health") -UseBasicParsing -TimeoutSec 2
            if ([int]$r.StatusCode -eq 200) { $health = [string]$r.Content; break }
        } catch { }
        Start-Sleep -Milliseconds 300
    }

    if ($health -eq $null) {
        $failures++
        Write-Host "  FAIL  gateway did not become healthy" -ForegroundColor Red
        if (Test-Path $outLog) { Get-Content $outLog -Tail 30 | ForEach-Object { Write-Host ("   out| " + $_) } }
        if (Test-Path $errLog) { Get-Content $errLog -Tail 30 | ForEach-Object { Write-Host ("   err| " + $_) } }
    } else {
        Write-Head "EDITION CONTRACT"
        Check "/health returns edition=lite" ($health -match '"edition"\s*:\s*"lite"') $health
        Check "/health returns protocolsReadOnly=true" ($health -match '"protocolsReadOnly"\s*:\s*true') $health

        $list = Invoke-Api "GET" "/api/config/protocols" ""
        Check "GET /api/config/protocols -> 200" ($list.Code -eq 200) ("code=" + $list.Code)

        $proto = "modbus-tcp"
        try {
            $arr = $list.Body | ConvertFrom-Json
            if ($arr -ne $null -and $arr.Count -gt 0) { $proto = [string]$arr[0] }
        } catch { }

        $r = Invoke-Api "PUT" ("/api/config/protocols/" + $proto) '{"schemaVersion":2}'
        Check ("PUT protocol (" + $proto + ") -> 403") ($r.Code -eq 403) ("code=" + $r.Code)

        $r = Invoke-Api "DELETE" ("/api/config/protocols/" + $proto) ""
        Check ("DELETE protocol (" + $proto + ") -> 403") ($r.Code -eq 403) ("code=" + $r.Code)

        $r = Invoke-Api "POST" ("/api/config/protocols/" + $proto + "/backups/none/restore") ""
        Check ("POST protocol restore (" + $proto + ") -> 403") ($r.Code -eq 403) ("code=" + $r.Code)

        $tags = Invoke-Api "GET" "/api/config/tags" ""
        Check "GET /api/config/tags -> 200" ($tags.Code -eq 200) ("code=" + $tags.Code)

        $tagName = "tags"
        try {
            $tagArr = $tags.Body | ConvertFrom-Json
            if ($tagArr -ne $null -and $tagArr.Count -gt 0) { $tagName = [string]$tagArr[0] }
        } catch { }

        $cur = Invoke-Api "GET" ("/api/config/tags/" + $tagName) ""
        Check ("GET tags item (" + $tagName + ") -> 200") ($cur.Code -eq 200) ("code=" + $cur.Code)

        $r = Invoke-Api "PUT" ("/api/config/tags/" + $tagName) $cur.Body
        Check ("PUT tags item (" + $tagName + ") -> 200 (writable)") ($r.Code -eq 200) ("code=" + $r.Code)
    }
} finally {
    if ($proc -ne $null -and -not $proc.HasExited) {
        try { Stop-Process -Id $proc.Id -Force } catch { }
        try { [void]$proc.WaitForExit(5000) } catch { }
    }
    if (Test-Path $work) {
        Remove-Item -Path $work -Recurse -Force -ErrorAction SilentlyContinue
    }
}

Write-Head "SUMMARY"
if ($failures -eq 0) {
    Write-Host "API SMOKE PASSED" -ForegroundColor Green
    exit 0
}
Write-Host ("API SMOKE FAILED: " + $failures + " check(s)") -ForegroundColor Red
exit 1
