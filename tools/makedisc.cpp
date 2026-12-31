// license:BSD-3-Clause
// copyright-holders:Andrei Kiralv
/***************************************************************************

    makedisc - turns a video of the laserdisc of Battlestar Galactica into a
    disc file (CHD) for the emulator

    makedisc [options] VIDEO [DISC]

    The video is read with ffmpeg and written directly to the disc file, so
    there is no huge file in between. Every picture gets its number. To find
    the first one, the cuts of the video are compared with the numbers in the
    program of the game.

    It is built with the libraries of MAME, see the workflow in .github.

***************************************************************************/

#include "avhuff.h"
#include "bitmap.h"
#include "chd.h"
#include "corefile.h"
#include "palette.h"
#include "png.h"
#include "vbiparse.h"

#include "osdcore.h"

#ifdef _WIN32
#include "strconv.h"

#include <windows.h>
#undef min
#undef max
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

// the parts of the disc that are cut into short pieces: first picture, number of pieces, length of a piece
struct part { int first, pieces, length; };
constexpr part PARTS[] = {
		{  2'611, 4 * 47, 30 },     // space battle
		{  8'251, 8 * 60, 10 },     // landing
		{ 13'621, 8 * 90, 10 } };   // flight over the planet

constexpr int LAST_USED = 20'852;   // the last picture with something on it
constexpr int PICTURES = 45'000;    // the program also asks for numbers of the disc of Fire Fox, up to about 44,250. They stay black
constexpr int RATE = 48'000;
constexpr int BLANK_LINES = 44;     // lines above the picture
constexpr double FPS = 30'000.0 / 1'001.0;

// small gray pictures for the comparison
constexpr int SMALL_W = 64, SMALL_H = 48;


//-------------------------------------------------
//  helpers for other programs and file names
//-------------------------------------------------

fs::path to_path(const std::string &name)
{
#ifdef _WIN32
	return fs::path(osd::text::to_wstring(name));
#else
	return fs::path(name);
#endif
}

std::string to_text(const fs::path &path)
{
#ifdef _WIN32
	return osd::text::from_wstring(path.wstring());
#else
	return path.string();
#endif
}

std::string quote(const std::string &text)
{
#ifdef _WIN32
	return '"' + text + '"';
#else
	std::string result = "'";
	for (char c : text)
		result += (c == '\'') ? std::string("'\\''") : std::string(1, c);
	return result + "'";
#endif
}

class reader
{
public:
	reader(const std::string &command)
	{
#ifdef _WIN32
		// cmd.exe removes the first and the last quote
		m_file = _wpopen(osd::text::to_wstring('"' + command + '"').c_str(), L"rb");
#else
		m_file = popen(command.c_str(), "r");
#endif
		if (!m_file)
			throw std::runtime_error("Can't start: " + command);
	}

	~reader()
	{
#ifdef _WIN32
		_pclose(m_file);
#else
		pclose(m_file);
#endif
	}

	bool read(void *data, size_t length) { return fread(data, 1, length, m_file) == length; }
	size_t read_some(void *data, size_t length) { return fread(data, 1, length, m_file); }

private:
	FILE *m_file;
};

int run(const std::string &command)
{
#ifdef _WIN32
	return _wsystem(osd::text::to_wstring('"' + command + '"').c_str());
#else
	return system(command.c_str());
#endif
}

fs::path program_folder(const std::string &name)
{
#ifdef _WIN32
	std::vector<wchar_t> buffer(32'768);
	const DWORD length = GetModuleFileNameW(nullptr, &buffer[0], DWORD(buffer.size()));
	if (length && length < buffer.size())
		return fs::path(&buffer[0]).parent_path();
#endif
	std::error_code err;
	return fs::absolute(to_path(name), err).parent_path();
}

// the window closes at the end if the video was dropped on the program
void wait_for_reader()
{
#ifdef _WIN32
	DWORD processes[2];
	if (GetConsoleProcessList(processes, 2) == 1)
	{
		puts("\nPress Enter to close this window.");
		getchar();
	}
#endif
}

// a program in the folder of this one, in a folder of its own next to it, or in the PATH
std::string find_program(const fs::path &here, const std::string &name)
{
#ifdef _WIN32
	const std::string file = name + ".exe";
#else
	const std::string file = name;
#endif
	for (const fs::path &folder : { here, here / name, here / "bin", here / name / "bin" })
	{
		std::error_code err;
		if (fs::is_regular_file(folder / file, err))
			return to_text(folder / file);
	}
	return name;
}

void progress(const char *what, int done, int total)
{
	static int last = -1;
	const int percent = int(int64_t(done) * 100 / std::max(total, 1));
	if (percent != last)
		printf("\r%s %3d%%", what, percent);
	if (done >= total && last != -1)
	{
		printf("\n");
		last = -1;
	}
	else
		last = percent;
	fflush(stdout);
}


//-------------------------------------------------
//  first pass: the brightness and the place of
//  the first picture
//-------------------------------------------------

struct survey
{
	int frames = 0;
	int offset = 0;         // frame of the video for picture 0
	double match = 0;       // how much stronger the cuts are than the rest
};

survey look(const std::string &ffmpeg, const std::string &video)
{
	survey result;
	std::vector<float> change;
	{
		reader in(quote(ffmpeg) + " -v error -nostdin -i " + quote(video)
				+ " -map 0:v:0 -fps_mode passthrough -vf scale=" + std::to_string(SMALL_W) + ":" + std::to_string(SMALL_H)
				+ ":flags=area,format=gray -f rawvideo -");
		std::vector<uint8_t> now(SMALL_W * SMALL_H), before(now.size());
		while (in.read(&now[0], now.size()))
		{
			uint32_t sum = 0;
			for (size_t i = 0; i < now.size(); i++)
				sum += std::abs(int(now[i]) - int(before[i]));
			change.push_back(result.frames ? float(sum) / now.size() : 0.0f);
			now.swap(before);
			if (!(++result.frames % 200))
				progress("Looking at the video", std::min(result.frames, LAST_USED), LAST_USED);
		}
		progress("Looking at the video", LAST_USED, LAST_USED);
	}
	if (result.frames < 1'000)
		throw std::runtime_error("ffmpeg can't read the video, or it is too short");

	// a cut can't count more than a clear change, so that the explosions don't decide
	for (float &value : change)
		value = std::min(value, 8.0f);

	// the sum of the changes at the places where the program expects a cut
	double best = -1;
	int cuts = 0;
	for (int offset = -3'000; offset <= 3'000; offset++)
	{
		double sum = 0;
		cuts = 0;
		for (const part &p : PARTS)
			for (int i = 0; i <= p.pieces; i++, cuts++)
			{
				const int frame = p.first + i * p.length + offset;
				if (frame > 0 && frame < result.frames)
					sum += change[frame];
			}
		if (sum > best)
		{
			best = sum;
			result.offset = offset;
		}
	}

	double all = 0;
	int count = 0;
	for (int frame = std::max(1, PARTS[0].first + result.offset); frame < std::min(result.frames, 20'821 + result.offset); frame++, count++)
		all += change[frame];
	result.match = (all > 0) ? (best / cuts) / (all / count) : 0;
	return result;
}


//-------------------------------------------------
//  the disc
//-------------------------------------------------

class disc_writer : public chd_file_compressor
{
public:
	disc_writer(const std::string &ffmpeg, const std::string &video, const std::string &sound, const survey &found, int scale, const std::string &upscaler, const fs::path &temporary) :
		m_scale(scale),
		m_width(720 * scale),
		m_height((BLANK_LINES + 480 * scale) / 2),
		m_picture_width(704 * scale),
		m_picture_height(480 * scale),
		m_frames(found.frames),
		m_offset(found.offset),
		m_upscaler(upscaler),
		m_temporary(temporary),
		m_bitmap(m_width, m_height * 2),
		m_raw(m_picture_width * m_picture_height * 2),
		m_numbers(size_t(PICTURES) * 2 * VBI_PACKED_BYTES)
	{
		// the video keeps its shape, and gets the colors that MAME expects from a disc
		const int read_scale = upscaler.empty() ? scale : 1;
		m_video = std::make_unique<reader>(quote(ffmpeg) + " -v error -nostdin -i " + quote(video)
				+ " -map 0:v:0 -fps_mode passthrough -vf scale=" + std::to_string(704 * read_scale) + ":" + std::to_string(480 * read_scale)
				+ (upscaler.empty()
					? ":flags=lanczos:out_color_matrix=bt601:out_range=tv,format=yuyv422 -f rawvideo -"
					: ":flags=lanczos,format=rgb24 -f rawvideo -"));

		// all of the sound, starting with that of the first picture
		{
			reader in(quote(ffmpeg) + " -v error -nostdin -i " + quote(sound) + " -map 0:a:0? -ac 2 -ar " + std::to_string(RATE) + " -f s16le -");
			std::vector<int16_t> buffer(1 << 20);
			size_t got;
			while ((got = in.read_some(&buffer[0], buffer.size() * 2)) > 0)
				m_sound.insert(m_sound.end(), buffer.begin(), buffer.begin() + got / 2);
		}
		m_delay = sound_delay();
		if (m_sound.empty())
			printf("The video has no sound\n");
		else
			printf("The sound is %.1f ms late, which is corrected\n", m_delay * 1000.0 / RATE);

		// the numbers of the pictures, as a player reads them from the disc
		for (int picture = 1; picture <= PICTURES; picture++)
		{
			uint32_t digits = 0;
			for (int rest = picture, shift = 0; shift < 20; shift += 4, rest /= 10)
				digits |= (rest % 10) << shift;
			for (int field = 0; field < 2; field++)
			{
				vbi_metadata vbi = { 0 };
				vbi.line17 = vbi.line18 = vbi.line1718 = field ? 0 : (0xf80000 | digits);
				const uint32_t number = (picture - 1) * 2 + field;
				vbi_metadata_pack(&m_numbers[size_t(number) * VBI_PACKED_BYTES], number, &vbi);
			}
		}
	}

	uint32_t samples() const { return uint32_t(std::ceil(RATE / (FPS * 2))); }
	uint32_t hunk() const { return avhuff_encoder::raw_data_size(m_width, m_height, 2, samples()); }

	void write(const std::string &name)
	{
		const chd_codec_type codecs[4] = { CHD_CODEC_AVHUFF, CHD_CODEC_NONE, CHD_CODEC_NONE, CHD_CODEC_NONE };
		check(create(name, uint64_t(PICTURES) * 2 * hunk(), hunk(), hunk(), codecs));
		char text[200];
		snprintf(text, sizeof(text), AV_METADATA_FORMAT, 59, 940'059, m_width, m_height, 1, 2, RATE);
		check(write_metadata(AV_METADATA_TAG, 0, std::string(text)));

		compress_begin();
		double done, ratio;
		std::error_condition err;
		while ((err = compress_continue(done, ratio)) == chd_file::error::WALKING_PARENT || err == chd_file::error::COMPRESSING)
		{
			// the black pictures at the end are faster
			const double picture = done * PICTURES;
			progress("Writing the disc", int(std::min(picture, double(LAST_USED)) * 5 + std::max(picture - LAST_USED, 0.0)), LAST_USED * 5 + PICTURES - LAST_USED);
			if (!m_problem.empty())
				throw std::runtime_error(m_problem);
		}
		check(err);
		progress("Writing the disc", 1, 1);
		check(write_metadata(AV_LD_METADATA_TAG, 0, m_numbers, 0));
		while (m_video->read(&m_raw[0], m_raw.size())) // the rest, so that ffmpeg doesn't complain
			;
	}

protected:
	virtual uint32_t read_data(void *destination, uint64_t offset, uint32_t length) override
	{
		uint8_t *dest = reinterpret_cast<uint8_t *>(destination);
		const uint32_t size = hunk();
		for (uint32_t done = 0; done < length; )
		{
			const uint32_t number = uint32_t((offset + done) / size);
			const uint32_t start = uint32_t((offset + done) % size);
			if (number != m_ready)
				field(number);
			const uint32_t part = std::min(size - start, length - done);
			memcpy(dest + done, &m_data[start], part);
			done += part;
		}
		return length;
	}

private:
	// the sound at the time of a picture. The time of the first frame of a video is one frame after the start of the sound
	int64_t sound_start(double picture) const { return std::llround((picture + m_offset + 1) / FPS * RATE); }

	// A capture can have the sound a little later than the picture. The music of the flight over the planet shows how much:
	// it is cut into the same pieces of 10 pictures. All eight versions have the same music, so it repeats after 10
	// pictures, except in the first piece of each group.
	int sound_delay() const
	{
		constexpr int REACH = RATE / 5;
		const part &planet = PARTS[2];
		const int64_t piece = std::llround(planet.length / FPS * RATE), group = piece * 8;
		std::vector<double> sums(group + 1);
		for (int number = 1; number < planet.pieces / 8 - 6; number++)
		{
			const int64_t start = sound_start(planet.first + number * 8 * planet.length) - REACH;
			if (start < piece || size_t(start + group) * 2 > m_sound.size())
				continue;
			for (int64_t i = 0; i < group; i++)
			{
				const int16_t *now = &m_sound[(start + i) * 2], *before = now - piece * 2;
				sums[i + 1] += std::abs((now[0] + now[1]) - (before[0] + before[1]));
			}
		}
		for (int64_t i = 0; i < group; i++)
			sums[i + 1] += sums[i];

		int best = REACH;
		double most = 0;
		for (int i = 0; i < REACH * 2; i++)
		{
			const double inside = (sums[i + piece] - sums[i]) / piece;
			const double outside = (sums[group] - sums[i + piece] + sums[i]) / (group - piece);
			if (inside > outside * 1.5 && inside - outside > most)
			{
				most = inside - outside;
				best = i;
			}
		}
		return best - REACH;
	}

	static void check(std::error_condition err)
	{
		if (err)
			throw std::runtime_error("Can't write the disc file: " + err.message());
	}

	void field(uint32_t number)
	{
		const int picture = number / 2 + 1;
		if (!(number & 1) || picture != m_picture)
			load(picture);

		// the samples of this field
		const uint32_t count = samples();
		std::vector<int16_t> left(count), right(count);
		if (picture <= LAST_USED + 1)
		{
			const int64_t first = sound_start(picture + (number & 1) * 0.5) + m_delay;
			for (uint32_t i = 0; i < count; i++)
				if (first + i >= 0 && size_t(first + i) * 2 + 1 < m_sound.size())
				{
					left[i] = m_sound[(first + i) * 2];
					right[i] = m_sound[(first + i) * 2 + 1];
				}
		}
		const double per_field = RATE / (FPS * 2);
		const int64_t length = std::llround((number + 1) * per_field) - std::llround(number * per_field);

		int16_t *channels[2] = { &left[0], &right[0] };
		bitmap_yuy16 lines(&m_bitmap.pix(number & 1), m_width, m_height, m_bitmap.rowpixels() * 2);
		if (avhuff_encoder::assemble_data(m_data, lines, 2, uint32_t(std::min<int64_t>(length, count)), channels) != AVHERR_NONE)
			m_problem = "Can't put the picture and the sound together";
		m_data.resize(hunk());
		m_ready = number;
	}

	void load(int picture)
	{
		m_picture = picture;
		if (!m_black)
			for (int y = 0; y < m_bitmap.height(); y++)
				std::fill_n(&m_bitmap.pix(y), m_width, 0x1080);
		m_black = true;

		const int wanted = picture + m_offset;
		if (wanted < 0 || wanted >= m_frames || picture > LAST_USED + 1)
			return;
		while (m_next <= wanted)
		{
			if (m_upscaler.empty() ? !m_video->read(&m_raw[0], m_raw.size()) : !upscaled())
			{
				m_frames = m_next;
				return;
			}
			m_next++;
		}
		m_black = false;
		for (int y = 0; y < m_picture_height; y++)
		{
			const uint8_t *src = &m_raw[size_t(y) * m_picture_width * 2];
			uint16_t *dst = &m_bitmap.pix(BLANK_LINES + y, 8 * m_scale);
			for (int x = 0; x < m_picture_width; x++, src += 2)
				dst[x] = (uint16_t(src[0]) << 8) | src[1];
		}
	}

	// the next picture from the upscaler, which works on a few hundred at a time
	bool upscaled()
	{
		if (m_batch_next == m_batch_size)
		{
			const fs::path in = m_temporary / "in", out = m_temporary / "out";
			std::error_code err;
			fs::remove_all(in, err);
			fs::remove_all(out, err);
			fs::create_directories(in);
			fs::create_directories(out);
			std::vector<uint8_t> rgb(704 * 480 * 3);
			bitmap_rgb32 bitmap(704, 480);
			for (m_batch_size = 0; m_batch_size < 200 && m_video->read(&rgb[0], rgb.size()); m_batch_size++)
			{
				for (int y = 0; y < 480; y++)
					for (int x = 0; x < 704; x++)
					{
						const uint8_t *src = &rgb[(y * 704 + x) * 3];
						bitmap.pix(y, x) = rgb_t(src[0], src[1], src[2]);
					}
				util::core_file::ptr file;
				if (util::core_file::open(to_text(in / name(m_batch_size)), OPEN_FLAG_WRITE | OPEN_FLAG_CREATE, file) || util::png_write_bitmap(*file, nullptr, bitmap, 0, nullptr))
				{
					m_problem = "Can't write to " + to_text(in);
					return false;
				}
			}
			m_batch_next = 0;
			if (!m_batch_size)
				return false;
			const std::string quiet = std::string(" > ") + quote(to_text(m_temporary / "upscaler.txt")) + " 2>&1";
			if (run(quote(m_upscaler) + " -i " + quote(to_text(in)) + " -o " + quote(to_text(out)) + " -n realesr-animevideov3 -s 2 -f png" + quiet) != 0)
			{
				m_problem = "The upscaler doesn't work. Its messages are in " + to_text(m_temporary / "upscaler.txt");
				return false;
			}
		}

		util::core_file::ptr file;
		util::png_info png;
		bitmap_argb32 bitmap;
		if (util::core_file::open(to_text(m_temporary / "out" / name(m_batch_next)), OPEN_FLAG_READ, file) || png.read_file(*file) || png.expand_buffer_8bit())
		{
			m_problem = "The upscaler didn't make all pictures. Its messages are in " + to_text(m_temporary / "upscaler.txt");
			return false;
		}
		m_batch_next++;
		convert(png);
		return m_problem.empty();
	}

	void convert(const util::png_info &png)
	{
		if (int(png.width) != m_picture_width || int(png.height) != m_picture_height || (png.color_type != 2 && png.color_type != 6))
		{
			m_problem = "The pictures from the upscaler have the wrong size";
			return;
		}
		const int step = (png.color_type == 6) ? 4 : 3;
		for (int y = 0; y < m_picture_height; y++)
		{
			const uint8_t *src = &png.image[size_t(y) * png.width * step];
			uint8_t *dst = &m_raw[size_t(y) * m_picture_width * 2];
			for (int x = 0; x < m_picture_width; x += 2, src += 2 * step, dst += 4)
			{
				const double r = (src[0] + src[step]) / 2.0, g = (src[1] + src[step + 1]) / 2.0, b = (src[2] + src[step + 2]) / 2.0;
				for (int i = 0; i < 2; i++)
				{
					const uint8_t *p = src + i * step;
					dst[i * 2] = uint8_t(std::lround(16 + 0.256788 * p[0] + 0.504129 * p[1] + 0.097906 * p[2]));
				}
				dst[1] = uint8_t(std::lround(128 - 0.148223 * r - 0.290993 * g + 0.439216 * b));
				dst[3] = uint8_t(std::lround(128 + 0.439216 * r - 0.367788 * g - 0.071427 * b));
			}
		}
	}

	static std::string name(int number)
	{
		char text[20];
		snprintf(text, sizeof(text), "%05d.png", number);
		return text;
	}

	const int m_scale, m_width, m_height, m_picture_width, m_picture_height;
	int m_frames, m_offset, m_delay = 0;
	const std::string m_upscaler;
	const fs::path m_temporary;
	bitmap_yuy16 m_bitmap;
	std::vector<uint8_t> m_raw, m_data;
	std::vector<uint8_t> m_numbers;
	std::vector<int16_t> m_sound;
	std::unique_ptr<reader> m_video;
	std::string m_problem;
	uint32_t m_ready = ~0U;
	int m_picture = 0, m_next = 0;
	bool m_black = false;
	int m_batch_size = 0, m_batch_next = 0;
};


int help()
{
	puts("Turns a video of the laserdisc of Battlestar Galactica into a disc file.\n\n"
			"  makedisc [options] VIDEO [DISC]\n\n"
			"DISC is roms/bsgalac/bsgalac.chd in the folder of this program, if you don't name another file.\n"
			"The program ffmpeg has to be in the same folder, or installed.\n\n"
			"  --double         pictures of twice the size, for a video that is already larger\n"
			"  --upscale        lets realesrgan-ncnn-vulkan double the size. It has to be in the folder\n"
			"                   realesrgan-ncnn-vulkan next to this program\n"
			"  --sound FILE     another file for the sound, as long as that of the video\n"
			"  --first NUMBER   frame of the video (counted from 0) with the picture number 1,\n"
			"                   if the program doesn't find it");
	return 1;
}


int convert(const std::vector<std::string> &args)
{
	std::string video, sound, disc;
	int scale = 1, first = -1'000'000;
	bool upscale = false;
	for (size_t i = 1; i < args.size(); i++)
	{
		if (args[i] == "--double")
			scale = 2;
		else if (args[i] == "--upscale")
		{
			scale = 2;
			upscale = true;
		}
		else if (args[i] == "--sound" && i + 1 < args.size())
			sound = args[++i];
		else if (args[i] == "--first" && i + 1 < args.size())
			first = atoi(args[++i].c_str());
		else if (args[i].substr(0, 2) == "--" || !disc.empty())
			return help();
		else if (video.empty())
			video = args[i];
		else
			disc = args[i];
	}
	if (video.empty())
		return help();

	try
	{
		std::error_code err;
		const fs::path here = program_folder(args[0]);
		const std::string ffmpeg = find_program(here, "ffmpeg");
#ifdef _WIN32
		const char *const nowhere = " -version > NUL 2>&1";
#else
		const char *const nowhere = " -version > /dev/null 2>&1";
#endif
		if (run(quote(ffmpeg) + nowhere) != 0)
			throw std::runtime_error("This needs ffmpeg. Get it from https://ffmpeg.org/download.html and put it into the folder of this program");
		if (sound.empty())
			sound = video;
		for (const std::string &file : { video, sound })
			if (!fs::is_regular_file(to_path(file), err))
				throw std::runtime_error("There is no file " + file);

		survey found = look(ffmpeg, video);
		if (first != -1'000'000)
			found.offset = first - 1;
		else if (found.match < 1.5)
			throw std::runtime_error("The cuts of this video don't fit to the game. Is it the video of the whole laserdisc?");
		printf("%d frames. Picture 1 is frame %d of the video\n", found.frames, found.offset + 1);

		fs::path target = disc.empty() ? here / "roms" / "bsgalac" / "bsgalac.chd" : to_path(disc);
		if (target.has_parent_path())
			fs::create_directories(target.parent_path());
		fs::path unfinished = target;
		unfinished += ".part";
		fs::path temporary = target;
		temporary += ".pictures";
		fs::remove(unfinished, err);

		try
		{
			disc_writer writer(ffmpeg, video, sound, found, scale, upscale ? find_program(here, "realesrgan-ncnn-vulkan") : std::string(), temporary);
			writer.write(to_text(unfinished));
		}
		catch (...)
		{
			fs::remove(unfinished, err);
			throw;
		}
		fs::remove(target, err);
		fs::rename(unfinished, target);
		if (upscale)
			fs::remove_all(temporary, err);
		printf("Done: %s (%.1f GB)\n", to_text(target).c_str(), double(fs::file_size(target)) / 1e9);
	}
	catch (const std::exception &e)
	{
		fprintf(stderr, "\n%s\n", e.what());
		return 1;
	}
	return 0;
}

} // anonymous namespace


int main(int argc, char *argv[])
{
	const std::vector<std::string> args = osd_get_command_line(argc, argv);
	const int result = convert(args);
	wait_for_reader();
	return result;
}
