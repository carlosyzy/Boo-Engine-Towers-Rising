@echo off
setlocal DisableDelayedExpansion
pushd "%~dp0" || exit /b 1

set "BOO_PROJECT=%~dp0..\Project"
set "BOO_ENGINE=%~dp0..\Common\engine"
set "BOO_VULKAN_DLL=%BOO_ENGINE%\libs\windows\vulkan\vulkan-1.dll"
if not exist "%BOO_VULKAN_DLL%" if defined VULKAN_SDK set "BOO_VULKAN_DLL=%VULKAN_SDK%\Bin\vulkan-1.dll"
if not exist "%BOO_VULKAN_DLL%" set "BOO_VULKAN_DLL=%SystemRoot%\System32\vulkan-1.dll"

rem Optional copies, one BOO_COPY_XX entry per line: "source|destination".
rem Sources are relative to Windows\; destinations are relative to build\Debug or build\Release.
rem A directory copies its contents. Use a new number for each entry.
rem set "BOO_COPY_01=..\Project\extra\config.json|config\custom.json"
rem set "BOO_COPY_02=..\Project\extra\textures|textures\custom"


echo [STEP] Check project settings, asset exclusions, icon and Vulkan loader
for %%F in ("%BOO_PROJECT%\setting.json" "%BOO_PROJECT%\assets\ignore.json" "%BOO_PROJECT%\icon.png" "%BOO_VULKAN_DLL%") do (
    if not exist "%%~fF" (
        >&2 echo Warning: required file is missing: "%%~fF"
        goto :failed
    )
    if exist "%%~fF\" (
        >&2 echo Warning: expected a file: "%%~fF"
        goto :failed
    )
)

echo [STEP] Select Visual Studio configuration
if /I "%~1"=="Release" (
    set "configuration=Release"
    goto :configuration_ready
)
if /I "%~1"=="Debug" (
    set "configuration=Debug"
    goto :configuration_ready
)
if not "%~1"=="" (
    >&2 echo Usage: build.bat [Debug^|Release]
    goto :failed
)
setlocal EnableDelayedExpansion
:select_configuration
set "selection=1"
set /p "selection=Visual Studio configuration [1=Debug, 2=Release] (default 1): "
if "!selection!"=="1" (
    endlocal
    set "configuration=Debug"
) else if "!selection!"=="2" (
    endlocal
    set "configuration=Release"
) else (
    echo Please enter 1 or 2.
    goto :select_configuration
)

:configuration_ready
set "BOO_LINK_ROOT=%CD%"
set "BOO_OUTPUT=%CD%\build\%configuration%"

echo [STEP] Prepare source links
powershell.exe -NoProfile -NonInteractive -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "function Set-BuildJunction($name, $sourcePath) {" ^
    "    $source = (Get-Item -LiteralPath $sourcePath).FullName;" ^
    "    $path = Join-Path $env:BOO_LINK_ROOT $name;" ^
    "    $item = Get-Item -Force -LiteralPath $path -ErrorAction SilentlyContinue;" ^
    "    if ($item) {" ^
    "        if ($item.LinkType -notin 'Junction', 'SymbolicLink') { throw ('Cannot replace ordinary path: ' + $path) };" ^
    "        $target = @($item.Target)[0];" ^
    "        if ($target) {" ^
    "            if (-not [IO.Path]::IsPathRooted($target)) { $target = Join-Path $env:BOO_LINK_ROOT $target };" ^
    "            if ([IO.Path]::GetFullPath($target).TrimEnd('\') -eq $source) { return };" ^
    "        };" ^
    "        if ($item.PSIsContainer) { [IO.Directory]::Delete($path) } else { [IO.File]::Delete($path) };" ^
    "    };" ^
    "    New-Item -ItemType Junction -Path $path -Target $source | Out-Null;" ^
    "};" ^
    "Set-BuildJunction 'engine' $env:BOO_ENGINE;" ^
    "Set-BuildJunction 'src' (Join-Path $env:BOO_PROJECT 'src');" ^
    "Set-BuildJunction 'assets' (Join-Path $env:BOO_PROJECT 'assets');" ^
    "exit 0"
