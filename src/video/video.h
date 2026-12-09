#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "core/state.h"

namespace Video
{

void save_state(State::Writer& w);
void load_state(State::Reader& r);

constexpr static int DISPLAY_WIDTH = 0x100;

//Output is always 240 lines tall, even in 224-line mode
constexpr static int DISPLAY_HEIGHT = 0xF0;

constexpr static int BITMAP_VRAM_START = 0x04000000;
constexpr static int BITMAP_VRAM_SIZE = 0x20000;
constexpr static int BITMAP_VRAM_END = BITMAP_VRAM_START + BITMAP_VRAM_SIZE;

constexpr static int TILE_VRAM_START = 0x04040000;
constexpr static int TILE_VRAM_SIZE = 0x10000;
constexpr static int TILE_VRAM_END = TILE_VRAM_START + TILE_VRAM_SIZE;

constexpr static int OAM_START = 0x04050000;
constexpr static int OAM_SIZE = 0x200;
constexpr static int OAM_END = OAM_START + OAM_SIZE;

constexpr static int PALETTE_START = 0x04051000;
constexpr static int PALETTE_SIZE = 0x200;
constexpr static int PALETTE_END = PALETTE_START + PALETTE_SIZE;

constexpr static int CAPTURE_START = 0x04052000;
constexpr static int CAPTURE_SIZE = 0x200;
constexpr static int CAPTURE_END = CAPTURE_START + CAPTURE_SIZE;

constexpr static int CTRL_REG_START = 0x04058000;
constexpr static int CTRL_REG_END = 0x04059000;

constexpr static int BITMAP_REG_START = 0x04059000;
constexpr static int BITMAP_REG_END = 0x0405A000;

constexpr static int BGOBJ_REG_START = 0x0405A000;
constexpr static int BGOBJ_REG_END = 0x0405B000;

constexpr static int DISPLAY_REG_START = 0x0405B000;
constexpr static int DISPLAY_REG_END = 0x0405C000;

constexpr static int IRQ_REG_START = 0x0405C000;
constexpr static int IRQ_REG_END = 0x0405D000;

constexpr static int DMA_CTRL_START = 0x0405E000;
constexpr static int DMA_CTRL_END = 0x0405F000;

constexpr static int DMA_START = 0x0405F000;
constexpr static int DMA_END = 0x04060000;

constexpr static int SYSCTL_START = 0x04060000;
constexpr static int SYSCTL_END = 0x04060010;

constexpr static int OBJ_COUNT = 128;

void initialize();
void shutdown();

void start_frame();
bool check_frame_end();
int get_display_scanlines();
int get_vcount();
// Emulated frames per emulated second (59.74)
double get_frame_rate();
// The same, exactly: num / den frames per second (160000000 / 2678299)
void get_frame_rate_fraction(int64_t& num, int64_t& den);
// Report palette and OAM writes that land on a line being drawn
void set_raster_warnings(bool enabled);
// Draw what palette, OAM and tile VRAM accesses during a line do to it
void set_raster_artifacts(bool enabled);
uint16_t get_background_color();
uint16_t* get_display_output();
// The console's video switch: from the next line drawn on, show this picture
// instead of the VDP's (DISPLAY_WIDTH x DISPLAY_HEIGHT, RGB555 with bit 15
// set; nullptr: the VDP's picture). Screenshots and recordings get what is
// shown; the VDP's own scanline capture still sees the VDP's picture.
void set_video_input(const uint16_t* picture);

// The raster signal's level on the CPU's PA13 pin (RASTER_DMA_CTRL)
bool raster_signal_level();

// The VDP's data latch: every 16-bit read or write of the VDP's address space
// leaves its data there, and a read of an address the VDP does not decode
// returns it (measured with LoopyProbe run 2).
void set_data_latch(uint16_t value);
uint16_t data_latch();

// For VDP dumps: the last frame's picture of one layer, DISPLAY_WIDTH wide and
// get_display_scanlines() tall, RGB555 with bit 15 set where the layer drew
enum class Layer
{
	Bitmap0,
	Bitmap1,
	Bitmap2,
	Bitmap3,
	Bg0,
	Bg1,
	Obj0,
	Obj1,
	ScreenA,
	ScreenB
};
const uint16_t* get_layer_output(Layer layer);

// How OAM entries map to the OBJ layers and to characters in tile VRAM
struct ObjLayout
{
	int id_offset;		 // entry n belongs to OBJ layer 1 when ((n - id_offset) & 0xFF) >= OBJ_COUNT
	int char_offset[2];	 // added to an entry's character number, per OBJ layer
	bool is_8bit;		 // characters are 64 bytes (8bpp) instead of 32 (4bpp)
	uint32_t char_base;	 // tile VRAM offset of character 0
};
ObjLayout get_obj_layout();

// For VDP dumps: every VDP register as a program reads it back, named as in
// kasami's homebrew template (include/loopy/vdp.h). Write-only ones show the
// value last written; the TRIGGER strobe (0x0C058006) keeps none and is left out.
struct Register
{
	std::string name;
	uint32_t addr;	// in the 0x0C05xxxx mirror programs use
	uint16_t value;
};
std::vector<Register> get_registers();

//Private internal use only! Screenshots should use get_display_output()
void dump_all_bmps();
void dump_current_frame(std::string path);
void dump_for_serial();

//TODO: should these MMIO accessors be moved to a different file?
uint8_t palette_read8(uint32_t addr);
uint16_t palette_read16(uint32_t addr);
uint32_t palette_read32(uint32_t addr);

void palette_write8(uint32_t addr, uint8_t value);
void palette_write16(uint32_t addr, uint16_t value);
void palette_write32(uint32_t addr, uint32_t value);

uint8_t oam_read8(uint32_t addr);
uint16_t oam_read16(uint32_t addr);
uint32_t oam_read32(uint32_t addr);

void oam_write8(uint32_t addr, uint8_t value);
void oam_write16(uint32_t addr, uint16_t value);
void oam_write32(uint32_t addr, uint32_t value);

uint8_t tile_read8(uint32_t addr);
uint16_t tile_read16(uint32_t addr);
uint32_t tile_read32(uint32_t addr);

void tile_write8(uint32_t addr, uint8_t value);
void tile_write16(uint32_t addr, uint16_t value);
void tile_write32(uint32_t addr, uint32_t value);

uint8_t capture_read8(uint32_t addr);
uint16_t capture_read16(uint32_t addr);
uint32_t capture_read32(uint32_t addr);

void capture_write8(uint32_t addr, uint8_t value);
void capture_write16(uint32_t addr, uint16_t value);
void capture_write32(uint32_t addr, uint32_t value);

uint8_t ctrl_read8(uint32_t addr);
uint16_t ctrl_read16(uint32_t addr);
uint32_t ctrl_read32(uint32_t addr);

void ctrl_write8(uint32_t addr, uint8_t value);
void ctrl_write16(uint32_t addr, uint16_t value);
void ctrl_write32(uint32_t addr, uint32_t value);

uint8_t bitmap_reg_read8(uint32_t addr);
uint16_t bitmap_reg_read16(uint32_t addr);
uint32_t bitmap_reg_read32(uint32_t addr);

void bitmap_reg_write8(uint32_t addr, uint8_t value);
void bitmap_reg_write16(uint32_t addr, uint16_t value);
void bitmap_reg_write32(uint32_t addr, uint32_t value);

uint8_t bgobj_read8(uint32_t addr);
uint16_t bgobj_read16(uint32_t addr);
uint32_t bgobj_read32(uint32_t addr);

void bgobj_write8(uint32_t addr, uint8_t value);
void bgobj_write16(uint32_t addr, uint16_t value);
void bgobj_write32(uint32_t addr, uint32_t value);

uint8_t display_read8(uint32_t addr);
uint16_t display_read16(uint32_t addr);
uint32_t display_read32(uint32_t addr);

void display_write8(uint32_t addr, uint8_t value);
void display_write16(uint32_t addr, uint16_t value);
void display_write32(uint32_t addr, uint32_t value);

uint8_t irq_read8(uint32_t addr);
uint16_t irq_read16(uint32_t addr);
uint32_t irq_read32(uint32_t addr);

void irq_write8(uint32_t addr, uint8_t value);
void irq_write16(uint32_t addr, uint16_t value);
void irq_write32(uint32_t addr, uint32_t value);

uint8_t dma_ctrl_read8(uint32_t addr);
uint16_t dma_ctrl_read16(uint32_t addr);
uint32_t dma_ctrl_read32(uint32_t addr);

void dma_ctrl_write8(uint32_t addr, uint8_t value);
void dma_ctrl_write16(uint32_t addr, uint16_t value);
void dma_ctrl_write32(uint32_t addr, uint32_t value);

uint8_t dma_read8(uint32_t addr);
uint16_t dma_read16(uint32_t addr);
uint32_t dma_read32(uint32_t addr);

void dma_write8(uint32_t addr, uint8_t value);
void dma_write16(uint32_t addr, uint16_t value);
void dma_write32(uint32_t addr, uint32_t value);

uint8_t sysctl_read8(uint32_t addr);
uint16_t sysctl_read16(uint32_t addr);
uint32_t sysctl_read32(uint32_t addr);

void sysctl_write8(uint32_t addr, uint8_t value);
void sysctl_write16(uint32_t addr, uint16_t value);
void sysctl_write32(uint32_t addr, uint32_t value);

}  // namespace Video