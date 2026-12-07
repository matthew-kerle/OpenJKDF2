// Proves the DroidWorks HD menu sidecar path without game assets:
//   - case-insensitive lookup of <data>/mods/hd/ui then <data>/hd/ui
//   - RGBA load of a tiny synthetic PNG
//   - letterboxed quad (Video_CalcPngMenuBackgroundQuad, via dwHdMenu_GetActiveQuad)
//   - index-0 punch underlay used by dialog snapshots
//   - offscreen GL readback of that quad when a context is available
//
// The full game menu is not booted here (no DroidWorks install). dwHdMenu_EmitBackground
// stays quiet until the engine GL renderer is initialized; the readback draws the
// same quad the emitter would submit.

#include "Dw/dwHdMenu.h"
#include "Dw/dwImage.h"
#include "Dw/dwInits.h"

extern "C" {
#include "General/stdBitmap.h"
}

#include "SDL2_helper.h"
#include "Win95/std.h"
#include "stdPlatform.h"

#include <png.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <sys/stat.h>
#include <unistd.h>

static HostServices g_hs;
static int g_failures = 0;

static void fail(const char* msg)
{
    std::printf("FAIL: %s\n", msg);
    g_failures++;
}

static int near_eq(flex_t got, double want)
{
    double d = (double)got - want;
    if (d < 0.0)
        d = -d;
    return d < 0.75;
}

static int write_solid_png(const char* path, int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    FILE* fp = std::fopen(path, "wb");
    png_structp png;
    png_infop info;
    png_byte row[64];

    if (!fp)
        return 0;
    if (w * 3 > (int)sizeof(row))
    {
        std::fclose(fp);
        return 0;
    }
    png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png)
    {
        std::fclose(fp);
        return 0;
    }
    info = png_create_info_struct(png);
    if (!info || setjmp(png_jmpbuf(png)))
    {
        png_destroy_write_struct(&png, info ? &info : NULL);
        std::fclose(fp);
        return 0;
    }
    png_init_io(png, fp);
    png_set_IHDR(png, info, (png_uint_32)w, (png_uint_32)h, 8, PNG_COLOR_TYPE_RGB,
        PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int x = 0; x < w; x++)
    {
        row[x * 3 + 0] = r;
        row[x * 3 + 1] = g;
        row[x * 3 + 2] = b;
    }
    for (int y = 0; y < h; y++)
        png_write_row(png, row);
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    std::fclose(fp);
    return 1;
}

static int ensure_dir(const std::string& path)
{
    if (path.empty())
        return 0;
    std::string cur;
    for (size_t i = 0; i < path.size(); i++)
    {
        cur.push_back(path[i]);
        if (path[i] == '/' && cur.size() > 1)
            mkdir(cur.c_str(), 0755);
    }
    return mkdir(path.c_str(), 0755) == 0 || errno == EEXIST;
}

struct PunchImage : dwImage
{
    uint8_t* pixels;
    int strideBytes;
    int Lock(void** ppPixels, int* pStride) override
    {
        *ppPixels = pixels;
        *pStride = strideBytes;
        return pixels != NULL;
    }
    int Unlock() override
    {
        return 1;
    }
};

static void test_underlay(stdBitmap* pBmp)
{
    uint8_t snap[4] = {0, 5, 0, 9};
    uint8_t plate[4] = {1, 2, 3, 4};
    PunchImage snapImg;
    PunchImage plateImg;

    snapImg.desc.bpp = 1;
    snapImg.desc.width = 2;
    snapImg.desc.height = 2;
    snapImg.pixels = snap;
    snapImg.strideBytes = 2;

    plateImg.desc.bpp = 1;
    plateImg.desc.width = 2;
    plateImg.desc.height = 2;
    plateImg.pixels = plate;
    plateImg.strideBytes = 2;

    dwHdMenu_SetActive(pBmp, &plateImg);
    dwHdMenu_UnderlayPunchedPixels(&snapImg);
    if (snap[0] != 1 || snap[1] != 5 || snap[2] != 3 || snap[3] != 9)
        fail("underlay should replace only palette index 0");

    snap[0] = 7;
    dwHdMenu_SetActive(NULL, NULL);
    dwHdMenu_UnderlayPunchedPixels(&snapImg);
    if (snap[0] != 7)
        fail("underlay with no active plate should leave pixels alone");
}

