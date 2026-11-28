#pragma once

#include <filesystem>
#include <string>

namespace VdpDump
{

// Write the VDP's memory and pictures of it into a folder (created if
// needed): the raw tiles.bin, bitmap.bin, oam.bin and palette.bin as the CPU
// sees them, tile sheets, the palette, the OAM decoded, and the last frame's
// picture of every layer. Call it between frames.
bool write(const std::filesystem::path& dir, std::string& error);

}  // namespace VdpDump
