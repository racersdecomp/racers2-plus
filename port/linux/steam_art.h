// PLUS: the pictures for Steam's library (steam_shortcut.h), made on the player's computer from the player's own game files: nothing of
// the game is in this source or in the package. Without the files: plain ones of our own. Part of port/setup.cpp, whose letters it draws with.

// --- A picture in floats, 0 to 1: red, green, blue, each times the fourth, how solid it is

struct sPicture {
	float* m_pData;
	int m_Width, m_Height;
};

sPicture NewPicture(int p_width, int p_height)
{
	sPicture picture = {(float*) SDL_calloc((size_t) p_width * p_height, 4 * sizeof(float)), p_width, p_height};
	if (!picture.m_pData) {
		picture.m_Width = picture.m_Height = 0;
	}
	return picture;
}

void FreePicture(sPicture* p_picture)
{
	SDL_free(p_picture->m_pData);
	SDL_zerop(p_picture);
}

// One direction of a scaling: smooth (Catmull-Rom); where it gets smaller, over all that falls together.
void ScaleLine(const float* p_from, int p_count, int p_step, float* p_to, int p_toCount, int p_toStep)
{
	float ratio = (float) p_count / p_toCount;
	float wide = SDL_max(ratio, 1.0f);
	for (int i = 0; i < p_toCount; i++) {
		float middle = (i + 0.5f) * ratio - 0.5f;
		float sum[4] = {0, 0, 0, 0};
		float all = 0;
		for (int k = (int) floorf(middle - 2 * wide) + 1; k <= (int) (middle + 2 * wide); k++) {
			float d = fabsf(k - middle) / wide;
			float weight = d < 1 ? 1 + d * d * (1.5f * d - 2.5f) : d < 2 ? 2 - d * (4 - d * (2.5f - 0.5f * d)) : 0;
			const float* from = p_from + SDL_clamp(k, 0, p_count - 1) * p_step;
			for (int c = 0; c < 4; c++) {
				sum[c] += from[c] * weight;
			}
			all += weight;
		}
		float* to = p_to + i * p_toStep;
		to[3] = SDL_clamp(sum[3] / all, 0.0f, 1.0f);
		for (int c = 0; c < 3; c++) {
			to[c] = SDL_clamp(sum[c] / all, 0.0f, to[3]);
		}
	}
}

sPicture Scaled(const sPicture* p_from, int p_width, int p_height)
{
	sPicture half = NewPicture(p_width, p_from->m_Height);
	sPicture whole = NewPicture(p_width, p_height);
	if (half.m_pData && whole.m_pData && p_from->m_pData) {
		for (int y = 0; y < p_from->m_Height; y++) {
			ScaleLine(p_from->m_pData + (size_t) y * p_from->m_Width * 4, p_from->m_Width, 4, half.m_pData + (size_t) y * p_width * 4, p_width, 4);
		}
		for (int x = 0; x < p_width; x++) {
			ScaleLine(half.m_pData + x * 4, p_from->m_Height, p_width * 4, whole.m_pData + x * 4, p_height, p_width * 4);
		}
	}
	FreePicture(&half);
	return whole;
}

// p_tint: instead of its own colours, this one (0xrrggbb); -1: its own.
void Lay(sPicture* p_on, const sPicture* p_what, int p_x, int p_y, float p_strength, int p_tint)
{
	float tint[3] = {(p_tint >> 16 & 255) / 255.0f, (p_tint >> 8 & 255) / 255.0f, (p_tint & 255) / 255.0f};
	for (int y = SDL_max(0, -p_y); y < p_what->m_Height && y + p_y < p_on->m_Height; y++) {
		for (int x = SDL_max(0, -p_x); x < p_what->m_Width && x + p_x < p_on->m_Width; x++) {
			const float* from = p_what->m_pData + ((size_t) y * p_what->m_Width + x) * 4;
			float* to = p_on->m_pData + ((size_t) (y + p_y) * p_on->m_Width + x + p_x) * 4;
			float solid = from[3] * p_strength;
			for (int c = 0; c < 4; c++) {
				float value = p_tint < 0 || c == 3 ? from[c] * p_strength : tint[c] * solid;
				to[c] = value + to[c] * (1 - solid);
			}
		}
	}
}

