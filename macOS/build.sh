#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

project_dir="$PWD/../Project"
output="$PWD/build"

# Optional copies, one "source|destination" per line. Sources are relative to macOS/ and
# destinations are relative to build/. A directory copies its contents.
copy_items=(
    # '../Project/extra/config.json|config/custom.json'
    # '../Project/extra/textures|textures/custom'
)

prepare_link() {
    local link="$1" target="$2"
    local source="$(dirname -- "$link")/$target"
    if [[ ! -d "$source" ]]; then
        printf 'Missing link target for %s: %s\n' "$link" "$target" >&2
        return 1
    fi
    if [[ -L "$link" ]]; then
        [[ "$link" -ef "$source" ]] && return 0
        rm -- "$link"
    elif [[ -e "$link" ]]; then
        printf 'Cannot create link; path already exists: %s\n' "$link" >&2
        return 1
    fi
    ln -s -- "$target" "$link"
}

copy_configured_item() {
    local entry="$1" source="${1%%|*}" relative="${1#*|}"
    local target part source_dir target_dir
    local -a parts
    if [[ "$entry" != *'|'* || -z "$source" || -z "$relative" ||
          "$relative" = /* || "$relative" = *'|'* || "$relative" = *$'\n'* ||
          "/$relative/" = */../* ]]; then
        printf 'Invalid copy entry (expected source|relative destination): %s\n' "$entry" >&2
        return 1
    fi
    target="$output"
    IFS=/ read -r -a parts <<< "$relative"
    for part in "${parts[@]}"; do
        [[ -n "$part" && "$part" != . ]] || continue
        target="$target/$part"
        if [[ -L "$target" ]]; then
            printf 'Copy destination cannot use a symbolic link: %s\n' "$target" >&2
            return 1
        fi
    done

    if [[ -d "$source" ]]; then
        source_dir="$(cd -- "$source" && pwd -P)"
        mkdir -p -- "$target"
        target_dir="$(cd -- "$target" && pwd -P)"
        if [[ "$target_dir/" = "${source_dir%/}/"* ]]; then
            printf 'Cannot copy a directory into itself: %s -> %s\n' "$source" "$target" >&2
            return 1
        fi
        printf 'Copying directory: %s -> %s\n' "$source" "$target"
        rsync -aL --8-bit-output --out-format='Copied: %n' \
            -- "$source_dir/" "$target_dir/"
    elif [[ -f "$source" ]]; then
        if [[ -d "$target" || "$relative" = */ ]]; then
            printf 'File destination must include a filename: %s\n' "$target" >&2
            return 1
        fi
        mkdir -p -- "$(dirname -- "$target")"
        cp -p -- "$source" "$target"
        printf 'Copied: %s -> %s\n' "$source" "$target"
    else
        printf 'Copy source does not exist: %s\n' "$source" >&2
        return 1
    fi
}

printf '[STEP] Check project settings, asset exclusions and icon\n'
settings="$project_dir/setting.json"
source_assets="$project_dir/assets"
exclude_config="$source_assets/ignore.json"
icon="$project_dir/icon.png"
for required_file in "$settings" "$exclude_config" "$icon"; do
    if [[ ! -f "$required_file" ]]; then
        printf 'Warning: required file is missing: %s\n' "$required_file" >&2
        exit 1
    fi
done
name="$(plutil -extract Project.name raw -expect string -o - "$settings")"
case "$name" in
    ''|*[/:\\]*|*..*|.)
        printf 'Invalid Project.name: %s\n' "$name" >&2
        exit 1
        ;;
esac
if [[ "$name" != *[![:space:]]* ]]; then
    printf 'Project.name must not be blank\n' >&2
    exit 1
fi

