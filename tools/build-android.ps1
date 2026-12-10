# Builds the Meritous debug APK (android/app/build/outputs/apk/debug/app-debug.apk).
# Output is also written to android/build-log.txt.
$ErrorActionPreference = 'Stop'
$env:JAVA_HOME = "$env:USERPROFILE\.jdks\jbr-21.0.11"
$proj = Join-Path $PSScriptRoot '..\android' | Resolve-Path
Set-Location $proj

if (-not (Test-Path 'gradlew.bat')) {
    # One-off: create the Gradle 8.9 wrapper using the copy Android Studio
    # already downloaded.
    $g = Get-ChildItem "$env:USERPROFILE\.gradle\wrapper\dists\gradle-8.9-bin\*\gradle-8.9\bin\gradle.bat" | Select-Object -First 1
    if (-not $g) { throw "Gradle 8.9 not found in ~/.gradle; open the project once in Android Studio" }
    & $g.FullName wrapper --gradle-version 8.9 --distribution-type bin
    if ($LASTEXITCODE -ne 0) { throw "gradle wrapper failed" }
}

# PowerShell 5.1 turns any stderr line (Gradle warnings) into an error record;
# don't let that abort the script.
$ErrorActionPreference = 'Continue'
& .\gradlew.bat assembleDebug --console=plain 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath build-log.txt
$code = $LASTEXITCODE
"BUILD-EXIT=$code" | Tee-Object -FilePath build-log.txt -Append
