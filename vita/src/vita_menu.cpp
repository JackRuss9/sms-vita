// The cheat menu: D-pad Left + Circle opens and closes it (Circle alone also
// closes it). Up/Down choose, Cross or Left/Right change. While it is open the
// game gets no input. The choices are kept in ux0:data/sms/cheats.txt (they
// override env.txt's SMS_CHEAT_* lines).
//
// The cheats are the PC port's own (sms-port platform/misc/port_cheats.cpp,
// read by its decomp patches; moon jump is sms-vita's,
// decomp-patches/zzzzzzzz-vita-91). The menu is drawn into the screen right
// before the swap (vita_gl.cpp) as a few hundred scissored clears: a 5x7
// font, no textures or shaders.
#include <vitaGL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/ctrl.h>

extern "C" int port_cheat_god_mode, port_cheat_infinite_fludd, port_cheat_infinite_lives, port_cheat_moon_jump,
	port_cheat_jump_height;
extern "C" int sms_vita_show_fps;
extern "C" void GXPC_SetScale(float scale);  // sms-port gx_render.cpp
extern "C" void GXPC_SetFrameOverlap(int on);  // sms-port gx_dualcore.cpp
extern "C" void port_vi_set_late_yield(double share);  // sms-port vi.cpp
// Settings the menu also changes (vita_main.cpp reads them at start-up)
extern "C" int sms_vita_scale_pct = 100;  // internal resolution, percent
extern "C" int sms_vita_dualcore = 1;     // takes effect at the next start
extern "C" int sms_vita_overlap = 0;      // dual core: frame overlap
extern "C" int sms_vita_glthread = 0;     // vitaGL on a thread of its own, at the next start
extern "C" int sms_vita_fastshade = 0;    // simpler pixel shaders (2: in half precision), at the next start
extern "C" int sms_vita_late_yield = 25;  // a late frame's share for background threads, percent

