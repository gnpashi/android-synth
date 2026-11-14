# Builds the native DSP stress test with the NDK and runs it on the connected phone.
# Usage: powershell -File tools\dsp_stress\run.ps1 [-Device <ip:port>]
param([string]$Device = "")

$ErrorActionPreference = "Stop"
$root = Resolve-Path "$PSScriptRoot\..\.."
$sdk = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { "C:\Android\Sdk" }
$clang = "$sdk\ndk\27.2.12479018\toolchains\llvm\prebuilt\windows-x86_64\bin\clang++.exe"
$cpp = "$root\app\src\main\cpp"
$out = "$root\build\dsp_stress"
New-Item -ItemType Directory -Force $out | Out-Null

& $clang --target=aarch64-linux-android29 -std=c++20 -O3 -ffast-math -fno-finite-math-only `
    -static-libstdc++ -I $cpp `
    "$PSScriptRoot\dsp_stress.cpp" "$cpp\engine\SynthCore.cpp" "$cpp\dsp\Wavetable.cpp" "$cpp\dsp\Fft.cpp" `
    -o "$out\dsp_stress"
if ($LASTEXITCODE -ne 0) { throw "compile failed" }

$adb = "$sdk\platform-tools\adb.exe"
$dev = if ($Device) { @("-s", $Device) } else { @() }
& $adb @dev push "$out\dsp_stress" /data/local/tmp/dsp_stress | Out-Null
& $adb @dev shell chmod 755 /data/local/tmp/dsp_stress
& $adb @dev shell /data/local/tmp/dsp_stress
