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
#include <atomic>
namespace gx { extern std::atomic<const char*> g_hangSpot; }  // sms-port gx_render.cpp (the hang report)
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <set>

extern "C" SceGxmContext* gxm_context; // vitaGL's (gxm.c)
extern "C" void* sms_vita_null_gl_get_proc(const char* name);
extern "C" int sms_vita_gpu_buffers;  // vita_menu.cpp
extern "C" int sms_vita_gpu_scenes;   // vita_menu.cpp
extern "C" int sms_vita_direct_draw;  // vita_menu.cpp: DIRECT DRAW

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
	// DIRECT DRAW: a range drawn up to "any index", so vitaGL does not scan
	// the indices for the highest one (the vertices are all in one buffer).
	if (sms_vita_direct_draw)
		glDrawRangeElements(mode, 0, 0xFFFFFFFEu, count, type, indices);
	else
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

// A shader that did not compile has no GPU program, and vitaGL would crash
// attaching or linking it: such programs are never linked and report a failed
// link (the graphics layer then skips their draws).
std::set<GLuint> g_badPrograms;

void attachShader(GLuint prog, GLuint sh)
{
	GLint ok = 0;
	glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		g_badPrograms.insert(prog);
		return;
	}
	glAttachShader(prog, sh);
}
void linkProgram(GLuint prog)
{
	if (!g_badPrograms.count(prog))
		glLinkProgram(prog);
}
void getProgramiv(GLuint prog, GLenum name, GLint* v)
{
	if (g_badPrograms.count(prog) && name == GL_LINK_STATUS) {
		*v = GL_FALSE;
		return;
	}
	glGetProgramiv(prog, name, v);
}
void getProgramInfoLog(GLuint prog, GLsizei size, GLsizei* len, GLchar* log)
{
	if (g_badPrograms.count(prog)) {
		snprintf(log, size, "a shader did not compile");
		if (len)
			*len = (GLsizei)strlen(log);
		return;
	}
	glGetProgramInfoLog(prog, size, len, log);
}
void deleteProgram(GLuint prog)
{
	// vitaGL's delete expects both shaders attached: a bad program keeps its slot
	if (!g_badPrograms.count(prog))
		glDeleteProgram(prog);
}
void useProgram(GLuint prog)
{
	glUseProgram(g_badPrograms.count(prog) ? 0 : prog);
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
	{"glAttachShader", (void*)&attachShader},
	{"glLinkProgram", (void*)&linkProgram},
	{"glGetProgramiv", (void*)&getProgramiv},
	{"glGetProgramInfoLog", (void*)&getProgramInfoLog},
	{"glDeleteProgram", (void*)&deleteProgram},
	{"glUseProgram", (void*)&useProgram},
	{"glEnable", (void*)&enable},
	{"glDisable", (void*)&disable},
	{"glGetProgramBinary", nullptr},
	{"glProgramBinary", nullptr},
	{"glProgramParameteri", nullptr},
	{"glMaxShaderCompilerThreadsKHR", nullptr},
};

