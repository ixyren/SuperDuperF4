param(
  [ValidateSet("debug", "release", "test")]
  [string]$Mode = "release"
)

$ErrorActionPreference = "Stop"
$Version = "2.0.0"

$CommonFlags = @(
  "-mwindows",
  "-lshlwapi",
  "-lpsapi",
  "-lshell32",
  "-ladvapi32",
  "-luser32",
  "-Wall",
  "-Wextra",
  "-Wno-unused-parameter"
)

function Build-Target {
  param(
    [string]$Arch,
    [string]$Windres,
    [string]$Cc,
    [string]$OutExe,
    [bool]$IsRelease,
    [bool]$Is64Bit
  )

  $ResObj = "superduperf4_$Arch.o"
  & $Windres -O coff -i "include/app.rc" -o $ResObj
  if ($LASTEXITCODE -ne 0) { throw "windres failed for $Arch" }

  $Flags = @() + $CommonFlags
  if ($IsRelease) {
    $Flags += @("-O2", "-s", "-static", "-Wl,--dynamicbase,--nxcompat")
    if ($Is64Bit) {
      $Flags += @("-Wl,--high-entropy-va")
    }
  } else {
    $Flags += @("-O2", "-g", "-DDEBUG")
  }

  & $Cc -o $OutExe "superduperf4.c" $ResObj @Flags
  if ($LASTEXITCODE -ne 0) { throw "gcc failed for $Arch" }

  Remove-Item $ResObj -ErrorAction SilentlyContinue
  Write-Output "Built $OutExe"
}

if ($Mode -eq "debug") {
  Build-Target -Arch "64" -Windres "x86_64-w64-mingw32-windres" -Cc "x86_64-w64-mingw32-gcc" -OutExe "SuperDuperF4.exe" -IsRelease $false -Is64Bit $true
  exit 0
}

if ($Mode -eq "release") {
  New-Item -ItemType Directory -Force -Path "bin/32", "bin/64" | Out-Null

  Build-Target -Arch "32" -Windres "i686-w64-mingw32-windres" -Cc "i686-w64-mingw32-gcc" -OutExe "bin/32/SuperDuperF4.exe" -IsRelease $true -Is64Bit $false
  Build-Target -Arch "64" -Windres "x86_64-w64-mingw32-windres" -Cc "x86_64-w64-mingw32-gcc" -OutExe "bin/64/SuperDuperF4.exe" -IsRelease $true -Is64Bit $true

  foreach ($dir in @("bin/32", "bin/64")) {
    Copy-Item "SuperDuperF4.ini" "$dir/" -Force
    Copy-Item "LICENSE" "$dir/" -Force
    if (Test-Path "README.md") {
      Copy-Item "README.md" "$dir/" -Force
    }
  }

  $Zip86 = "bin/SuperDuperF4-$Version-x86.zip"
  $Zip64 = "bin/SuperDuperF4-$Version-x64.zip"
  Remove-Item $Zip86, $Zip64 -ErrorAction SilentlyContinue
  Compress-Archive -Path "bin/32/*" -DestinationPath $Zip86
  Compress-Archive -Path "bin/64/*" -DestinationPath $Zip64
  Write-Output "Packaged $Zip86 and $Zip64"

  $Makensis = Get-Command makensis -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
  if (-not $Makensis) {
    foreach ($candidate in @(
      "C:\Program Files (x86)\NSIS\makensis.exe",
      "C:\Program Files\NSIS\makensis.exe",
      (Join-Path $env:LOCALAPPDATA "Programs\NSIS\makensis.exe")
    )) {
      if (Test-Path $candidate) {
        $Makensis = $candidate
        break
      }
    }
  }
  if ($Makensis) {
    & $Makensis -V2 -Dx64 "installer.nsi"
    if ($LASTEXITCODE -ne 0) { throw "makensis failed" }
    Write-Output "Built bin/SuperDuperF4-$Version-Setup.exe"
  } else {
    Write-Warning "makensis.exe not found; skipping NSIS installer generation."
  }
}

if ($Mode -eq "test") {
  & x86_64-w64-mingw32-gcc -o "tests/stubborn_app.exe" "tests/stubborn_app.c" -mwindows -O2 -Wall -Wextra -Wno-unused-parameter -static
  if ($LASTEXITCODE -ne 0) { throw "Failed to compile tests/stubborn_app.exe" }

  & x86_64-w64-mingw32-gcc -o "tests/test_suite.exe" "tests/test_suite.c" -lshlwapi -lpsapi -luser32 -ladvapi32 -O2 -Wall -Wextra -Wno-unused-parameter -static
  if ($LASTEXITCODE -ne 0) { throw "Failed to compile tests/test_suite.exe" }

  Write-Output "Running automated test suite..."
  & ".\tests\test_suite.exe"
  if ($LASTEXITCODE -ne 0) { throw "Test suite failed with exit code $LASTEXITCODE" }
}
