// The Vita's controls as the GameCube controller in port 1 (sms-port
// platform/pad/pad.cpp calls sms_vita_pad_read on every PADRead, after the
// port's own sources, so scripted input (SMS_AUTOPRESS) still works):
//
//   left stick   control stick        right stick  C stick
//   Cross        A                    Circle       B
//   Square       X                    Triangle     Y
//   R            R (full press)       L            L (full press)
//   rear touch   R (light press)
//   Up + R       save a state (pause menu: the state menu); Down + L: load the newest
//   Start        Start                Select       Z
//   D-pad        D-pad
//   Left + Circle  the cheat menu (vita_menu.cpp)
//
// R and FLUDD: the GameCube's R is analog. A light press sprays while Mario
// runs; a full press plants his feet to aim. By default the Vita's R is the
// full press (stand and aim) and a touch held anywhere on the rear touch pad
// the light press (spray while running; the Vita's stand-in for L3/R3).
// SMS_VITA_SOFT_R=1: R is always light (L + R full); 0: always full (no rear
// touch); 2: by the left stick as R goes down (held: light, centred: full).
//
// The touch tools below are off unless SMS_VITA_DEBUG_TOUCH=1 (a stray touch
// started a trace, which stalls the game for seconds).
//
// A tap on the rear touch pad cycles the renderer's debug views
// (sms_vita_gx_debug, read by sms-port's gx_render.cpp; the number of the view
// shows as that many small squares in the top-left corner):
//   0  normal
//   1  skinned characters transformed on the CPU (vitaCpuSkin)
//   2  as 0 (was a skinning test)
//   3  as 0, without indirect texture offsets (the heat haze's distortion)
// SMS_VITA_GX_DEBUG=n starts in view n.
//
// A tap on the front touch screen writes a trace of the next frame's draws
// and copies (sms-port gx_trace.cpp) to ux0:data/sms/gx_trace.txt.
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

// dolphin/pad.h
struct PADStatus {
	uint16_t button;
	int8_t stickX, stickY, substickX, substickY;
	uint8_t triggerLeft, triggerRight, analogA, analogB;
	int8_t err;
};
enum : uint16_t {
	PAD_BUTTON_LEFT = 0x0001,
	PAD_BUTTON_RIGHT = 0x0002,
	PAD_BUTTON_DOWN = 0x0004,
	PAD_BUTTON_UP = 0x0008,
	PAD_TRIGGER_Z = 0x0010,
	PAD_TRIGGER_R = 0x0020,
	PAD_TRIGGER_L = 0x0040,
	PAD_BUTTON_A = 0x0100,
	PAD_BUTTON_B = 0x0200,
	PAD_BUTTON_X = 0x0400,
	PAD_BUTTON_Y = 0x0800,
	PAD_BUTTON_START = 0x1000,
};

// A Vita stick (0..255, 128 at rest) as a GameCube one (about -100..100 at
// the rim), with a small dead zone for the stick's rest drift.
int8_t axis(uint8_t v, bool invert)
{
	int d = int(v) - 128;
	if (invert)
		d = -d;
	const int dead = 12;
	if (d > -dead && d < dead)
		return 0;
	d = d > 0 ? (d - dead) * 110 / (127 - dead) : (d + dead) * 110 / (128 - dead);
	if (d > 110)
		d = 110;
	if (d < -110)
		d = -110;
	return (int8_t)d;
}

bool g_init, g_touching, g_touchingFront, g_rHeld, g_rLight, g_debugTouch, g_saveCombo, g_loadCombo;
int g_softRMode = 3;  // 0 always full, 1 always light, 2 by the stick, 3 full + rear touch light

} // namespace

extern "C" int sms_vita_gx_debug = 0;
extern "C" int sms_vita_touch_capture;  // vita_menu.cpp: FRAME CAPTURE (FRONT TOUCH)
static bool g_frontSampling;
extern "C" void GXPC_TraceNextFrame(const char* path);  // sms-port gx_trace.cpp
extern "C" void port_savestate_hotkey(int action);       // sms-port platform/savestate
extern "C" bool sms_vita_menu_pad(uint32_t buttons);     // vita_menu.cpp