if errorlevel 1 goto :failed

echo [STEP] Generate Visual Studio solution
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :failed

echo [STEP] Read project name and asset exclusions
powershell.exe -NoProfile -NonInteractive -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "function Remove-AssetPath($path, [switch]$LinkOnly) {" ^
    "    $item = Get-Item -Force -LiteralPath $path -ErrorAction SilentlyContinue;" ^
    "    if (-not $item) { return };" ^
    "    $isLink = $item.Attributes -band [IO.FileAttributes]::ReparsePoint;" ^
    "    if ($LinkOnly -and -not $isLink) { return };" ^
    "    if ($item.PSIsContainer) { [IO.Directory]::Delete($path, (-not $isLink)) }" ^
    "    else { [IO.File]::Delete($path) };" ^
    "};" ^
    "function Copy-FilteredAssets($source, $destination, $relative) {" ^
    "    [IO.Directory]::CreateDirectory($destination) | Out-Null;" ^
    "    foreach ($item in Get-ChildItem -Force -LiteralPath $source) {" ^
    "        $path = $relative + $item.Name;" ^
    "        if ($ignored.Contains($path)) { continue };" ^
    "        $target = Join-Path $destination $item.Name;" ^
    "        if ($item.PSIsContainer) { Copy-FilteredAssets $item.FullName $target ($path + '\') }" ^
    "        else {" ^
    "            [IO.File]::Copy($item.FullName, $target);" ^
    "            Write-Output ('Copied: assets\' + $path);" ^
    "        };" ^
    "    };" ^
    "};" ^
    "$settings = Join-Path $env:BOO_PROJECT 'setting.json';" ^
    "$source = Join-Path $env:BOO_PROJECT 'assets';" ^
    "$icon = Join-Path $env:BOO_PROJECT 'icon.png';" ^
    "if (-not (Test-Path -LiteralPath $icon -PathType Leaf)) { Write-Warning ('Required icon is missing: ' + $icon); exit 1 };" ^
    "$name = (Get-Content -Raw -Encoding UTF8 -LiteralPath $settings | ConvertFrom-Json).Project.name;" ^
    "if ($name -isnot [string] -or [string]::IsNullOrWhiteSpace($name) -or $name.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0 -or $name.Contains('..') -or $name -match '[. ]$') { throw 'Invalid Project.name' };" ^
    "$config = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $source 'ignore.json') | ConvertFrom-Json;" ^
    "if ($config.ignores -isnot [array]) { throw 'ignores must be an array of strings' };" ^
    "$ignored = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase);" ^
    "[void]$ignored.Add('ignore.json');" ^
    "foreach ($entry in $config.ignores) {" ^
    "    if ($entry -isnot [string] -or $entry -match '^[\\/]|:') { throw ('Invalid relative asset path: ' + $entry) };" ^
    "    $parts = @($entry -split '[\\/]' | Where-Object { $_ -and $_ -ne '.' });" ^
    "    if (-not $parts.Count -or $parts -contains '..') { throw ('Invalid relative asset path: ' + $entry) };" ^
    "    [void]$ignored.Add(($parts -join '\'));" ^
    "};" ^
    "$root = $env:BOO_OUTPUT;" ^
    "$destination = Join-Path $root $name;" ^
    "Write-Output ('[STEP] Clean previous resources in ' + $destination);" ^
    "$rootItem = [IO.Directory]::CreateDirectory($root);" ^
    "if ($rootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw ('Build output must be a real directory: ' + $root) };" ^
    "Remove-AssetPath (Join-Path $root 'assets');" ^
    "Remove-AssetPath $destination;" ^
    "$stage = Join-Path $root ('.build-assets.' + [guid]::NewGuid().ToString('N'));" ^
    "try {" ^
    "    Write-Output ('[STEP] Copy asset files to ' + (Join-Path $destination 'assets'));" ^
    "    Copy-FilteredAssets $source (Join-Path $stage 'assets') '';" ^
    "    Write-Output ('[STEP] Copy setting.json to ' + $destination);" ^
    "    [IO.File]::Copy($settings, (Join-Path $stage 'setting.json'));" ^
    "    [IO.Directory]::Move($stage, $destination);" ^
    "    Write-Output ('Copied: ' + (Join-Path $destination 'setting.json'));" ^
    "} finally { Remove-AssetPath $stage };" ^
    "exit 0"
