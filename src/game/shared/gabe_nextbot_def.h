// Script format and asset importing shared by the menu and server.
#ifndef GABE_NEXTBOT_DEF_H
#define GABE_NEXTBOT_DEF_H
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "tier1/utlbuffer.h"
#include "tier1/strtools.h"
#include <string.h>
#include <stdlib.h>

enum GabeNextBotBehavior { GNB_CHASE, GNB_FOLLOW, GNB_WANDER, GNB_IDLE, GNB_HIDE, GNB_AMBUSH, GNB_BEHAVIOR_COUNT };
enum GabeNextBotProperty { GNB_SPEED, GNB_HEALTH, GNB_BEHAVIOR, GNB_DAMAGE, GNB_VOLUME, GNB_SIZE };
struct GabeNextBotDef
{
    char id[64], name[96], model[256], sprite[128], sound[128];
    bool is2D, loopSound, canJump, hideWhenHurt;
    int behavior, health, soundPitch;
    float speed, damage, attackRange, attackInterval, noticeRange, volume, soundlength, scale, spriteHeight;
    float acceleration, deceleration, turnRate, jumpHeight, jumpCooldown, coverRadius, hideTime, hideHealth;
};

inline bool GabeNextBotID(const char *file, char *id, int capacity)
{
    if (!file || !*file) return false;
    int n = Q_strlen(file);
    if (n > 4 && !Q_stricmp(file+n-4, ".txt")) n -= 4;
    if (n < 1 || n >= capacity || n > 63) return false;
    for (int i=0; i<n; ++i)
    {
        char c = file[i];
        if (!((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-')) return false;
        id[i] = c;
    }
    id[n] = 0;
    return true;
}
inline float GabeNextBotNumber(KeyValues *kv, const char *key, float def, float lo, float hi)
{
    const char *raw=kv->GetString(key,"");
    if (!raw || !*raw) return def;
    char *end=NULL;
    double value=strtod(raw,&end);
    return end!=raw && !*end && value>=lo && value<=hi ? (float)value : def;
}
inline bool GabeNextBotModelPath(const char *s)
{
    int n = Q_strlen(s);
    if (n < 12 || n >= 256 || Q_strnicmp(s,"models/",7) || Q_stricmp(s+n-4,".mdl") || strstr(s,"..")) return false;
    for (int i=0;i<n;++i)
    {
        char c=s[i];
        if (!((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-' || c=='/' || c=='.')) return false;
    }
    return true;
}
inline const char *GabeNextBotBehaviorName(int b)
{
    static const char *names[] = {"chase","follow","wander","idle","hide","ambush"};
    return names[b>=0 && b<GNB_BEHAVIOR_COUNT ? b : 0];
}
// Source resolves models, materials and audio in their normal directories.
// Copy only matching, bounded files from settings/nextbots, not arbitrary paths.
inline bool GabeNextBotImport(const char *id, const char *ext, const char *dir, unsigned int maxBytes)
{
    char src[256], dst[256];
    Q_snprintf(src,sizeof(src),"settings/nextbots/%s.%s",id,ext);
    Q_snprintf(dst,sizeof(dst),"%s/%s.%s",dir,id,ext);
    if (!filesystem->FileExists(src,"MOD")) return filesystem->FileExists(dst,"GAME");
    unsigned int n = filesystem->Size(src,"MOD");
    if (!n || n > maxBytes) return false;
    CUtlBuffer data;
    if (!filesystem->ReadFile(src,"MOD",data) || data.TellPut() != (int)n) return false;
    if (filesystem->FileExists(dst,"MOD") && filesystem->Size(dst,"MOD") == n)
    {
        CUtlBuffer old;
        if (filesystem->ReadFile(dst,"MOD",old) && old.TellPut()==(int)n &&
            !memcmp(old.Base(),data.Base(),n)) return true;
    }
    filesystem->CreateDirHierarchy(dir,"MOD");
    return filesystem->WriteFile(dst,"MOD",data);
}
inline bool GabeNextBotLoad(const char *file, GabeNextBotDef &d, bool importAssets)
{
    memset(&d,0,sizeof(d));
    if (!GabeNextBotID(file,d.id,sizeof(d.id))) return false;
    char path[160]; Q_snprintf(path,sizeof(path),"settings/nextbots/%s.txt",d.id);
    if (!filesystem->FileExists(path,"MOD") || filesystem->Size(path,"MOD") > 65536) return false;
    KeyValues *kv = new KeyValues("NextBot");
    if (!kv->LoadFromFile(filesystem,path,"MOD")) { kv->deleteThis(); return false; }
    const char *type=kv->GetString("type","2d");
    if (Q_stricmp(type,"2d") && Q_stricmp(type,"3d")) { kv->deleteThis(); return false; }
    d.is2D=!Q_stricmp(type,"2d");
    Q_strncpy(d.name,kv->GetString("name",d.id),sizeof(d.name));
    if (!d.name[0] || d.name[0]=='~') Q_strncpy(d.name,d.id,sizeof(d.name));
    const char *model=kv->GetString("model","models/humans/group01/male_07.mdl");
    if (!d.is2D && !GabeNextBotModelPath(model)) { kv->deleteThis(); return false; }
    Q_strncpy(d.model,d.is2D ? "models/humans/group01/male_07.mdl" : model,sizeof(d.model));
    Q_snprintf(d.sprite,sizeof(d.sprite),"sprites/gabe_nextbots/%s.vmt",d.id);
    d.loopSound=kv->GetBool("loop_sound",true);
    d.soundPitch=(int)GabeNextBotNumber(kv,"sound_pitch",100,50,200);
    bool soundEnabled=kv->GetBool("sound_enabled",true);
    d.behavior=GNB_CHASE;
    for (int i=0;i<GNB_BEHAVIOR_COUNT;++i) if (!Q_stricmp(kv->GetString("behavior","chase"),GabeNextBotBehaviorName(i))) d.behavior=i;
    d.health=(int)GabeNextBotNumber(kv,"health",100,1,10000);
    d.speed=GabeNextBotNumber(kv,"speed",280,20,1000);
    d.damage=GabeNextBotNumber(kv,"damage",25,0,200);
    d.attackRange=GabeNextBotNumber(kv,"attack_range",64,24,160);
    d.attackInterval=GabeNextBotNumber(kv,"attack_interval",0.8f,0.2f,10);
    d.noticeRange=GabeNextBotNumber(kv,"notice_range",4096,128,8192);
    d.volume=GabeNextBotNumber(kv,"volume",0.65f,0,1);
    d.soundlength=GabeNextBotNumber(kv,"sound_length",0,0,3600);
    d.scale=GabeNextBotNumber(kv,"scale",0.5f,0.1f,4);
    d.spriteHeight=GabeNextBotNumber(kv,"sprite_center",64,16,256);
    d.acceleration=GabeNextBotNumber(kv,"acceleration",850,100,3000);
    d.deceleration=GabeNextBotNumber(kv,"deceleration",1050,100,4000);
    d.turnRate=GabeNextBotNumber(kv,"turn_rate",260,60,720);
    d.canJump=kv->GetBool("can_jump",true);
    d.jumpHeight=GabeNextBotNumber(kv,"jump_height",96,32,160);
    d.jumpCooldown=GabeNextBotNumber(kv,"jump_cooldown",1.1f,0.5f,5);
    d.hideWhenHurt=kv->GetBool("hide_when_hurt",true);
    d.coverRadius=GabeNextBotNumber(kv,"cover_radius",850,192,1600);
    d.hideTime=GabeNextBotNumber(kv,"hide_time",3.0f,1,15);
    d.hideHealth=GabeNextBotNumber(kv,"hide_health_fraction",0.35f,0.05f,1);
    kv->deleteThis();
    if (!filesystem->FileExists(d.model,"GAME")) return false;
    if (importAssets && d.is2D)
    {
        if (!GabeNextBotImport(d.id,"vmt","materials/sprites/gabe_nextbots",65536) ||
            !GabeNextBotImport(d.id,"vtf","materials/sprites/gabe_nextbots",32*1024*1024)) return false;
    }
    // A separate UnlitGeneric material keeps the HUD preview independent
    // of the world sprite shader and uses the same imported texture.
    if (importAssets && d.is2D)
    {
        char iconPath[160], materialText[384];
        Q_snprintf(iconPath,sizeof(iconPath),"materials/vgui/gabe_nextbots/%s.vmt",d.id);
        Q_snprintf(materialText,sizeof(materialText),
            "UnlitGeneric\n{\n\t\"$basetexture\" \"sprites/gabe_nextbots/%s\"\n\t\"$translucent\" \"1\"\n\t\"$vertexcolor\" \"1\"\n\t\"$vertexalpha\" \"1\"\n}\n",d.id);
        CUtlBuffer icon;
        icon.Put(materialText,Q_strlen(materialText));
        filesystem->CreateDirHierarchy("materials/vgui/gabe_nextbots","MOD");
        if (!filesystem->FileExists(iconPath,"MOD"))
            filesystem->WriteFile(iconPath,"MOD",icon);
    }
    if (soundEnabled)
    {
        char soundPath[160];
        Q_snprintf(soundPath,sizeof(soundPath),"sound/gabe_nextbots/%s.wav",d.id);
        if ((importAssets && GabeNextBotImport(d.id,"wav","sound/gabe_nextbots",32*1024*1024)) ||
            (!importAssets && filesystem->FileExists(soundPath,"GAME")))
            Q_snprintf(d.sound,sizeof(d.sound),"gabe_nextbots/%s.wav",d.id);
    }
    return true;
}
#endif
