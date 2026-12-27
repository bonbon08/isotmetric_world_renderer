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
    X(PFNGLUNIFORM3FPROC, Uniform3f) \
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
    X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) \
    X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
    X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
    X(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) \
    X(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
    X(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus)

#define DECLARE(type, name) static type p##name;
GL_FUNCS(DECLARE)

enum { TILE_ROWS = 32, TILE_W = 8 * 16, TILE_H = TILE_ROWS * 16 };

static struct { GLuint program; GLint offset, depth0, view, zoom, light; } block;
static struct { GLuint program, vao, vbo; GLint view, light, alpha; } tri;
static GLuint tiles, atlas;
static int tile_count, screen_w, screen_h;
static int shelf_x, shelf_y, shelf_h;     // atlas packing: next free spot
static float light_r = 1, light_g = 1, light_b = 1;

// A block is drawn as its 16x16 picture. Each pixel gets the depth
// (x + y + z) of the cube surface it shows, so that sprites are covered
// correctly even while they move between two blocks.
static const char *block_vs =
    "#version 330 core\n"
    "layout(location = 0) in uvec4 block;\n"    // x, y, z, tile
    "layout(location = 1) in vec4 tint;\n"
    "uniform vec2 offset, view;\n"
    "uniform vec3 light;\n"
    "uniform float zoom, depth0;\n"
    "out vec2 uv, pixel;\n"
    "flat out vec3 colour;\n"
    "flat out float depth;\n"
    "void main() {\n"
    "    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n"
    "    vec3 b = vec3(block.xyz);\n"
    "    vec2 p = vec2(8 * (b.x - b.y) - 8, 4 * (b.x + b.y) - 8 * b.z - 8);\n"
    "    p = offset + zoom * (p + 16 * corner);\n"
    "    gl_Position = vec4(p.x * view.x - 1, 1 - p.y * view.y, 0, 1);\n"
    "    uv = (vec2(block.w & 7u, block.w >> 3) + corner) * vec2(1.0 / 8, 1.0 / 32);\n"
    "    pixel = corner * 16;\n"
    // The small extra per block lets the block in front win where faces of
    // two blocks lie in the same plane.
    "    depth = (depth0 + b.x + b.y) * 1.004 + b.z * 1.002;\n"
    "    colour = tint.rgb * (255.0 / 128) * light;\n"
    "}\n";

static const char *block_fs =
    "#version 330 core\n"
    "uniform sampler2D tex;\n"
    "in vec2 uv, pixel;\n"
    "flat in vec3 colour;\n"
    "flat in float depth;\n"
    "out vec4 frag;\n"
    "void main() {\n"
    "    vec4 t = texture(tex, uv);\n"
    "    if (t.a < 0.4) discard;\n"
    "    frag = vec4(t.rgb * colour, 1);\n"
    // Follow the line of sight through (x, y, 0) up to the first face, which
    // is at x = 1, y = 1 or z = 1.
    "    vec2 texel = floor(pixel);\n"
    "    float sum = (texel.y - 7.5) / 4, side = min(texel.x, 15 - texel.x);\n"
    "    float z = min(1 - (sum + (7.5 - side) / 8) / 2, 1);\n"
    // Pictures overlap by one row: the lowest pixels belong to the ground the
    // block stands on, so they get the depth of its underside.
    "    if (floor(side / 2) == texel.y - 12) z = 0;\n"
    "    gl_FragDepth = 0.5 - (depth + sum + 3 * z) / 4096;\n"
    "}\n";

static const char *tri_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec3 pos;\n"
    "layout(location = 1) in vec2 texel;\n"
    "layout(location = 2) in vec4 tint;\n"
    "uniform vec2 view;\n"
    "out vec2 uv;\n"
    "out vec4 colour;\n"
    "void main() {\n"
    "    gl_Position = vec4(pos.x * view.x - 1, 1 - pos.y * view.y, -pos.z / 2048, 1);\n"
    "    uv = texel / 2048;\n"                 // ATLAS
    "    colour = tint;\n"
    "}\n";

static const char *tri_fs =
    "#version 330 core\n"
    "uniform sampler2D tex;\n"
    "uniform vec3 light;\n"
    "uniform float alpha;\n"
    "in vec2 uv;\n"
    "in vec4 colour;\n"
    "out vec4 frag;\n"
    "void main() {\n"
    "    vec4 t = texture(tex, uv) * colour;\n"
    "    if (t.a < 0.05) discard;\n"
    "    frag = vec4(t.rgb * light, t.a * alpha);\n"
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

static GLuint link_program(const char *vs_src, const char *fs_src)
{
    GLuint vs = compile(GL_VERTEX_SHADER, vs_src), fs = compile(GL_FRAGMENT_SHADER, fs_src);
    GLuint p = pCreateProgram();
    pAttachShader(p, vs);
    pAttachShader(p, fs);
    pLinkProgram(p);
    pDeleteShader(vs);
    pDeleteShader(fs);
    GLint ok;
    pGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (ok)
        return p;
    char log[1024];
    pGetProgramInfoLog(p, sizeof log, NULL, log);
    SDL_SetError("link: %s", log);
    pDeleteProgram(p);
    return 0;
}

static GLuint empty_texture(int w, int h, int levels)
{
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    void *zero = SDL_calloc((size_t)w * (size_t)h, 4);
    for (int i = 0; i < levels; i++)
        glTexImage2D(GL_TEXTURE_2D, i, GL_RGBA8, w >> i, h >> i, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
    SDL_free(zero);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, levels - 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return t;
}

// Half size picture for zoom 0.5. Colours are averaged over the covered
// texels only, otherwise tiles would get dark outlines.
static void halve(const Uint8 *src, int pitch, Uint8 out[8][8][4])
{
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int sum[3] = {0}, n = 0;
            for (int k = 0; k < 4; k++) {
                const Uint8 *p = src + (y * 2 + k / 2) * pitch + (x * 2 + k % 2) * 4;
                if (p[3] < 128)
                    continue;
                for (int c = 0; c < 3; c++)
                    sum[c] += p[c];
                n++;
            }
            for (int c = 0; c < 3; c++)
                out[y][x][c] = (Uint8)(n ? sum[c] / n : 0);
            out[y][x][3] = (Uint8)(n * 255 / 4);
        }
}

int render_add_tiles(SDL_Surface *img)
{
    int cols = img->w / 16, rows = img->h / 16, first = tile_count;
    if (!cols || !rows || img->w % 16 || img->h % 16) {
        SDL_SetError("tile sheets need a multiple of 16 pixels, this one has %dx%d", img->w, img->h);
        return -1;
    }
    if (first + cols * rows > TILE_ROWS * 8) {
        SDL_SetError("more than %d tiles", TILE_ROWS * 8);
        return -1;
    }
    glBindTexture(GL_TEXTURE_2D, tiles);
    for (int i = 0; i < cols * rows; i++) {
        const Uint8 *src = (Uint8 *)img->pixels + i / cols * 16 * img->pitch + i % cols * 16 * 4;
        int x = tile_count % 8, y = tile_count / 8;
        Uint8 half[8][8][4];
        halve(src, img->pitch, half);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, img->pitch / 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x * 16, y * 16, 16, 16, GL_RGBA, GL_UNSIGNED_BYTE, src);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexSubImage2D(GL_TEXTURE_2D, 1, x * 8, y * 8, 8, 8, GL_RGBA, GL_UNSIGNED_BYTE, half);
        tile_count++;
    }
    return first;
}

