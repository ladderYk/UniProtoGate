# webui/build.ps1 -- build the Vue 3 + Vite management UI into webui\dist.
#
# The repository path contains no '#', so Vite can build in place; the legacy
# temp-directory workaround used by the upstream tree is no longer needed.
#
# Usage: powershell -ExecutionPolicy Bypass -File webui\build.ps1
$ErrorActionPreference = "Stop"
$src = $PSScriptRoot
Push-Location $src
try {
    if (-not (Test-Path (Join-Path $src "node_modules"))) {
        npm install
        if ($LASTEXITCODE -ne 0) { throw "npm install failed" }
    }
    npm run build
    if ($LASTEXITCODE -ne 0) { throw "vite build failed" }
} finally {
    Pop-Location
}
Write-Host ("WebUI build done -> " + (Join-Path $src "dist"))
