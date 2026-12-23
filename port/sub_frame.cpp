// Smooth pictures between two ticks: see src/Engine/Render/Sub Frame.h. This unit is outside src/, so its tables are not in
// netplay's snapshots (tools/port.py write_ranges).

#include "Engine/Render/Sub Frame.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Render/Particles.h"
#include "Game Code/Game Control/Plus Settings.h"

#include <math.h>
#include <string.h>

namespace SubFrame
{
namespace
{

const int c_blocks = 4096;
const int c_values = 1 << 17;
const int c_particles = 4000; // cParticleManager's pool
const int c_overlays = 300;
const int c_texts = 200;
const float c_particleJump = 6.0f; // in a tick; the snow's box is 50 across, a car at full speed does less than 3
const float c_overlayJump = 0.3f;  // of the picture

enum eKind { eKind_Linear, eKind_Rotation, eKind_Set, eKind_Bits, eKind_Still };

// A run of values of one object. Its values before the tick, after it, and as drawn are in the tables below from m_first on.
struct sBlock {
	float* m_p;
	int m_count;
	int m_stride;
	int m_first;
	int m_kind;
	float m_maxStep;
	unsigned int m_set; // eKind_Set, eKind_Bits
};

sBlock s_blocks[c_blocks];
int s_numBlocks;
int s_numValues;
float s_old[c_values];
float s_new[c_values];
float s_drawn[c_values];

// The pools: what is blended of a slot, all floats or colour bytes.
struct sLook {
	float m_f[12];
	unsigned char m_colour[4];
	cTextureRect m_texture; // overlays only
};
struct sSlot {
	unsigned int m_known; // s_tick: in use, and the same thing, since before the tick
	int m_drawn; // blended values are in the game's memory
	sLook m_old, m_new, m_put;
};
sSlot s_particles[c_particles];
sSlot s_overlays[c_overlays];
sSlot s_texts[c_texts];
cParticleLink* s_pool;

unsigned int s_tick;
// Which values have a block in this tick: twice as many places as blocks.
const int c_named = 8192;
struct {
	const float* m_p;
	unsigned int m_tick;
} s_named[c_named];
int s_ticked;  // a tick has run since the last EndTicks
int s_valid;   // s_old and s_new hold a tick
int s_drawing;
float s_back; // while drawing: BeginDraw's p_dt

inline int Same(float p_a, float p_b) // to the bit
{
	return !memcmp(&p_a, &p_b, sizeof(float));
}

// Where the fields are.
struct sFields {
	float* m_f[12];
	int m_count;
	unsigned char* m_colour;
};

void Fields(cParticleLink& p_particle, sFields& p_out)
{
	p_out.m_f[0] = &p_particle.Position.x;
	p_out.m_f[1] = &p_particle.Position.y;
	p_out.m_f[2] = &p_particle.Position.z;
	p_out.m_f[3] = &p_particle.XSize;
	p_out.m_f[4] = &p_particle.YSize;
	p_out.m_count = 5;
	p_out.m_colour = (unsigned char*) &p_particle.Colour;
}

void Fields(cOverlay& p_overlay, sFields& p_out)
{
	sOverlayProps& desc = p_overlay.Desc;
	for (int i = 0; i < 2; i++) {
		p_out.m_f[i * 2] = &desc.Positions[i].m_X;
		p_out.m_f[i * 2 + 1] = &desc.Positions[i].m_Y;
		p_out.m_f[i * 2 + 4] = &desc.ClipWindow[i].m_X;
		p_out.m_f[i * 2 + 5] = &desc.ClipWindow[i].m_Y;
	}
	p_out.m_f[8] = &desc.Angle;
	p_out.m_count = 9;
	p_out.m_colour = (unsigned char*) &desc.Colour;
}

void Fields(cTextString& p_text, sFields& p_out)
{
	sTextStringProps& desc = p_text.Desc;
	p_out.m_f[0] = &desc.Position.m_X;
	p_out.m_f[1] = &desc.Position.m_Y;
	p_out.m_f[2] = &desc.Scale;
	p_out.m_f[3] = &p_text.Time; // the pulse and the wave
	p_out.m_count = 4;
	p_out.m_colour = (unsigned char*) &desc.Colour;
}

template <class T> void Read(T& p_item, sLook& p_look)
{
	sFields fields;
	Fields(p_item, fields);
	for (int i = 0; i < fields.m_count; i++) {
		p_look.m_f[i] = *fields.m_f[i];
	}
	memcpy(p_look.m_colour, fields.m_colour, 4);
}

void Read(cOverlay& p_overlay, sLook& p_look)
{
	Read<cOverlay>(p_overlay, p_look);
	p_look.m_texture = p_overlay.Desc.Texture;
}

// The menus' backgrounds take another picture and its colour in one tick: the old picture's alpha is not the new one's.
inline int SamePicture(const sSlot& p_slot)
{
	return !memcmp(&p_slot.m_old.m_texture, &p_slot.m_new.m_texture, sizeof(cTextureRect));
}

// p_moving: the first values are a place, and a jump of one of them by more than p_jump means the thing was put elsewhere.
template <class T> void Put(T& p_item, sSlot& p_slot, int p_moving, float p_jump, float p_dt)
{
	sFields fields;
	Fields(p_item, fields);
	for (int i = 0; i < p_moving; i++) {
		if (!(fabsf(p_slot.m_new.m_f[i] - p_slot.m_old.m_f[i]) <= p_jump)) {
			return;
		}
	}
	for (int i = 0; i < fields.m_count; i++) {
		p_slot.m_put.m_f[i] = p_slot.m_new.m_f[i];
		if (Same(*fields.m_f[i], p_slot.m_new.m_f[i])) { // else the frame's own code moves it, not the tick
			p_slot.m_put.m_f[i] += (p_slot.m_old.m_f[i] - p_slot.m_new.m_f[i]) * p_dt;
			*fields.m_f[i] = p_slot.m_put.m_f[i];
		}
	}
	memcpy(p_slot.m_put.m_colour, p_slot.m_new.m_colour, 4);
	if (SamePicture(p_slot) && !memcmp(fields.m_colour, p_slot.m_new.m_colour, 4)) {
		for (int i = 0; i < 4; i++) {
			int to = p_slot.m_new.m_colour[i];
			p_slot.m_put.m_colour[i] = (unsigned char) (to + (int) lroundf((float) (p_slot.m_old.m_colour[i] - to) * p_dt));
		}
		memcpy(fields.m_colour, p_slot.m_put.m_colour, 4);
	}
	p_slot.m_drawn = 1;
}

template <class T> void Restore(T& p_item, sSlot& p_slot)
{
	if (!p_slot.m_drawn) {
		return;
	}
	p_slot.m_drawn = 0;
	sFields fields;
	Fields(p_item, fields);
	for (int i = 0; i < fields.m_count; i++) {
		if (Same(*fields.m_f[i], p_slot.m_put.m_f[i])) { // else drawing has set it, and that counts
			*fields.m_f[i] = p_slot.m_new.m_f[i];
		}
	}
	if (!memcmp(fields.m_colour, p_slot.m_put.m_colour, 4)) {
		memcpy(fields.m_colour, p_slot.m_new.m_colour, 4);
	}
}

sBlock* NewBlock(float* p_p, int p_count, int p_stride, int p_kind, float p_maxStep)
{
	if (!s_ticked || !On() || s_numBlocks == c_blocks || p_count <= 0 || s_numValues + p_count > c_values) {
		return 0;
	}
	unsigned int at = (unsigned int) ((size_t) p_p >> 2) * 2654435761u >> 19;
	for (; s_named[at].m_tick == s_tick; at = (at + 1) % c_named) {
		if (s_named[at].m_p == p_p) {
			return 0; // this tick has it already
		}
	}
	s_named[at].m_p = p_p;
	s_named[at].m_tick = s_tick;
	sBlock* block = &s_blocks[s_numBlocks++];
	block->m_p = p_p;
	block->m_count = p_count;
	block->m_stride = p_stride;
	block->m_first = s_numValues;
	block->m_kind = p_kind;
	block->m_maxStep = p_maxStep > 0.0f ? p_maxStep : 1e6f;
	block->m_set = 0;
	s_numValues += p_count;
	return block;
}

void PutBlock(sBlock& p_block, float p_dt)
{
	float* p = p_block.m_p;
	float* from = s_old + p_block.m_first;
	float* to = s_new + p_block.m_first;
	float* drawn = s_drawn + p_block.m_first;
	int stride = p_block.m_stride;
	if (p_block.m_kind == eKind_Set || p_block.m_kind == eKind_Bits) {
		unsigned int value;
		memcpy(&value, p, sizeof(value));
		memcpy(to, &value, sizeof(value));
		value = p_block.m_kind == eKind_Set ? p_block.m_set : value | p_block.m_set;
		memcpy(drawn, &value, sizeof(value));
		memcpy(p, &value, sizeof(value));
		return;
	}
	for (int i = 0; i < p_block.m_count; i++) {
		drawn[i] = to[i];
	}
	if (!(p_dt > 0.0f) || p_block.m_kind == eKind_Still) {
		return;
	}
	if (p_block.m_kind == eKind_Rotation) {
		float dot = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3];
		if (memcmp(p, to, 4 * sizeof(float)) || !(fabsf(dot) > 0.7f)) { // more than 90 degrees in a tick
			return;
		}
		float weight = dot < 0.0f ? -p_dt : p_dt;
		float q[4];
		float length = 0.0f;
		for (int i = 0; i < 4; i++) {
			q[i] = from[i] * weight + to[i] * (1.0f - p_dt);
			length += q[i] * q[i];
		}
		length = 1.0f / sqrtf(length);
		for (int i = 0; i < 4; i++) {
			p[i] = drawn[i] = q[i] * length;
		}
		return;
	}
	for (int i = 0; i < p_block.m_count; i++) {
		float step = from[i] - to[i];
		if (step == 0.0f || !(fabsf(step) <= p_block.m_maxStep) || !Same(p[i * stride], to[i])) {
			continue;
		}
		p[i * stride] = drawn[i] = to[i] + step * p_dt;
	}
}

void RestoreBlock(sBlock& p_block)
{
	float* p = p_block.m_p;
	for (int i = 0; i < p_block.m_count; i++) {
		if (Same(p[i * p_block.m_stride], s_drawn[p_block.m_first + i])) {
			memcpy(&p[i * p_block.m_stride], &s_new[p_block.m_first + i], sizeof(float));
		}
	}
}

} // namespace

