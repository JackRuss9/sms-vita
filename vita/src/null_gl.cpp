// A "null" OpenGL (SMS_VITA_NULL_GL=1) for measuring the CPU alone: every entry point the
// graphics layer (sms-port platform/gx) asks for exists and accepts its call,
// but nothing is drawn. The game, the GX command processing (display lists,
// vertex loading, texture decoding, shader generation) and the sound all run
// as they will with a real renderer, so the frame rate this build reaches is
// the ceiling the Vita's CPU allows, before any GPU work.
//
// The graphics layer gets these through GXPC_Init (gx_platform.cpp's
// GXPC_InitAuto on __vita__), as it gets a desktop driver's from SDL.
#include <GL/glcorearb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <vector>

namespace {

GLuint g_nextName = 1;
GLuint g_boundBuffer[16]; // by target slot (slotOf)
std::map<GLuint, std::vector<uint8_t>> g_mapped; // scratch memory per buffer

int slotOf(GLenum target)
{
	switch (target) {
	case GL_ARRAY_BUFFER: return 0;
	case GL_ELEMENT_ARRAY_BUFFER: return 1;
	case GL_UNIFORM_BUFFER: return 2;
	case GL_PIXEL_PACK_BUFFER: return 3;
	case GL_PIXEL_UNPACK_BUFFER: return 4;
	case GL_COPY_READ_BUFFER: return 5;
	case GL_COPY_WRITE_BUFFER: return 6;
	default: return 7;
	}
}

// Anything not listed below: accepts its arguments, returns zero.
template <typename F> struct Zero;
template <typename R, typename... A> struct Zero<R(APIENTRYP)(A...)> {
	static R APIENTRY call(A...) { return R(); }
};
template <typename... A> struct Zero<void(APIENTRYP)(A...)> {
	static void APIENTRY call(A...) {}
};

void APIENTRY genNames(GLsizei n, GLuint* names)
{
	for (GLsizei i = 0; i < n; i++)
		names[i] = g_nextName++;
}
GLuint APIENTRY createName(void) { return g_nextName++; }
GLuint APIENTRY createShader(GLenum) { return g_nextName++; }

const GLubyte* APIENTRY getString(GLenum name)
{
	switch (name) {
	case GL_VENDOR: return (const GLubyte*)"sms-vita";
	case GL_RENDERER: return (const GLubyte*)"null renderer (no drawing)";
	case GL_VERSION: return (const GLubyte*)"3.3 null";
	case GL_SHADING_LANGUAGE_VERSION: return (const GLubyte*)"3.30";
	default: return (const GLubyte*)"";
	}
}
const GLubyte* APIENTRY getStringi(GLenum, GLuint) { return (const GLubyte*)""; }

void APIENTRY getIntegerv(GLenum name, GLint* v)
{
	switch (name) {
	case GL_MAJOR_VERSION: *v = 3; break;
	case GL_MINOR_VERSION: *v = 3; break;
	case GL_NUM_EXTENSIONS: *v = 0; break;
	case GL_MAX_TEXTURE_SIZE: *v = 4096; break;
	case GL_MAX_RENDERBUFFER_SIZE: *v = 4096; break;
	case GL_MAX_SAMPLES: *v = 4; break;
	case GL_MAX_TEXTURE_IMAGE_UNITS: *v = 16; break;
	case GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS: *v = 32; break;
	case GL_MAX_VERTEX_ATTRIBS: *v = 16; break;
	case GL_MAX_UNIFORM_BLOCK_SIZE: *v = 65536; break;
	case GL_MAX_UNIFORM_BUFFER_BINDINGS: *v = 36; break;
	case GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT: *v = 256; break;
	case GL_MAX_VIEWPORT_DIMS: v[0] = v[1] = 4096; break;
	case GL_VIEWPORT:
	case GL_SCISSOR_BOX: v[0] = v[1] = 0; v[2] = 640; v[3] = 528; break;
	default: *v = 0; break;
	}
}

void APIENTRY getShaderiv(GLuint, GLenum name, GLint* v)
{
	*v = name == GL_COMPILE_STATUS ? GL_TRUE : 0;
}
void APIENTRY getProgramiv(GLuint, GLenum name, GLint* v)
{
	*v = (name == GL_LINK_STATUS || name == GL_VALIDATE_STATUS) ? GL_TRUE : 0;
}
void APIENTRY getInfoLog(GLuint, GLsizei size, GLsizei* length, GLchar* log)
{
	if (length)
		*length = 0;
	if (log && size > 0)
		log[0] = 0;
}
GLint APIENTRY getUniformLocation(GLuint, const GLchar*) { return 0; }
GLenum APIENTRY checkFramebufferStatus(GLenum) { return GL_FRAMEBUFFER_COMPLETE; }

void APIENTRY bindBuffer(GLenum target, GLuint buffer) { g_boundBuffer[slotOf(target)] = buffer; }
void APIENTRY bindBufferBase(GLenum target, GLuint, GLuint buffer) { g_boundBuffer[slotOf(target)] = buffer; }
void APIENTRY bindBufferRange(GLenum target, GLuint, GLuint buffer, GLintptr, GLsizeiptr)
{
	g_boundBuffer[slotOf(target)] = buffer;
}
// Mapped buffers get scratch memory to write into, which is then dropped. Only
// as much as one mapping writes: the graphics layer streams vertices through a
// 192 MiB buffer (a ring and a display-list arena), and memory for every
// offset in it would not fit in the Vita's.
void* APIENTRY mapBufferRange(GLenum target, GLintptr, GLsizeiptr length, GLbitfield)
{
	std::vector<uint8_t>& scratch = g_mapped[g_boundBuffer[slotOf(target)]];
	if (scratch.size() < (size_t)length)
		scratch.resize((size_t)length);
	return scratch.data();
}
GLboolean APIENTRY unmapBuffer(GLenum) { return GL_TRUE; }
void APIENTRY deleteBuffers(GLsizei n, const GLuint* names)
{
	for (GLsizei i = 0; i < n; i++)
		g_mapped.erase(names[i]);
}

GLsync APIENTRY fenceSync(GLenum, GLbitfield) { return (GLsync)(uintptr_t)1; }
GLenum APIENTRY clientWaitSync(GLsync, GLbitfield, GLuint64) { return GL_ALREADY_SIGNALED; }

void APIENTRY getQueryObjectuiv(GLuint, GLenum name, GLuint* v)
{
	*v = name == GL_QUERY_RESULT_AVAILABLE ? GL_TRUE : 0;
}

// Reads come back as zeros (unless they go into a pixel-pack buffer).
void APIENTRY readPixels(GLint, GLint, GLsizei w, GLsizei h, GLenum format, GLenum type, void* pixels)
{
	if (g_boundBuffer[slotOf(GL_PIXEL_PACK_BUFFER)] || !pixels || w <= 0 || h <= 0)
		return;
	size_t components = format == GL_RGBA || format == GL_BGRA || format == GL_RGBA_INTEGER ? 4
	                    : format == GL_RGB                                                   ? 3
	                    : format == GL_RG                                                    ? 2
	                                                                                         : 1;
	size_t bytes = type == GL_UNSIGNED_BYTE || type == GL_BYTE                   ? 1
	               : type == GL_UNSIGNED_SHORT || type == GL_SHORT || type == GL_HALF_FLOAT ? 2
	                                                                                        : 4;
	if (type == GL_UNSIGNED_INT_24_8 || type == GL_UNSIGNED_INT_8_8_8_8 || type == GL_UNSIGNED_INT_8_8_8_8_REV)
		components = 1, bytes = 4;
	memset(pixels, 0, (size_t)w * (size_t)h * components * bytes);
}

struct Entry {
	const char* name;
	void* fn;
};

#define ZERO(type, name) {#name, (void*)&Zero<type>::call},
const Entry kZero[] = {
#include "null_gl_list.inc"
};
#undef ZERO

const Entry kSpecial[] = {
	{"glGenBuffers", (void*)&genNames},
	{"glGenVertexArrays", (void*)&genNames},
	{"glGenTextures", (void*)&genNames},
	{"glGenFramebuffers", (void*)&genNames},
	{"glGenQueries", (void*)&genNames},
	{"glGenRenderbuffers", (void*)&genNames},
	{"glGenSamplers", (void*)&genNames},
	{"glCreateProgram", (void*)&createName},
	{"glCreateShader", (void*)&createShader},
	{"glGetString", (void*)&getString},
	{"glGetStringi", (void*)&getStringi},
	{"glGetIntegerv", (void*)&getIntegerv},
	{"glGetShaderiv", (void*)&getShaderiv},
	{"glGetProgramiv", (void*)&getProgramiv},
	{"glGetShaderInfoLog", (void*)&getInfoLog},
	{"glGetProgramInfoLog", (void*)&getInfoLog},
	{"glGetUniformLocation", (void*)&getUniformLocation},
	{"glCheckFramebufferStatus", (void*)&checkFramebufferStatus},
	{"glBindBuffer", (void*)&bindBuffer},
	{"glBindBufferBase", (void*)&bindBufferBase},
	{"glBindBufferRange", (void*)&bindBufferRange},
	{"glMapBufferRange", (void*)&mapBufferRange},
	{"glUnmapBuffer", (void*)&unmapBuffer},
	{"glDeleteBuffers", (void*)&deleteBuffers},
	{"glFenceSync", (void*)&fenceSync},
	{"glClientWaitSync", (void*)&clientWaitSync},
	{"glGetQueryObjectuiv", (void*)&getQueryObjectuiv},
	{"glReadPixels", (void*)&readPixels},
};

} // namespace

// The get-proc function for the null renderer (vita_gl.cpp hands it to
// GXPC_Init with SMS_VITA_NULL_GL=1). Optional entry points newer than GL 3.3
// (glBufferStorage, program binaries, ...) are reported missing, so the
// graphics layer takes its plain GL 3.3 paths.
extern "C" void* sms_vita_null_gl_get_proc(const char* name)
{
	for (const Entry& e : kSpecial)
		if (!strcmp(e.name, name))
			return e.fn;
	for (const Entry& e : kZero)
		if (!strcmp(e.name, name))
			return e.fn;
	return NULL;
}
