#!/usr/bin/env bash
set -euo pipefail

repo=$GITHUB_REPOSITORY
tag=$GITHUB_REF_NAME
commit=$GITHUB_SHA
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
[[ "$commit" =~ ^[0-9a-f]{40}$ ]]

out=$1
ipk="com.joel.ihsplay_${tag#v}-${commit:0:8}_arm.ipk"
manifest=com.joel.ihsplay.manifest.json
assets=("$ipk" "$manifest" apps.json SHA256SUMS provenance.jsonl)

verify() (
    cd "$1"
    sha256sum -c SHA256SUMS
    hash=$(sha256sum "$ipk" | cut -d ' ' -f 1)
    url="https://github.com/$repo/releases/download/$tag"
    jq -e --arg hash "$hash" --arg url "$url/$ipk" --arg version "${tag#v}" \
        '.id == "com.joel.ihsplay" and .version == $version and .ipkHash.sha256 == $hash and .ipkUrl == $url' \
        "$manifest" > /dev/null
    jq -e --slurpfile manifest "$manifest" --arg url "$url/$manifest" \
        '.packages | length == 1 and .[0].id == $manifest[0].id
          and .[0].manifest == $manifest[0] and .[0].manifestUrl == $url' apps.json > /dev/null
    gh attestation verify "$ipk" --bundle provenance.jsonl --repo "$repo" \
        --signer-workflow "$repo/.github/workflows/build-test.yml" \
        --source-ref "refs/tags/$tag" --source-digest "$commit" --deny-self-hosted-runners
)

# Do not overwrite any already-published release. On retry, verify and use its
# published assets so a failed feed update is recoverable without a rebuild.
draft=$(gh release view "$tag" -R "$repo" --json isDraft --jq .isDraft 2>/dev/null || true)
if [[ "$draft" == false ]]; then
    out=$(mktemp -d)
    patterns=()
    for asset in "${assets[@]}"; do patterns+=(-p "$asset"); done
    gh release download "$tag" -R "$repo" --dir "$out" "${patterns[@]}"
    verify "$out"
else
    verify "$out"
    files=()
    for asset in "${assets[@]}"; do files+=("$out/$asset"); done
    if [[ "$draft" == true ]]; then
        gh release upload "$tag" -R "$repo" --clobber "${files[@]}"
    else
        notes="Verified webOS ARM build from commit \`$commit\`. See the README for Homebrew Channel installation and IPK attestation verification."
        gh release create "$tag" -R "$repo" --verify-tag --draft \
            --title "IHSplay – Joel $tag" --notes "$notes" "${files[@]}"
    fi
    latest=$(gh release view -R "$repo" --json tagName --jq .tagName 2>/dev/null || true)
    if [[ -z "$latest" || "$(printf '%s\n' "$latest" "$tag" | sort -V | tail -1)" == "$tag" ]]; then
        gh release edit "$tag" -R "$repo" --draft=false --latest
    else
        gh release edit "$tag" -R "$repo" --draft=false --latest=false
    fi
fi

if [[ "$(gh release view -R "$repo" --json tagName --jq .tagName)" != "$tag" ]]; then
    echo "Published $tag, but did not change the feed for a newer release."
    exit 0
fi

# Homebrew Channel reads this file in a browser. raw.githubusercontent.com
# serves it with CORS, unlike a GitHub Release asset redirect.
git_api="repos/$repo/git"
ref=refs/heads/homebrew-feed
parent=$(gh api "$git_api/matching-refs/heads/homebrew-feed" \
    --jq '.[] | select(.ref == "refs/heads/homebrew-feed") | .object.sha')
tree=$(jq -n --rawfile content "$out/apps.json" \
    '{tree: [{path:"apps.json", mode:"100644", type:"blob", content:$content}]}' |
    gh api "$git_api/trees" --input - --jq .sha)
if [[ -n "$parent" && "$(gh api "$git_api/commits/$parent" --jq .tree.sha)" == "$tree" ]]; then
    exit 0
fi
next=$(jq -n --arg parent "$parent" --arg tree "$tree" --arg message "Publish Homebrew feed for $tag" \
    '{message:$message, tree:$tree, parents:([$parent] | map(select(length > 0)))}' |
    gh api "$git_api/commits" --input - --jq .sha)
if [[ -n "$parent" ]]; then
    gh api -X PATCH "$git_api/refs/heads/homebrew-feed" -f sha="$next" -F force=false --silent
else
    gh api "$git_api/refs" -f ref="$ref" -f sha="$next" --silent
fi
