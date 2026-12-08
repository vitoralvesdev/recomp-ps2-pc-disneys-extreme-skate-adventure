#pragma once

#include "common.h"

namespace ds {

struct ReleaseAsset {
    std::wstring name;
    std::wstring downloadUrl;
    uint64_t size = 0;
};

struct ReleaseInfo {
    std::wstring tag;
    std::wstring title;
    std::wstring notes;
    std::wstring htmlUrl;
    std::wstring publishedAt;
    std::vector<ReleaseAsset> assets;

    const ReleaseAsset* findAssetWithSuffix(std::wstring_view suffix) const;
};

// Queries the GitHub releases API. Never blocks longer than the WinHTTP timeouts.
// Returns every published release, newest version first, so the UI can show the history
// instead of only the newest entry.
bool fetchReleases(std::vector<ReleaseInfo>& releases, std::wstring& error);

// Topic lines to show for each release, index-aligned with the input. The curated
// "Histórico de versões" section of the newest release wins; a version without a curated
// entry falls back to the bullets of its own notes.
std::vector<std::vector<std::wstring>> historyTopics(const std::vector<ReleaseInfo>& releases,
                                                     size_t limit);

// History shipped inside the launcher: the "## Histórico de versões" section of
// docs/releases/<versão>.md, embedded as IDR_RELEASE_NOTES. One entry per "### x.y.z"
// subsection (a "dd/mm/aaaa" in the heading becomes publishedAt), newest version first, with
// the link to its release page. Nothing here touches the network.
void localHistory(std::wstring_view notes, std::vector<ReleaseInfo>& releases,
                  std::vector<std::vector<std::wstring>>& topics);

// "2026-11-28T02:15:25Z" rendered as "28/11/2026"; empty when the value is not an ISO date.
std::wstring formatReleaseDate(std::wstring_view publishedAt);

// Numeric comparison of versions such as "v0.4.0" and "0.10.1"; returns <0 when
// left is older. A prerelease suffix sorts before the same release version.
int compareVersions(std::wstring_view left, std::wstring_view right);

std::wstring installerNameForTag(std::wstring_view tag);

// Downloads an installer/component asset to destination with progress.
bool downloadReleaseAsset(const std::wstring& url, const fs::path& destination,
                          std::wstring_view expectedTag, std::wstring_view expectedName,
                          uint64_t expectedSize, const CancelToken& cancel,
                          const std::function<void(uint64_t, uint64_t)>& onProgress,
                          std::wstring& error);

} // namespace ds
