#include "render.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stddef.h>

#define GL_FUNCS(X) \
    X(PFNGLCREATESHADERPROC, CreateShader) \
    X(PFNGLSHADERSOURCEPROC, ShaderSource) \
    X(PFNGLCOMPILESHADERPROC, CompileShader) \
    X(PFNGLGETSHADERIVPROC, GetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) \
    X(PFNGLDELETESHADERPROC, DeleteShader) \
    X(PFNGLCREATEPROGRAMPROC, CreateProgram) \
    X(PFNGLATTACHSHADERPROC, AttachShader) \
    X(PFNGLLINKPROGRAMPROC, LinkProgram) \
    X(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) \
    X(PFNGLDELETEPROGRAMPROC, DeleteProgram) \
    X(PFNGLUSEPROGRAMPROC, UseProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
    X(PFNGLUNIFORM2FPROC, Uniform2f) \
    X(PFNGLUNIFORM1FPROC, Uniform1f) \
    X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) \
    X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
    X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) \
    X(PFNGLGENBUFFERSPROC, GenBuffers) \
    X(PFNGLBINDBUFFERPROC, BindBuffer) \
    X(PFNGLBUFFERDATAPROC, BufferData) \
    X(PFNGLDELETEBUFFERSPROC, DeleteBuffers) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) \
    X(PFNGLVERTEXATTRIBIPOINTERPROC, VertexAttribIPointer) \
    X(PFNGLVERTEXATTRIBDIVISORPROC, VertexAttribDivisor) \
    X(PFNGLDRAWARRAYSINSTANCEDPROC, DrawArraysInstanced) \
    X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
    X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
    X(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) \
    X(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
    X(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus)

#define DECLARE(type, name) static type p##name;
GL_FUNCS(DECLARE)

static GLuint program, texture;
static GLint u_offset, u_view, u_zoom;

static const char *vertex_src =
    "#version 330 core\n"
    "layout(location = 0) in uvec4 block;\n"    // x, y, z, tile
    "layout(location = 1) in vec4 tint;\n"
    "uniform vec2 offset, view;\n"
    "uniform float zoom;\n"
    "out vec2 uv;\n"
    "flat out vec3 colour;\n"
    "void main() {\n"
    "    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n"
    "    vec3 b = vec3(block.xyz);\n"
    "    vec2 p = vec2(8 * (b.x - b.y) - 8, 4 * (b.x + b.y) - 8 * b.z - 8);\n"
    "    p = offset + zoom * (p + 16 * corner);\n"
    "    gl_Position = vec4(p.x * view.x - 1, 1 - p.y * view.y, 0, 1);\n"
    "    uv = (vec2(block.w & 7u, block.w >> 3) + corner) * vec2(1.0 / 8, 1.0 / 3);\n"
    "    colour = tint.rgb * (255.0 / 128);\n"
    "}\n";

static const char *fragment_src =
    "#version 330 core\n"
    "uniform sampler2D tiles;\n"
    "in vec2 uv;\n"
    "flat in vec3 colour;\n"
    "out vec4 frag;\n"
    "void main() {\n"
    "    vec4 t = texture(tiles, uv);\n"
    "    if (t.a < 0.4) discard;\n"
    "    frag = vec4(t.rgb * colour, 1);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = pCreateShader(type);
    pShaderSource(s, 1, &src, NULL);
    pCompileShader(s);
    GLint ok;
    pGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        pGetShaderInfoLog(s, sizeof log, NULL, log);
        SDL_Log("shader: %s", log);
    }
    return s;
}