// SMS_VITA_SHADER_PROBE=1: compiles a few small Cg shaders, each using one
// feature the generated ones rely on, and logs which the compiler takes.
void probeCompiler()
{
	static const struct {
		const char* what;
		GLenum type;
		const char* src;
	} kProbes[] = {
		{"vertex: minimal", GL_CG_VERTEX_SHADER_EXT,
		 "void main(float3 a_pos, out float4 gl_Position : POSITION) { gl_Position = float4(a_pos, 1.0); }"},
		{"vertex: uniform array, dynamic index", GL_CG_VERTEX_SHADER_EXT,
		 "uniform float4 xf[200];\nvoid main(float3 a_pos, float4 a_mtx0, out float4 gl_Position : POSITION) {\n"
		 "  int pm = int(a_mtx0.x + 0.5); float4 p = float4(a_pos, 1.0);\n"
		 "  gl_Position = float4(dot(xf[pm], p), dot(xf[pm + 1], p), dot(xf[pm + 2], p), 1.0); }"},
		{"vertex: block : BUFFER[0]", GL_CG_VERTEX_SHADER_EXT,
		 "uniform XFBlock { float4 xf[200]; } : BUFFER[0];\nvoid main(float3 a_pos, float4 a_mtx0, out float4 gl_Position : POSITION) {\n"
		 "  int pm = int(a_mtx0.x + 0.5); float4 p = float4(a_pos, 1.0);\n"
		 "  gl_Position = float4(dot(xf[pm], p), dot(xf[pm + 1], p), dot(xf[pm + 2], p), 1.0); }"},
		{"vertex: array : BUFFER[0]", GL_CG_VERTEX_SHADER_EXT,
		 "uniform float4 xf[200] : BUFFER[0];\nvoid main(float3 a_pos, float4 a_mtx0, out float4 gl_Position : POSITION) {\n"
		 "  int pm = int(a_mtx0.x + 0.5); float4 p = float4(a_pos, 1.0);\n"
		 "  gl_Position = float4(dot(xf[pm], p), dot(xf[pm + 1], p), dot(xf[pm + 2], p), 1.0); }"},
		{"vertex: struct : BUFFER[0]", GL_CG_VERTEX_SHADER_EXT,
		 "struct XF { float4 xf[200]; };\nuniform XF xfb : BUFFER[0];\nvoid main(float3 a_pos, float4 a_mtx0, out float4 gl_Position : POSITION) {\n"
		 "  int pm = int(a_mtx0.x + 0.5); float4 p = float4(a_pos, 1.0);\n"
		 "  gl_Position = float4(dot(xfb.xf[pm], p), dot(xfb.xf[pm + 1], p), dot(xfb.xf[pm + 2], p), 1.0); }"},
		{"vertex: outputs COLOR0 TEXCOORD8", GL_CG_VERTEX_SHADER_EXT,
		 "void main(float3 a_pos, float4 a_clr0, out float4 gl_Position : POSITION, out float4 v_c0 : COLOR0,\n"
		 "  out float3 v_tc0 : TEXCOORD0, out float2 v_z : TEXCOORD8) {\n"
		 "  gl_Position = float4(a_pos, 1.0); v_c0 = a_clr0; v_tc0 = a_pos; v_z = a_pos.xy; }"},
		{"fragment: minimal", GL_CG_FRAGMENT_SHADER_EXT, "float4 main() : COLOR { return float4(1.0, 0.0, 0.0, 1.0); }"},
		{"fragment: overloads, discard, ternaries", GL_CG_FRAGMENT_SHADER_EXT,
		 "float3 wrap256(float3 v) { return v - 256.0 * floor(v * (1.0 / 256.0)); }\n"
		 "float wrap256(float v) { return v - 256.0 * floor(v * (1.0 / 256.0)); }\n"
		 "uniform float4 u_tevreg[4];\nuniform float2 u_alpharef;\nuniform sampler2D u_tex0;\n"
		 "float4 main(float4 v_c0 : COLOR0, float3 v_tc0 : TEXCOORD0, float2 v_z : TEXCOORD8) : COLOR {\n"
		 "  float4 tex = floor(saturate(tex2D(u_tex0, v_tc0.xy / (v_tc0.z == 0.0 ? 1.0 : v_tc0.z))) * 255.0 + 0.5).rgba;\n"
		 "  float3 r = clamp(wrap256(tex.rgb) + u_tevreg[0].rgb, 0.0, 255.0);\n"
		 "  float a = wrap256(tex.a) > u_alpharef.x ? 1.0 : 0.0;\n"
		 "  if (!(a > 0.5 && true)) discard;\n"
		 "  return float4(lerp(r / 255.0, v_c0.rgb, saturate(v_z.x / v_z.y)), a); }"},
	};
	for (const auto& p : kProbes) {
		GLuint sh = glCreateShader(p.type);
		const char* src = p.src;
		glShaderSource(sh, 1, &src, NULL);
		glCompileShader(sh);
		GLint ok = 0;
		glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
		char log[1024] = "";
		if (!ok)
			glGetShaderInfoLog(sh, sizeof log, NULL, log);
		fprintf(stderr, "[vita] shader probe: %-40s %s %s\n", p.what, ok ? "ok" : "FAILED", log);
		glDeleteShader(sh);
	}
}

