#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

project_dir="$PWD/../Project"
output="$PWD/app/src/main/assets"
icon_destinations=("$PWD/app/src/main/res/drawable/icon.png")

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
prepare_link app/src/main/cpp/engine ../../../../../Common/engine
prepare_link app/src/main/cpp/src ../../../../../Project/src

printf '[STEP] Clean previous resources in %s/%s\n' "$output" "$name"
if [[ -L "$output" ]]; then
    rm -- "$output"
fi
mkdir -p -- "$output"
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
for icon_destination in "${icon_destinations[@]}"; do
    cp -p -- "$icon" "$icon_destination"
    printf 'Icon updated: %s\n' "$icon_destination"
done

printf 'Resources ready: %s\n' "$output/$name"
printf 'Open Android/ in Android Studio to build and run.\n'
