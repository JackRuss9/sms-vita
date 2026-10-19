// OpenGL on the PS Vita's GPU through vitaGL, for the port's graphics layer
// (sms-port platform/gx), which asks for its GL 3.3 entry points by name
// (GXPC_Init's get-proc function, as it does SDL's on a desktop).
//
// vitaGL provides most of them. The rest are stand-ins here:
//   - sync objects: a fence is a number; waiting for one waits for the GPU to
//     finish everything queued (the graphics layer waits only when it is about
//     to reuse memory the GPU may still read).
//   - base vertex: vitaGL's glDrawElementsBaseVertex is not used (the Vita
//     path of the graphics layer writes absolute indices), so the stand-ins
//     draw with plain glDrawElements; a multi-draw is a loop of them.
//   - glBufferStorage: an ordinary buffer. vitaGL maps a buffer as a pointer
//     straight into its memory, which stays valid: what a persistent mapping is.
//   - the graphics layer's GL 3.3-only calls that have no Vita counterpart
//     (integer attributes, logic ops, a constant blend colour, fragment output
//     names) do nothing; its Vita path avoids needing them.
//
// SMS_VITA_NULL_GL=1 (env.txt) uses the null renderer (null_gl.cpp) instead:
// nothing is drawn, for measuring the CPU alone.
#include <vitaGL.h>
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" SceGxmContext* gxm_context; // vitaGL's (gxm.c)
extern "C" void* sms_vita_null_gl_get_proc(const char* name);

namespace {

bool g_null;
bool g_ready;

// ---------------------------------------------------------------- sync objects
// Fences count up; g_done is the newest one known to have passed.
const GLenum kAlreadySignaled = 0x911A, kConditionSatisfied = 0x911C; // GL 3.2
uint32_t g_fence, g_done;

void* fenceSync(GLenum, GLbitfield)
{
	return (void*)(uintptr_t)++g_fence;
}

GLenum clientWaitSync(void* sync, GLbitfield, uint64_t)
{
	const uint32_t f = (uint32_t)(uintptr_t)sync;
	if (f > g_done) {
		glFinish(); // ends the scene being recorded
		sceGxmFinish(gxm_context);
		g_done = g_fence;
		return kConditionSatisfied;
	}
	return kAlreadySignaled;
}

void deleteSync(void*) {}

// ---------------------------------------------------------------- draws
void drawElementsBaseVertex(GLenum mode, GLsizei count, GLenum type, const void* indices, GLint base)
{
	if (base != 0) {
		static bool told;
		if (!told) {
			told = true;
			fprintf(stderr, "[vita] GL: a draw with a base vertex (%d); drawn without it\n", (int)base);
		}
	}
	glDrawElements(mode, count, type, indices);
}

void multiDrawElementsBaseVertex(GLenum mode, const GLsizei* count, GLenum type, const void* const* indices,
                                 GLsizei n, const GLint* base)
{
	for (GLsizei i = 0; i < n; i++)
		drawElementsBaseVertex(mode, count[i], type, indices[i], base ? base[i] : 0);
}

// ---------------------------------------------------------------- buffers
void bufferStorage(GLenum target, GLsizeiptr size, const void* data, GLbitfield)
{
	glBufferData(target, size, data, GL_DYNAMIC_DRAW);
}

// ---------------------------------------------------------------- no counterpart
void bindFragDataLocation(GLuint, GLuint, const GLchar*) {}
void blendColor(GLfloat, GLfloat, GLfloat, GLfloat) {}
void logicOp(GLenum) {}
void vertexAttribI4ui(GLuint, GLuint, GLuint, GLuint, GLuint) {}
void vertexAttribIPointer(GLuint, GLint, GLenum, GLsizei, const void*) {}
void compressedTexSubImage2D(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLsizei, const void*) {}
void renderbufferStorageMultisample(GLenum target, GLsizei, GLenum format, GLsizei w, GLsizei h)
{
	glRenderbufferStorage(target, format, w, h);
}

// Capabilities vitaGL does not have (clip distances, depth clamping, logic
// ops) are left alone rather than raising errors on every draw.
bool unsupportedCap(GLenum cap)
{
	return cap == 0x3000 /* GL_CLIP_DISTANCE0 */ || cap == 0x3001 || cap == 0x864F /* GL_DEPTH_CLAMP */ ||
	       cap == 0x0BF2 /* GL_COLOR_LOGIC_OP */ || cap == 0x8642 /* GL_PROGRAM_POINT_SIZE */ ||
	       cap == 0x8DB9 /* GL_FRAMEBUFFER_SRGB */;
}
void enable(GLenum cap)
{
	if (!unsupportedCap(cap))
		glEnable(cap);
}
void disable(GLenum cap)
{
	if (!unsupportedCap(cap))
		glDisable(cap);
}

// The graphics layer's Vita shaders are written in Cg (gx_shader.cpp), which
// vitaGL compiles as it is (its GLSL path would translate them first).
GLuint createShader(GLenum type)
{
	return glCreateShader(type == GL_VERTEX_SHADER ? GL_CG_VERTEX_SHADER_EXT
	                      : type == GL_FRAGMENT_SHADER ? GL_CG_FRAGMENT_SHADER_EXT
	                                                   : type);
}

// Program binaries and parallel compiles: vitaGL keeps its own shader cache
// (ux0:data/sms/shader_cache), so the graphics layer's is left off.
struct Entry {
	const char* name;
	void* fn;
};
const Entry kOwn[] = {
	{"glFenceSync", (void*)&fenceSync},
	{"glClientWaitSync", (void*)&clientWaitSync},
	{"glDeleteSync", (void*)&deleteSync},
	{"glDrawElementsBaseVertex", (void*)&drawElementsBaseVertex},
	{"glMultiDrawElementsBaseVertex", (void*)&multiDrawElementsBaseVertex},
	{"glBufferStorage", (void*)&bufferStorage},
	{"glBindFragDataLocation", (void*)&bindFragDataLocation},
	{"glBlendColor", (void*)&blendColor},
	{"glLogicOp", (void*)&logicOp},
	{"glVertexAttribI4ui", (void*)&vertexAttribI4ui},
	{"glVertexAttribIPointer", (void*)&vertexAttribIPointer},
	{"glCompressedTexSubImage2D", (void*)&compressedTexSubImage2D},
	{"glRenderbufferStorageMultisample", (void*)&renderbufferStorageMultisample},
	{"glCreateShader", (void*)&createShader},
	{"glEnable", (void*)&enable},
	{"glDisable", (void*)&disable},
	{"glGetProgramBinary", nullptr},
	{"glProgramBinary", nullptr},
	{"glProgramParameteri", nullptr},
	{"glMaxShaderCompilerThreadsKHR", nullptr},
};

} // namespace