// SMS_VITA_SHADER_PROBE=1 also: which row of a float4 array a vertex shader
// reads for a computed index, drawn into a 4x1 target and read back. Row r
// of the array holds r/255, so a pixel's red * 255 is the row that was read.
// Indices 0, 1, 5 and 33, for the array in a uniform buffer (as the
// generated shaders keep the XF block) and as a default uniform array, the
// index from a uniform and from a vertex attribute.
void probeIndexing()
{
	static const char* kFs = "float4 main(float4 c : COLOR0) : COLOR { return c; }";
	static const struct {
		const char* what;
		bool buffer, attr;
		const char* vs;
	} kTests[] = {
		// controls: a constant (7), the index itself from the uniform and
		// from the attribute, literal indices
		{"control: constant 7", true, false,
		 "uniform float4 xf[64] : BUFFER[0];\nuniform float u_i;\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  c = float4(7.0 / 255.0, 0.0, 0.0, 1.0); o = float4(a_pos, 0.0, 1.0); }"},
		{"control: uniform index value", true, false,
		 "uniform float u_i;\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  c = float4(u_i / 255.0, 0.0, 0.0, 1.0); o = float4(a_pos, 0.0, 1.0); }"},
		{"control: attribute index value", true, true,
		 "void main(float2 a_pos, float4 a_i, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  c = float4(a_i.x / 255.0, 0.0, 0.0, 1.0); o = float4(a_pos, 0.0, 1.0); }"},
		{"control: buffer, literal 5", true, false,
		 "uniform float4 xf[64] : BUFFER[0];\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  c = xf[5]; o = float4(a_pos, 0.0, 1.0); }"},
		{"control: default uniform, literal 5", false, false,
		 "uniform float4 xd[64];\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  c = xd[5]; o = float4(a_pos, 0.0, 1.0); }"},
		{"buffer, uniform index", true, false,
		 "uniform float4 xf[64] : BUFFER[0];\nuniform float u_i;\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  int i = int(u_i + 0.5); c = xf[i]; o = float4(a_pos, 0.0, 1.0); }"},
		{"buffer, attribute index", true, true,
		 "uniform float4 xf[64] : BUFFER[0];\n"
		 "void main(float2 a_pos, float4 a_i, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  int i = int(a_i.x + 0.5); c = xf[i]; o = float4(a_pos, 0.0, 1.0); }"},
		{"buffer, uniform index x4", true, false,
		 "uniform float4 xf[64] : BUFFER[0];\nuniform float u_i;\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  int i = int(u_i + 0.5); c = xf[i * 4]; o = float4(a_pos, 0.0, 1.0); }"},
		{"default uniform, uniform index", false, false,
		 "uniform float4 xd[64];\nuniform float u_i;\n"
		 "void main(float2 a_pos, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  int i = int(u_i + 0.5); c = xd[i]; o = float4(a_pos, 0.0, 1.0); }"},
		{"default uniform, attribute index", false, true,
		 "uniform float4 xd[64];\n"
		 "void main(float2 a_pos, float4 a_i, out float4 o : POSITION, out float4 c : COLOR0) {\n"
		 "  int i = int(a_i.x + 0.5); c = xd[i]; o = float4(a_pos, 0.0, 1.0); }"},
	};
	static const int kIdx[4] = {0, 1, 5, 33};
	static float rows[64 * 4];
	for (int r = 0; r < 64; r++)
		for (int c = 0; c < 4; c++)
			rows[r * 4 + c] = c == 3 ? 1.0f : float(r) / 255.0f;

	GLuint tex, fbo, ubo, vbo;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);  // (a 4x1 target drew nothing)
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	glGenBuffers(1, &ubo);
	glBindBuffer(GL_UNIFORM_BUFFER, ubo);
	glBufferData(GL_UNIFORM_BUFFER, sizeof rows, rows, GL_STATIC_DRAW);
	glBindBufferBase(GL_UNIFORM_BUFFER, 0, ubo);
	static const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof quad, quad, GL_STATIC_DRAW);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);

	for (const auto& t : kTests) {
		GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
		glShaderSource(vs, 1, &t.vs, NULL);
		glShaderSource(fs, 1, &kFs, NULL);
		glCompileShader(vs);
		glCompileShader(fs);
		GLint okv = 0, okf = 0;
		glGetShaderiv(vs, GL_COMPILE_STATUS, &okv);
		glGetShaderiv(fs, GL_COMPILE_STATUS, &okf);
		if (!okv || !okf) {
			fprintf(stderr, "[vita] index probe: %-36s did not compile\n", t.what);
			continue;
		}
		GLuint p = glCreateProgram();
		glAttachShader(p, vs);
		glAttachShader(p, fs);
		glBindAttribLocation(p, 0, "a_pos");
		if (t.attr)
			glBindAttribLocation(p, 1, "a_i");
		glLinkProgram(p);
		glUseProgram(p);
		if (!t.buffer)
			glUniform4fv(glGetUniformLocation(p, "xd"), 64, rows);
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, ubo);
		GLint ui = glGetUniformLocation(p, "u_i");
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
		for (int k = 0; k < 4; k++) {
			glViewport(k * 16, 0, 16, 16);
			if (t.attr)
				glVertexAttrib4f(1, float(kIdx[k]), 0.0f, 0.0f, 0.0f);
			else
				glUniform1f(ui, float(kIdx[k]));
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		}
		static uint8_t img[64 * 64 * 4];
		memset(img, 0xEE, sizeof img);
		glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, img);
		unsigned v[4];
		for (int k = 0; k < 4; k++) {  // a pixel inside each square, whichever way up the rows are
			unsigned a = img[(8 * 64 + k * 16 + 8) * 4], b = img[(56 * 64 + k * 16 + 8) * 4];
			v[k] = a != 0xEE && a != 0 ? a : b;
		}
		fprintf(stderr, "[vita] index probe: %-36s index 0,1,5,33 gave %u,%u,%u,%u\n", t.what, v[0], v[1], v[2],
		        v[3]);
		glUseProgram(0);
		glDeleteProgram(p);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &tex);
}

} // namespace

