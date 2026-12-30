param([Parameter(Mandatory)][string]$Path)
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath $Path)) { throw "Target binary not found: $Path" }
if ([string]::IsNullOrWhiteSpace($env:WINDOWS_SIGN_CERT_BASE64) -or [string]::IsNullOrWhiteSpace($env:WINDOWS_SIGN_CERT_PASSWORD)) {
    Write-Host "Authenticode secrets not configured; leaving $Path unsigned."
    exit 0
}
$signTool = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin\*\x64\signtool.exe' -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1
if (!$signTool) { throw 'signtool.exe not found in Windows Kits.' }
$timestampUrl = if ([string]::IsNullOrWhiteSpace($env:WINDOWS_SIGN_TIMESTAMP_URL)) {
    'http://timestamp.digicert.com'
} else {
    $env:WINDOWS_SIGN_TIMESTAMP_URL
}
$certDir = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }
$pfxPath = Join-Path $certDir ("omega-sign-" + [System.Guid]::NewGuid().ToString('N') + ".pfx")
try {
    [System.IO.File]::WriteAllBytes($pfxPath, [System.Convert]::FromBase64String($env:WINDOWS_SIGN_CERT_BASE64.Trim()))
    & $signTool.FullName sign /fd SHA256 /tr $timestampUrl /td SHA256 /f $pfxPath /p $env:WINDOWS_SIGN_CERT_PASSWORD $Path
    if ($LASTEXITCODE -ne 0) { throw "signtool sign failed with exit code $LASTEXITCODE" }
    & $signTool.FullName verify /pa $Path
    if ($LASTEXITCODE -ne 0) { throw "signtool verify failed with exit code $LASTEXITCODE" }
    Write-Host "Signed and verified Authenticode signature on $Path"
} finally {
    if (Test-Path -LiteralPath $pfxPath) { Remove-Item -LiteralPath $pfxPath -Force -ErrorAction SilentlyContinue }
}
