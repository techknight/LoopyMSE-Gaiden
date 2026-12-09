#include "videoin.h"

#include <SDL.h>
#include <SDL_image.h>
#include <expansion/magicalshop/magicalshop.h>
#include <log/log.h>
#include <sound/sound.h>
#include <video/video.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <vector>

#include "subprocess.h"

namespace VideoIn
{

namespace
{

namespace MS = Expansion::MagicalShop;

constexpr size_t FRAME_BYTES = (size_t)MS::WIDTH * MS::HEIGHT * 3;

// The video on the input
struct Clip
{
	std::string path;
	std::string ffmpeg;
	Subprocess::Reader* decoder = nullptr;
	uint32_t next = 0;	 // the frame the decoder gives next
	int64_t shown = -1;	 // the frame on the input
	std::vector<uint8_t> rgb;

	// Its sound, decoded at the output's rate by a second ffmpeg
	Subprocess::Reader* audio = nullptr;
	int audio_rate = 0;
	bool audio_missing = false;	 // none that ffmpeg can read
	uint32_t audio_clock = 0;	 // the input clock the sound has been read up to
	uint64_t audio_next = 0;	 // stereo samples read so far
	std::vector<float> samples;
};
Clip clip;
bool playing = false;

bool load_picture(const std::string& path, std::vector<uint8_t>& rgb, std::string& error)
{
	SDL_Surface* loaded = IMG_Load(path.c_str());
	if (!loaded)
	{
		error = IMG_GetError();
		return false;
	}
	SDL_Surface* src = SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_RGB24, 0);
	SDL_FreeSurface(loaded);
	if (!src)
	{
		error = SDL_GetError();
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
	rgb.assign(FRAME_BYTES, 0);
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

// ffmpeg, from the clip's first frame: the first video stream, one frame per
// emulated frame, fitted into the 4:3 frame like a picture (with swscale's
// bit-exact arithmetic, so every host gets the same pixels), looped. Only
// fatal errors are shown: closing the pipe makes ffmpeg report a failed write.
std::vector<std::string> decoder_args()
{
	int64_t num, den;
	Video::get_frame_rate_fraction(num, den);
	std::string w = std::to_string(MS::WIDTH), h = std::to_string(MS::HEIGHT);
	std::string fit_w = "w='if(gt(dar,4/3)," + w + ",round(" + w + "*dar*3/4))'";
	std::string fit_h = "h='if(gt(dar,4/3),round(" + h + "*4/3/dar)," + h + ")'";
	std::string filter = "fps=" + std::to_string(num) + "/" + std::to_string(den) + ",scale=" + fit_w + ":" + fit_h +
						 ":flags=area+accurate_rnd+full_chroma_int+bitexact,format=rgb24,setsar=1,pad=" + w + ":" + h +
						 ":(ow-iw)/2:(oh-ih)/2";
	return {clip.ffmpeg, "-hide_banner", "-loglevel", "fatal",	  "-nostdin", "-stream_loop",
			"-1",		 "-i",			 clip.path,	  "-map",	  "0:v:0",	  "-vf",
			filter,		 "-f",			 "rawvideo",  "-pix_fmt", "rgb24",	  "-"};
}

void stop_decoder()
{
	if (clip.decoder) Subprocess::stop(clip.decoder);
	clip.decoder = nullptr;
	clip.next = 0;
}

bool start_decoder(std::string& error)
{
	stop_decoder();
	clip.decoder = Subprocess::start_reader(decoder_args(), error);
	return clip.decoder != nullptr;
}

bool read_frame()
{
	FILE* out = Subprocess::output(clip.decoder);
	if (!out || fread(clip.rgb.data(), 1, FRAME_BYTES, out) != FRAME_BYTES) return false;
	clip.next++;
	return true;
}

void stop_audio()
{
	if (clip.audio) Subprocess::stop(clip.audio);
	clip.audio = nullptr;
	clip.audio_clock = 0;
	clip.audio_next = 0;
}

// The first sound stream, stereo 32-bit float at RATE, looped like the picture
bool start_audio(int rate)
{
	stop_audio();
	clip.audio_rate = rate;
	std::vector<std::string> args = {clip.ffmpeg,	 "-hide_banner", "-loglevel", "fatal",	 "-nostdin",
									 "-stream_loop", "-1",			 "-i",		  clip.path, "-map",
									 "0:a:0",		 "-ac",			 "2",		  "-ar",	 std::to_string(rate),
									 "-f",			 "f32le",		 "-"};
	std::string error;
	clip.audio = Subprocess::start_reader(args, error);
	return clip.audio != nullptr;
}

// The sound's position at an input clock: as many samples as the frames take
uint64_t samples_at(uint32_t clock)
{
	int64_t num, den;
	Video::get_frame_rate_fraction(num, den);
	return (uint64_t)clock * ((uint64_t)clip.audio_rate * (uint64_t)den) / (uint64_t)num;
}

// Read the sound up to the input clock WANT. The frame just played goes to
// the output if the console passes the input's sound (PA9); anything else
// (catching up after a savestate) is read and dropped.
void feed_audio(uint32_t want)
{
	int rate = Sound::get_input_sample_rate();
	if (clip.audio_missing || rate <= 0) return;
	bool restarted = false;
	if (!clip.audio || rate != clip.audio_rate || want < clip.audio_clock)
	{
		if (!start_audio(rate))
		{
			clip.audio_missing = true;
			return;
		}
		restarted = true;
	}
	if (want == clip.audio_clock) return;

	uint64_t count = samples_at(want) - clip.audio_next;
	clip.samples.resize(count * 2);
	FILE* out = Subprocess::output(clip.audio);
	if (count && fread(clip.samples.data(), sizeof(float) * 2, count, out) != count)
	{
		if (clip.audio_next == 0)
			Log::info("[Magical Shop] the video has no sound that ffmpeg can read");
		else
			Log::error("[Magical Shop] the video's sound ended (ffmpeg stopped)");
		stop_audio();
		clip.audio_missing = true;
		return;
	}
	bool one_frame = want == clip.audio_clock + 1;
	clip.audio_next += count;
	clip.audio_clock = want;
	if (one_frame && !restarted && MS::input_heard()) Sound::mix_input(clip.samples.data(), (int)count);
}

}  // namespace

void close()
{
	stop_decoder();
	stop_audio();
	clip.shown = -1;
	clip.audio_missing = false;
	playing = false;
}

bool set(const std::string& path, const std::string& ffmpeg, std::string& error)
{
	close();
	if (path.empty() || path == "none")
	{
		MS::set_input(nullptr);
		return true;
	}
	std::error_code ec;
	if (!std::filesystem::is_regular_file(std::filesystem::u8path(path), ec))
	{
		error = "cannot find the video input " + path;
		return false;
	}

	std::vector<uint8_t> rgb;
	std::string picture_error;
	if (load_picture(path, rgb, picture_error))
	{
		MS::set_input(rgb.data());
		Log::info("Magical Shop video input: %s", path.c_str());
		return true;
	}

	// Not a picture: a video, if ffmpeg can read one
	clip.path = path;
	clip.ffmpeg = ffmpeg;
	clip.rgb.assign(FRAME_BYTES, 0);
	std::string video_error;
	if (!start_decoder(video_error) || !read_frame())
	{
		close();
		error = "cannot read " + path + " as a picture (" + picture_error + ") or as a video through ffmpeg ('" +
				ffmpeg + "'" + (video_error.empty() ? "" : ": " + video_error) + "; record.ffmpeg names the program)";
		return false;
	}
	clip.shown = 0;
	playing = true;
	MS::restart_input_clock();
	MS::set_input(clip.rgb.data());
	Log::info("Magical Shop video input: %s (a video, played while it is seen or heard)", path.c_str());
	return true;
}

void feed()
{
	if (!playing) return;
	uint32_t want = MS::input_clock();
	feed_audio(want);
	if ((int64_t)want == clip.shown) return;

	if (want < clip.next)
	{
		// Back in time (a reboot or an earlier savestate): decode from the start
		std::string error;
		if (!start_decoder(error))
		{
			Log::error("[Magical Shop] cannot restart the video: %s", error.c_str());
			close();
			return;
		}
	}
	if (want - clip.next > 600)
	{
		Log::info("[Magical Shop] decoding %u frames of the video to reach frame %u", want - clip.next, want);
	}
	while (clip.next <= want)
	{
		if (!read_frame())
		{
			Log::error(
				"[Magical Shop] the video ended at frame %u (ffmpeg stopped); the input keeps its last frame", clip.next
			);
			stop_decoder();
			playing = false;
			return;
		}
	}
	clip.shown = want;
	MS::set_input(clip.rgb.data());
}

}  // namespace VideoIn