// Sets up vitaGL (once). Returns 0 with SMS_VITA_NULL_GL=1 or when vitaGL
// could not start (then the null renderer is used).
// vitaGL is up (RESOLUTION AUTO starts the GPU timer once it is)
extern "C" int sms_vita_gl_ready(void) { return g_ready; }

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
	// SMS_VITA_CACHED_MEM=1: the memory the CPU writes for the GPU (vertex
	// and uniform data, the stream ring) is cached. Uncached, the CPU's writes
	// to it are slow (about 2 MB a frame); whether the GPU then always sees
	// them is what the test is for.
	{
		const char* cm = getenv("SMS_VITA_CACHED_MEM");
		if (cm && *cm && strcmp(cm, "0") != 0) {
			vglUseCachedMem(GL_TRUE);
			fprintf(stderr, "[vita] GL: cached memory for the GPU's data\n");
		}
	}
	// GPU BUFFERS x2/x4 (testing menu): bigger GXM rings, and a 32 MiB
	// parameter buffer (the default 16 MiB, when full, makes the GPU render
	// the scene in parts and the CPU wait for it).
	if (sms_vita_gpu_buffers == 2 || sms_vita_gpu_buffers == 4) {
		const uint32_t n = (uint32_t)sms_vita_gpu_buffers;
		vglSetVDMBufferSize(n * SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE);
		vglSetVertexBufferSize(n * SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE);
		vglSetFragmentBufferSize(n * SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE);
		vglSetUSSEBufferSize(n * SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE);
		// x2: 32 MiB, x4: 64 MiB (a full parameter buffer makes the GPU render
		// the scene in parts, whatever the resolution)
		vglSetParamBufferSize(n * 16 * 1024 * 1024);
		fprintf(stderr, "[vita] GL: GPU buffers x%u (parameter buffer %u MiB)\n", n, n * 16);
	}
	// GPU SCENES (testing menu, next start): scenes per frame each texture
	// render target may have in flight. vitaGL's default, 1, made every scene
	// after an EFB copy (the EFB is drawn again in a new scene on the same
	// render target) wait in sceGxmEndScene until the GPU had finished the one
	// before: the render thread waited for the main scene (~13 ms a frame at
	// the statue). 8 is GXM's most.
	vglSetupRenderTargetScenesNum(1, (uint8_t)sms_vita_gpu_scenes);
	fprintf(stderr, "[vita] GL: %d scenes per frame per texture render target\n", sms_vita_gpu_scenes);
	// SMS_GX_ZONES=1 (measurement runs): the GPU's busy time per frame too
	// (vita/vitagl-patches/0009, a thread polling the scenes' fences).
	// RESOLUTION AUTO no longer needs it (it reads the swap's wait).
	const bool gpuTimer = getenv("SMS_GX_ZONES") && getenv("SMS_GX_ZONES")[0] == '1';
	if (vglInitExtended(0, 960, 544, 32 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE))
		fprintf(stderr, "[vita] GL: vitaGL lowered the screen resolution\n");
	// No waiting for the screen's refresh: the game paces itself.
	vglWaitVblankStart(GL_FALSE);
	fprintf(stderr, "[vita] GL: vitaGL ready (%u KiB of GPU memory free)\n",
	        (unsigned)(vglMemFree(VGL_MEM_ALL) / 1024));
	g_ready = true;
	if (gpuTimer)
		vglSmsGpuTimer(1);
	const char* probe = getenv("SMS_VITA_SHADER_PROBE");
	if (probe && *probe && strcmp(probe, "0") != 0)
	{
		probeCompiler();
		probeIndexing();
	}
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
// The memory of the bound 2D texture (sms-port gx_render.cpp: the goop's
// copy write-backs read it without waiting for the GPU).
extern "C" void* sms_vita_bound_tex_data(void) { return vglGetTexDataPointer(GL_TEXTURE_2D); }

