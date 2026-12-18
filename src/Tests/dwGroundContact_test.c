// Ground-contact sanity check for DroidWorks walking and rolling.
// No game assets. Build:
//   cc -I src src/Tests/dwGroundContact_test.c -o dwGroundContact_test && ./dwGroundContact_test
//
// A 150 Hz step under DroidWorks' 15 Hz slope tune must remove the whole
// into-floor velocity. Scaling that reject by dt/(1/15) leaves a sink that
// collision bounces on every step.

#include "Engine/sithGroundContact.h"

#include <math.h>
#include <stdio.h>

static int g_failed = 0;

static void expect_near(const char* name, float got, float want, float tol)
{
    if (fabsf(got - want) > tol)
    {
        fprintf(stderr, "FAIL %s: got %g want %g\n", name, got, want);
        g_failed++;
    }
}

static void expect_true(const char* name, int cond)
{
    if (!cond)
    {
        fprintf(stderr, "FAIL %s\n", name);
        g_failed++;
    }
}

// Flat-floor contact, matching the attached-player terms that matter here:
// a small down-accel while moving, then the normal reject, then the 15 Hz
// height correction. Collision is intentionally not applied, so a leftover
// sink shows up as velocity into the floor.
static void step_flat(float* heightError, float* velZ, float rejectScale, float dt, float canonical, float gravity)
{
    float corr;
    float lim;

    *velZ -= gravity * dt * 0.2f;
    *velZ *= (1.0f - rejectScale);
    *heightError += *velZ * dt;
    corr = *heightError * (dt / canonical);
    lim = dt * 0.5f;
    if (corr > lim)
        corr = lim;
    if (corr < -lim)
        corr = -lim;
    *heightError -= corr;
}

int main(void)
{
    const float dt = 1.0f / 150.0f;
    const float dwCanonical = 1.0f / 15.0f;
    const float jkCanonical = 1.0f / 25.0f;
    const float gravity = 4.0f;
    float dwScale;
    float jkScale;
    float heightError;
    float velZ;
    int i;

    dwScale = sithGroundContact_NormalRejectScale(1, 1, dt, dwCanonical);
    jkScale = sithGroundContact_NormalRejectScale(0, 1, dt, jkCanonical);
    expect_near("droidworks reject is complete", dwScale, 1.0f, 1.0e-6f);
    expect_near("jk reject stays scaled", jkScale, dt / jkCanonical, 1.0e-6f);
    expect_near("jk at its own tick is unscaled",
        sithGroundContact_NormalRejectScale(0, 1, jkCanonical, jkCanonical), 1.0f, 1.0e-6f);
    expect_near("unstepped physics is unscaled",
        sithGroundContact_NormalRejectScale(0, 0, dt, jkCanonical), 1.0f, 1.0e-6f);

    heightError = 0.02f;
    velZ = 0.0f;
    for (i = 0; i < 300; i++)
        step_flat(&heightError, &velZ, dwScale, dt, dwCanonical, gravity);
    expect_true("droidworks contact does not sink", velZ > -1.0e-4f && heightError > -1.0e-4f);
    expect_near("droidworks vertical speed settles", velZ, 0.0f, 1.0e-4f);

    heightError = 0.02f;
    velZ = 0.0f;
    for (i = 0; i < 300; i++)
        step_flat(&heightError, &velZ, dt / dwCanonical, dt, dwCanonical, gravity);
    expect_true("scaled 15 Hz reject digs into the floor", velZ < -0.02f && heightError < 0.0f);

    if (g_failed)
    {
        fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    printf("dwGroundContact_test ok\n");
    return 0;
}