excludes=(--exclude=/ignore.json)
count="$(plutil -extract ignores raw -expect array -o - "$exclude_config")"
for ((index = 0; index < count; index++)); do
    entry="$(plutil -extract "ignores.$index" raw -expect string -o - "$exclude_config")"
    if [[ -z "$entry" || "$entry" = /* || "/$entry/" = */../* ]]; then
        printf 'Invalid relative asset path: %s\n' "$entry" >&2
        exit 1
    fi

    # Normalize relative paths and escape rsync glob characters.
    IFS=/ read -r -a segments <<< "$entry"
    path=
    for segment in "${segments[@]}"; do
        [[ -z "$segment" || "$segment" = . ]] && continue
        path="$path/$segment"
    done
    if [[ -z "$path" ]]; then
        printf 'Empty relative asset path in %s\n' "$exclude_config" >&2
        exit 1
    fi
    path=${path//\[/[[]}
    path=${path//\*/[*]}
    path=${path//\?/[?]}
    excludes+=("--exclude=$path")
done

printf '[STEP] Prepare source links\n'
prepare_link engine ../Common/engine
prepare_link src ../Project/src
prepare_link assets ../Project/assets

if [[ -L "$output" ]]; then
    printf 'Build output must be a real directory: %s\n' "$output" >&2
    exit 1
fi

printf '[STEP] Configure CMake\n'
cmake -S . -B build -G 'Unix Makefiles'

printf '[STEP] Compile game\n'
cmake --build build

vulkan_source="$PWD/engine/libs/mac/vulkan"
printf '[STEP] Check Vulkan runtime directories\n'
for source in "$vulkan_source/lib" "$vulkan_source/vulkan"; do
    if [[ ! -d "$source" ]]; then
        printf 'Missing Vulkan runtime directory: %s\n' "$source" >&2
        exit 1
    fi
done

printf '[STEP] Copy Vulkan libraries to build/lib\n'
rm -rf -- "$output/lib"
mkdir -p -- "$output/lib"
rsync -aL --8-bit-output --out-format='Copied: lib/%n (%b transfer bytes)' \
    -- "$vulkan_source/lib/" "$output/lib/"

printf '[STEP] Copy Vulkan runtime files to build/vulkan\n'
rm -rf -- "$output/vulkan"
mkdir -p -- "$output/vulkan"
rsync -aL --8-bit-output --out-format='Copied: vulkan/%n (%b transfer bytes)' \
    -- "$vulkan_source/vulkan/" "$output/vulkan/"

printf '[STEP] Copy linked third-party libraries to build/lib\n'
copy_runtime_libraries() {
    local binary="$1" imports dependency target
    imports="$(otool -L "$binary" | awk '/^[[:space:]]/ {
        sub(/^[[:space:]]+/, "")
        sub(/ \(compatibility version .*/, "")
        if (!seen[$0]++) print
    }')"
    while IFS= read -r dependency; do
        case "$dependency" in
            /usr/lib/*|/System/Library/*|@*|'') continue ;;
        esac
        target="$output/lib/${dependency##*/}"
        [[ ! -f "$target" ]] || continue
        if [[ "$dependency" != /* || ! -f "$dependency" ]]; then
            printf 'Missing linked library for %s: %s\n' "$binary" "$dependency" >&2
            return 1
        fi
        cp -p -- "$dependency" "$target"
        printf 'Copied: %s\n' "$target"
        copy_runtime_libraries "$target"
    done <<< "$imports"
}
copy_runtime_libraries "$output/BETowersRising"

printf '[STEP] Clean previous resources in %s/%s\n' "$output" "$name"
rm -rf -- "$output/assets"
rm -rf -- "$output/$name"

printf '[STEP] Copy asset files to %s/%s/assets\n' "$output" "$name"
stage="$(mktemp -d "$output/.build-assets.XXXXXXXX")"
trap 'rm -rf -- "$stage"' EXIT
mkdir -p -- "$stage/$name/assets"
rsync -aL --8-bit-output --out-format='Copied: assets/%n (%b transfer bytes)' \
    "${excludes[@]}" -- "$source_assets/" "$stage/$name/assets/"

printf '[STEP] Copy setting.json to %s/%s\n' "$output" "$name"
cp -p -- "$settings" "$stage/$name/setting.json"
mv -- "$stage/$name" "$output/"
rm -rf -- "$stage"
trap - EXIT
printf 'Copied: %s\n' "$output/$name/setting.json"

printf '[STEP] Update platform icon\n'
if [[ -L "$output/icon.png" || -d "$output/icon.png" ]]; then
    printf 'Icon destination must be a regular file: %s\n' "$output/icon.png" >&2
    exit 1
fi
cp -p -- "$icon" "$output/icon.png"
printf 'Copied: %s -> %s\n' "$icon" "$output/icon.png"

if [[ ${copy_items[0]+set} ]]; then
    printf '[STEP] Copy configured files and directories\n'
    for entry in "${copy_items[@]}"; do
        copy_configured_item "$entry"
    done
fi

printf '[STEP] Launch BETowersRising\n'
cd build
exec ./BETowersRising