// With a soft shadow below it.
void Place(sPicture* p_on, const sPicture* p_what, float p_x, float p_y, float p_width, float p_height)
{
	if (!p_what->m_pData || p_width < 1 || p_height < 1) {
		return;
	}
	sPicture sized = Scaled(p_what, (int) (p_width + 0.5f), (int) (p_height + 0.5f));
	int edge = SDL_max(sized.m_Width / 12, 2);
	sPicture larger = NewPicture(sized.m_Width + edge * 2, sized.m_Height + edge * 2);
	if (sized.m_pData && larger.m_pData) {
		Lay(&larger, &sized, edge, edge, 1.0f, -1);
		sPicture small = Scaled(&larger, SDL_max(larger.m_Width * 3 / edge, 4), SDL_max(larger.m_Height * 3 / edge, 4));
		sPicture shadow = Scaled(&small, larger.m_Width, larger.m_Height);
		if (small.m_pData && shadow.m_pData) {
			Lay(p_on, &shadow, (int) p_x - edge, (int) p_y - edge + edge / 3, 0.45f, 0);
		}
		Lay(p_on, &sized, (int) p_x, (int) p_y, 1.0f, -1);
		FreePicture(&small);
		FreePicture(&shadow);
	}
	FreePicture(&larger);
	FreePicture(&sized);
}

// --- The game's files: GAMEDATA.GTC, chunks of 128 KB packed one by one; COMPRESS.INF says where they are, FILELIST.INF which file is
// where in all of them together (src/Engine/Core/File Support.cpp). Read apart from the game, whose own reader is not up yet.

struct sGameData {
	enum { c_chunk = 0x20000, c_entry = 0x88, c_info = 20 };
	SDL_IOStream* m_pStream;
	unsigned char* m_pChunks;
	unsigned char* m_pList;
	size_t m_ChunkCount, m_ListCount;
	unsigned char m_Chunk[c_chunk];
	int m_Loaded;
};

unsigned int Word(const unsigned char* p_at)
{
	return p_at[0] | p_at[1] << 8 | p_at[2] << 16 | (unsigned int) p_at[3] << 24;
}

void CloseGameData(sGameData* p_data)
{
	if (p_data) {
		if (p_data->m_pStream) {
			SDL_CloseIO(p_data->m_pStream);
		}
		SDL_free(p_data->m_pChunks);
		SDL_free(p_data->m_pList);
		SDL_free(p_data);
	}
}

sGameData* OpenGameData(const char* p_folder)
{
	sGameData* data = (sGameData*) SDL_calloc(1, sizeof(sGameData));
	if (!data) {
		return NULL;
	}
	static const char* const c_names[3] = {"GAMEDATA.GTC", "COMPRESS.INF", "FILELIST.INF"};
	char paths[3][c_path];
	for (int i = 0; i < 3; i++) {
		char path[c_path];
		SDL_snprintf(path, sizeof(path), "%s/%s", p_folder, c_names[i]);
		Platform::ResolvePath(path, paths[i], c_path);
	}
	size_t chunks = 0;
	size_t list = 0;
	data->m_Loaded = -1;
	data->m_pStream = SDL_IOFromFile(paths[0], "rb");
	data->m_pChunks = (unsigned char*) SDL_LoadFile(paths[1], &chunks);
	data->m_pList = (unsigned char*) SDL_LoadFile(paths[2], &list);
	data->m_ChunkCount = chunks / sGameData::c_info;
	data->m_ListCount = list / sGameData::c_entry;
	if (!data->m_pStream || !data->m_pChunks || !data->m_pList) {
		CloseGameData(data);
		return NULL;
	}
	return data;
}

// The game's Decompress (Platform Support.cpp), which trusts its input; this one does not. 0: damaged. p_to holds zeros before.
int Unpack(const unsigned char* p_from, size_t p_size, unsigned char* p_to, size_t p_room)
{
	const unsigned char* end = p_from + p_size;
	size_t at = 0;
	unsigned int bits;
	int left = 32;
// A word of bits comes right after the last bit of the one before was done with: between the bytes of the pieces.
#define NEED(n) if (end - p_from < (n)) return 0
#define WORD() { NEED(4); bits = Word(p_from); p_from += 4; left = 32; }
#define NEXT() { bits >>= 1; if (!--left) WORD() }
	WORD();
	for (;;) {
		if (!(bits & 1)) {
			NEED(1);
			if (at >= p_room) {
				return 0;
			}
			p_to[at++] = *p_from++;
			NEXT();
			continue;
		}
		NEXT();
		size_t back;
		size_t count;
		if (bits & 1) {
			NEED(2);
			unsigned int code = p_from[0] | p_from[1] << 8;
			p_from += 2;
			back = 0x2000 - (code >> 3);
			count = code & 7;
			if (count) {
				count += 2;
			}
			else {
				NEED(1);
				unsigned int more = *p_from++;
				back += more & 0x80 ? 0x2000 : 0;
				more &= 0x7f;
				if (more == 1) {
					return 1;
				}
				count = more + 2;
				if (!more) {
					NEED(2);
					count = p_from[0] | p_from[1] << 8;
					p_from += 2;
				}
			}
		}
		else {
			NEED(1);
			back = 0x100 - *p_from++;
			count = 2;
			NEXT();
			count += bits & 1 ? 2 : 0;
			NEXT();
			count += bits & 1;
		}
		if (back > at || count > p_room - at) {
			return 0;
		}
		for (; count; count--, at++) {
			p_to[at] = p_to[at - back];
		}
		NEXT();
	}
#undef NEXT
#undef WORD
#undef NEED
}

