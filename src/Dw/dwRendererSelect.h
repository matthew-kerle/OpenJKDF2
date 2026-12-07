#ifndef _DW_RENDERER_SELECT_H
#define _DW_RENDERER_SELECT_H

// DroidWorks world-renderer choice. Software stays the default. Hardware is
// opt-in, except that a jkgm material pack under jkgm/materials/ selects
// hardware when nothing more specific was set.
//
// Precedence, first match wins:
//   1. -dwhw                         hardware
//   2. OPENDROIDWORKS_HW_RENDER      1/true/yes/on = hardware, 0/false/no/off = software
//   3. r_softwareRenderer in a cvar  explicit file value (1 = software)
//      JSON file (openjkdf2_cvars.json)
//   4. a subdirectory of jkgm/materials/   hardware
//   5. otherwise                     software
//
// Jedi Knight / MotS never call this. The result is written into the existing
// r_softwareRenderer cvar so a later console change still takes effect.

#ifdef __cplusplus
extern "C" {
#endif

typedef struct dwRendererChoice
{
    int bFlagHardware; // -dwhw was passed
    int bEnvPresent;   // OPENDROIDWORKS_HW_RENDER was set to a recognized value
    int bEnvHardware;  // that value asked for hardware
    int bCvarPresent;  // r_softwareRenderer was present in a cvar file
    int bCvarSoftware; // that value (1 = software)
    int bJkgmPack;     // jkgm/materials/ has a pack directory
} dwRendererChoice;

// 1 = use the software rasterizer, 0 = use the OpenGL path.
// pReason may be NULL. When set, it receives a stable string literal.
int dwRenderer_ChooseSoftware(const dwRendererChoice* pChoice, const char** pReason);

// Recognized env values only. Returns 1 and writes *pHardware when recognized.
int dwRenderer_ParseEnv(const char* pValue, int* pHardware);

// Returns 1 when the file contains an r_softwareRenderer bool/0/1.
// *pSoftware is 1 for true/1 and 0 for false/0.
int dwRenderer_ReadCvarFile(const char* pPath, int* pSoftware);

// Returns 1 when pPath exists and contains a subdirectory (a jkgm pack).
int dwRenderer_JkgmPackPresent(const char* pPath);

#ifdef __cplusplus
}
#endif

#endif // _DW_RENDERER_SELECT_H
