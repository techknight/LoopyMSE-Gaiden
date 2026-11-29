#include "vdpdump.h"

#include <core/sh2/sh2_bus.h>
#include <video/video.h>

#include <cstdio>
#include <fstream>
#include <vector>

#include "imgwriter.h"

namespace VdpDump
{

namespace fs = std::filesystem;
namespace imagew = SDL::ImageWriter;

constexpr int SHEET_COLUMNS = 32;  // characters across a tile sheet (256 pixels)

static std::vector<uint8_t> read_region(uint32_t addr, uint32_t size)
{
	std::vector<uint8_t> data(size);
	for (uint32_t i = 0; i < size; i++) data[i] = SH2::Bus::read8(addr + i);
	return data;
}

static bool write_bytes(const fs::path& path, const std::vector<uint8_t>& data, std::string& error)
{
	std::ofstream file(path, std::ios::binary);
	if (!file.is_open())
	{
		error = "cannot write " + path.string();
		return false;
	}
	file.write((const char*)data.data(), data.size());
	return true;
}

static bool write_png(
	const fs::path& path, int width, int height, std::vector<uint16_t>& pixels, bool transparent, std::string& error
)
{
	if (!imagew::save_image_16bpp(imagew::IMAGE_TYPE_PNG, path, width, height, pixels.data(), transparent))
	{
		error = "cannot write " + path.string();
		return false;
	}
	return true;
}

static uint16_t be16(const std::vector<uint8_t>& data, size_t at)
{
	return (uint16_t)((data[at] << 8) | data[at + 1]);
}

// 16 x 16 swatches of 8 x 8 pixels, entry 0 at the top left
static bool palette_png(const fs::path& path, const std::vector<uint8_t>& palette, std::string& error)
{
	constexpr int SIZE = 16 * 8;
	std::vector<uint16_t> pixels(SIZE * SIZE);
	for (int y = 0; y < SIZE; y++)
	{
		for (int x = 0; x < SIZE; x++)
		{
			int entry = (y / 8) * 16 + x / 8;
			pixels[y * SIZE + x] = be16(palette, entry * 2) & 0x7FFF;
		}
	}
	return write_png(path, SIZE, SIZE, pixels, false, error);
}

// All of tile VRAM as 8 x 8 characters, 32 across, from offset 0 (the maps
// come first and show as noise). 4bpp in shades of grey, since the palette a
// character is drawn with is chosen where it is used; 8bpp in the palette's
// colours. Colour 0 is transparent.
static bool tiles_png(
	const fs::path& path, const std::vector<uint8_t>& tiles, const std::vector<uint8_t>& palette, bool is_8bit,
	std::string& error
)
{
	int char_bytes = is_8bit ? 64 : 32;
	int chars = (int)tiles.size() / char_bytes;
	int width = SHEET_COLUMNS * 8;
	int height = (chars / SHEET_COLUMNS) * 8;
	std::vector<uint16_t> pixels(width * height);
	for (int c = 0; c < chars; c++)
	{
		int cx = (c % SHEET_COLUMNS) * 8;
		int cy = (c / SHEET_COLUMNS) * 8;
		for (int y = 0; y < 8; y++)
		{
			for (int x = 0; x < 8; x++)
			{
				int index;
				if (is_8bit)
				{
					index = tiles[c * 64 + y * 8 + x];
				}
				else
				{
					uint8_t pair = tiles[c * 32 + y * 4 + x / 2];
					index = (x & 1) ? (pair & 0xF) : (pair >> 4);
				}
				uint16_t color = 0;
				if (index)
				{
					int grey = index * 31 / 15;
					color = 0x8000 | (is_8bit ? (be16(palette, index * 2) & 0x7FFF) : (grey << 10 | grey << 5 | grey));
				}
				pixels[(cy + y) * width + cx + x] = color;
			}
		}
	}
	return write_png(path, width, height, pixels, true, error);
}

// One line per OAM entry, decoded as the renderer draws it
static bool oam_text(const fs::path& path, const std::vector<uint8_t>& oam, std::string& error)
{
	FILE* f = fopen(path.string().c_str(), "wb");
	if (!f)
	{
		error = "cannot write " + path.string();
		return false;
	}
	Video::ObjLayout layout = Video::get_obj_layout();
	int char_bytes = layout.is_8bit ? 64 : 32;
	int sheet_chars = Video::TILE_VRAM_SIZE / char_bytes;
	fprintf(
		f,
		"# OAM (oam.bin): %d entries of 32 bits. Characters are %s; character 0 is at\n"
		"# tile VRAM offset 0x%04X, so a sprite's first character is at \"sheet\" in %s.\n"
		"# Entries with ((n - %d) & 0xFF) >= %d are OBJ layer 1; the layers add 0x%03X and\n"
		"# 0x%03X to the character. x and y are 9-bit (the picture is 256 wide); larger\n"
		"# sprites take their other characters in rows of 8 (see the renderer).\n"
		"#  id  descriptor  layer    x    y  size   char  sheet  pal  flip\n",
		Video::OBJ_COUNT, layout.is_8bit ? "8bpp (64 bytes)" : "4bpp (32 bytes)", layout.char_base,
		layout.is_8bit ? "tiles-8bpp.png" : "tiles-4bpp.png", layout.id_offset, Video::OBJ_COUNT, layout.char_offset[0],
		layout.char_offset[1]
	);
	static const char* SIZES[4] = {"8x8", "16x16", "16x32", "32x32"};
	static const char* FLIPS[4] = {"-", "H", "V", "HV"};
	for (int id = 0; id < Video::OBJ_COUNT; id++)
	{
		uint32_t d = (uint32_t)be16(oam, id * 4) << 16 | be16(oam, id * 4 + 2);
		int layer = ((id - layout.id_offset) & 0xFF) >= Video::OBJ_COUNT ? 1 : 0;
		int x = d & 0x1FF;
		int y = ((d >> 16) & 0xFF) | (((d >> 9) & 1) << 8);
		int character = (int)(d >> 24) + layout.char_offset[layer];
		int sheet = ((int)layout.char_base / char_bytes + character) % sheet_chars;
		fprintf(
			f, "%5d  0x%08X  %5d  %3d  %3d  %-5s  0x%03X  %5d  %3d  %s\n", id, d, layer, x, y, SIZES[(d >> 10) & 3],
			character, sheet, (int)((d >> 12) & 3), FLIPS[(d >> 14) & 3]
		);
	}
	fclose(f);
	return true;
}

// One line per VDP register: what a program would read back
static bool registers_text(const fs::path& path, std::string& error)
{
	FILE* f = fopen(path.string().c_str(), "wb");
	if (!f)
	{
		error = "cannot write " + path.string();
		return false;
	}
	fprintf(
		f,
		"# VDP registers as a program reads them back, named as in kasami's homebrew\n"
		"# template (include/loopy/vdp.h). SYNC_IRQ_CTRL and UNK_60000 are write-only:\n"
		"# they show the value last written. TRIGGER (0x0C058006) is a strobe and keeps\n"
		"# no value. UNK_5E000 bit 0 is the bitmap fast mode. HCOUNT and VCOUNT are where\n"
		"# the picture was when the dump was taken.\n"
		"#   address name             value\n"
	);
	for (const auto& r : Video::get_registers())
	{
		fprintf(f, "0x%08X  %-15s  0x%04X\n", r.addr, r.name.c_str(), r.value);
	}
	fclose(f);
	return true;
}

static bool layer_png(const fs::path& path, const uint16_t* source, std::string& error)
{
	int lines = Video::get_display_scanlines();
	std::vector<uint16_t> pixels(source, source + Video::DISPLAY_WIDTH * lines);
	return write_png(path, Video::DISPLAY_WIDTH, lines, pixels, true, error);
}

bool write(const fs::path& dir, std::string& error)
{
	std::error_code ec;
	fs::create_directories(dir, ec);
	if (ec)
	{
		error = "cannot create " + dir.string() + ": " + ec.message();
		return false;
	}

	auto tiles = read_region(Video::TILE_VRAM_START, Video::TILE_VRAM_SIZE);
	auto bitmap = read_region(Video::BITMAP_VRAM_START, Video::BITMAP_VRAM_SIZE);
	auto oam = read_region(Video::OAM_START, Video::OAM_SIZE);
	auto palette = read_region(Video::PALETTE_START, Video::PALETTE_SIZE);
	if (!write_bytes(dir / "tiles.bin", tiles, error) || !write_bytes(dir / "bitmap.bin", bitmap, error) ||
		!write_bytes(dir / "oam.bin", oam, error) || !write_bytes(dir / "palette.bin", palette, error))
	{
		return false;
	}

	if (!palette_png(dir / "palette.png", palette, error) ||
		!tiles_png(dir / "tiles-4bpp.png", tiles, palette, false, error) ||
		!tiles_png(dir / "tiles-8bpp.png", tiles, palette, true, error) || !oam_text(dir / "oam.txt", oam, error) ||
		!registers_text(dir / "registers.txt", error))
	{
		return false;
	}

	struct LayerFile
	{
		Video::Layer layer;
		const char* name;
	};
	static const LayerFile LAYERS[] = {
		{Video::Layer::Bitmap0, "layer-bitmap0.png"}, {Video::Layer::Bitmap1, "layer-bitmap1.png"},
		{Video::Layer::Bitmap2, "layer-bitmap2.png"}, {Video::Layer::Bitmap3, "layer-bitmap3.png"},
		{Video::Layer::Bg0, "layer-bg0.png"},		  {Video::Layer::Bg1, "layer-bg1.png"},
		{Video::Layer::Obj0, "layer-obj0.png"},		  {Video::Layer::Obj1, "layer-obj1.png"},
		{Video::Layer::ScreenA, "screen-a.png"},	  {Video::Layer::ScreenB, "screen-b.png"},
	};
	for (const auto& l : LAYERS)
	{
		if (!layer_png(dir / l.name, Video::get_layer_output(l.layer), error)) return false;
	}
	return layer_png(dir / "display.png", Video::get_display_output(), error);
}

}  // namespace VdpDump
