#!/bin/bash
set -euo pipefail

platform_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
dist="$platform_dir/dist"
app_name=BETowersRising
identity="${MACOS_SIGN_IDENTITY:--}"
version="${PACKAGE_VERSION:-1.0.0}"

printf '[STEP] Check build inputs\n'
build_dir="$platform_dir/build"
if [[ ! -d "$build_dir" || -L "$build_dir" ]]; then
    printf 'Expected a real build directory: %s\n' "$build_dir" >&2
    exit 1
fi
project_dir=
for settings in "$build_dir"/*/setting.json; do
    [[ -f "$settings" ]] || continue
    if [[ -n "$project_dir" ]]; then
        printf 'Multiple project settings found under %s\n' "$build_dir" >&2
        exit 1
    fi
    project_dir="${settings%/setting.json}"
    if [[ -L "$settings" || -L "$project_dir" ]]; then
        printf 'Project settings must be staged in the build directory: %s\n' "$settings" >&2
        exit 1
    fi
    name="$(plutil -extract Project.name raw -expect string -o - "$settings")"
    if [[ "$name" != "${project_dir##*/}" ]]; then
        printf 'Project.name in %s must match its directory name.\n' "$settings" >&2
        exit 1
    fi
done
if [[ -z "$project_dir" ]]; then
    printf 'Missing package input: %s/<project name>/setting.json\n' "$build_dir" >&2
    exit 1
fi
required_files=(
    "$build_dir/$app_name"
    "$build_dir/lib/libvulkan.1.dylib"
    "$build_dir/icon.png"
)
for path in "${required_files[@]}"; do
    if [[ ! -f "$path" ]]; then
        printf 'Missing package input: %s\nRun the macOS build before packaging.\n' "$path" >&2
        exit 1
    fi
done
for path in "$project_dir/assets" "$build_dir/vulkan/icd.d"; do
    if [[ ! -d "$path" ]]; then
        printf 'Missing package input directory: %s\n' "$path" >&2
        exit 1
    fi
done
if [[ -L "$dist" ]]; then
    printf 'Output must be a real directory: %s\n' "$dist" >&2
    exit 1
fi
external_links="$(find "$project_dir" "$build_dir/lib" "$build_dir/vulkan" -type l -print)"
if [[ -n "$external_links" || -L "$build_dir/icon.png" || -L "$build_dir/$app_name" ]]; then
    printf 'Package inputs must be staged files and directories, without symbolic links:\n%s\n' "$external_links" >&2
    exit 1
fi
if [[ ! "$version" =~ ^[0-9]+(\.[0-9]+){0,2}$ ]]; then
    printf 'PACKAGE_VERSION must contain one to three numeric components.\n' >&2
    exit 1
fi

printf '[STEP] Assemble %s.app\n' "$app_name"
stage="$(mktemp -d "$platform_dir/.package.XXXXXXXX")"
trap 'rm -rf -- "$stage"' EXIT
app="$stage/$app_name.app"
macos="$app/Contents/MacOS"
frameworks="$app/Contents/Frameworks"
resources="$app/Contents/Resources"
mkdir -p -- "$macos" "$frameworks" "$resources/vulkan"
cp -p -- "$build_dir/$app_name" "$macos/$app_name"
rsync -a --8-bit-output --exclude=.DS_Store --out-format='Copied: %n (%b transfer bytes)' \
    -- "$project_dir" "$resources/"
# The engine resolves its resource and Vulkan loader paths relative to the executable.
ln -s -- "../Resources/$name" "$macos/$name"
ln -s -- ../Frameworks "$macos/lib"
rsync -a --8-bit-output --exclude=.DS_Store --out-format='Copied: vulkan/%n (%b transfer bytes)' \
    -- "$build_dir/vulkan/" "$resources/vulkan/"
