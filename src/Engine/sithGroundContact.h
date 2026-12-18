#ifndef _ENGINE_SITHGROUNDCONTACT_H
#define _ENGINE_SITHGROUNDCONTACT_H

// Fraction of the into-surface velocity to remove on this physics step.
// 1 removes the whole component, so the thing stops digging into the floor.
//
// JK and MotS keep the canonical-tick scale. A rendered frame shorter than
// that tick used to reject the full component and oscillate on slopes.
// DroidWorks does not. Its canonical period is 1/15 s, and physics steps at
// 150 Hz, so that scale would leave about 90% of the sink. Collision then
// bounces the leftover every step of a walk or a roll. The height correction
// in sithPhysics_UpdateAttachedThingPhysics stays on the 15 Hz tune, which is
// what keeps slope speed where Training.jkl expects it.
static inline float sithGroundContact_NormalRejectScale(int bDroidWorks, int bApplyCanonicalScale, float secDeltaTime, float canonicalTick)
{
    if (!bDroidWorks && bApplyCanonicalScale && secDeltaTime < canonicalTick)
        return secDeltaTime / canonicalTick;
    return 1.0f;
}

#endif // _ENGINE_SITHGROUNDCONTACT_H