int LoadChunk(sGameData* p_data, size_t p_index)
{
	if (p_data->m_Loaded == (int) p_index) {
		return 1;
	}
	if (p_index >= p_data->m_ChunkCount) {
		return 0;
	}
	const unsigned char* info = p_data->m_pChunks + p_index * sGameData::c_info;
	unsigned int packed = Word(info + 4);
	unsigned int padded = Word(info + 8);
	size_t size = SDL_min(padded, (unsigned int) sGameData::c_chunk);
	unsigned char* raw = (unsigned char*) SDL_malloc(size + 1);
	int good = raw && SDL_SeekIO(p_data->m_pStream, Word(info), SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(p_data->m_pStream, raw, size) == size;
	p_data->m_Loaded = -1;
	SDL_zeroa(p_data->m_Chunk);
	if (good && padded >= sGameData::c_chunk) {
		memcpy(p_data->m_Chunk, raw, size); // as it is
	}
	else if (good) {
		good = packed <= padded && Unpack(raw + padded - packed, packed, p_data->m_Chunk, sGameData::c_chunk);
	}
	SDL_free(raw);
	p_data->m_Loaded = good ? (int) p_index : -1;
	return good;
}

// SDL_free it. 0: not there, or damaged.
unsigned char* ReadGameFile(sGameData* p_data, const char* p_name, size_t* p_size)
{
	for (size_t i = 0; p_data && i < p_data->m_ListCount; i++) {
		const unsigned char* entry = p_data->m_pList + i * sGameData::c_entry;
		if (!memchr(entry, 0, 0x80) || SDL_strcasecmp((const char*) entry, p_name)) {
			continue;
		}
		size_t at = Word(entry + 0x80);
		size_t size = Word(entry + 0x84);
		unsigned char* out = size < 4000000 ? (unsigned char*) SDL_malloc(size + 1) : NULL;
		for (size_t done = 0; out && done < size;) {
			size_t from = (at + done) % sGameData::c_chunk;
			size_t part = SDL_min(size - done, sGameData::c_chunk - from);
			if (!LoadChunk(p_data, (at + done) / sGameData::c_chunk)) {
				SDL_free(out);
				return NULL;
			}
			memcpy(out + done, p_data->m_Chunk + from, part);
			done += part;
		}
		*p_size = size;
		return out;
	}
	return NULL;
}

// A .MIP: a TGA, not packed, its lowest row first (src/Engine/Render/TGA Reader.cpp). Smaller sizes may follow the picture.
sPicture GamePicture(sGameData* p_data, const char* p_name)
{
	sPicture picture = {NULL, 0, 0};
	size_t size = 0;
	unsigned char* file = ReadGameFile(p_data, p_name, &size);
	if (file && size > 18) {
		int width = file[12] | file[13] << 8;
		int height = file[14] | file[15] << 8;
		int bytes = file[16] / 8;
		int entry = file[1] ? file[7] / 8 : 0;
		int colours = file[5] | file[6] << 8;
		size_t palette = 18 + file[0];
		size_t data = palette + (size_t) entry * colours;
		int plain = bytes == 3 || bytes == 4;
		if (width > 0 && height > 0 && width <= 1024 && height <= 1024 && (plain || (bytes == 1 && entry >= 3 && entry <= 4)) &&
			data + (size_t) width * height * bytes <= size) {
			picture = NewPicture(width, height);
		}
		for (int y = 0; y < picture.m_Height; y++) {
			for (int x = 0; x < width; x++) {
				const unsigned char* pixel = file + data + ((size_t) (height - 1 - y) * width + x) * bytes;
				int has = bytes;
				if (!plain) {
					has = entry;
					pixel = file + palette + (*pixel < colours ? *pixel : 0) * entry;
				}
				float* to = picture.m_pData + ((size_t) y * width + x) * 4;
				to[3] = has == 4 ? pixel[3] / 255.0f : 1.0f;
				for (int c = 0; c < 3; c++) {
					to[c] = pixel[2 - c] / 255.0f * to[3];
				}
			}
		}
	}
	SDL_free(file);
	return picture;
}

// p_name with "%d": pieces 1, 2, ... of a larger one, p_columns beside each other. All of one size, or nothing.
sPicture GamePieces(sGameData* p_data, const char* p_name, int p_columns, int p_rows)
{
	sPicture whole = {NULL, 0, 0};
	for (int i = 0; i < p_columns * p_rows; i++) {
		char name[128];
		SDL_snprintf(name, sizeof(name), p_name, i + 1);
		sPicture piece = GamePicture(p_data, name);
		if (!i && piece.m_pData) {
			whole = NewPicture(piece.m_Width * p_columns, piece.m_Height * p_rows);
		}
		if (!piece.m_pData || !whole.m_pData || piece.m_Width * p_columns != whole.m_Width || piece.m_Height * p_rows != whole.m_Height) {
			FreePicture(&piece);
			FreePicture(&whole);
			return whole;
		}
		Lay(&whole, &piece, i % p_columns * piece.m_Width, i / p_columns * piece.m_Height, 1.0f, -1);
		FreePicture(&piece);
	}
	return whole;
}

// The game's logo without its background, cut to what is left. It lies on studs, the same every 32 columns; the last ones are free of it.
// Each point gets as much of the background taken out as it can have in it, so on a blue like that one it looks as it did.
sPicture GameLogo(sGameData* p_data)
{
	sPicture logo = GamePieces(p_data, "GAME DATA\\FRONTEND\\CAR BUILDER BITS\\LR2 LOGO\\CAR BUILDER LOGO %02d.MIP", 5, 1);
	sPicture cut = {NULL, 0, 0};
	if (logo.m_Width < 128) {
		FreePicture(&logo);
		return cut;
	}
	int free = logo.m_Width - 32;
	int left = logo.m_Width, right = 0, top = logo.m_Height, bottom = 0;
	for (int y = 0; y < logo.m_Height; y++) {
		float ground[32 * 4];
		float* row = logo.m_pData + (size_t) y * logo.m_Width * 4;
		memcpy(ground, row + free * 4, sizeof(ground));
		for (int x = 0; x < logo.m_Width; x++) {
			float* pixel = row + x * 4;
			const float* under = ground + ((x - free) & 31) * 4;
			float solid = 0;
			float most = 0;
			for (int c = 0; c < 3; c++) {
				float more = pixel[c] - under[c];
				float room = more > 0 ? 1 - under[c] : under[c];
				most = SDL_max(most, fabsf(more));
				solid = SDL_max(solid, room > 0.004f ? fabsf(more) / room : 0.0f);
			}
			solid = most < 0.1f ? 0 : SDL_min(solid, 1.0f); // the studs' own small differences
			for (int c = 0; c < 3; c++) {
				pixel[c] = solid > 0 ? SDL_clamp(pixel[c] - (1 - solid) * under[c], 0.0f, solid) : 0;
			}
			pixel[3] = solid;
			if (solid > 0.3f) {
				left = SDL_min(left, x);
				right = SDL_max(right, x);
				top = SDL_min(top, y);
				bottom = SDL_max(bottom, y);
			}
		}
	}
	if (right - left > 100 && bottom - top > 20) {
		left = SDL_max(left - 6, 0);
		top = SDL_max(top - 4, 0);
		cut = NewPicture(SDL_min(right + 12, logo.m_Width) - left, SDL_min(bottom + 8, logo.m_Height) - top);
		Lay(&cut, &logo, -left, -top, 1.0f, -1);
	}
	FreePicture(&logo);
	return cut;
}

// The menu's ground of blue bricks, p_scale times as large as in a 640 x 480 menu, from p_x, p_y of that on. It has three flat colours:
// made larger, its edges stay sharp when each point goes to the nearer two of them. Its upper left corner has a logo: keep away from there.
void LayBricks(const sPicture* p_ground, sPicture* p_on, float p_scale, float p_x, float p_y)
{
	const sPicture& ground = *p_ground;
	float colours[3][3];
	int count = 0;
	int tally[4096] = {};
	size_t points = (size_t) ground.m_Width * ground.m_Height;
	for (size_t i = 0; i < points; i++) {
		const float* p = ground.m_pData + i * 4;
		tally[(int) (p[0] * 15 + 0.5f) << 8 | (int) (p[1] * 15 + 0.5f) << 4 | (int) (p[2] * 15 + 0.5f)]++;
	}
	for (int n = 0; n < 12 && count < 3; n++) {
		int best = 0;
		for (int i = 1; i < 4096; i++) {
			best = tally[i] > tally[best] ? i : best;
		}
		tally[best] = 0;
		float colour[3] = {(best >> 8) / 15.0f, (best >> 4 & 15) / 15.0f, (best & 15) / 15.0f};
		int other = 1;
		for (int i = 0; i < count; i++) {
			other &= fabsf(colour[0] - colours[i][0]) + fabsf(colour[1] - colours[i][1]) + fabsf(colour[2] - colours[i][2]) > 0.11f;
		}
		if (other) {
			memcpy(colours[count++], colour, sizeof(colour));
		}
	}
	// Only the part that is seen, and a little around it
	float sx = p_scale * 640 / ground.m_Width;
	float sy = p_scale * 480 / ground.m_Height;
	int left = (int) (p_x * p_scale / sx);
	int top = (int) (p_y * p_scale / sy);
	sPicture part = NewPicture(SDL_min((int) (p_on->m_Width / sx) + 2, ground.m_Width - left), SDL_min((int) (p_on->m_Height / sy) + 2, ground.m_Height - top));
	Lay(&part, &ground, -left, -top, 1.0f, -1);
	sPicture large = Scaled(&part, SDL_max((int) (part.m_Width * sx), p_on->m_Width), SDL_max((int) (part.m_Height * sy), p_on->m_Height));
	points = (size_t) large.m_Width * large.m_Height;
	for (size_t i = 0; count > 1 && i < points; i++) {
		float* p = large.m_pData + i * 4;
		float far[3];
		for (int k = 0; k < count; k++) {
			far[k] = (p[0] - colours[k][0]) * (p[0] - colours[k][0]) + (p[1] - colours[k][1]) * (p[1] - colours[k][1]) + (p[2] - colours[k][2]) * (p[2] - colours[k][2]);
		}
		int a = 0;
		for (int k = 1; k < count; k++) {
			a = far[k] < far[a] ? k : a;
		}
		int b = a ? 0 : 1;
		for (int k = 0; k < count; k++) {
			b = k != a && far[k] < far[b] ? k : b;
		}
		float near = sqrtf(far[a]);
		float part = near / SDL_max(near + sqrtf(far[b]), 0.001f); // half way between the two at most
		part = SDL_max(0.5f - (0.5f - part) * SDL_max(sx, 1.0f), 0.0f);
		for (int c = 0; c < 3; c++) {
			p[c] = colours[a][c] * (1 - part) + colours[b][c] * part;
		}
	}
	Lay(p_on, &large, 0, 0, 1.0f, -1);
	FreePicture(&large);
	FreePicture(&part);
}

// --- Our own

// Letters of strokes (strokes.h), as thick as p_thick of their height, with that much of a dark edge around them.
sPicture Lettering(const char* p_text, float p_height, float p_thick, float p_edge, int p_colour)
{
	Uint32* pixels = s_pixels;
	int size[2] = {s_width, s_height};
	float half = p_height * p_thick / 2;
	float edge = half + p_height * p_edge;
	sPicture out = NewPicture((int) (TextWidth(p_text, p_height) + edge * 2 + 2), (int) (p_height + edge * 2 + 2));
	s_width = out.m_Width;
	s_height = out.m_Height;
	for (int layer = p_edge > 0 ? 0 : 1; layer < 2; layer++) {
		s_pixels = (Uint32*) SDL_calloc((size_t) s_width * s_height + 1, 4);
		float x = edge + 1;
		for (const char* text = p_text; s_pixels && *text;) {
			float scale;
			char letter = Letter(&text, &scale);
			float sy = p_height / 6.0f * scale;
			float sx = sy * 0.85f;
			float top = edge + 1 + p_height * (1.0f - scale);
			const char* before = NULL;
			for (const char* s = letter == ' ' ? "" : Strokes(letter); *s;) {
				if (*s == ' ') {
					before = NULL;
					s++;
					continue;
				}
				if (before) {
					Line(x + (before[0] - '0') * sx, top + (before[1] - '0') * sy, x + (s[0] - '0') * sx, top + (s[1] - '0') * sy, layer ? half : edge, c_white);
				}
				before = s;
				s += 2;
			}
			x += 5.8f * sx;
		}
		sPicture mask = NewPicture(s_width, s_height);
		for (size_t i = 0; s_pixels && i < (size_t) mask.m_Width * mask.m_Height; i++) {
			mask.m_pData[i * 4 + 3] = (s_pixels[i] & 255) / 255.0f;
		}
		Lay(&out, &mask, 0, 0, 1.0f, layer ? p_colour : 0x0a1030);
		FreePicture(&mask);
		SDL_free(s_pixels);
	}
	s_pixels = pixels;
	s_width = size[0];
	s_height = size[1];
	return out;
}

// A plate with studs, for a player without the game's files.
void LayPlate(sPicture* p_on, float p_stud)
{
	for (int y = 0; y < p_on->m_Height; y++) {
		for (int x = 0; x < p_on->m_Width; x++) {
			float dx = fmodf(x + 0.5f, p_stud) / p_stud - 0.5f;
			float dy = fmodf(y + 0.5f, p_stud) / p_stud - 0.5f;
			float inside = SDL_clamp((0.31f - sqrtf(dx * dx + dy * dy)) * p_stud, 0.0f, 1.0f);
			float below = SDL_clamp((0.33f - sqrtf((dx - 0.05f) * (dx - 0.05f) + (dy - 0.07f) * (dy - 0.07f))) * p_stud / 2, 0.0f, 1.0f);
			float light = (1 - 0.35f * below) * (1 - inside) + 1.12f * inside;
			float* to = p_on->m_pData + ((size_t) y * p_on->m_Width + x) * 4;
			to[0] = 0.08f * light;
			to[1] = 0.24f * light;
			to[2] = 0.72f * light;
			to[3] = 1;
		}
	}
}

void LayChequers(sPicture* p_on, int p_top, int p_size, int p_rows)
{
	for (int y = SDL_max(p_top, 0); y < SDL_min(p_top + p_size * p_rows, p_on->m_Height); y++) {
		for (int x = 0; x < p_on->m_Width; x++) {
			float* to = p_on->m_pData + ((size_t) y * p_on->m_Width + x) * 4;
			to[0] = to[1] = to[2] = ((y - p_top) / p_size + x / p_size) & 1 ? 0.06f : 0.95f;
		}
	}
}

// Darker towards an edge, for what lies there: 1 at p_from (0 to 1 over the picture), p_dark at p_to.
void Shade(sPicture* p_on, float p_from, float p_to, float p_dark, int p_down)
{
	for (int y = 0; y < p_on->m_Height; y++) {
		for (int x = 0; x < p_on->m_Width; x++) {
			float at = p_down ? (y + 0.5f) / p_on->m_Height : (x + 0.5f) / p_on->m_Width;
			float part = SDL_clamp((at - p_from) / (p_to - p_from), 0.0f, 1.0f);
			float light = 1 - (1 - p_dark) * part * part * (3 - 2 * part);
			float* to = p_on->m_pData + ((size_t) y * p_on->m_Width + x) * 4;
			to[0] *= light;
			to[1] *= light;
			to[2] *= light;
		}
	}
}

// --- The five that Steam shows

enum eArt { eArt_Capsule, eArt_Wide, eArt_Hero, eArt_Logo, eArt_Icon, eArt_Count };
struct sArtKind {
	const char* m_pSuffix; // after the shortcut's number
	int m_Width, m_Height;
};
const sArtKind c_art[eArt_Count] = {{"p", 600, 900}, {"", 920, 430}, {"_hero", 1920, 620}, {"_logo", 960, 350}, {"_icon", 256, 256}};

struct sArt {
	unsigned char* m_pFile[eArt_Count]; // as PNG
	size_t m_Size[eArt_Count];
	int m_Plain; // not from the game's files
};

// How our own files are known again: only those are ever replaced or deleted. (A PNG may hold a remark.)
const char c_artMark[] = "Software\0lr2-plus-linux add-to-steam";
const char c_artPlain[] = ", without the game's files";

// The name of the game with "PLUS": the game's logo where there is one.
void PlaceTitle(sPicture* p_on, const sPicture* p_logo, float p_x, float p_y, float p_width)
{
	if (p_logo->m_pData) {
		float height = p_width * p_logo->m_Height / p_logo->m_Width;
		Place(p_on, p_logo, p_x, p_y, p_width, height);
		sPicture plus = Lettering("PLUS", p_width * 0.085f, 0.24f, 0.13f, 0xffffff);
		Place(p_on, &plus, p_x + p_width - plus.m_Width * 1.25f, p_y + height * 0.97f, (float) plus.m_Width, (float) plus.m_Height);
		FreePicture(&plus);
		return;
	}
	sPicture small = Lettering("LEGO", 60, 0.2f, 0.12f, 0xffffff);
	sPicture large = Lettering("RACERS 2", 120, 0.22f, 0.12f, 0xffd21e);
	sPicture plus = Lettering("PLUS", 60, 0.2f, 0.12f, 0xff6a4a);
	float scale = p_width / large.m_Width;
	Place(p_on, &small, p_x, p_y, small.m_Width * scale, small.m_Height * scale);
	Place(p_on, &large, p_x, p_y + small.m_Height * scale, p_width, large.m_Height * scale);
	Place(p_on, &plus, p_x + p_width - plus.m_Width * scale, p_y + (small.m_Height + large.m_Height) * scale, plus.m_Width * scale, plus.m_Height * scale);
	FreePicture(&small);
	FreePicture(&large);
	FreePicture(&plus);
}

int StorePicture(const sPicture* p_picture, int p_opaque, int p_plain, unsigned char** p_file, size_t* p_size)
{
	SDL_Surface* surface = SDL_CreateSurface(p_picture->m_Width, p_picture->m_Height, p_opaque ? SDL_PIXELFORMAT_RGB24 : SDL_PIXELFORMAT_RGBA32);
	SDL_IOStream* stream = SDL_IOFromDynamicMem();
	int good = 0;
	if (surface && stream && p_picture->m_pData) {
		int bytes = p_opaque ? 3 : 4;
		for (int y = 0; y < p_picture->m_Height; y++) {
			unsigned char* to = (unsigned char*) surface->pixels + y * surface->pitch;
			const float* from = p_picture->m_pData + (size_t) y * p_picture->m_Width * 4;
			for (int x = 0; x < p_picture->m_Width; x++, from += 4, to += bytes) {
				float solid = p_opaque ? 1.0f : from[3];
				for (int c = 0; c < 3; c++) {
					to[c] = (unsigned char) (SDL_clamp(solid > 0.002f ? from[c] / solid : 0.0f, 0.0f, 1.0f) * 255 + 0.5f);
				}
				if (!p_opaque) {
					to[3] = (unsigned char) (solid * 255 + 0.5f);
				}
			}
		}
		const int head = 33; // the signature and the first chunk
		Sint64 size = SDL_SavePNG_IO(surface, stream, false) ? SDL_GetIOSize(stream) : 0;
		unsigned char chunk[128];
		size_t text = sizeof(c_artMark) - 1;
		memcpy(chunk + 4, "tEXt", 4);
		memcpy(chunk + 8, c_artMark, text);
		if (p_plain) {
			memcpy(chunk + 8 + text, c_artPlain, sizeof(c_artPlain) - 1);
			text += sizeof(c_artPlain) - 1;
		}
		Uint32 sum = SDL_Swap32BE(SDL_crc32(0, chunk + 4, text + 4));
		Uint32 length = SDL_Swap32BE((Uint32) text);
		memcpy(chunk, &length, 4);
		memcpy(chunk + 8 + text, &sum, 4);
		size_t more = text + 12;
		*p_file = size > head ? (unsigned char*) SDL_malloc((size_t) size + more) : NULL;
		if (*p_file && SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET) == 0 && SDL_ReadIO(stream, *p_file, head) == (size_t) head &&
			SDL_ReadIO(stream, *p_file + head + more, (size_t) size - head) == (size_t) size - head) {
			memcpy(*p_file + head, chunk, more);
			*p_size = (size_t) size + more;
			good = 1;
		}
	}
	SDL_DestroySurface(surface);
	if (stream) {
		SDL_CloseIO(stream);
	}
	return good;
}

