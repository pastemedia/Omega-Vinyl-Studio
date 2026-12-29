param([Parameter(Mandatory)][ValidateSet('x64','Win32')][string]$Arch)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Run on a clean GitHub Actions runner only.' }
$target = Join-Path $env:RUNNER_TEMP "OmegaInstall-$Arch"
$installer = Get-Item "installers\OmegaVinylStudio-10.0-$Arch-Setup.exe"
$shortcut = "Omega Vinyl Studio ($Arch).lnk"
$links = 'DesktopDirectory','Programs' | ForEach-Object { Join-Path ([Environment]::GetFolderPath($_)) $shortcut }
function Invoke-Checked($file, $arguments) {
    $process = Start-Process -FilePath $file -ArgumentList $arguments -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "$file failed with exit code $($process.ExitCode)" }
}
$quiet = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
Invoke-Checked $installer.FullName "$quiet /TASKS=desktopicon /DIR=""$target"""
$exe = Join-Path $target 'OmegaVinylStudio.exe'
if (!(Test-Path (Join-Path $target "Qt5Network.dll"))) { throw "Qt Network runtime missing" }
$shell = New-Object -ComObject WScript.Shell
foreach ($link in $links) {
    if (!(Test-Path $link) -or $shell.CreateShortcut($link).TargetPath -ne $exe) { throw "Invalid shortcut $link" }
}
$env:QT_PLUGIN_PATH = ''
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
Invoke-Checked $exe '--test'
Invoke-Checked "$target\unins000.exe" $quiet
foreach ($file in @($exe) + $links) {
    if (Test-Path $file) { throw "Uninstall left $file" }
}
$hash = (Get-FileHash $installer.FullName -Algorithm SHA256).Hash
"$hash  $($installer.Name)" | Set-Content "$($installer.FullName).sha256" -Encoding ascii