bool render_add_image(SDL_Surface *img, int *x, int *y)
{
    // Pictures are placed in rows, one texel apart.
    if (shelf_x + img->w > ATLAS) {
        shelf_x = 0;
        shelf_y += shelf_h;
        shelf_h = 0;
    }
    if (img->w > ATLAS || shelf_y + img->h > ATLAS)
        return SDL_SetError("no room for a %dx%d picture, all pictures share %dx%d", img->w, img->h, ATLAS, ATLAS);
    *x = shelf_x;
    *y = shelf_y;
    shelf_x += img->w + 1;
    shelf_h = SDL_max(shelf_h, img->h + 1);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, img->pitch / 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, *x, *y, img->w, img->h, GL_RGBA, GL_UNSIGNED_BYTE, img->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    return true;
}

bool render_init(void)
{
#define LOAD(type, name) \
    if (!(p##name = (type)SDL_GL_GetProcAddress("gl" #name))) \
        return SDL_SetError("missing gl" #name);
    GL_FUNCS(LOAD)

    block.program = link_program(block_vs, block_fs);
    tri.program = link_program(tri_vs, tri_fs);
    if (!block.program || !tri.program)
        return false;
    block.offset = pGetUniformLocation(block.program, "offset");
    block.depth0 = pGetUniformLocation(block.program, "depth0");
    block.view = pGetUniformLocation(block.program, "view");
    block.zoom = pGetUniformLocation(block.program, "zoom");
    block.light = pGetUniformLocation(block.program, "light");
    tri.view = pGetUniformLocation(tri.program, "view");
    tri.light = pGetUniformLocation(tri.program, "light");
    tri.alpha = pGetUniformLocation(tri.program, "alpha");

    tile_count = shelf_x = shelf_y = shelf_h = 0;
    tiles = empty_texture(TILE_W, TILE_H, 2);
    atlas = empty_texture(ATLAS, ATLAS, 1);

    pGenVertexArrays(1, &tri.vao);
    pGenBuffers(1, &tri.vbo);
    pBindVertexArray(tri.vao);
    pBindBuffer(GL_ARRAY_BUFFER, tri.vbo);
    for (GLuint i = 0; i < 3; i++)
        pEnableVertexAttribArray(i);
    pVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, x));
    pVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, u));
    pVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void *)offsetof(Vertex, color));
    return true;
}

