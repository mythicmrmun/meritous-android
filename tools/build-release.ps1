# Builds a signed release APK into dist/. Asks for the keystore password.
param(
    [string]$Keystore = "$env:USERPROFILE\.meritous-release\meritous-release.jks"
)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path $Keystore)) { throw "No keystore at $Keystore; run tools\make-release-key.ps1 first." }
$env:JAVA_HOME = "$env:USERPROFILE\.jdks\jbr-21.0.11"
$sec = Read-Host -AsSecureString "Keystore password"
$env:MERITOUS_KEYSTORE = (Resolve-Path $Keystore).Path
$env:MERITOUS_KEYSTORE_PASSWORD = [Runtime.InteropServices.Marshal]::PtrToStringAuto(
    [Runtime.InteropServices.Marshal]::SecureStringToBSTR($sec))
$env:MERITOUS_KEY_ALIAS = 'meritous'

$root = Join-Path $PSScriptRoot '..' | Resolve-Path
Set-Location (Join-Path $root 'android')
$ErrorActionPreference = 'Continue'
& .\gradlew.bat assembleRelease --console=plain 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath build-log.txt
$code = $LASTEXITCODE
Remove-Item Env:MERITOUS_KEYSTORE_PASSWORD
if ($code -ne 0) { "BUILD-EXIT=$code" | Tee-Object -FilePath build-log.txt -Append; exit $code }

$apk = 'app\build\outputs\apk\release\app-release.apk'
$ver = (Select-String -Path 'app\build.gradle' -Pattern "versionName '([^']+)'").Matches[0].Groups[1].Value
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
$out = Join-Path $dist "meritous-$ver.apk"
Copy-Item $apk $out -Force
$apksigner = Get-ChildItem "$env:LOCALAPPDATA\Android\Sdk\build-tools\*\apksigner.bat" | Sort-Object FullName | Select-Object -Last 1
& $apksigner.FullName verify --print-certs $out | Tee-Object -FilePath build-log.txt -Append
"RELEASE-APK=$out" | Tee-Object -FilePath build-log.txt -Append
"BUILD-EXIT=0" | Tee-Object -FilePath build-log.txt -Append
