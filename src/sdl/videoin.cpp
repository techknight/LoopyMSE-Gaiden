#include "videoin.h"

#include <SDL.h>
#include <SDL_image.h>
#include <expansion/magicalshop/magicalshop.h>

#include <algorithm>

namespace VideoIn
{

namespace MS = Expansion::MagicalShop;

bool load(const std::string& path, std::vector<uint8_t>& rgb, std::string& error)
{
	SDL_Surface* loaded = IMG_Load(path.c_str());
	if (!loaded)
	{
		error = "cannot load picture " + path + ": " + IMG_GetError();
		return false;
	}
	SDL_Surface* src = SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_RGB24, 0);
	SDL_FreeSurface(loaded);
	if (!src)
	{
		error = "cannot convert picture " + path + ": " + SDL_GetError();
		return false;
	}

	// The frame is 4:3 on a TV: fit the picture inside it, keeping its shape
	int sw = src->w, sh = src->h;
	int dw = MS::WIDTH, dh = MS::HEIGHT;
	if ((int64_t)sw * 3 > (int64_t)sh * 4)
	{
		dh = std::max(1, (int)((int64_t)MS::HEIGHT * sh * 4 / ((int64_t)sw * 3)));
	}
	else
	{
		dw = std::max(1, (int)((int64_t)MS::WIDTH * sw * 3 / ((int64_t)sh * 4)));
	}
	int ox = (MS::WIDTH - dw) / 2, oy = (MS::HEIGHT - dh) / 2;

	// Each pixel is the average of the source pixels it covers
	rgb.assign(MS::WIDTH * MS::HEIGHT * 3, 0);
	const uint8_t* pixels = (const uint8_t*)src->pixels;
	for (int dy = 0; dy < dh; dy++)
	{
		int y0 = (int)((int64_t)dy * sh / dh);
		int y1 = std::max(y0 + 1, (int)((int64_t)(dy + 1) * sh / dh));
		for (int dx = 0; dx < dw; dx++)
		{
			int x0 = (int)((int64_t)dx * sw / dw);
			int x1 = std::max(x0 + 1, (int)((int64_t)(dx + 1) * sw / dw));
			uint64_t sum[3] = {0, 0, 0};
			for (int y = y0; y < y1; y++)
			{
				const uint8_t* row = pixels + (size_t)y * src->pitch;
				for (int x = x0; x < x1; x++)
				{
					for (int c = 0; c < 3; c++) sum[c] += row[x * 3 + c];
				}
			}
			uint64_t n = (uint64_t)(y1 - y0) * (x1 - x0);
			uint8_t* out = &rgb[((size_t)(oy + dy) * MS::WIDTH + ox + dx) * 3];
			for (int c = 0; c < 3; c++) out[c] = (uint8_t)((sum[c] + n / 2) / n);
		}
	}
	SDL_FreeSurface(src);
	return true;
}

}  // namespace VideoIn