static void test_quad(stdBitmap* pBmp)
{
    flex_t x0, y0, x1, y1, u0, v0, u1, v1;

    dwHdMenu_SetActive(pBmp, NULL);
    if (!dwHdMenu_GetActiveQuad(1920, 1080, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
    {
        fail("GetActiveQuad returned 0 for a 4:3 plate");
        return;
    }
    // 1920x1080, 4:3 image: the plate fills the centered 1440x1080 menu viewport.
    if (!near_eq(x0, 240.0) || !near_eq(y0, 0.0) || !near_eq(x1, 1680.0) || !near_eq(y1, 1080.0))
        fail("wide-window letterbox quad is not the 4:3 menu viewport");
    if (!near_eq(u0, 0.0) || !near_eq(v0, 0.0) || !near_eq(u1, 1.0) || !near_eq(v1, 1.0))
        fail("4:3 plate should not crop UVs on a wide window");

    if (!dwHdMenu_GetActiveQuad(800, 1000, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
    {
        fail("GetActiveQuad returned 0 for a tall window");
        return;
    }
    // 800x1000: viewport is 800x600, vertically centered.
    if (!near_eq(x0, 0.0) || !near_eq(x1, 800.0) || !near_eq(y0, 200.0) || !near_eq(y1, 800.0))
        fail("tall-window letterbox quad is not vertically centered");
}

static GLuint compile_shader(GLenum type, const char* src)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512];
        glGetShaderInfoLog(shader, (GLsizei)sizeof(log), NULL, log);
        std::printf("shader compile: %s\n", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static int gl_read_quad(stdBitmap* pBmp)
{
    const int winW = 960;
    const int winH = 480;
    SDL_Window* window;
    SDL_GLContext ctx;
    int pixW = 0;
    int pixH = 0;
    flex_t x0, y0, x1, y1, u0, v0, u1, v1;
    GLuint vs, fs, prog, vao, vbo;
    const char* vsrc =
        "#version 330 core\n"
        "layout(location=0) in vec2 pos;\n"
        "void main() { gl_Position = vec4(pos, 0.0, 1.0); }\n";
    const char* fsrc =
        "#version 330 core\n"
        "uniform vec4 color;\n"
        "out vec4 fragColor;\n"
        "void main() { fragColor = color; }\n";

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    window = SDL_CreateWindow("dw hd menu probe", winW, winH, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!window)
    {
        std::printf("GL readback skipped: %s\n", SDL_GetError());
        return 0;
    }
    ctx = SDL_GL_CreateContext(window);
    if (!ctx)
    {
        std::printf("GL readback skipped: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        return 0;
    }
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK)
    {
        std::printf("GL readback skipped: glewInit failed\n");
        SDL_GL_DestroyContext(ctx);
        SDL_DestroyWindow(window);
        return 0;
    }

    SDL_GetWindowSizeInPixels(window, &pixW, &pixH);
    if (pixW < 16 || pixH < 16)
    {
        std::printf("GL readback skipped: drawable %dx%d\n", pixW, pixH);
        SDL_GL_DestroyContext(ctx);
        SDL_DestroyWindow(window);
        return 0;
    }

    dwHdMenu_SetActive(pBmp, NULL);
    if (!dwHdMenu_GetActiveQuad(pixW, pixH, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
    {
        fail("GetActiveQuad failed for the GL drawable");
        SDL_GL_DestroyContext(ctx);
        SDL_DestroyWindow(window);
        return 1;
    }

    vs = compile_shader(GL_VERTEX_SHADER, vsrc);
    fs = compile_shader(GL_FRAGMENT_SHADER, fsrc);
    if (!vs || !fs)
    {
        std::printf("GL readback skipped: shader compile failed\n");
        SDL_GL_DestroyContext(ctx);
        SDL_DestroyWindow(window);
        return 0;
    }
    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        std::printf("GL readback skipped: program link failed\n");
        SDL_GL_DestroyContext(ctx);
        SDL_DestroyWindow(window);
        return 0;
    }

    // Solid red plate. UV orientation does not matter; the quad position is what we check.
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glViewport(0, 0, pixW, pixH);
    glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(prog);

    float left = ((float)x0 / (float)pixW) * 2.0f - 1.0f;
    float right = ((float)x1 / (float)pixW) * 2.0f - 1.0f;
    float top = 1.0f - ((float)y0 / (float)pixH) * 2.0f;
    float bot = 1.0f - ((float)y1 / (float)pixH) * 2.0f;
    float verts[] = {
        left, top, right, top, right, bot,
        left, top, right, bot, left, bot,
    };
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glUniform4f(glGetUniformLocation(prog, "color"), 1.0f, 0.0f, 0.0f, 1.0f);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glFinish();

    auto read_at = [&](int x, int yDown, unsigned char* out) {
        int yGl = pixH - 1 - yDown;
        if (x < 0) x = 0;
        if (yGl < 0) yGl = 0;
        if (x >= pixW) x = pixW - 1;
        if (yGl >= pixH) yGl = pixH - 1;
        glReadPixels(x, yGl, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, out);
    };

    unsigned char px[4];
    int cx = (int)(((double)x0 + (double)x1) * 0.5);
    int cy = (int)(((double)y0 + (double)y1) * 0.5);
    read_at(cx, cy, px);
    if (px[0] < 250 || px[1] > 5 || px[2] > 5)
    {
        std::printf("center pixel rgba %u %u %u %u at %d,%d (quad %.1f,%.1f-%.1f,%.1f drawable %dx%d)\n",
            px[0], px[1], px[2], px[3], cx, cy, (double)x0, (double)y0, (double)x1, (double)y1, pixW, pixH);
        fail("GL center of the letterboxed quad is not the plate color");
    }

    if ((double)x0 > 4.0)
    {
        read_at(2, pixH / 2, px);
        if (px[0] < 250 || px[1] > 5 || px[2] < 250)
            fail("GL left letterbox bar is not the clear color");
    }
    if ((double)y0 > 4.0)
    {
        read_at(pixW / 2, 2, px);
        if (px[0] < 250 || px[1] > 5 || px[2] < 250)
            fail("GL top letterbox bar is not the clear color");
    }

    std::printf("GL readback ok: drawable %dx%d quad (%.1f,%.1f)-(%.1f,%.1f)\n",
        pixW, pixH, (double)x0, (double)y0, (double)x1, (double)y1);

    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    return 0;
}

static int g_emitCalls = 0;
static void emit_should_not_run(
    uint32_t, flex_t, flex_t, flex_t, flex_t, flex_t, flex_t, flex_t, flex_t,
    uint8_t, uint8_t, uint8_t, uint8_t, void*)
{
    g_emitCalls++;
}

int main(int argc, char** argv)
{
    char tmpl[] = "/tmp/dwHdMenuXXXXXX";
    char* root;
    std::string rootSlash;
    std::string rootBackslash;
    std::string modsDir;
    std::string hdDir;
    char resolved[512];
    stdBitmap* pBmp;
    (void)argc;
    (void)argv;

    stdInitServices(&g_hs);
    std_g_pHS = &g_hs;
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    root = mkdtemp(tmpl);
    if (!root)
    {
        std::printf("mkdtemp failed\n");
        return 1;
    }
    rootSlash = std::string(root) + "/";
    modsDir = rootSlash + "mods/hd/ui";
    hdDir = rootSlash + "hd/ui";
    if (!ensure_dir(modsDir) || !ensure_dir(hdDir))
    {
        std::printf("mkdir failed under %s\n", root);
        return 1;
    }
    if (!write_solid_png((modsDir + "/wbackground.png").c_str(), 4, 3, 255, 0, 0))
        fail("could not write mods png");
    if (!write_solid_png((hdDir + "/wbackground.png").c_str(), 4, 3, 0, 0, 255))
        fail("could not write hd png");

    dwCore_installPath.AssignCStr(rootSlash.c_str());
    dwCore_workingDir.AssignCStr("");
    dwCore_sourcePath.AssignCStr("");

    if (!dwHdMenu_ResolvePath("WBACKGROUND.RLE", resolved, (int)sizeof(resolved)))
        fail("WBACKGROUND.RLE should resolve case-insensitively");
    if (!std::strstr(resolved, "mods/hd/ui"))
        fail("mods/hd/ui should win over hd/ui");
    if (dwHdMenu_ResolvePath("NO_SUCH_PLATE.RLE", resolved, (int)sizeof(resolved)))
        fail("missing sidecar should not resolve");

    pBmp = dwHdMenu_LoadForBackground("ui\\WBACKGROUND.RLE");
    if (!pBmp)
        fail("sidecar PNG did not load");
    else
    {
        if (pBmp->pngWidth != 4 || pBmp->pngHeight != 3)
            fail("loaded PNG size is not 4x3");
        if (!pBmp->pPngRgbaData || pBmp->pPngRgbaData[0] != 255 || pBmp->pPngRgbaData[2] != 0)
            fail("mods override should be the red plate");
    }

    // Backslash data root, and the non-mod folder once the override is gone.
    std::remove((modsDir + "/wbackground.png").c_str());
    rootBackslash = rootSlash;
    for (size_t i = 0; i < rootBackslash.size(); i++)
    {
        if (rootBackslash[i] == '/')
            rootBackslash[i] = '\\';
    }
    dwCore_installPath.AssignCStr(rootBackslash.c_str());
    if (!dwHdMenu_ResolvePath("wbackground.rle", resolved, (int)sizeof(resolved)))
        fail("backslash data root should still find hd/ui");
    if (std::strstr(resolved, "mods/hd/ui"))
        fail("removed mods file should not still win");
    if (!std::strstr(resolved, "hd/ui"))
        fail("fallback path should be hd/ui");

    if (pBmp)
    {
        stdBitmap_Free(pBmp);
        pBmp = NULL;
    }
    pBmp = dwHdMenu_LoadForBackground("WBACKGROUND.RLE");
    if (!pBmp || !pBmp->pPngRgbaData || pBmp->pPngRgbaData[2] != 255)
        fail("hd/ui plate should be the blue PNG after the mod is removed");

    // Working directory is the next root when install is empty.
    dwCore_installPath.AssignCStr("");
    dwCore_workingDir.AssignCStr(rootSlash.c_str());
    if (!dwHdMenu_ResolvePath("WBACKGROUND.RLE", resolved, (int)sizeof(resolved)))
        fail("working directory should be searched when install is empty");

    if (pBmp)
    {
        test_quad(pBmp);
        test_underlay(pBmp);

        g_emitCalls = 0;
        dwHdMenu_SetActive(pBmp, NULL);
        if (dwHdMenu_EmitBackground(960, 480, emit_should_not_run, NULL) != 0 || g_emitCalls != 0)
            fail("EmitBackground should wait until the engine GL renderer is up");

        gl_read_quad(pBmp);
        dwHdMenu_ClearActive(pBmp);
        stdBitmap_Free(pBmp);
    }

    std::remove((hdDir + "/wbackground.png").c_str());
    rmdir(hdDir.c_str());
    rmdir((rootSlash + "hd").c_str());
    rmdir(modsDir.c_str());
    rmdir((rootSlash + "mods/hd").c_str());
    rmdir((rootSlash + "mods").c_str());
    rmdir(root);

    SDL_Quit();
    if (g_failures)
    {
        std::printf("%d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("dwHdMenu_test passed\n");
    return 0;
}
