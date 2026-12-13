@echo off
setlocal DisableDelayedExpansion
pushd "%~dp0" || exit /b 1

set "BOO_PROJECT=%~dp0..\Project"
set "BOO_ENGINE=%~dp0..\Common\engine"

echo [STEP] Check project settings, asset exclusions and icon
for %%F in ("%BOO_PROJECT%\setting.json" "%BOO_PROJECT%\assets\ignore.json" "%BOO_PROJECT%\icon.png") do (
    if not exist "%%~fF" (
        >&2 echo Warning: required file is missing: "%%~fF"
        goto :failed
    )
    if exist "%%~fF\" (
        >&2 echo Warning: expected a file: "%%~fF"
        goto :failed
    )
)

set "BOO_LINK_ROOT=%CD%\entry\src\main\cpp"
set "BOO_OUTPUT=%CD%\entry\src\main\resources\rawfile"
set "BOO_ICON=%CD%\AppScope\resources\base\media\icon.png"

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
    "exit 0"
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
    "Remove-AssetPath $root -LinkOnly;" ^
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

echo [STEP] Update shared AppScope icon
copy /Y "%BOO_PROJECT%\icon.png" "%BOO_ICON%" >nul
if errorlevel 1 goto :failed
echo Icon updated: "%BOO_ICON%"

echo [DONE] Open HarmonyOS\ in DevEco Studio to build and run.
popd
exit /b 0

:failed
popd
exit /b 1
