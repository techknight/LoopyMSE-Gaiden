#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Pictures for the Magical Shop's video input (expansion/magicalshop).
namespace VideoIn
{

// Load a PNG, JPG or BMP and fit it into the 256 x 224 frame the accessory
// captures, as a TV would show it: the frame is 4:3, so the picture keeps its
// shape and any space left over is black. Out: 8-bit R, G, B per pixel.
bool load(const std::string& path, std::vector<uint8_t>& rgb, std::string& error);

}  // namespace VideoIn