static bool load_tiles(const char *path)
{
    SDL_Surface *raw = SDL_LoadPNG(path);
    SDL_Surface *img = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(raw);
    if (!img)
        return false;
    if (img->w != 128 || img->h != 48) {
        SDL_DestroySurface(img);
        return SDL_SetError("%s: expected a 128x48 tile sheet", path);
    }

    // Half size level for zoom 0.5. Colours are averaged over the covered
    // texels only, otherwise tiles would get dark outlines.
    Uint8 half[24][64][4];
    for (int y = 0; y < 24; y++)
        for (int x = 0; x < 64; x++) {
            int sum[3] = {0}, n = 0;
            for (int k = 0; k < 4; k++) {
                const Uint8 *p = (Uint8 *)img->pixels + (y * 2 + k / 2) * img->pitch + (x * 2 + k % 2) * 4;
                if (p[3] < 128)
                    continue;
                for (int c = 0; c < 3; c++)
                    sum[c] += p[c];
                n++;
            }
            for (int c = 0; c < 3; c++)
                half[y][x][c] = (Uint8)(n ? sum[c] / n : 0);
            half[y][x][3] = (Uint8)(n * 255 / 4);
        }

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, img->pitch / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 128, 48, 0, GL_RGBA, GL_UNSIGNED_BYTE, img->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 64, 24, 0, GL_RGBA, GL_UNSIGNED_BYTE, half);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    SDL_DestroySurface(img);
    return true;
}

bool render_init(const char *tiles_png)
{
#define LOAD(type, name) \
    if (!(p##name = (type)SDL_GL_GetProcAddress("gl" #name))) \
        return SDL_SetError("missing gl" #name);
    GL_FUNCS(LOAD)

    if (!load_tiles(tiles_png))
        return false;

    GLuint vs = compile(GL_VERTEX_SHADER, vertex_src);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragment_src);
    program = pCreateProgram();
    pAttachShader(program, vs);
    pAttachShader(program, fs);
    pLinkProgram(program);
    pDeleteShader(vs);
    pDeleteShader(fs);
    GLint ok;
    pGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        pGetProgramInfoLog(program, sizeof log, NULL, log);
        return SDL_SetError("link: %s", log);
    }
    u_offset = pGetUniformLocation(program, "offset");
    u_view = pGetUniformLocation(program, "view");
    u_zoom = pGetUniformLocation(program, "zoom");
    return true;
}

void render_quit(void)
{
    pDeleteProgram(program);
    glDeleteTextures(1, &texture);
}

Mesh render_upload(const Instance *inst, int count)
{
    Mesh m;
    pGenVertexArrays(1, &m.vao);
    pGenBuffers(1, &m.vbo);
    pBindVertexArray(m.vao);
    pBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    pBufferData(GL_ARRAY_BUFFER, count * (GLsizeiptr)sizeof *inst, inst, GL_STATIC_DRAW);
    pEnableVertexAttribArray(0);
    pEnableVertexAttribArray(1);
    pVertexAttribIPointer(0, 4, GL_UNSIGNED_BYTE, sizeof *inst, (void *)0);
    pVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof *inst, (void *)offsetof(Instance, tint));
    pVertexAttribDivisor(0, 1);
    pVertexAttribDivisor(1, 1);
    return m;
}

void render_free(Mesh *m)
{
    if (m->vao) {
        pDeleteVertexArrays(1, &m->vao);
        pDeleteBuffers(1, &m->vbo);
    }
    *m = (Mesh){0};
}

void render_begin(int width, int height, float zoom)
{
    glViewport(0, 0, width, height);
    glClearColor(0.10f, 0.16f, 0.30f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindTexture(GL_TEXTURE_2D, texture);
    pUseProgram(program);
    pUniform2f(u_view, 2.0f / (float)width, 2.0f / (float)height);
    pUniform1f(u_zoom, zoom);
}

void render_chunk(Mesh m, int count, float x, float y)
{
    pUniform2f(u_offset, x, y);
    pBindVertexArray(m.vao);
    pDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
}

bool render_offscreen(int width, int height)
{
    GLuint fbo, rb;
    pGenFramebuffers(1, &fbo);
    pGenRenderbuffers(1, &rb);
    pBindFramebuffer(GL_FRAMEBUFFER, fbo);
    pBindRenderbuffer(GL_RENDERBUFFER, rb);
    pRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    pFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
    if (pCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        return SDL_SetError("cannot create a %dx%d render target", width, height);
    return true;
}

void render_finish(void) { glFinish(); }

bool render_save_png(const char *path, int width, int height)
{
    SDL_Surface *s = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    if (!s)
        return false;
    glPixelStorei(GL_PACK_ROW_LENGTH, s->pitch / 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
    bool ok = SDL_FlipSurface(s, SDL_FLIP_VERTICAL) && SDL_SavePNG(s, path);
    SDL_DestroySurface(s);
    return ok;
}