extern "C" void sms_vita_pad_read(void* status)
{
	if (!g_init) {
		g_init = true;
		sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
		const char* e = getenv("SMS_VITA_SOFT_R");
		g_softRMode = !e || !*e ? 3 : (*e >= '0' && *e <= '3') ? *e - '0' : 3;
		const char* dt = getenv("SMS_VITA_DEBUG_TOUCH");
		g_debugTouch = dt && *dt && strcmp(dt, "0") != 0;
		if (g_debugTouch || g_softRMode == 3)
			sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
		if (g_debugTouch)
			sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
		const char* d = getenv("SMS_VITA_GX_DEBUG");
		if (d && *d >= '0' && *d <= '3')
			sms_vita_gx_debug = *d - '0';
	}
	SceTouchData t;
	memset(&t, 0, sizeof t);
	bool rearHeld = false;  // the light R press (g_softRMode 3)
	if ((g_debugTouch || g_softRMode == 3) && sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) >= 0) {
		const bool touching = t.reportNum > 0;
		rearHeld = touching && !g_debugTouch;  // with the debug tools on, a rear tap is theirs
		if (g_debugTouch && touching && !g_touching) {
			sms_vita_gx_debug = (sms_vita_gx_debug + 1) % 4;
			fprintf(stderr, "[vita] debug view %d\n", sms_vita_gx_debug);
		}
		g_touching = touching;
	}
	memset(&t, 0, sizeof t);
	// a front tap traces the next frame: SMS_VITA_DEBUG_TOUCH, or FRAME
	// CAPTURE (FRONT TOUCH) in the testing menu (the rear pad stays R's)
	const bool frontCapture = g_debugTouch || sms_vita_touch_capture;
	if (frontCapture && !g_frontSampling) {
		sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
		g_frontSampling = true;
	}
	if (frontCapture && sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) >= 0) {
		const bool touching = t.reportNum > 0;
		if (touching && !g_touchingFront) {
			GXPC_TraceNextFrame("ux0:data/sms/gx_trace.txt");
			fprintf(stderr, "[vita] tracing the next frame to ux0:data/sms/gx_trace.txt\n");
		}
		g_touchingFront = touching;
	}
	SceCtrlData c;
	memset(&c, 0, sizeof c);
	if (sceCtrlPeekBufferPositive(0, &c, 1) < 0)
		return;
	PADStatus& s = *(PADStatus*)status;
	// the cheat menu (vita_menu.cpp): Left + Circle; while open the game gets
	// nothing from the controller
	if (sms_vita_menu_pad(c.buttons)) {
		s.button = 0;
		s.stickX = s.stickY = s.substickX = s.substickY = 0;
		s.triggerLeft = s.triggerRight = s.analogA = s.analogB = 0;
		return;
	}
	static const struct {
		uint32_t vita;
		uint16_t gc;
	} kMap[] = {
		{SCE_CTRL_CROSS, PAD_BUTTON_A},    {SCE_CTRL_CIRCLE, PAD_BUTTON_B},  {SCE_CTRL_SQUARE, PAD_BUTTON_X},
		{SCE_CTRL_TRIANGLE, PAD_BUTTON_Y}, {SCE_CTRL_START, PAD_BUTTON_START}, {SCE_CTRL_SELECT, PAD_TRIGGER_Z},
		{SCE_CTRL_UP, PAD_BUTTON_UP},      {SCE_CTRL_DOWN, PAD_BUTTON_DOWN}, {SCE_CTRL_LEFT, PAD_BUTTON_LEFT},
		{SCE_CTRL_RIGHT, PAD_BUTTON_RIGHT},
	};
	// Save states (the port's, platform/savestate): Up + R saves one (in the
	// pause menu, opens the state menu); Down + L loads the newest. While a
	// pair is held, neither button reaches the game (the game leaves the
	// D-pad unused in play).
	const bool saveCombo = (c.buttons & SCE_CTRL_UP) && (c.buttons & SCE_CTRL_RTRIGGER);
	const bool loadCombo = (c.buttons & SCE_CTRL_DOWN) && (c.buttons & SCE_CTRL_LTRIGGER);
	if (saveCombo && !g_saveCombo)
		port_savestate_hotkey(0);  // PORT_SAVESTATE_HOTKEY_SAVE
	if (loadCombo && !g_loadCombo)
		port_savestate_hotkey(1);  // PORT_SAVESTATE_HOTKEY_LOAD_NEWEST
	g_saveCombo = saveCombo;
	g_loadCombo = loadCombo;
	if (saveCombo)
		c.buttons &= ~(SCE_CTRL_UP | SCE_CTRL_RTRIGGER);
	if (loadCombo)
		c.buttons &= ~(SCE_CTRL_DOWN | SCE_CTRL_LTRIGGER);
	for (const auto& m : kMap)
		if (c.buttons & m.vita)
			s.button |= m.gc;
	if (s.button & PAD_BUTTON_A)
		s.analogA = 255;
	if (s.button & PAD_BUTTON_B)
		s.analogB = 255;
	const bool l = c.buttons & SCE_CTRL_LTRIGGER, r = c.buttons & SCE_CTRL_RTRIGGER;
	const int8_t lx = axis(c.lx, false), ly = axis(c.ly, true);
	const int8_t rx = axis(c.rx, false), ry = axis(c.ry, true);
	if (r && !g_rHeld)  // the press's kind, chosen as R goes down
		g_rLight = g_softRMode == 1 || (g_softRMode == 2 && (lx * lx + ly * ly) > 24 * 24);
	g_rHeld = r;
	const bool softR = (g_softRMode == 1 || g_softRMode == 2) && g_rLight;
	if (l && !(softR && r)) {
		s.button |= PAD_TRIGGER_L;
		s.triggerLeft = 255;
	}
	if (r) {
		if (softR && !l) {
			if (s.triggerRight < 150)
				s.triggerRight = 150;
		} else {
			s.button |= PAD_TRIGGER_R;
			s.triggerRight = 255;
		}
	} else if (rearHeld && s.triggerRight < 150) {
		s.triggerRight = 150;  // light press: analog only, no digital R
	}
	if (lx || ly) {
		s.stickX = lx;
		s.stickY = ly;
	}
	if (rx || ry) {
		s.substickX = rx;
		s.substickY = ry;
	}
}