void FreeArt(sArt* p_art)
{
	for (int i = 0; i < eArt_Count; i++) {
		SDL_free(p_art->m_pFile[i]);
	}
	SDL_zerop(p_art);
}

// p_game: the folder of the game's files, or empty.
int MakeArt(const char* p_game, sArt* p_art)
{
	SDL_zerop(p_art);
	sGameData* data = *p_game ? OpenGameData(p_game) : NULL;
	static const char* const c_icons[] = {"MODE ICON ADVENTURE", "ONE PLAYER ICON", "MODE ICON BEST TIMES", "WORLD ICON SANDY BAY",
		"WORLD ICON ADVENTURERS", "WORLD ICON LOM", "WORLD ICON ARCTIC", "WORLD ICON XALAX"};
	enum { eIcon_Racer, eIcon_Driver, eIcon_Cup, eIcon_Worlds, eIcon_Mars = eIcon_Worlds + 2, eIcon_Count = SDL_arraysize(c_icons), c_worlds = eIcon_Count - eIcon_Worlds };
	sPicture icons[eIcon_Count];
	sPicture logo = GameLogo(data);
	sPicture ground = GamePieces(data, "GAME DATA\\FRONTEND\\BACKGROUND\\PC\\BACKBLUE%d.MIP", 2, 2);
	int whole = logo.m_pData && ground.m_pData; // all of the game's pictures, or none
	for (int i = 0; i < eIcon_Count; i++) {
		char name[128];
		SDL_snprintf(name, sizeof(name), "GAME DATA\\FRONTEND\\FRONTEND BITS\\CIRCULAR THING\\%s.MIP", c_icons[i]);
		icons[i] = GamePicture(data, name);
		whole &= icons[i].m_pData != NULL;
	}
	// Mars has a black sign, made for a light ground: white here, but for the maker's red square at its foot.
	sPicture* mars = &icons[eIcon_Mars];
	for (int i = 0; i < mars->m_Width * mars->m_Height; i++) {
		float* p = mars->m_pData + i * 4;
		int row = i / mars->m_Width * 100 / mars->m_Height;
		int name = row > 62 && row < 81 && abs(i % mars->m_Width * 2 - mars->m_Width) < mars->m_Width / 4;
		for (int c = 0; c < 3 && !name; c++) {
			p[c] = p[3] - p[c];
		}
	}
	if (!whole) {
		FreePicture(&logo);
	}
	p_art->m_Plain = !whole;
	int good = 1;
	for (int kind = 0; kind < eArt_Count; kind++) {
		float width = (float) c_art[kind].m_Width;
		float height = (float) c_art[kind].m_Height;
		sPicture picture = NewPicture(c_art[kind].m_Width, c_art[kind].m_Height);
		if (!picture.m_pData) {
			good = 0;
			continue;
		}
		static const float c_bricks[eArt_Count][3] = {{2.1f, 320, 50}, {1.6f, 60, 90}, {3.0f, 0, 150}, {0, 0, 0}, {1.3f, 250, 150}};
		if (kind != eArt_Logo) {
			if (whole) {
				LayBricks(&ground, &picture, c_bricks[kind][0], c_bricks[kind][1], c_bricks[kind][2]);
			}
			else {
				LayPlate(&picture, kind == eArt_Icon ? 64.0f : kind == eArt_Hero ? 80.0f : 60.0f);
			}
		}
		switch (kind) {
		case eArt_Capsule:
			Shade(&picture, 0.5f, 0.0f, 0.55f, 1);
			Shade(&picture, 0.6f, 1.0f, 0.4f, 1);
			if (!whole) {
				LayChequers(&picture, 640, 50, 3);
			}
			PlaceTitle(&picture, &logo, 25, 45, 550);
			if (whole) {
				Place(&picture, &icons[eIcon_Racer], 30, 215, 540, 540);
				for (int i = 0; i < c_worlds; i++) {
					Place(&picture, &icons[eIcon_Worlds + i], 12.0f + i * 116, 768, 112, 112);
				}
			}
			break;
		case eArt_Wide:
			Shade(&picture, 0.75f, 0.0f, 0.5f, 0);
			if (!whole) {
				LayChequers(&picture, 330, 34, 2);
			}
			PlaceTitle(&picture, &logo, whole ? 25 : 180, whole ? 90 : 35, whole ? 535 : 560);
			if (whole) {
				Place(&picture, &icons[eIcon_Racer], 540, 25, 380, 380);
				for (int i = 0; i < c_worlds; i++) {
					Place(&picture, &icons[eIcon_Worlds + i], 22.0f + i * 105, 296, 102, 102);
				}
			}
			break;
		case eArt_Hero: // the logo comes over it, at the lower left; what is at its sides is cut off on some screens
			Shade(&picture, 0.6f, 0.0f, 0.45f, 0);
			Shade(&picture, 0.6f, 1.0f, 0.6f, 1);
			if (!whole) {
				LayChequers(&picture, 480, 70, 2);
			}
			else {
				Place(&picture, &icons[eIcon_Cup], 860, 60, 330, 330);
				Place(&picture, &icons[eIcon_Driver], 1500, 90, 380, 380);
				Place(&picture, &icons[eIcon_Racer], 1060, 30, 560, 560);
			}
			break;
		case eArt_Logo:
			PlaceTitle(&picture, &logo, 20, 15, whole ? 920.0f : 560.0f);
			break;
		case eArt_Icon:
			if (whole) {
				Place(&picture, &icons[eIcon_Racer], 4, 4, width - 8, height - 8);
			}
			else {
				sPicture two = Lettering("2", 170, 0.24f, 0.1f, 0xffd21e);
				Place(&picture, &two, (width - two.m_Width) / 2 + 10, (height - two.m_Height) / 2, (float) two.m_Width, (float) two.m_Height);
				FreePicture(&two);
			}
			break;
		}
		good &= StorePicture(&picture, kind != eArt_Logo, !whole, &p_art->m_pFile[kind], &p_art->m_Size[kind]);
		FreePicture(&picture);
	}
	for (int i = 0; i < eIcon_Count; i++) {
		FreePicture(&icons[i]);
	}
	FreePicture(&logo);
	FreePicture(&ground);
	CloseGameData(data);
	return good;
}