// Shows the frame drawn into the default framebuffer.
extern "C" int sms_vita_gx_debug;  // vita_pad.cpp

// The debug view's number as that many small squares in the top-left corner.
static void drawDebugMark(int n)
{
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
	glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
	for (int i = 0; i < n; i++) {
		glScissor(12 + i * 24, 544 - 28, 16, 16);
		glClear(GL_COLOR_BUFFER_BIT);
	}
	glClearColor(cc[0], cc[1], cc[2], cc[3]);
	glScissor(box[0], box[1], box[2], box[3]);
	if (!sc)
		glDisable(GL_SCISSOR_TEST);
	glColorMask(cm[0], cm[1], cm[2], cm[3]);
	if (fb)
		glBindFramebuffer(GL_FRAMEBUFFER, fb);
}

// Frames shown per second in the top-left corner ("17.8 FPS"; SMS_VITA_SHOW_FPS=0
// in env.txt hides it) and the internal resolution in the top-right one
// ("87%", SHOW RESOLUTION): seven-segment characters drawn as a few dozen
// scissored clears into the screen, right before the swap (well under 0.1 ms).
extern "C" int sms_vita_show_fps = 0;  // vita_main.cpp (env.txt), the testing menu
extern "C" int sms_vita_show_res = 0;  // the testing menu
extern "C" void sms_vita_menu_draw(void);  // vita_menu.cpp
extern "C" float GXPC_GetScale(void);      // sms-port gx_render.cpp

namespace {
const int kU = 2;                      // the unit, in screen pixels
const int kDW = 4 * kU, kDH = 7 * kU;  // a character's size
const int kGap = 2 * kU;
// segments a-g: a top, b top right, c bottom right, d bottom, e bottom left,
// f top left, g middle
unsigned char segOf(char c)
{
	static const unsigned char kDigit[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
	if (c >= '0' && c <= '9')
		return kDigit[c - '0'];
	if (c == 'F')
		return 0x71;
	if (c == '-')
		return 0x40;
	if (c == 'H')
		return 0x76;
	if (c == 'P')
		return 0x73;
	if (c == 'S')
		return 0x6D;
	return 0;
}
int cellW(char c)
{
	if (c == '.')
		return kU + kGap;
	if (c == ' ')
		return 2 * kU;
	return kDW + kGap;
}
int textW(const char* t)
{
	int w = 0;
	for (; *t; t++)
		w += cellW(*t);
	return w - kGap;
}
void rect(int x, int y, int w, int h)  // y from the top
{
	glScissor(x, 544 - y - h, w, h);
	glClear(GL_COLOR_BUFFER_BIT);
}
// The text on a black box, its top-left corner at (x0, top).
void drawText(int x0, int top, const char* t)
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	rect(x0 - kGap, top - kGap, textW(t) + 2 * kGap, kDH + 2 * kGap);
	glClearColor(1.0f, 1.0f, 0.2f, 1.0f);
	for (int x = x0; *t; x += cellW(*t), t++) {
		const char c = *t;
		const int y = top, mid = y + 3 * kU;
		if (c == '.') {
			rect(x, top + kDH - kU, kU, kU);
			continue;
		}
		if (c == '%') {  // two dots and a stepped slash
			rect(x, y, kU, kU);
			rect(x + kDW - kU, y + kDH - kU, kU, kU);
			for (int i = 0; i < 7; i++)
				rect(x + (kDW - kU) * (6 - i) / 6, y + i * kU, kU, kU);
			continue;
		}
		const unsigned m = segOf(c);
		if (m & 0x01) rect(x, y, kDW, kU);
		if (m & 0x02) rect(x + kDW - kU, y, kU, 4 * kU);
		if (m & 0x04) rect(x + kDW - kU, mid, kU, 4 * kU);
		if (m & 0x08) rect(x, y + kDH - kU, kDW, kU);
		if (m & 0x10) rect(x, mid, kU, 4 * kU);
		if (m & 0x20) rect(x, y, kU, 4 * kU);
		if (m & 0x40) rect(x, mid, kDW, kU);
	}
}
}  // namespace

