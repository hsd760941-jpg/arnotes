# ARNOTES Build Helper for Windows 11
# Uses Docker (preferred) or WSL 2 (Ubuntu with fxSDK + gint installed).
# Usage: .\build.ps1

$ErrorActionPreference = "Stop"
$ProjectDir = $PSScriptRoot
Set-Location $ProjectDir

function Test-Cmd($Name) {
    return $null -ne (Get-Command $Name -ErrorAction SilentlyContinue)
}

if (Test-Cmd "docker") {
    Write-Host "[ARNOTES] Building with Docker (ghcr.io/therainbowphoenix/gint-docker:main)..." -ForegroundColor Cyan
    docker run --rm -v "${ProjectDir}:/work" -w /work ghcr.io/therainbowphoenix/gint-docker:main bash -c "rm -rf build-cg && fxsdk build-cg && (sh-elf-size build-cg/arnotes || true) && ls -lh ARNOTES.g3a"
    if ($LASTEXITCODE -ne 0) {
        throw "Docker build failed (exit $LASTEXITCODE)."
    }
    Write-Host "[ARNOTES] Done! Copy ARNOTES.g3a to your fx-CG50 USB root." -ForegroundColor Green
    exit 0
}

if (Test-Cmd "wsl") {
    $wslCheck = wsl -l -q 2>$null
    if ($LASTEXITCODE -eq 0 -and $wslCheck) {
        Write-Host "[ARNOTES] Building with WSL..." -ForegroundColor Cyan
        $wslPath = wsl wslpath -a "$ProjectDir"
        wsl -e bash -lc "cd '$wslPath' && rm -rf build-cg && fxsdk build-cg && (sh-elf-size build-cg/arnotes || true) && ls -lh ARNOTES.g3a"
        if ($LASTEXITCODE -ne 0) {
            throw "WSL build failed (exit $LASTEXITCODE)."
        }
        Write-Host "[ARNOTES] Done! Copy ARNOTES.g3a to your fx-CG50 USB root." -ForegroundColor Green
        exit 0
    }
}

Write-Host "[ARNOTES] Neither Docker nor a WSL distro is installed on this PC." -ForegroundColor Yellow
Write-Host "Options:"
Write-Host "  1. Push this folder to GitHub -> Actions tab builds ARNOTES.g3a automatically."
Write-Host "  2. Install Docker Desktop, then re-run: .\build.ps1"
Write-Host "  3. Install WSL 2 Ubuntu (wsl --install -d Ubuntu) with fxSDK + gint, then re-run: .\build.ps1"
exit 1