if errorlevel 1 goto :failed

echo [STEP] Copy Windows runtime DLLs
powershell.exe -NoProfile -NonInteractive -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "function Copy-RuntimeDll($source) {" ^
    "    $target = Join-Path $env:BOO_OUTPUT ([IO.Path]::GetFileName($source));" ^
    "    [IO.File]::Copy($source, $target, $true);" ^
    "    Write-Output ('Copied: ' + $source + ' -> ' + $target);" ^
    "};" ^
    "Write-Output '[STEP] Copy FFmpeg DLLs';" ^
    "$ffmpeg = Join-Path $env:BOO_ENGINE 'libs\windows\ffmpeg\bin';" ^
    "$ffmpegDlls = @(Get-ChildItem -File -Filter '*.dll' -LiteralPath $ffmpeg);" ^
    "if (-not $ffmpegDlls.Count) { throw ('No FFmpeg DLLs found in ' + $ffmpeg) };" ^
    "foreach ($dll in $ffmpegDlls) { Copy-RuntimeDll $dll.FullName };" ^
    "Write-Output '[STEP] Copy MSVC runtime DLLs';" ^
    "$redist = $env:VCToolsRedistDir;" ^
    "if (-not $redist) {" ^
    "    $line = Select-String -LiteralPath 'build\CMakeCache.txt' -Pattern '^CMAKE_GENERATOR_INSTANCE:INTERNAL=' | Select-Object -First 1;" ^
    "    if ($line) {" ^
    "        $instance = $line.Line -replace '^CMAKE_GENERATOR_INSTANCE:INTERNAL=', '' -replace ',version=.*$', '';" ^
    "        if ($instance) {" ^
    "            $redist = (Get-ChildItem -Directory -LiteralPath (Join-Path $instance 'VC\Redist\MSVC') -ErrorAction SilentlyContinue |" ^
    "                Where-Object { $_.Name -match '^\d+(\.\d+)+$' } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1).FullName;" ^
    "        };" ^
    "    };" ^
    "};" ^
    "$debug = $env:configuration -eq 'Debug';" ^
    "$crtDlls = @();" ^
    "if ($redist) {" ^
    "    $archPath = if ($debug) { 'debug_nonredist\x64' } else { 'x64' };" ^
    "    $filter = if ($debug) { 'Microsoft.VC*.DebugCRT' } else { 'Microsoft.VC*.CRT' };" ^
    "    $crt = Get-ChildItem -Directory -Filter $filter -LiteralPath (Join-Path $redist $archPath) -ErrorAction SilentlyContinue |" ^
    "        Sort-Object Name -Descending | Select-Object -First 1;" ^
    "    if ($crt) { $crtDlls = @(Get-ChildItem -File -Filter '*.dll' -LiteralPath $crt.FullName) };" ^
    "};" ^
    "if (-not $crtDlls.Count) { Write-Warning ('No MSVC runtime DLLs found for ' + $env:configuration + '. Check the Visual Studio C++ runtime components.') };" ^
    "foreach ($dll in $crtDlls) { Copy-RuntimeDll $dll.FullName };" ^
    "Write-Output '[STEP] Copy Vulkan loader';" ^
    "Copy-RuntimeDll $env:BOO_VULKAN_DLL;" ^
    "exit 0"
if errorlevel 1 goto :failed