int On()
{
	static int s_on = -1;
	if (s_on < 0) {
		s_on = !PlusSettings::Original();
	}
	return s_on;
}

void BeginTick()
{
	if (!On()) {
		return;
	}
	s_ticked = 1;
	s_valid = 0;
	s_numBlocks = 0;
	s_numValues = 0;
	if (!++s_tick) {
		s_tick = 1;
	}
	s_pool = gParticleManager.m_pPool;
	if (s_pool) {
		for (cParticleLink* link = gParticleManager.m_pUsed; link; link = link->m_pNext) {
			sSlot& slot = s_particles[link - s_pool];
			slot.m_known = s_tick;
			Read(*link, slot.m_old);
		}
	}
	for (int i = 0; i < c_overlays; i++) {
		cOverlay& overlay = gOverlayManager.Overlays[i];
		s_overlays[i].m_known = (overlay.Flags & 3) == 3 ? s_tick : 0; // in use and seen: one not seen is put in place first
		if (s_overlays[i].m_known) {
			Read(overlay, s_overlays[i].m_old);
		}
	}
	for (int i = 0; i < c_texts; i++) {
		cTextString& text = gOverlayManager.TextStrings[i];
		s_texts[i].m_known = (text.Flags & 3) == 3 ? s_tick : 0;
		if (s_texts[i].m_known) {
			Read(text, s_texts[i].m_old);
		}
	}
}

