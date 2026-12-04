# Flash a test image into recovery, boot it, and measure how long until Android is back on adb.
# usage: run-timed.ps1 IMAGE   -> prints SECONDS=<n>
param([string]$Image)
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$adb = Join-Path $root 'tools\platform-tools\adb.exe'
$fb = Join-Path $root 'tools\platform-tools\fastboot.exe'
function Wait-Adb([int]$secs) {
	$t0 = Get-Date
	while (((Get-Date) - $t0).TotalSeconds -lt $secs) {
		if ((& $adb devices) -match "`tdevice$") { return $true }
		Start-Sleep -Milliseconds 1000
	}
	return $false
}
function Wait-Fastboot([int]$secs) {
	$t0 = Get-Date
	while (((Get-Date) - $t0).TotalSeconds -lt $secs) {
		if (& $fb devices) { return $true }
		Start-Sleep -Milliseconds 1000
	}
	return $false
}
if (-not (Wait-Adb 30)) {
	if (-not (Wait-Fastboot 5)) { "NO PHONE (neither adb nor fastboot)"; exit 1 }
} else {
	& $adb reboot bootloader | Out-Null
	if (-not (Wait-Fastboot 60)) { "NO FASTBOOT"; exit 1 }
}
& $fb flash recovery $Image 2>&1 | Select-String 'Writing|FAILED' | ForEach-Object { "$_" }
& $fb reboot 2>&1 | Out-Null
if (-not (Wait-Adb 150)) { "ANDROID DID NOT COME BACK AFTER FLASH"; exit 1 }
Start-Sleep 5
& $adb reboot recovery | Out-Null
$t0 = Get-Date
Start-Sleep 8	# the device leaves adb first
if (Wait-Adb 400) {
	"SECONDS={0:N0}" -f ((Get-Date) - $t0).TotalSeconds
} else {
	"TIMEOUT: no adb within 400 s (test hung?)"
}