echo [STEP] Update platform icon
copy /Y "%BOO_PROJECT%\icon.png" "%BOO_OUTPUT%\icon.png" >nul
if errorlevel 1 goto :failed
echo Copied: "%BOO_PROJECT%\icon.png" to "%BOO_OUTPUT%\icon.png"

powershell.exe -NoProfile -NonInteractive -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "$entries = @(Get-ChildItem Env: | Where-Object { $_.Name -match '^BOO_COPY_\d+$' } | Sort-Object { [int]($_.Name -replace '^BOO_COPY_', '') });" ^
    "if (-not $entries.Count) { exit 0 };" ^
    "Write-Output '[STEP] Copy configured files and directories';" ^
    "$output = [IO.Path]::GetFullPath($env:BOO_OUTPUT).TrimEnd('\');" ^
    "function Assert-CopyTarget($path) {" ^
    "    $item = Get-Item -Force -LiteralPath $path -ErrorAction SilentlyContinue;" ^
    "    if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw ('Copy destination cannot use a link: ' + $path) };" ^
    "};" ^
    "function Copy-ConfiguredItem($source, $target) {" ^
    "    Assert-CopyTarget $target;" ^
    "    if ($source.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw ('Copy source cannot use a link: ' + $source.FullName) };" ^
    "    if ($source.PSIsContainer) {" ^
    "        [IO.Directory]::CreateDirectory($target) | Out-Null;" ^
    "        foreach ($child in Get-ChildItem -Force -LiteralPath $source.FullName) {" ^
    "            Copy-ConfiguredItem $child (Join-Path $target $child.Name);" ^
    "        };" ^
    "    } else {" ^
    "        if ([IO.Directory]::Exists($target)) { throw ('File destination must include a filename: ' + $target) };" ^
    "        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null;" ^
    "        [IO.File]::Copy($source.FullName, $target, $true);" ^
    "        Write-Output ('Copied: ' + $source.FullName + ' -> ' + $target);" ^
    "    };" ^
    "};" ^
    "foreach ($entry in $entries) {" ^
    "    $parts = $entry.Value.Split('|');" ^
    "    if ($parts.Count -ne 2 -or -not $parts[0] -or -not $parts[1] -or $parts[1] -match '^[\\/]|:|(^|[\\/])\.\.([\\/]|$)') { throw ('Invalid copy entry (expected source|relative destination): ' + $entry.Value) };" ^
    "    $sourcePath = $parts[0];" ^
    "    if (-not [IO.Path]::IsPathRooted($sourcePath)) { $sourcePath = Join-Path $env:BOO_LINK_ROOT $sourcePath };" ^
    "    $source = Get-Item -Force -LiteralPath $sourcePath;" ^
    "    $target = [IO.Path]::GetFullPath((Join-Path $output $parts[1])).TrimEnd('\');" ^
    "    if ($target -ne $output -and -not $target.StartsWith($output + '\', [StringComparison]::OrdinalIgnoreCase)) { throw ('Destination must stay inside the build directory: ' + $target) };" ^
    "    for ($parent = $target; $parent -ne $output; $parent = [IO.Path]::GetDirectoryName($parent)) { Assert-CopyTarget $parent };" ^
    "    if ($source.PSIsContainer -and ($target -eq $source.FullName -or $target.StartsWith($source.FullName.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase))) { throw ('Cannot copy a directory into itself: ' + $source.FullName) };" ^
    "    if (-not $source.PSIsContainer -and $parts[1] -match '[\\/]$') { throw ('File destination must include a filename: ' + $parts[1]) };" ^
    "    if ($source.PSIsContainer) { Write-Output ('Copying directory: ' + $source.FullName + ' -> ' + $target) };" ^
    "    Copy-ConfiguredItem $source $target;" ^
    "};" ^
    "exit 0"
if errorlevel 1 goto :failed

echo [DONE] Open build\BETowersRising.sln in Visual Studio and build the %configuration% configuration.
popd
exit /b 0

:failed
popd
exit /b 1