extern "C" int port_tour_stop, port_tour_stops;  // sms-port port_tour.cpp
extern "C" volatile int GXPC_BgShadersDone, GXPC_BgShadersAll;
static void drawFps()
{
	if (!sms_vita_show_fps && !sms_vita_show_res && !port_tour_stops)
		return;
	static unsigned long long since = 0;
	static unsigned frames = 0, shown = 0;
	const unsigned long long now = sceKernelGetProcessTimeWide();
	if (!since)
		since = now;
	frames++;
	if (now - since >= 1000000) {  // once a second, in tenths of a frame
		shown = (unsigned)((frames * 10000000ULL + (now - since) / 2) / (now - since));
		frames = 0;
		since = now;
	}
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
	char text[24];
	if (sms_vita_show_fps) {
		const unsigned t = shown > 9999 ? 9999 : shown;
		snprintf(text, sizeof text, "%u.%u FPS", t / 10, t % 10);
		drawText(6, 6, text);
		// BACKGROUND SHADERS at work (sms-port gx_shader.cpp): how far, as it takes some of the frame rate shown
		if (const int all = GXPC_BgShadersAll) {
			snprintf(text, sizeof text, "SH %d%%", GXPC_BgShadersDone * 100 / all);
			drawText(6, 30, text);
		}
	}
	if (port_tour_stops) {  // STUDY TOUR: the stop it is at, of how many
		snprintf(text, sizeof text, "S %d-%d", port_tour_stop, port_tour_stops);
		drawText(960 - 6 - textW(text), 30, text);
	}
	if (sms_vita_show_res) {
		const int pct = (int)(GXPC_GetScale() * 100.0f + 0.5f);
		snprintf(text, sizeof text, "%d%%", pct);
		drawText(960 - 6 - textW(text), 6, text);
	}
	glClearColor(cc[0], cc[1], cc[2], cc[3]);
	glScissor(box[0], box[1], box[2], box[3]);
	if (!sc)
		glDisable(GL_SCISSOR_TEST);
	glColorMask(cm[0], cm[1], cm[2], cm[3]);
	if (fb)
		glBindFramebuffer(GL_FRAMEBUFFER, fb);
}

extern "C" unsigned long long sms_vita_prof_now(void);           // vita_perf.cpp
extern "C" void sms_vita_prof_add(int stage, unsigned long long since);

extern "C" void sms_vita_frame_mark(void);                      // vita_perf.cpp
extern "C" void sms_vita_gl_swap(void)
{
	if (!g_ready)
		return;
	if (sms_vita_gx_debug > 0)
		drawDebugMark(sms_vita_gx_debug);
	sms_vita_frame_mark();
	drawFps();
	sms_vita_menu_draw();
	const unsigned long long t0 = sms_vita_prof_now();
	gx::g_hangSpot.store("present: vglSwapBuffers", std::memory_order_relaxed);
	vglSwapBuffers(GL_FALSE);
	gx::g_hangSpot.store("present: after the swap", std::memory_order_relaxed);
	// the menu's DIRECT DRAW, applied between frames (on the drawing thread)
	static int direct = -1;
	if (direct != sms_vita_direct_draw) {
		direct = sms_vita_direct_draw;
		vglSmsSetFast(direct);
	}
	sms_vita_prof_add(12, t0);  // "(swap)" in the perf report
	// Keep the screen bright and the Vita awake while the game shows frames:
	// without buttons pressed (a movie, a cutscene) the system dimmed the
	// screen. Once every 60 frames resets its dim, screen-off and sleep timers.
	static unsigned frames = 0;
	if (frames++ % 60 == 0)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}
