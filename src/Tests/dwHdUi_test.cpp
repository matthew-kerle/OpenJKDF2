// Path resolution and 640x480 -> present-pixel mapping for DroidWorks HD UI.
// No game assets: the files under the temp root are empty stand-ins.

#include "Dw/dwHdUi.h"
#include "Dw/dwInits.h"

#include "Win95/std.h"
#include "stdPlatform.h"

#include <cerrno>
#include <cstdio>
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

static int ensure_dir(const std::string& path)
{
    std::string cur;
    for (size_t i = 0; i < path.size(); i++)
    {
        cur.push_back(path[i]);
        if (path[i] == '/' && cur.size() > 1)
            mkdir(cur.c_str(), 0755);
    }
    return mkdir(path.c_str(), 0755) == 0 || errno == EEXIST;
}

static int touch_file(const std::string& path)
{
    FILE* fp = std::fopen(path.c_str(), "wb");
    if (!fp)
        return 0;
    std::fputc(0, fp);
    std::fclose(fp);
    return 1;
}

static void test_paths(const std::string& root)
{
    char resolved[512];
    std::string mods = root + "mods/hd/ui";
    std::string hd = root + "hd/ui";
    std::string fonts = root + "hd/fonts";
    std::string dataFonts = root + "fonts";

    if (!ensure_dir(mods) || !ensure_dir(hd) || !ensure_dir(fonts) || !ensure_dir(dataFonts))
    {
        fail("mkdir");
        return;
    }
    if (!touch_file(mods + "/ButtonUp.png") || !touch_file(hd + "/buttonup.png"))
        fail("touch ui png");
    if (!touch_file(fonts + "/arial12.ttf"))
        fail("touch arial ttf");
    if (!touch_file(dataFonts + "/LiberationSans-Regular.ttf"))
        fail("touch liberation sans");
    if (!touch_file(fonts + "/LiberationSerif.ttf"))
        fail("touch liberation serif");

    dwCore_installPath.AssignCStr(root.c_str());
    dwCore_workingDir.AssignCStr("");
    dwCore_sourcePath.AssignCStr("");

    if (!dwHdMenu_ResolvePath("ui\\ButtonUp.rle", resolved, (int)sizeof(resolved)))
        fail("button sidecar should resolve");
    else if (!std::strstr(resolved, "mods/hd/ui"))
        fail("mods/hd/ui should win for UI stills");

    std::remove((mods + "/ButtonUp.png").c_str());
    if (!dwHdMenu_ResolvePath("BUTTONUP.RLE", resolved, (int)sizeof(resolved)))
        fail("case-insensitive hd/ui fallback");
    else if (std::strstr(resolved, "mods/hd/ui") || !std::strstr(resolved, "hd/ui"))
        fail("removed mods file should fall through to hd/ui");

    if (dwHdMenu_ResolvePath("no_such_widget.rle", resolved, (int)sizeof(resolved)))
        fail("missing still should not resolve");

    if (!dwHdUi_ResolveFontPath("Arial12.laf", resolved, (int)sizeof(resolved)))
        fail("Arial12.laf should find hd/fonts/arial12.ttf");
    else if (!std::strstr(resolved, "hd/fonts") || !std::strstr(resolved, ".ttf"))
        fail("font sidecar path is not hd/fonts/*.ttf");

    std::remove((fonts + "/arial12.ttf").c_str());
    if (!dwHdUi_ResolveFontPath("ui\\Arial12.laf", resolved, (int)sizeof(resolved)))
        fail("Arial face should fall back to Liberation Sans");
    else if (!std::strstr(resolved, "LiberationSans"))
        fail("Arial fallback is not Liberation Sans");

    if (!dwHdUi_ResolveFontPath("Times10.laf", resolved, (int)sizeof(resolved)))
        fail("Times face should find Liberation Serif");
    else if (!std::strstr(resolved, "LiberationSerif"))
        fail("Times fallback is not Liberation Serif");

    if (dwHdUi_ResolveFontPath("Courier.laf", resolved, (int)sizeof(resolved)))
        fail("a face with no sidecar and no alias should miss");
}

