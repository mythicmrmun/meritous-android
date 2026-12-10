# Creates the release signing key (run once, interactively).
# keytool asks for a password; you type it, it is never stored in the repo.
# BACK UP the .jks file and remember the password: updates to the app can only
# be installed over an existing install if they are signed with this same key.
param(
    [string]$Keystore = "$env:USERPROFILE\.meritous-release\meritous-release.jks"
)
$ErrorActionPreference = 'Stop'
$keytool = "$env:USERPROFILE\.jdks\jbr-21.0.11\bin\keytool.exe"
if (Test-Path $Keystore) { throw "$Keystore already exists; not overwriting it." }
New-Item -ItemType Directory -Force (Split-Path $Keystore) | Out-Null
# The certificate name is public (anyone can read it from the APK), so it
# deliberately says nothing about who you are.
& $keytool -genkeypair -v -keystore $Keystore -alias meritous `
    -keyalg RSA -keysize 4096 -validity 10000 `
    -dname "CN=Meritous Android port, O=Meritous Android port"
if ($LASTEXITCODE -ne 0) { throw "keytool failed" }
Write-Host ""
Write-Host "Created $Keystore"
Write-Host "Back this file up somewhere safe, together with its password."
