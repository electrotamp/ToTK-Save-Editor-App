#pragma once

#include <borealis.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace totk {

bool loadJpegFromMem(brls::Image* image, const std::vector<uint8_t>& jpegBytes);

// Both return false if the picture is missing, too large, the wrong format or can't be decoded.
bool loadPngFromMem(brls::Image* image, const std::vector<uint8_t>& pngBytes);

}  // namespace totk