void EndTicks()
{
	if (!s_ticked) {
		return;
	}
	s_ticked = 0;
	s_valid = 1;
	for (int i = 0; i < s_numBlocks; i++) {
		sBlock& block = s_blocks[i];
		for (int k = 0; k < block.m_count; k++) {
			s_new[block.m_first + k] = block.m_p[k * block.m_stride];
		}
	}
	if (s_pool != gParticleManager.m_pPool) {
		s_pool = 0;
	}
	for (cParticleLink* link = s_pool ? gParticleManager.m_pUsed : 0; link; link = link->m_pNext) {
		Read(*link, s_particles[link - s_pool].m_new);
	}
	for (int i = 0; i < c_overlays; i++) {
		if (s_overlays[i].m_known) {
			Read(gOverlayManager.Overlays[i], s_overlays[i].m_new);
		}
	}
	for (int i = 0; i < c_texts; i++) {
		if (s_texts[i].m_known) {
			Read(gOverlayManager.TextStrings[i], s_texts[i].m_new);
		}
	}
}

void BeginDraw(float p_dt)
{
	if (!s_valid || s_drawing) {
		return;
	}
	s_drawing = 1;
	float dt = p_dt > 0.0f ? (p_dt < 1.0f ? p_dt : 1.0f) : 0.0f; // also not a number
	s_back = dt;
	for (int i = 0; i < s_numBlocks; i++) {
		PutBlock(s_blocks[i], dt);
	}
	if (dt == 0.0f) {
		return;
	}
	if (s_pool && s_pool == gParticleManager.m_pPool) {
		for (cParticleLink* link = gParticleManager.m_pUsed; link; link = link->m_pNext) {
			sSlot& slot = s_particles[link - s_pool];
			if (slot.m_known == s_tick) {
				Put(*link, slot, 3, c_particleJump, dt);
			}
		}
	}
	for (int i = 0; i < c_overlays; i++) {
		if (s_overlays[i].m_known) {
			Put(gOverlayManager.Overlays[i], s_overlays[i], 8, c_overlayJump, dt);
		}
	}
	for (int i = 0; i < c_texts; i++) {
		if (s_texts[i].m_known) {
			Put(gOverlayManager.TextStrings[i], s_texts[i], 2, c_overlayJump, dt);
		}
	}
}