static void test_map(void)
{
    flex_t x0, y0, x1, y1;

    dwHdUi_MapRect(1920, 1080, 0, 0, 640, 480, &x0, &y0, &x1, &y1);
    if (!near_eq(x0, 240.0) || !near_eq(y0, 0.0) || !near_eq(x1, 1680.0) || !near_eq(y1, 1080.0))
        fail("full 640x480 plate is not the wide-window letterbox");

    dwHdUi_MapRect(1920, 1080, 100, 50, 132, 66, &x0, &y0, &x1, &y1);
    if (!near_eq(x0, 465.0) || !near_eq(y0, 112.5) || !near_eq(x1, 537.0) || !near_eq(y1, 148.5))
        fail("widget rect is not scaled inside the 4:3 viewport");

    dwHdUi_MapRect(1920, 1080, 14, 39, 609, 439, &x0, &y0, &x1, &y1);
    if (!(x0 > 240.0 && x1 < 1680.0 && y0 > 0.0 && y1 < 1080.0))
        fail("HUD view rect should sit inside the letterbox, not cover the window");

    dwHdUi_MapRect(800, 1000, 0, 0, 640, 480, &x0, &y0, &x1, &y1);
    if (!near_eq(x0, 0.0) || !near_eq(x1, 800.0) || !near_eq(y0, 200.0) || !near_eq(y1, 800.0))
        fail("tall-window plate is not vertically centered");
}

static void test_clip_and_view(void)
{
    int x0, y0, x1, y1;
    float u0, v0, u1, v1;
    dwRect clip;

    if (!dwHdUi_ClipBlit(100, 50, 40, 20, 0, 0, 640, 480, NULL, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
        fail("unclipped blit should be visible");
    else if (x0 != 100 || y0 != 50 || x1 != 140 || y1 != 70
        || u0 > 0.001f || v0 > 0.001f || u1 < 0.999f || v1 < 0.999f)
        fail("unclipped blit should use the whole PNG");

    clip.left = 110;
    clip.top = 50;
    clip.right = 130;
    clip.bottom = 60;
    if (!dwHdUi_ClipBlit(100, 50, 40, 20, 0, 0, 640, 480, &clip, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
        fail("clipped blit should still be visible");
    else if (x0 != 110 || y0 != 50 || x1 != 130 || y1 != 60)
        fail("clipped dest rect is wrong");
    else if (u0 < 0.24f || u0 > 0.26f || v0 > 0.001f || u1 < 0.74f || u1 > 0.76f || v1 < 0.49f || v1 > 0.51f)
        fail("clipped UVs are not the visible fraction of the PNG");

    if (dwHdUi_ClipBlit(700, 10, 16, 16, 0, 0, 640, 480, NULL, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
        fail("a blit fully outside 640x480 should be empty");

    if (!dwHdUi_CoversHudView(0, 0, 640, 480, 14, 39, 609, 439))
        fail("a full-window plate covers the HUD view");
    if (dwHdUi_CoversHudView(0, 0, 80, 30, 14, 39, 609, 439))
        fail("a corner chrome piece must not count as covering the view");
    if (dwHdUi_CoversHudView(0, 0, 640, 480, 0, 0, 0, 0))
        fail("an empty view is not covered");
}

int main(int argc, char** argv)
{
    char tmpl[] = "/tmp/dwHdUiXXXXXX";
    char* root;
    (void)argc;
    (void)argv;

    stdInitServices(&g_hs);
    std_g_pHS = &g_hs;

    root = mkdtemp(tmpl);
    if (!root)
    {
        std::printf("mkdtemp failed\n");
        return 1;
    }
    test_paths(std::string(root) + "/");
    test_map();
    test_clip_and_view();

    if (g_failures)
    {
        std::printf("%d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("dwHdUi_test passed\n");
    return 0;
}
