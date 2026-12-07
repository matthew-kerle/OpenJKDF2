// Renderer-selection tests for DroidWorks hardware opt-in.
// Does not need game data or a GL context.
//
//   cc -I src src/Tests/dwRendererSelect_test.c src/Dw/dwRendererSelect.c -o dwRendererSelect_test

#include "Dw/dwRendererSelect.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static int g_failed = 0;

static void expect_int(const char* name, int got, int want)
{
    if (got != want)
    {
        fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
        g_failed++;
    }
}

static void expect_str(const char* name, const char* got, const char* want)
{
    if (!got || !want || strcmp(got, want) != 0)
    {
        fprintf(stderr, "FAIL %s: got \"%s\" want \"%s\"\n", name, got ? got : "(null)", want ? want : "(null)");
        g_failed++;
    }
}

static dwRendererChoice blank(void)
{
    dwRendererChoice c;
    memset(&c, 0, sizeof(c));
    return c;
}

static void test_choose(void)
{
    const char* reason = NULL;
    dwRendererChoice c = blank();

    expect_int("default", dwRenderer_ChooseSoftware(&c, &reason), 1);
    expect_str("default reason", reason, "default software");

    c = blank();
    c.bJkgmPack = 1;
    expect_int("pack", dwRenderer_ChooseSoftware(&c, &reason), 0);
    expect_str("pack reason", reason, "jkgm pack");

    c = blank();
    c.bJkgmPack = 1;
    c.bCvarPresent = 1;
    c.bCvarSoftware = 1;
    expect_int("cvar beats pack", dwRenderer_ChooseSoftware(&c, &reason), 1);
    expect_str("cvar sw reason", reason, "r_softwareRenderer=1");

    c = blank();
    c.bCvarPresent = 1;
    c.bCvarSoftware = 0;
    expect_int("cvar hardware", dwRenderer_ChooseSoftware(&c, &reason), 0);
    expect_str("cvar hw reason", reason, "r_softwareRenderer=0");

    c = blank();
    c.bCvarPresent = 1;
    c.bCvarSoftware = 1;
    c.bEnvPresent = 1;
    c.bEnvHardware = 1;
    expect_int("env beats cvar", dwRenderer_ChooseSoftware(&c, &reason), 0);
    expect_str("env hw reason", reason, "OPENDROIDWORKS_HW_RENDER=1");

    c = blank();
    c.bJkgmPack = 1;
    c.bEnvPresent = 1;
    c.bEnvHardware = 0;
    expect_int("env software beats pack", dwRenderer_ChooseSoftware(&c, &reason), 1);
    expect_str("env sw reason", reason, "OPENDROIDWORKS_HW_RENDER=0");

    c = blank();
    c.bEnvPresent = 1;
    c.bEnvHardware = 0;
    c.bFlagHardware = 1;
    expect_int("flag beats env", dwRenderer_ChooseSoftware(&c, &reason), 0);
    expect_str("flag reason", reason, "-dwhw");

    expect_int("null", dwRenderer_ChooseSoftware(NULL, &reason), 1);
    expect_str("null reason", reason, "no input");
}

static void test_env(void)
{
    int hw = -1;
    expect_int("env empty", dwRenderer_ParseEnv("", &hw), 0);
    expect_int("env null", dwRenderer_ParseEnv(NULL, &hw), 0);
    expect_int("env junk", dwRenderer_ParseEnv("maybe", &hw), 0);
    expect_int("env 1", dwRenderer_ParseEnv("1", &hw), 1);
    expect_int("env 1 val", hw, 1);
    expect_int("env true", dwRenderer_ParseEnv("TRUE", &hw), 1);
    expect_int("env true val", hw, 1);
    expect_int("env yes", dwRenderer_ParseEnv("yes", &hw), 1);
    expect_int("env on", dwRenderer_ParseEnv("on", &hw), 1);
    expect_int("env 0", dwRenderer_ParseEnv("0", &hw), 1);
    expect_int("env 0 val", hw, 0);
    expect_int("env false", dwRenderer_ParseEnv("False", &hw), 1);
    expect_int("env false val", hw, 0);
    expect_int("env no", dwRenderer_ParseEnv("no", &hw), 1);
    expect_int("env off", dwRenderer_ParseEnv("off", &hw), 1);
    expect_int("env no out", dwRenderer_ParseEnv("1", NULL), 0);
}

static void test_cvar_file(void)
{
    const char* path = "dw_renderer_cvar_test.json";
    FILE* fp;
    int software = -1;

    expect_int("missing file", dwRenderer_ReadCvarFile(path, &software), 0);

    fp = fopen(path, "wb");
    if (!fp)
    {
        fprintf(stderr, "FAIL could not write %s\n", path);
        g_failed++;
        return;
    }
    fputs("{\n  \"r_hidpi\": false,\n  \"r_softwareRenderer\": false\n}\n", fp);
    fclose(fp);
    expect_int("file false", dwRenderer_ReadCvarFile(path, &software), 1);
    expect_int("file false val", software, 0);

    fp = fopen(path, "wb");
    fputs("{ \"r_softwareRenderer\" : true }", fp);
    fclose(fp);
    expect_int("file true", dwRenderer_ReadCvarFile(path, &software), 1);
    expect_int("file true val", software, 1);

    fp = fopen(path, "wb");
    fputs("{ \"r_softwareRenderer\": 0 }", fp);
    fclose(fp);
    expect_int("file zero", dwRenderer_ReadCvarFile(path, &software), 1);
    expect_int("file zero val", software, 0);

    fp = fopen(path, "wb");
    fputs("{ \"other\": 1 }", fp);
    fclose(fp);
    expect_int("file absent key", dwRenderer_ReadCvarFile(path, &software), 0);
    remove(path);
}

static void test_pack(void)
{
    const char* root = "dw_renderer_pack_test";
    const char* pack = "dw_renderer_pack_test/hi";
    expect_int("pack missing", dwRenderer_JkgmPackPresent(root), 0);
#ifdef _WIN32
    _mkdir(root);
    _mkdir(pack);
#else
    mkdir(root, 0755);
    mkdir(pack, 0755);
#endif
    expect_int("pack present", dwRenderer_JkgmPackPresent(root), 1);
    rmdir(pack);
    rmdir(root);
    expect_int("pack null", dwRenderer_JkgmPackPresent(NULL), 0);
}

int main(void)
{
    test_choose();
    test_env();
    test_cvar_file();
    test_pack();
    if (g_failed)
    {
        fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    printf("dwRendererSelect_test: ok\n");
    return 0;
}
