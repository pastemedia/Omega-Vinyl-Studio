param(
    [Parameter(Mandatory)][ValidateSet('x64','Win32')][string]$Arch,
    [switch]$RequireSigned
)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Run on a clean GitHub Actions runner only.' }
$target = Join-Path $env:RUNNER_TEMP "OmegaInstall-$Arch"
$installer = Get-Item "installers\OmegaVinylStudio-10.4.0-$Arch-Setup.exe"
$shortcut = "Omega Vinyl Studio ($Arch).lnk"
$links = 'DesktopDirectory','Programs' | ForEach-Object { Join-Path ([Environment]::GetFolderPath($_)) $shortcut }
function Invoke-Checked($file, $arguments) {
    $process = Start-Process -FilePath $file -ArgumentList $arguments -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "$file failed with exit code $($process.ExitCode)" }
}
if ($RequireSigned) {
    $instSig = Get-AuthenticodeSignature -FilePath $installer.FullName
    if ($instSig.Status -ne 'Valid') { throw "Installer Authenticode signature invalid: $($instSig.Status)" }
}
$quiet = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
Invoke-Checked $installer.FullName "$quiet /TASKS=desktopicon /DIR=""$target"""
$exe = Join-Path $target 'OmegaVinylStudio.exe'
if ($RequireSigned) {
    $exeSig = Get-AuthenticodeSignature -FilePath $exe
    if ($exeSig.Status -ne 'Valid') { throw "Installed executable Authenticode signature invalid: $($exeSig.Status)" }
}
if (!(Test-Path (Join-Path $target "Qt5Network.dll"))) { throw "Qt Network runtime missing" }
$expectedMachine = if ($Arch -eq 'x64') { 0x8664 } else { 0x014c }
$reader = [System.IO.BinaryReader]::new([System.IO.File]::OpenRead($exe))
try {
    $reader.BaseStream.Position = 0x3c
    $reader.BaseStream.Position = $reader.ReadUInt32()
    $peOffset = $reader.BaseStream.Position
    if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne $expectedMachine) {
        throw "Invalid PE signature or incorrect architecture for $Arch"
    }
    $reader.BaseStream.Position = $peOffset + 24 + 48
    if ($reader.ReadUInt16() -ne 6 -or $reader.ReadUInt16() -ne 1) {
        throw 'Expected the Windows 7 subsystem version 6.1'
    }
} finally {
    $reader.Dispose()
}
$installedHash = (Get-FileHash $exe -Algorithm SHA256).Hash
if ($installedHash -ne (Get-FileHash 'package\OmegaVinylStudio.exe' -Algorithm SHA256).Hash) {
    throw 'Installed executable differs from portable build'
}
$package = (Get-Item 'package').FullName
$payload = Get-ChildItem $package -Recurse -File
foreach ($source in $payload) {
    $relative = $source.FullName.Substring($package.Length + 1)
    $installed = Join-Path $target $relative
    if ((Get-FileHash -LiteralPath $source.FullName).Hash -ne (Get-FileHash -LiteralPath $installed).Hash) {
        throw "Installed file mismatch for $relative"
    }
}
Write-Host "Verified $($payload.Count) installed files and subsystem 6.1"
Write-Host "Verified $Arch executable SHA256 $installedHash"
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