void render_quit(void)
{
    if (tri.vao) {
        pDeleteVertexArrays(1, &tri.vao);
        pDeleteBuffers(1, &tri.vbo);
        pDeleteProgram(block.program);
        pDeleteProgram(tri.program);
        glDeleteTextures(1, &tiles);
        glDeleteTextures(1, &atlas);
    }
    tri.vao = 0;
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

void render_begin(int width, int height, float zoom, IsoColor sky, IsoColor light)
{
    screen_w = width;
    screen_h = height;
    light_r = (float)light.r / 255;
    light_g = (float)light.g / 255;
    light_b = (float)light.b / 255;
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glClearColor((float)sky.r / 255 * light_r, (float)sky.g / 255 * light_g, (float)sky.b / 255 * light_b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindTexture(GL_TEXTURE_2D, tiles);
    pUseProgram(block.program);
    pUniform2f(block.view, 2.0f / (float)width, 2.0f / (float)height);
    pUniform1f(block.zoom, zoom);
    pUniform3f(block.light, light_r, light_g, light_b);
}

void render_chunk(Mesh m, int count, float x, float y, float depth0)
{
    pUniform2f(block.offset, x, y);
    pUniform1f(block.depth0, depth0);
    pBindVertexArray(m.vao);
    pDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
}

void render_triangles(const Vertex *v, int count, Pass pass)
{
    if (!count)
        return;
    bool world = pass != PASS_UI;
    glEnable(GL_BLEND);
    pBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (world)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    glDepthFunc(pass == PASS_COVERED ? GL_GREATER : GL_LEQUAL);
    glDepthMask(pass == PASS_SPRITES);
    glBindTexture(GL_TEXTURE_2D, atlas);
    pUseProgram(tri.program);
    pUniform2f(tri.view, 2.0f / (float)screen_w, 2.0f / (float)screen_h);
    pUniform3f(tri.light, world ? light_r : 1, world ? light_g : 1, world ? light_b : 1);
    pUniform1f(tri.alpha, pass == PASS_COVERED ? 0.35f : 1);
    pBindVertexArray(tri.vao);
    pBindBuffer(GL_ARRAY_BUFFER, tri.vbo);
    pBufferData(GL_ARRAY_BUFFER, count * (GLsizeiptr)sizeof *v, v, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, count);
}

bool render_offscreen(int width, int height)
{
    GLuint fbo, rb, depth;
    pGenFramebuffers(1, &fbo);
    pGenRenderbuffers(1, &rb);
    pBindFramebuffer(GL_FRAMEBUFFER, fbo);
    pBindRenderbuffer(GL_RENDERBUFFER, rb);
    pRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    pFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
    pGenRenderbuffers(1, &depth);
    pBindRenderbuffer(GL_RENDERBUFFER, depth);
    pRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    pFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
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