namespace {

const char* const kFile = "ux0:data/sms/cheats.txt";

enum Shown { ON_OFF, TIMES, PERCENT, OFF_ON_HALF };
struct Item {
	const char* key;   // in cheats.txt
	const char* label;
	int* value;
	const int* choices;  // the values it steps through
	int count;
	Shown shown;
	void (*changed)(int);  // applies a change now (null: read where it is used)
};
void scaleChanged(int pct) { GXPC_SetScale(float(pct) / 100.0f); }
void overlapChanged(int on) { GXPC_SetFrameOverlap(on); }
void lateYieldChanged(int pct) { port_vi_set_late_yield(pct / 100.0); }
const int kOnOff[] = {0, 1};
const int kHeights[] = {1, 2, 4, 6};
const int kScales[] = {100, 87, 75, 62, 50};
const int kFastShading[] = {0, 1, 2};
const int kLateYield[] = {25, 10, 0};
const Item kItems[] = {
	{"health", "INFINITE HEALTH", &port_cheat_god_mode, kOnOff, 2, ON_OFF, nullptr},
	{"water", "INFINITE WATER", &port_cheat_infinite_fludd, kOnOff, 2, ON_OFF, nullptr},
	{"lives", "INFINITE LIVES", &port_cheat_infinite_lives, kOnOff, 2, ON_OFF, nullptr},
	{"moon_jump", "MOON JUMP (HOLD CROSS)", &port_cheat_moon_jump, kOnOff, 2, ON_OFF, nullptr},
	{"jump_height", "JUMP HEIGHT", &port_cheat_jump_height, kHeights, 4, TIMES, nullptr},
	{"show_fps", "SHOW FPS", &sms_vita_show_fps, kOnOff, 2, ON_OFF, nullptr},
	{"resolution", "RESOLUTION", &sms_vita_scale_pct, kScales, 5, PERCENT, scaleChanged},
	{"dual_core", "DUAL CORE (NEXT START)", &sms_vita_dualcore, kOnOff, 2, ON_OFF, nullptr},
	{"overlap", "FRAME OVERLAP (MAY SHAKE)", &sms_vita_overlap, kOnOff, 2, ON_OFF, overlapChanged},
	{"gl_thread", "GL THREAD (NEXT START)", &sms_vita_glthread, kOnOff, 2, ON_OFF, nullptr},
	{"fast_shading", "FAST SHADING (NEXT START)", &sms_vita_fastshade, kFastShading, 3, OFF_ON_HALF, nullptr},
	{"late_yield", "LATE FRAME: BACKGROUND", &sms_vita_late_yield, kLateYield, 3, PERCENT, lateYieldChanged},
};
const int kCount = sizeof kItems / sizeof kItems[0];

volatile bool g_open;
volatile int g_selected;
uint32_t g_prev;
bool g_waitRelease;  // after closing: the buttons stay away from the game until let go

void save()
{
	FILE* f = fopen(kFile, "w");
	if (!f)
		return;
	for (const Item& it : kItems)
		fprintf(f, "%s=%d\n", it.key, *it.value);
	fclose(f);
}

void step(const Item& it, int dir)
{
	int i = 0;
	while (i < it.count && it.choices[i] != *it.value)
		i++;
	if (i == it.count)
		i = 0;
	i = (i + dir + it.count) % it.count;
	*it.value = it.choices[i];
	fprintf(stderr, "[vita] menu: %s = %d\n", it.key, *it.value);
	if (it.changed)
		it.changed(*it.value);
	save();
}

// ---- drawing
struct Glyph {
	char c;
	uint8_t rows[7];
};
const Glyph kFont[] = {
	{' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
	{'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
	{'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
	{')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
	{'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
	{'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
	{',', {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}},
	{'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
	{'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
	{'/', {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
	{'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
	{'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
	{'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
	{'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
	{'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
	{'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
	{'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
	{'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
	{'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
	{'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
	{':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
	{'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
	{'=', {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}},
	{'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
	{'?', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}},
	{'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
	{'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
	{'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
	{'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
	{'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
	{'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
	{'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
	{'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
	{'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
	{'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
	{'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
	{'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
	{'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
	{'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
	{'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
	{'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
	{'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
	{'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
	{'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
	{'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
	{'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
	{'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
	{'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
	{'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
	{'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
	{'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
};

const uint8_t* glyph(char c)
{
	if (c >= 'a' && c <= 'z')
		c = char(c - 'a' + 'A');
	for (const Glyph& g : kFont)
		if (g.c == c)
			return g.rows;
	return kFont[0].rows;  // space
}

const int kScale = 2, kCellW = 6 * kScale, kLineH = 10 * kScale;

void rect(int x, int y, int w, int h)  // y from the top of the 960x544 screen
{
	glScissor(x, 544 - y - h, w, h);
	glClear(GL_COLOR_BUFFER_BIT);
}

void text(int x, int y, const char* s)
{
	for (; *s; s++, x += kCellW) {
		const uint8_t* g = glyph(*s);
		for (int row = 0; row < 7; row++) {
			const uint8_t bits = g[row];
			for (int col = 0; col < 5;) {  // runs of lit pixels as one rectangle
				if (!(bits & (0x10 >> col))) {
					col++;
					continue;
				}
				int end = col;
				while (end < 5 && (bits & (0x10 >> end)))
					end++;
				rect(x + col * kScale, y + row * kScale, (end - col) * kScale, kScale);
				col = end;
			}
		}
	}
}

void color(float r, float g, float b) { glClearColor(r, g, b, 1.0f); }

} // namespace

// Called on every pad read with the Vita's buttons: true while the menu has
// them (the game then sees none).
extern "C" bool sms_vita_menu_pad(uint32_t buttons)
{
	const uint32_t pressed = buttons & ~g_prev;
	g_prev = buttons;
	if (!g_open) {
		if (g_waitRelease) {
			if (buttons & (SCE_CTRL_CIRCLE | SCE_CTRL_LEFT | SCE_CTRL_CROSS))
				return true;
			g_waitRelease = false;
		}
		if ((buttons & SCE_CTRL_LEFT) && (buttons & SCE_CTRL_CIRCLE) && (pressed & (SCE_CTRL_LEFT | SCE_CTRL_CIRCLE))) {
			g_open = true;
			fprintf(stderr, "[vita] cheat menu open\n");
			return true;
		}
		return false;
	}
	if (pressed & SCE_CTRL_CIRCLE) {
		g_open = false;
		g_waitRelease = true;
		return true;
	}
	if (pressed & SCE_CTRL_UP)
		g_selected = (g_selected + kCount - 1) % kCount;
	if (pressed & SCE_CTRL_DOWN)
		g_selected = (g_selected + 1) % kCount;
	if (pressed & (SCE_CTRL_CROSS | SCE_CTRL_RIGHT))
		step(kItems[g_selected], 1);
	if (pressed & SCE_CTRL_LEFT)
		step(kItems[g_selected], -1);
	return true;
}

// The saved choices (after env.txt's, which they override).
extern "C" void sms_vita_menu_load(void)
{
	FILE* f = fopen(kFile, "r");
	if (!f)
		return;
	char line[96];
	while (fgets(line, sizeof line, f)) {
		char* eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = '\0';
		for (const Item& it : kItems)
			if (!strcmp(line, it.key)) {
				const int v = atoi(eq + 1);
				for (int i = 0; i < it.count; i++)
					if (it.choices[i] == v)
						*it.value = v;
				if (it.changed)
					it.changed(*it.value);
			}
	}
	fclose(f);
}

// Right before the swap, into the screen (vita_gl.cpp).
extern "C" void sms_vita_menu_draw(void)
{
	if (!g_open)
		return;
	GLint fb = 0, box[4];
	GLfloat cc[4];
	GLboolean cm[4];
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
	const GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
	glGetIntegerv(GL_SCISSOR_BOX, box);
	glGetFloatv(GL_COLOR_CLEAR_VALUE, cc);
	glGetBooleanv(GL_COLOR_WRITEMASK, cm);
	if (fb)
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glEnable(GL_SCISSOR_TEST);

	const int x0 = 24, y0 = 56, pad = 12, valueCol = 26 * kCellW;
	const int w = valueCol + 4 * kCellW + 2 * pad, h = (kCount + 3) * kLineH + 2 * pad;
	color(0.05f, 0.05f, 0.12f);
	rect(x0, y0, w, h);
	color(0.95f, 0.75f, 0.1f);
	text(x0 + pad, y0 + pad, "CHEATS");
	const int sel = g_selected;
	for (int i = 0; i < kCount; i++) {
		const int y = y0 + pad + (i + 1) * kLineH + kLineH / 2;
		if (i == sel) {
			color(0.2f, 0.3f, 0.6f);
			rect(x0 + pad / 2, y - 3, w - pad, kLineH);
		}
		color(1.0f, 1.0f, 1.0f);
		text(x0 + pad, y, kItems[i].label);
		char v[8];
		if (kItems[i].shown == ON_OFF)
			snprintf(v, sizeof v, "%s", *kItems[i].value ? "ON" : "OFF");
		else if (kItems[i].shown == OFF_ON_HALF)
			snprintf(v, sizeof v, "%s", *kItems[i].value == 2 ? "HALF" : *kItems[i].value ? "ON" : "OFF");
		else if (kItems[i].shown == PERCENT)
			snprintf(v, sizeof v, "%d%%", *kItems[i].value);
		else
			snprintf(v, sizeof v, "X%d", *kItems[i].value);
		if (*kItems[i].value != kItems[i].choices[0])
			color(0.4f, 1.0f, 0.4f);
		else
			color(0.6f, 0.6f, 0.6f);
		text(x0 + pad + valueCol, y, v);
	}
	color(0.7f, 0.7f, 0.7f);
	text(x0 + pad, y0 + pad + (kCount + 2) * kLineH, "CROSS: CHANGE   CIRCLE: CLOSE");

	glClearColor(cc[0], cc[1], cc[2], cc[3]);
	glScissor(box[0], box[1], box[2], box[3]);
	if (!sc)
		glDisable(GL_SCISSOR_TEST);
	glColorMask(cm[0], cm[1], cm[2], cm[3]);
	if (fb)
		glBindFramebuffer(GL_FRAMEBUFFER, fb);
}