// Sets up vitaGL (once). Returns 0 with SMS_VITA_NULL_GL=1 or when vitaGL
// could not start (then the null renderer is used).
extern "C" int sms_vita_gl_init(void)
{
	static bool tried;
	if (tried)
		return g_ready;
	tried = true;
	const char* e = getenv("SMS_VITA_NULL_GL");
	g_null = e && *e && strcmp(e, "0") != 0;
	if (g_null) {
		fprintf(stderr, "[vita] GL: null renderer (SMS_VITA_NULL_GL): nothing is drawn\n");
		return 0;
	}
	// The system's shader compiler, which homebrew cannot ship: extracted
	// from the firmware by ShaRKBR33D (vitaShaRK loads it from either place).
	SceIoStat st;
	if (sceIoGetstat("ur0:data/libshacccg.suprx", &st) < 0 && sceIoGetstat("ur0:data/external/libshacccg.suprx", &st) < 0)
		fprintf(stderr, "[vita] GL: ur0:data/libshacccg.suprx is missing: shaders cannot be compiled (nothing will "
		                "be drawn). Install it with ShaRKBR33D.\n");
	vglSetShaderCachePath("ux0:data/sms/shader_cache");
	// The shader compiler: fast maths; full precision (the TEV's colour
	// arithmetic is in 0..255 steps).
	vglSetupRuntimeShaderCompiler(SHARK_OPT_FAST, GL_TRUE, GL_FALSE, GL_FALSE);
	// Everything the game's own heap (newlib) left, less 32 MiB for threads
	// and the system. (Its result says whether the resolution had to be
	// lowered, not whether it started.)
	if (vglInitExtended(0, 960, 544, 32 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE))
		fprintf(stderr, "[vita] GL: vitaGL lowered the screen resolution\n");
	// No waiting for the screen's refresh: the game paces itself.
	vglWaitVblankStart(GL_FALSE);
	fprintf(stderr, "[vita] GL: vitaGL ready (%u KiB of GPU memory free)\n",
	        (unsigned)(vglMemFree(VGL_MEM_ALL) / 1024));
	g_ready = true;
	return 1;
}

extern "C" void* sms_vita_gl_get_proc(const char* name)
{
	if (!sms_vita_gl_init())
		return sms_vita_null_gl_get_proc(name);
	for (const Entry& e : kOwn)
		if (!strcmp(e.name, name))
			return e.fn;
	return vglGetProcAddress(name);
}

extern "C" int sms_vita_gl_active(void) { return g_ready; }

// Shows the frame drawn into the default framebuffer.
extern "C" void sms_vita_gl_swap(void)
{
	if (g_ready)
		vglSwapBuffers(GL_FALSE);
}