void EndDraw()
{
	if (!s_drawing) {
		return;
	}
	s_drawing = 0;
	s_back = 0.0f;
	for (int i = 0; i < s_numBlocks; i++) {
		RestoreBlock(s_blocks[i]);
	}
	if (s_pool && s_pool == gParticleManager.m_pPool) {
		for (cParticleLink* link = gParticleManager.m_pUsed; link; link = link->m_pNext) {
			Restore(*link, s_particles[link - s_pool]);
		}
	}
	for (int i = 0; i < c_overlays; i++) {
		Restore(gOverlayManager.Overlays[i], s_overlays[i]);
	}
	for (int i = 0; i < c_texts; i++) {
		Restore(gOverlayManager.TextStrings[i], s_texts[i]);
	}
}

float Back()
{
	return s_back;
}

void Track(float* p_values, int p_count, float p_maxStep, int p_stride)
{
	sBlock* block = NewBlock(p_values, p_count, p_stride, eKind_Linear, p_maxStep);
	for (int i = 0; block && i < p_count; i++) {
		s_old[block->m_first + i] = p_values[i * p_stride];
	}
}

void TrackFrom(float* p_values, const float* p_from, int p_count, float p_maxStep)
{
	sBlock* block = NewBlock(p_values, p_count, 1, eKind_Linear, p_maxStep);
	if (block) {
		memcpy(s_old + block->m_first, p_from, p_count * sizeof(float));
	}
}

