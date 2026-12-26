#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totk::net {

struct HyruleWorksBuildSummary {
    int id = 0;
    std::string name;
    std::string creator;
    std::string description;
    std::string imageUrl;    // fetch through hyruleWorksImageCdnUrl()
    std::string caiFileUrl;  // fetch through downloadHyruleWorksBlueprint()
};

struct HyruleWorksBuildDetail : HyruleWorksBuildSummary {
    std::vector<std::string> imageUrls;
    std::vector<std::string> tags;
};

// Reads the newest builds from the site's home page. Its search page loads results through a private
// API, and robots.txt rules out both, so neither is used. Older builds are reached by number.
bool fetchHyruleWorksLatestBuilds(std::vector<HyruleWorksBuildSummary>& outBuilds, std::string& error);

// Older builds, newest first: reads the public page of each build number below
// `below`, which is moved down past every number read. Many builds are deleted
// or have no blueprint, sometimes dozens in a row, so it reads 20 at a time
// until it has a few rows that can be imported, up to 80 numbers per call.
// Only an unreachable site is a failure. Call only when the user asks for
// another page.
bool fetchHyruleWorksOlderBuilds(int& below, std::vector<HyruleWorksBuildSummary>& outBuilds, std::string& error);

// Reads a build's own page, which has every picture and tag.
bool fetchHyruleWorksBuildDetail(int buildId, HyruleWorksBuildDetail& outDetail, std::string& error);

// Downloads a build's .cai file from the site's public file host.
bool downloadHyruleWorksBlueprint(const std::string& caiFileUrl, std::vector<uint8_t>& outBytes, std::string& error);

// Address of a picture on the site's public image host, resized to `width` and converted to JPEG,
// because the app can't decode WebP.
std::string hyruleWorksImageCdnUrl(const std::string& rawImageUrl, int width);

}  // namespace totk::net
