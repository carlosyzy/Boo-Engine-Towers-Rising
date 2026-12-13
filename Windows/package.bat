@echo off
setlocal DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "BOO_PACKAGE_ROOT=%CD%"

echo [STEP] Prepare Release resources
call "%~dp0build.bat" Release
if errorlevel 1 goto :failed

echo [STEP] Compile Release
cmake --build "%~dp0build" --config Release --parallel
if errorlevel 1 goto :failed

echo [STEP] Check Release build inputs
powershell.exe -NoProfile -NonInteractive -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "$root = $env:BOO_PACKAGE_ROOT;" ^
    "$buildRoot = Join-Path $root 'build';" ^
    "$build = Join-Path $buildRoot 'Release';" ^
    "foreach ($directory in $buildRoot, $build) {" ^
    "    $item = Get-Item -Force -LiteralPath $directory -ErrorAction SilentlyContinue;" ^
    "    if (-not $item -or -not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw ('Expected a real build directory: ' + $directory) };" ^
    "};" ^
    "$dist = Join-Path $root 'dist';" ^
    "$exe = Join-Path $build 'BETowersRising.exe';" ^
    "function Require-BuildFile($path) {" ^
    "    if (-not [IO.File]::Exists($path)) { throw ('Missing package input: ' + $path + '. Prepare and compile Release before packaging.') };" ^
    "    if ((Get-Item -Force -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw ('Package input must be a staged file: ' + $path) };" ^
    "};" ^
    "$icon = Join-Path $build 'icon.png';" ^
    "$vulkan = Join-Path $build 'vulkan-1.dll';" ^
    "foreach ($file in $exe, $icon, $vulkan) { Require-BuildFile $file };" ^
    "$projects = @(Get-ChildItem -Directory -LiteralPath $build | Where-Object { -not ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) -and [IO.File]::Exists((Join-Path $_.FullName 'setting.json')) });" ^
    "if ($projects.Count -ne 1) { throw ('Expected one <project name>\setting.json under ' + $build + '; found ' + $projects.Count) };" ^
    "$resources = $projects[0].FullName;" ^
    "$settings = Join-Path $resources 'setting.json';" ^
    "Require-BuildFile $settings;" ^
    "$name = (Get-Content -Raw -Encoding UTF8 -LiteralPath $settings | ConvertFrom-Json).Project.name;" ^
    "if ($name -isnot [string] -or $name -cne $projects[0].Name) { throw ('Project.name must match the folder name: ' + $settings) };" ^
    "if (-not [IO.Directory]::Exists((Join-Path $resources 'assets'))) { throw ('Missing package input directory: ' + (Join-Path $resources 'assets')) };" ^
    "$existingDist = Get-Item -Force -LiteralPath $dist -ErrorAction SilentlyContinue;" ^
    "if ($existingDist) {" ^
    "    if (-not $existingDist.PSIsContainer -or ($existingDist.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw ('Expected a real output directory: ' + $dist) };" ^
    "    if ((Get-ChildItem -Force -LiteralPath $dist) -and -not [IO.File]::Exists((Join-Path $dist 'BETowersRising.exe'))) { throw ('Output directory contains files from another package: ' + $dist) };" ^
    "};" ^
    "Write-Output '[STEP] Locate Visual Studio dependency tools';" ^
    "$dumpbin = (Get-Command dumpbin.exe -ErrorAction SilentlyContinue).Source;" ^
    "if (-not $dumpbin) {" ^
    "    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe';" ^
    "    if ([IO.File]::Exists($vswhere)) {" ^
    "        $dumpbin = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'VC\Tools\MSVC\**\bin\Hostx64\x64\dumpbin.exe' | Select-Object -First 1;" ^
    "    };" ^
    "};" ^
    "if (-not [IO.File]::Exists($dumpbin)) { throw 'Visual Studio x64 C++ tools are required for dependency checks.' };" ^
    "$stage = Join-Path $root ('.package.' + [guid]::NewGuid().ToString('N'));" ^
    "$payload = Join-Path $stage 'payload';" ^
    "$backup = Join-Path $stage 'previous';" ^
    "$published = $false;" ^
    "function Copy-PackageFile($source, $target) {" ^
    "    [IO.File]::Copy($source, $target);" ^
    "    Write-Output ('Copied: ' + $target.Substring($payload.Length + 1));" ^
    "};" ^
    "function Copy-ResourceTree($source, $target) {" ^
    "    [IO.Directory]::CreateDirectory($target) | Out-Null;" ^
    "    foreach ($entry in Get-ChildItem -Force -LiteralPath $source) {" ^
    "        if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw ('Package input cannot be a link: ' + $entry.FullName) };" ^
    "        $destination = Join-Path $target $entry.Name;" ^
    "        if ($entry.PSIsContainer) { Copy-ResourceTree $entry.FullName $destination }" ^
    "        elseif ($entry.Name -ne '.DS_Store') { Copy-PackageFile $entry.FullName $destination };" ^
    "    };" ^
    "};" ^
    "try {" ^
    "    Write-Output '[STEP] Copy game and project resources';" ^
    "    [IO.Directory]::CreateDirectory($payload) | Out-Null;" ^
    "    Copy-PackageFile $exe (Join-Path $payload 'BETowersRising.exe');" ^
    "    Copy-ResourceTree $resources (Join-Path $payload $name);" ^
    "    Copy-PackageFile $icon (Join-Path $payload 'icon.png');" ^
    "    Write-Output '[STEP] Resolve and copy runtime DLLs';" ^
    "    $queue = New-Object 'System.Collections.Generic.Queue[string]';" ^
    "    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase);" ^
    "    $queue.Enqueue($exe);" ^
    "    Copy-PackageFile $vulkan (Join-Path $payload 'vulkan-1.dll');" ^
    "    [void]$seen.Add('vulkan-1.dll');" ^
    "    $queue.Enqueue($vulkan);" ^
    "    while ($queue.Count) {" ^
    "        $binary = $queue.Dequeue();" ^
    "        $dependencies = & $dumpbin /nologo /dependents $binary;" ^
    "        if ($LASTEXITCODE -ne 0) { throw ('Cannot read dependencies of ' + $binary) };" ^
    "        foreach ($line in $dependencies) {" ^
    "            if ($line -notmatch '^\s*([\w.-]+\.dll)\s*$') { continue };" ^
    "            $dll = $Matches[1];" ^
    "            if (-not $seen.Add($dll) -or $dll -match '^(api|ext)-ms-') { continue };" ^
    "            $source = Join-Path $build $dll;" ^
    "            if (-not [IO.File]::Exists($source) -and $dll -notmatch '^(msvcp|vcruntime|concrt|vcomp)\d' -and [IO.File]::Exists((Join-Path ([Environment]::SystemDirectory) $dll))) { continue };" ^
    "            Require-BuildFile $source;" ^
    "            Copy-PackageFile $source (Join-Path $payload $dll);" ^
    "            $queue.Enqueue($source);" ^
    "        };" ^
    "    };" ^
    "    Write-Output '[STEP] Publish game to dist';" ^
    "    if ($existingDist) { [IO.Directory]::Move($dist, $backup) };" ^
    "    try { [IO.Directory]::Move($payload, $dist) }" ^
    "    catch { if ([IO.Directory]::Exists($backup)) { [IO.Directory]::Move($backup, $dist) }; throw };" ^
    "    $published = $true;" ^
    "    Write-Output ('[DONE] ' + (Join-Path $dist 'BETowersRising.exe'));" ^
    "} finally {" ^
    "    if ([IO.Directory]::Exists($backup) -and -not $published) { Write-Warning ('Previous output remains at ' + $backup) }" ^
    "    elseif ([IO.Directory]::Exists($stage)) { [IO.Directory]::Delete($stage, $true) };" ^
    "};" ^
    "exit 0"
set "result=%errorlevel%"
popd
exit /b %result%

:failed
popd
exit /b 1
