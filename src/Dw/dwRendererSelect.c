#include "Dw/dwRendererSelect.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

int dwRenderer_ChooseSoftware(const dwRendererChoice* pChoice, const char** pReason)
{
    const char* reason = "default software";
    int software = 1;

    if (!pChoice)
    {
        if (pReason)
            *pReason = "no input";
        return 1;
    }

    if (pChoice->bFlagHardware)
    {
        software = 0;
        reason = "-dwhw";
    }
    else if (pChoice->bEnvPresent)
    {
        software = pChoice->bEnvHardware ? 0 : 1;
        reason = pChoice->bEnvHardware ? "OPENDROIDWORKS_HW_RENDER=1" : "OPENDROIDWORKS_HW_RENDER=0";
    }
    else if (pChoice->bCvarPresent)
    {
        software = pChoice->bCvarSoftware ? 1 : 0;
        reason = pChoice->bCvarSoftware ? "r_softwareRenderer=1" : "r_softwareRenderer=0";
    }
    else if (pChoice->bJkgmPack)
    {
        software = 0;
        reason = "jkgm pack";
    }

    if (pReason)
        *pReason = reason;
    return software;
}

static int dwRenderer_EqualToken(const char* pValue, const char* pToken)
{
    size_t i;
    if (!pValue || !pToken)
        return 0;
    for (i = 0; pToken[i]; i++)
    {
        char a = pValue[i];
        char b = pToken[i];
        if (a >= 'A' && a <= 'Z')
            a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = (char)(b - 'A' + 'a');
        if (a != b)
            return 0;
    }
    return pValue[i] == 0;
}

int dwRenderer_ParseEnv(const char* pValue, int* pHardware)
{
    if (!pValue || !pValue[0] || !pHardware)
        return 0;
    if (dwRenderer_EqualToken(pValue, "1") || dwRenderer_EqualToken(pValue, "true")
        || dwRenderer_EqualToken(pValue, "yes") || dwRenderer_EqualToken(pValue, "on"))
    {
        *pHardware = 1;
        return 1;
    }
    if (dwRenderer_EqualToken(pValue, "0") || dwRenderer_EqualToken(pValue, "false")
        || dwRenderer_EqualToken(pValue, "no") || dwRenderer_EqualToken(pValue, "off"))
    {
        *pHardware = 0;
        return 1;
    }
    return 0;
}

static const char* dwRenderer_SkipSpace(const char* p)
{
    while (p && *p && isspace((unsigned char)*p))
        p++;
    return p;
}

int dwRenderer_ReadCvarFile(const char* pPath, int* pSoftware)
{
    FILE* fp;
    char buf[65536];
    size_t n;
    const char* key;
    const char* p;
    const char* name = "\"r_softwareRenderer\"";

    if (!pPath || !pSoftware)
        return 0;
    fp = fopen(pPath, "rb");
    if (!fp)
        return 0;
    n = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    buf[n] = 0;

    key = strstr(buf, name);
    if (!key)
        return 0;
    p = dwRenderer_SkipSpace(key + strlen(name));
    if (*p == ':')
        p = dwRenderer_SkipSpace(p + 1);

    if (strncmp(p, "true", 4) == 0 || *p == '1')
    {
        *pSoftware = 1;
        return 1;
    }
    if (strncmp(p, "false", 5) == 0 || *p == '0')
    {
        *pSoftware = 0;
        return 1;
    }
    return 0;
}

int dwRenderer_JkgmPackPresent(const char* pPath)
{
    if (!pPath || !pPath[0])
        return 0;
#ifdef _WIN32
    {
        char pattern[512];
        struct _finddata_t fd;
        intptr_t handle;
        int found = 0;
        snprintf(pattern, sizeof(pattern), "%s\\*", pPath);
        handle = _findfirst(pattern, &fd);
        if (handle < 0)
            return 0;
        do
        {
            if ((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0)
            {
                found = 1;
                break;
            }
        } while (_findnext(handle, &fd) == 0);
        _findclose(handle);
        return found;
    }
#else
    {
        DIR* dir = opendir(pPath);
        struct dirent* ent;
        if (!dir)
            return 0;
        while ((ent = readdir(dir)) != NULL)
        {
            char child[768];
            struct stat st;
            if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
                continue;
            snprintf(child, sizeof(child), "%s/%s", pPath, ent->d_name);
            if (stat(child, &st) == 0 && S_ISDIR(st.st_mode))
            {
                closedir(dir);
                return 1;
            }
        }
        closedir(dir);
        return 0;
    }
#endif
}
