#pragma once
#include <string>

// Pictures and videos for the Magical Shop's video input (expansion/magicalshop).
namespace VideoIn
{

// Put a picture or a video on the input ("" or "none": no signal).
//
// A picture (PNG, JPG, BMP...) is fitted into the 256 x 224 frame the
// accessory captures as a TV would show it: the frame is 4:3, so the picture
// keeps its shape and any space left over is black.
//
// Anything SDL_image cannot read is opened as a video through ffmpeg (the
// program FFMPEG), fitted the same way, resampled to the console's frame rate
// and looped. It plays one frame per emulated frame while the console shows
// the input or plays its sound, and waits otherwise
// (MagicalShop::input_clock), so runs and savestates are repeatable. Its sound
// goes to the output while the console passes it on (MagicalShop::input_heard).
bool set(const std::string& path, const std::string& ffmpeg, std::string& error);

// Before each emulated frame: put the video's frame for the input's clock on
// the input. Nothing to do for a picture.
void feed();

// Stop the video's decoder.
void close();

}  // namespace VideoIn
