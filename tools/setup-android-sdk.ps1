# Installs what the Meritous Android build needs into the Android Studio SDK:
# the SDK command-line tools (for sdkmanager), NDK 27.0.12077973 and CMake 3.31.0.
# Safe to re-run: steps that are already done are skipped.
$ErrorActionPreference = 'Stop'
$env:JAVA_HOME = "$env:USERPROFILE\.jdks\jbr-21.0.11"
$sdk = "$env:LOCALAPPDATA\Android\Sdk"
$clt = "$sdk\cmdline-tools\latest"

if (-not (Test-Path "$clt\bin\sdkmanager.bat")) {
    $zip = "$env:TEMP\commandlinetools-win-17093898_latest.zip"
    Write-Host "Downloading Android command-line tools..."
    # curl.exe (built into Windows) is far faster than Invoke-WebRequest in PowerShell 5.1.
    & curl.exe -fL -o $zip "https://dl.google.com/android/repository/commandlinetools-win-17093898_latest.zip"
    if ($LASTEXITCODE -ne 0) { throw "Download failed" }
    $sha1 = (Get-FileHash $zip -Algorithm SHA1).Hash.ToLower()
    if ($sha1 -ne '967ec3b35648fec8bb5720e2745b04073767a1ce') { throw "Checksum mismatch: $sha1" }
    $tmp = "$env:TEMP\clt-extract"
    if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
    Expand-Archive $zip -DestinationPath $tmp
    New-Item -ItemType Directory -Force "$sdk\cmdline-tools" | Out-Null
    Move-Item "$tmp\cmdline-tools" $clt
    Remove-Item -Recurse -Force $tmp
    Remove-Item -Force $zip
}

# Licences already accepted in Android Studio are reused. If sdkmanager asks
# about a new one, answer the prompt yourself.
Write-Host "Installing NDK and CMake (this downloads about 1 GB)..."
# cmdline-tools 24 replaced sdkmanager with the "android" CLI. Call android.exe
# directly: sdkmanager.bat is a batch file, and cmd.exe splits "ndk;27..." at
# the ';'. Usage metrics are switched off.
& "$clt\bin\android.exe" --no-metrics sdk install "ndk/27.0.12077973" "cmake/3.31.0"
if ($LASTEXITCODE -ne 0) { throw "android sdk install failed ($LASTEXITCODE)" }
if (-not (Test-Path "$sdk\ndk\27.0.12077973\source.properties")) { throw "NDK not installed" }
if (-not (Test-Path "$sdk\cmake\3.31.0\bin\cmake.exe")) { throw "CMake not installed" }
Write-Host "SETUP-DONE"
