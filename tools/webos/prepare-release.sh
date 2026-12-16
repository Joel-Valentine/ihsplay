#!/usr/bin/env bash
set -euo pipefail

dist=$1
out=$2
repo=$3
tag=$4
commit=$5
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
[[ "$commit" =~ ^[0-9a-f]{40}$ ]]

version=${tag#v}
app_id=com.joel.ihsplay
ipk="${app_id}_${version}-${commit:0:8}_arm.ipk"
manifest="${app_id}.manifest.json"
release_url="https://github.com/$repo/releases/download/$tag"
icon="https://raw.githubusercontent.com/$repo/$commit/deploy/webos/largeIcon.png"
mkdir -p "$out"
cp "$dist/$ipk" "$out/$ipk"

hash=$(sha256sum "$out/$ipk" | cut -d ' ' -f 1)
size=$(wc -c < "$out/$ipk")
jq -e --arg id "$app_id" --arg version "$version" --arg hash "$hash" --argjson size "$size" \
    '.id == $id and .version == $version and .ipkHash.sha256 == $hash and .ipkSize == $size' \
    "$dist/$manifest" > /dev/null

jq --arg url "$release_url/$ipk" --arg icon "$icon" --arg source "https://github.com/$repo/tree/$commit" \
    '.ipkUrl = $url | .iconUri = $icon | .sourceUrl = $source' \
    "$dist/$manifest" > "$out/$manifest"
jq --arg manifest_url "$release_url/$manifest" \
    '{packages: [{id, title, iconUri, shortDescription: "Steam Remote Play for LG webOS",
      manifestUrl: $manifest_url, manifest: .}]}' \
    "$out/$manifest" > "$out/apps.json"
(
    cd "$out"
    sha256sum "$ipk" "$manifest" apps.json > SHA256SUMS
)