found_icd=false
for icd in "$resources/vulkan/icd.d/"*.json; do
    [[ -f "$icd" ]] || continue
    found_icd=true
    driver="$(plutil -extract ICD.library_path raw -expect string -o - "$icd")"
    driver="${driver##*/}"
    if [[ "$driver" != *.dylib || ! -f "$build_dir/lib/$driver" ]]; then
        printf 'Missing Vulkan driver referenced by %s: %s/lib/%s\n' "$icd" "$build_dir" "$driver" >&2
        exit 1
    fi
    plutil -replace ICD.library_path -string "../../../Frameworks/$driver" "$icd"
done
if [[ "$found_icd" == false ]]; then
    printf 'Missing Vulkan driver manifests in %s/vulkan/icd.d/\n' "$build_dir" >&2
    exit 1
fi

printf '[STEP] Bundle dynamic libraries\n'
for library in "$build_dir/lib/"*.dylib; do
    cp -p -- "$library" "$frameworks/"
    printf 'Bundled: %s\n' "${library##*/}"
done

rewrite_libraries() {
    local binary="$1" prefix="$2" own_id="$3"
    local imports dependency library
    imports="$(otool -L "$binary" | awk '/^[[:space:]]/ {
        sub(/^[[:space:]]+/, "")
        sub(/ \(compatibility version .*/, "")
        if (!seen[$0]++) print
    }')"
    while IFS= read -r dependency; do
        [[ -n "$dependency" && "$dependency" != "$own_id" ]] || continue
        case "$dependency" in
            /usr/lib/*|/System/Library/*) continue ;;
        esac
        library="${dependency##*/}"
        if [[ ! -f "$frameworks/$library" ]]; then
            printf 'Missing library for %s: %s/lib/%s\n' "${binary##*/}" "$build_dir" "$library" >&2
            return 1
        fi
        install_name_tool -change "$dependency" "@loader_path/$prefix$library" "$binary"
    done <<< "$imports"
}

for library in "$frameworks/"*.dylib; do
    chmod u+w "$library"
    install_name_tool -id "@rpath/${library##*/}" "$library"
    rewrite_libraries "$library" "" "@rpath/${library##*/}"
done
rewrite_libraries "$macos/$app_name" ../Frameworks/ ""

printf '[STEP] Create app metadata and icon\n'
sips -z 512 512 "$build_dir/icon.png" --out "$stage/AppIcon.png" >/dev/null
sips -s format icns "$stage/AppIcon.png" --out "$resources/AppIcon.icns" >/dev/null
cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>$app_name</string>
    <key>CFBundleIdentifier</key><string>com.booengine.towersrising</string>
    <key>CFBundleName</key><string>孤境守卫</string>
    <key>CFBundleDisplayName</key><string>孤境守卫</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleIconFile</key><string>AppIcon.icns</string>
    <key>CFBundleShortVersionString</key><string>$version</string>
    <key>CFBundleVersion</key><string>$version</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
plutil -lint "$app/Contents/Info.plist"

printf '[STEP] Sign and verify the app\n'
sign_options=(--force --sign "$identity")
if [[ "$identity" != - ]]; then
    sign_options+=(--options runtime --timestamp)
fi
for library in "$frameworks"/*.dylib; do
    codesign "${sign_options[@]}" "$library"
done
codesign "${sign_options[@]}" "$app"
codesign --verify --deep --strict "$app"

printf '[STEP] Publish app to dist\n'
mkdir -p -- "$dist"
destination="$dist/$app_name.app"
if [[ -L "$destination" || ( -e "$destination" && ! -d "$destination" ) ]]; then
    printf 'Cannot replace an unexpected path: %s\n' "$destination" >&2
    exit 1
fi
if [[ -d "$destination" ]]; then
    mv -- "$destination" "$stage/previous.app"
fi
if ! mv -- "$app" "$dist/"; then
    if [[ -d "$stage/previous.app" ]] && ! mv -- "$stage/previous.app" "$destination"; then
        trap - EXIT
        printf 'Previous app is still at %s\n' "$stage/previous.app" >&2
    fi
    exit 1
fi
printf '[DONE] %s\n' "$destination"
