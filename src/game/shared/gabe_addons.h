#ifndef GABE_ADDONS_H
#define GABE_ADDONS_H
#ifdef _WIN32
#pragma once
#endif
struct GabeAddonInfo
{
    char id[64],name[128],author[128],version[32],icon[256],root[1024];
    char sharedScript[256],serverScript[256],clientScript[256];
    char email[128],website[256];
};
struct GabeAddonInstalled
{
    GabeAddonInfo info;
    bool requested,mounted;
    int mapCount;
};
struct GabeAddonMap
{
    char map[128],title[128],credits[128],material[256];
    int addon,order;
};
// Both client and server use the same deterministic, startup-only mount rules.
void GabeAddons_EnsureMounted();
void GabeAddons_RefreshInstalled();
int GabeAddons_InstalledCount();
const GabeAddonInstalled *GabeAddons_GetInstalled(int i);
bool GabeAddons_SetEnabled(const char *id,bool enable);
bool GabeAddons_RestartRequired();
int GabeAddons_Count();
const GabeAddonInfo *GabeAddons_Get(int i);
int GabeAddons_MapCount();
const GabeAddonMap *GabeAddons_GetMap(int i);
const GabeAddonMap *GabeAddons_FindMap(const char *name);
#endif
