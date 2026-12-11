# build_flash.ps1 -- LED-only handset firmware: build (+ flash)
#
#   Build only : powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1 -NoFlash
#   Build+flash: powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1
#   Clean build: powershell -NoProfile -ExecutionPolicy Bypass -File .\build_flash.ps1 -Clean
#
# NOTE: this script is ASCII-only on purpose (PS 5.1 mis-reads UTF-8 .ps1 as GBK).

param(
    [switch]$NoFlash,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

$Root = 'E:\Creations\STM32\CarrotCupHandset_led'
$Cube = 'C:\Users\LunarWhisper\AppData\Local\STM32Cube\bundles'
$Prog = Join-Path $Cube 'programmer\2.24.0+st.1\bin\STM32_Programmer_CLI.exe'

$env:Path = (@(
    (Join-Path $Cube 'cmake\4.4.3+st.1\bin'),
    (Join-Path $Cube 'ninja\1.13.2+st.1\bin'),
    (Join-Path $Cube 'gnu-tools-for-stm32\15.3.1+st.1\bin')
) -join ';') + ';' + $env:Path

if (-not (Test-Path $Root)) { throw "repo not found: $Root" }
Set-Location $Root

# ---- version guard: make sure we are on the LED-only branch ----
$branch = (git rev-parse --abbrev-ref HEAD).Trim()
Write-Host "branch : $branch"
if ($branch -ne 'led-slot') {
    Write-Warning "expected branch 'led-slot' (LED-only). You are on '$branch'."
}

if ($Clean) {
    Write-Host '[0/4] clean build dir' -ForegroundColor Cyan
    Remove-Item -Recurse -Force (Join-Path $Root 'build') -ErrorAction SilentlyContinue
}

if (-not (Test-Path (Join-Path $Root 'build\Debug\CMakeCache.txt'))) {
    Write-Host '[1/4] cmake configure' -ForegroundColor Cyan
    cmake --preset Debug
    if ($LASTEXITCODE -ne 0) { throw 'cmake configure failed' }
} else {
    Write-Host '[1/4] cmake configure (cached)' -ForegroundColor DarkGray
}

Write-Host '[2/4] build' -ForegroundColor Cyan
cmake --build --preset Debug
if ($LASTEXITCODE -ne 0) { throw 'build failed' }

Write-Host '[3/4] objcopy -> hex' -ForegroundColor Cyan
arm-none-eabi-objcopy -O ihex 'build\Debug\handset.elf' 'build\Debug\handset.hex'
if ($LASTEXITCODE -ne 0) { throw 'objcopy failed' }

arm-none-eabi-size 'build\Debug\handset.elf'

if ($NoFlash) {
    Write-Host '[4/4] flash skipped (-NoFlash)' -ForegroundColor Yellow
    Write-Host 'hex: ' (Resolve-Path 'build\Debug\handset.hex').Path
    return
}

if (-not (Test-Path $Prog)) { throw "STM32_Programmer_CLI not found: $Prog" }

Write-Host '[4/4] flash (ST-Link / SWD)' -ForegroundColor Cyan
Write-Host '      power: plug USB-C 5V or battery BEFORE flashing; do NOT feed 3V3/5V from ST-Link.' -ForegroundColor Yellow
& $Prog -c port=SWD -w (Join-Path $Root 'build\Debug\handset.hex') -rst
if ($LASTEXITCODE -ne 0) { throw 'flash failed - check ST-Link, USB cable, board power' }

Write-Host 'DONE' -ForegroundColor Green
