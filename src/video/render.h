#pragma once
#include <cstdint>

namespace Video::Renderer
{

void draw_scanline(int y);
void draw_border_scanline(int y);

// Tile VRAM offset of character 0 for BG and OBJ characters, as drawn now
uint32_t char_base(bool is_8bit);

}  // namespace Video::Renderer