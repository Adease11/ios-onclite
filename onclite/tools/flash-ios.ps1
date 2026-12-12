# Write the iOS root into userdata (ERASES ANDROID'S DATA, user approved 2026-12-05) and the iOS boot
# image into recovery. Nothing else is written: no boot, persist, modem or bootloader partition.
param([string]$Root, [string]$BootImg)
$base = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$adb = Join-Path $base 'tools\platform-tools\adb.exe'
$fb = Join-Path $base 'tools\platform-tools\fastboot.exe'
if (-not (Test-Path $Root)) { "missing $Root"; exit 1 }
"root image: {0:N0} bytes" -f (Get-Item $Root).Length
if ((& $adb devices) -match "`tdevice$") { & $adb reboot bootloader | Out-Null }
$t0 = Get-Date
while (((Get-Date) - $t0).TotalSeconds -lt 90 -and -not (& $fb devices)) { Start-Sleep 2 }
if (-not (& $fb devices)) { "NO FASTBOOT"; exit 1 }
& $fb getvar partition-size:userdata 2>&1 | Select-String 'partition-size' | ForEach-Object { "$_" }
"== flash userdata $(Get-Date -Format T)"
& $fb -S 256M flash userdata $Root 2>&1 | Select-String -NotMatch 'super' | Select-Object -Last 6 | ForEach-Object { "$_" }
"== flash recovery $(Get-Date -Format T)"
& $fb -S 256M flash recovery $BootImg 2>&1 | Select-String 'Writing|FAILED|OKAY' | Select-Object -Last 3 | ForEach-Object { "$_" }
"== done $(Get-Date -Format T)"