void TrackRotation(float* p_quaternion)
{
	sBlock* block = NewBlock(p_quaternion, 4, 1, eKind_Rotation, 0.0f);
	if (block) {
		memcpy(s_old + block->m_first, p_quaternion, 4 * sizeof(float));
	}
}

void CameFrom(float* p_values, const float* p_from, int p_count)
{
	if (!s_ticked) {
		return;
	}
	sBlock* block = 0;
	for (int i = s_numBlocks - 1; i >= 0 && !block; i--) { // mostly one of the last few
		if (s_blocks[i].m_p == p_values) {
			block = &s_blocks[i];
		}
	}
	if (!block) {
		block = NewBlock(p_values, p_count, 1, eKind_Still, 0.0f);
	}
	if (block) {
		block->m_kind = p_from ? eKind_Linear : eKind_Still;
		block->m_maxStep = 1e6f;
		if (p_from) {
			memcpy(s_old + block->m_first, p_from, p_count * sizeof(float));
		}
	}
}

void CameFrom(const cOverlay* p_overlay, const sOverlayProps& p_from)
{
	if (!s_ticked || !On()) {
		return;
	}
	cOverlay& overlay = gOverlayManager.Overlays[p_overlay - gOverlayManager.Overlays];
	sSlot& slot = s_overlays[p_overlay - gOverlayManager.Overlays];
	sOverlayProps now = overlay.Desc;
	overlay.Desc = p_from;
	Read(overlay, slot.m_old);
	overlay.Desc = now;
	slot.m_known = s_tick;
}

void CameFrom(const cTextString* p_text, const sPoint& p_from)
{
	if (!s_ticked || !On()) {
		return;
	}
	cTextString& text = gOverlayManager.TextStrings[p_text - gOverlayManager.TextStrings];
	sSlot& slot = s_texts[p_text - gOverlayManager.TextStrings];
	Read(text, slot.m_old);
	slot.m_old.m_f[0] = p_from.m_X;
	slot.m_old.m_f[1] = p_from.m_Y;
	slot.m_known = s_tick;
}

void Touch(int* p_flag, int p_value)
{
	sBlock* block = NewBlock((float*) p_flag, 1, 1, eKind_Set, 0.0f);
	if (block) {
		block->m_set = (unsigned int) p_value;
	}
}

void TouchBits(unsigned int* p_flags, unsigned int p_bits)
{
	sBlock* block = NewBlock((float*) p_flags, 1, 1, eKind_Bits, 0.0f);
	if (block) {
		block->m_set = p_bits;
	}
}

void Fresh(const void* p_item)
{
	const char* item = (const char*) p_item;
	if (s_pool && item >= (const char*) s_pool && item < (const char*) (s_pool + c_particles)) {
		sSlot& slot = s_particles[(const cParticleLink*) p_item - s_pool];
		slot.m_known = slot.m_drawn = 0;
	}
	else if (item >= (const char*) gOverlayManager.Overlays && item < (const char*) (gOverlayManager.Overlays + c_overlays)) {
		sSlot& slot = s_overlays[(const cOverlay*) p_item - gOverlayManager.Overlays];
		slot.m_known = slot.m_drawn = 0;
	}
	else if (item >= (const char*) gOverlayManager.TextStrings && item < (const char*) (gOverlayManager.TextStrings + c_texts)) {
		sSlot& slot = s_texts[(const cTextString*) p_item - gOverlayManager.TextStrings];
		slot.m_known = slot.m_drawn = 0;
	}
}

void Forget(const void* p_block, size_t p_size)
{
	const char* begin = (const char*) p_block;
	const char* end = begin + p_size;
	for (int i = 0; i < s_numBlocks;) {
		const char* p = (const char*) s_blocks[i].m_p;
		if (p >= begin && p < end) {
			s_blocks[i] = s_blocks[--s_numBlocks];
		}
		else {
			i++;
		}
	}
}

float& Kept(int p_index)
{
	static float s_kept[8];
	return s_kept[p_index & 7];
}

} // namespace SubFrame
