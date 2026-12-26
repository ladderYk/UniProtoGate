# scripts/package-windows.ps1 -- build a Windows release zip.
#
# Steps:
#   1. Read the version from src/Core/include/MyProt/Core/Version.hpp (single
#      source of truth; never duplicate it here).
#   2. Build UniProtoGate.sln (Release x64 by default) through scripts\build.bat.
#   3. Run the regression gate (scripts\ci.ps1, unit suites + E2E).
#   4. Stage bin\ + configs\ + webui\dist\ + README/LICENSE into
#      dist\UniProtoGate-<version>-Windows-<platform>\.
#   5. Smoke-test the staged exe (--version) and write a .zip + .sha256.
#
# This script never commits, tags or pushes. Versioning a release stays a
# separate, explicit step.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1 -SkipTests
#   powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1 -Config Debug -Platform Win32
#
# NOTE: ASCII-only (no BOM) -- stable output on Windows PowerShell 5.1 and 7.

param(
    [string]$Config = "Release",
    [string]$Platform = "x64",
    [string]$OutDir = "",
    [switch]$SkipBuild,
    [switch]$SkipTests,
    [switch]$SkipWebUI
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

function Write-Head([string]$text) {
    Write-Host ""
    Write-Host "============================================================"
    Write-Host " $text"
    Write-Host "============================================================"
}

# ---- 1. version (single source of truth) ----------------------------------
$versionHeader = Join-Path $root "src\Core\include\MyProt\Core\Version.hpp"
if (-not (Test-Path $versionHeader)) {
    throw "version header not found: $versionHeader"
}
$headerText = Get-Content -Path $versionHeader -Raw

function Read-Define([string]$name) {
    $m = [regex]::Match($headerText, "(?m)^#define\s+$name\s+(\S+)\s*$")
    if (-not $m.Success) { throw "cannot parse $name from $versionHeader" }
    return $m.Groups[1].Value.Trim('"')
}

$major = Read-Define "MYPROT_VERSION_MAJOR"
$minor = Read-Define "MYPROT_VERSION_MINOR"
$patch = Read-Define "MYPROT_VERSION_PATCH"
$suffix = Read-Define "MYPROT_VERSION_SUFFIX"

if ($major -notmatch '^\d+$' -or $minor -notmatch '^\d+$' -or $patch -notmatch '^\d+$') {
    throw "version numbers must be numeric (got $major.$minor.$patch)"
}
if ($suffix -ne "" -and $suffix -notmatch '^-[0-9A-Za-z.]+$') {
    throw "MYPROT_VERSION_SUFFIX must be empty or start with '-' (got '$suffix')"
}

$numericVersion = "$major.$minor.$patch"
$version = "$numericVersion$suffix"
$stageName = "UniProtoGate-$version-Windows-$Platform"

Write-Head "PACKAGE $stageName"

# ---- 2. build -------------------------------------------------------------
if (-not $SkipBuild) {
    Write-Head "BUILD $Config | $Platform"
    $buildBat = Join-Path $PSScriptRoot "build.bat"
    & cmd /c "`"$buildBat`" $Config $Platform"
    if ($LASTEXITCODE -ne 0) { throw "build failed (exit=$LASTEXITCODE)" }
}

$binDir = Join-Path $root ("build\{0}\{1}\bin" -f $Config, $Platform)
$appExe = Join-Path $binDir "UniProtoGate.exe"
if (-not (Test-Path $appExe)) {
    throw "application binary not found: $appExe (run without -SkipBuild first)"
}

# ---- 3. regression gate ---------------------------------------------------
if (-not $SkipTests) {
    Write-Head "REGRESSION (unit suites + E2E)"
    $ci = Join-Path $PSScriptRoot "ci.ps1"
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $ci `
        -Config $Config -Platform $Platform -SkipBuild -SkipWebUI
    if ($LASTEXITCODE -ne 0) {
        throw "regression failed: $LASTEXITCODE step(s) red -- package aborted"
    }
} else {
    Write-Host "[package] regression skipped (-SkipTests)" -ForegroundColor Yellow
}

# ---- 4. stage -------------------------------------------------------------
$webDist = Join-Path $root "webui\dist"
if (-not $SkipWebUI -and -not (Test-Path (Join-Path $webDist "index.html"))) {
    throw "webui\dist\index.html missing -- run webui\build.ps1 first (or pass -SkipWebUI)"
}

if ($OutDir -eq "") { $OutDir = Join-Path $root "dist" }
$stageDir = Join-Path $OutDir $stageName

# Safety guard: the stage directory is deleted first, so it must stay in-tree.
$rootFull = [System.IO.Path]::GetFullPath($root) + [System.IO.Path]::DirectorySeparatorChar
$stageFull = [System.IO.Path]::GetFullPath($stageDir)
if (-not $stageFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "output directory must stay inside the repository: $rootFull"
}

if (Test-Path $stageDir) { Remove-Item -Path $stageDir -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $stageDir "bin") | Out-Null

Write-Host "[package] staging $stageDir"
Copy-Item -Path $appExe -Destination (Join-Path $stageDir "bin")
# Runtime DLLs (OpenSSL when present); test executables live in bin\tests and are not shipped.
Get-ChildItem -Path $binDir -Filter *.dll -File -ErrorAction SilentlyContinue |
    Copy-Item -Destination (Join-Path $stageDir "bin")

$configSrc = Join-Path $root "configs"
$configDst = Join-Path $stageDir "configs"
Get-ChildItem -Path $configSrc -Recurse -File |
    Where-Object { $_.Name -notmatch '\.bak(\.|$)' } |
    ForEach-Object {
        $rel = $_.FullName.Substring($configSrc.Length).TrimStart('\')
        $dest = Join-Path $configDst $rel
        New-Item -ItemType Directory -Path (Split-Path -Parent $dest) -Force | Out-Null
        Copy-Item -Path $_.FullName -Destination $dest
    }

if (-not $SkipWebUI) {
    $webuiDst = Join-Path $stageDir "webui"
    New-Item -ItemType Directory -Path $webuiDst -Force | Out-Null
    Copy-Item -Path $webDist -Destination $webuiDst -Recurse -Force
}

Copy-Item -Path (Join-Path $root "README.md") -Destination $stageDir
Copy-Item -Path (Join-Path $root "README.zh.md") -Destination $stageDir
Copy-Item -Path (Join-Path $root "LICENSE") -Destination $stageDir

# v140 Release links the CRT dynamically (/MD): target machines need the
# Visual C++ 2015-2022 Redistributable unless the DLLs are shipped next to the exe.
$crtLocal = @("msvcp140.dll", "vcruntime140.dll") |
    Where-Object { Test-Path (Join-Path $stageDir ("bin\" + $_)) }
if ($crtLocal.Count -lt 2) {
    Write-Host "[package] NOTE: install the Visual C++ 2015-2022 Redistributable on target machines" -ForegroundColor Yellow
}

# ---- 5. smoke test + archive ---------------------------------------------
$stagedExe = Join-Path $stageDir "bin\UniProtoGate.exe"
$versionLines = & $stagedExe --version
if ($LASTEXITCODE -ne 0) { throw "staged exe failed to start (exit=$LASTEXITCODE)" }
$versionLines | ForEach-Object { Write-Host ("  " + $_) }
if (($versionLines -join "`n").IndexOf($version, [System.StringComparison]::Ordinal) -lt 0) {
    throw "staged exe does not report version $version"
}

New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
$zipName = $stageName + ".zip"
$zipPath = Join-Path $OutDir $zipName
if (Test-Path $zipPath) { Remove-Item -Path $zipPath -Force }
Compress-Archive -Path $stageDir -DestinationPath $zipPath -CompressionLevel Optimal

$hash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash
Set-Content -Path ($zipPath + ".sha256") -Value ("{0}  {1}" -f $hash, $zipName) -Encoding ASCII

$sizeMb = [math]::Round((Get-Item $zipPath).Length / 1MB, 2)
Write-Head "DONE"
Write-Host ("  version : {0}" -f $version)
Write-Host ("  layout  : {0}" -f $stageDir)
Write-Host ("  archive : {0} ({1} MB)" -f $zipPath, $sizeMb)
Write-Host ("  sha256  : {0}" -f $hash)
Write-Host ""
Write-Host "Next: review dist\, then commit and tag v$version explicitly (this script does neither)."
exit 0