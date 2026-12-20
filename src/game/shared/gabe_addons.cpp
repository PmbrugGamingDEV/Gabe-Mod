// Gabe-Mod folder addons, map catalogs and opt-in VScript loading.
// Compile in BOTH Source SDK Base 2013 MP DLLs.
#include "cbase.h"
#include "gabe_addons.h"
#include "vscript_shared.h"
#include "filesystem.h"
#include "igamesystem.h"
#include "tier1/KeyValues.h"
#include "tier1/utlvector.h"
#include "vscript_shared.h"
#include "tier1/utlbuffer.h"
#include "tier0/memdbgon.h"

namespace
{
enum { MAX_ADDONS=128, MAX_MAPS=8192, MAX_MANIFESTS=256 };
struct Folder { char id[64]; };
struct LevelFile { char name[128]; };
struct RunningScript { HSCRIPT scope; int addon; bool failed; };
CUtlVector<GabeAddonInfo> s_addons;
CUtlVector<GabeAddonInstalled> s_installed;
CUtlVector<GabeAddonMap> s_maps;
CUtlVector<RunningScript> s_running;
bool s_mounted=false;
#ifdef CLIENT_DLL
ConVar gabe_addons_client_scripts("gabe_addons_client_scripts","0",FCVAR_ARCHIVE,
    "Execute trusted locally installed addon client/shared scripts, next map.",true,0,true,1);
#else
ConVar gabe_addons_server_scripts("gabe_addons_server_scripts","0",FCVAR_ARCHIVE,
    "Execute trusted locally installed addon server/shared scripts, next map.",true,0,true,1);
#endif
bool NameSafe(const char *s,int maxlen)
{
    if(!s||!*s||Q_strlen(s)>=maxlen)return false;
    for(const char *p=s;*p;++p)
        if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'))return false;
    return true;
}
bool PathSafe(const char *s)
{
    if(!s||!*s||Q_strlen(s)>=256||s[0]=='/'||Q_strstr(s,".."))return false;
    for(const char *p=s;*p;++p)
        if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'||*p=='/'||*p=='.'))return false;
    return true;
}
void CleanText(char *out,int len,const char *value)
{
    int n=0;if(value)for(const unsigned char *p=(const unsigned char*)value;*p&&n<len-1;++p)
        if(*p>=32&&*p!=127)out[n++]=(char)*p;
    out[n]=0;
}
bool Ends(const char *s,const char *suffix)
{
    int a=Q_strlen(s),b=Q_strlen(suffix);return a>=b&&!Q_stricmp(s+a-b,suffix);
}
void MaterialName(char *out,const char *value)
{
    out[0]=0;if(!value||!*value)return;
    if(!Q_strnicmp(value,"materials/",10))value+=10;
    if(!PathSafe(value))return;
    Q_strncpy(out,value,256);
    if(Ends(out,".vmt"))out[Q_strlen(out)-4]=0;
}
int __cdecl CompareFolders(const Folder *a,const Folder *b){return Q_stricmp(a->id,b->id);}
int __cdecl CompareFiles(const LevelFile *a,const LevelFile *b){return Q_stricmp(a->name,b->name);}
void Normalize(char *p){for(;*p;++p)if(*p=='\\')*p='/';}
bool SameFile(const char *a,const char *b)
{
    char x[1536],y[1536];Q_strncpy(x,a,sizeof(x));Q_strncpy(y,b,sizeof(y));Normalize(x);Normalize(y);
#ifdef _WIN32
    return !Q_stricmp(x,y);
#else
    return !Q_strcmp(x,y);
#endif
}
bool RootContains(const char *root,const char *file)
{
    char a[1024],b[1536];Q_strncpy(a,root,sizeof(a));Q_strncpy(b,file,sizeof(b));Normalize(a);Normalize(b);
    int n=Q_strlen(a);
#ifdef _WIN32
    return !Q_strnicmp(a,b,n)&&b[n]=='/';
#else
    return !Q_strncmp(a,b,n)&&b[n]=='/';
#endif
}
GabeAddonMap *FindMapMutable(const char *map)
{
    for(int i=0;i<s_maps.Count();++i)if(!Q_stricmp(s_maps[i].map,map))return &s_maps[i];
    return NULL;
}
void AddMap(int addon,const char *map,const char *title,const char *credits,const char *material,int order)
{
    if(!NameSafe(map,128)||!Q_strnicmp(map,"background",10)||!Q_strnicmp(map,"intro",5))return;
    char relative[160];Q_snprintf(relative,sizeof(relative),"maps/%s.bsp",map);
    if(!filesystem->FileExists(relative,"GAME"))return;
    GabeAddonMap *existing=FindMapMutable(map);
    if(existing&&existing->addon!=addon)return;
    if(!existing)
    {
        if(s_maps.Count()>=MAX_MAPS)return;
        GabeAddonMap e;Q_memset(&e,0,sizeof(e));e.addon=addon;e.order=1000000;
        Q_strncpy(e.map,map,sizeof(e.map));s_maps.AddToTail(e);existing=&s_maps[s_maps.Count()-1];
    }
    const GabeAddonInfo &a=s_addons[addon];
    CleanText(existing->title,sizeof(existing->title),title&&*title?title:map);
    CleanText(existing->credits,sizeof(existing->credits),credits&&*credits?credits:a.author);
    MaterialName(existing->material,material);
    existing->order=order;
}
void ScanLooseMaps(int addon)
{
    const GabeAddonInfo &a=s_addons[addon];
    char pattern[192];Q_snprintf(pattern,sizeof(pattern),"addons/%s/maps/*.bsp",a.id);
    FileFindHandle_t h=FILESYSTEM_INVALID_FIND_HANDLE;
    const char *entry=filesystem->FindFirstEx(pattern,"MOD",&h);
    CUtlVector<LevelFile> files;
    while(entry)
    {
        if(!filesystem->FindIsDirectory(h)&&Ends(entry,".bsp")&&Q_strlen(entry)<128&&files.Count()<MAX_MAPS)
        {LevelFile f;Q_strncpy(f.name,entry,sizeof(f.name));files.AddToTail(f);}
        entry=filesystem->FindNext(h);
    }
    if(h!=FILESYSTEM_INVALID_FIND_HANDLE)filesystem->FindClose(h);
    files.Sort(CompareFiles);
    for(int i=0;i<files.Count();++i)
    {
        char map[128];Q_strncpy(map,files[i].name,sizeof(map));map[Q_strlen(map)-4]=0;
        if(!NameSafe(map,128))continue;
        char relative[160],intended[1280],resolved[1536];
        Q_snprintf(relative,sizeof(relative),"maps/%s.bsp",map);
        Q_snprintf(intended,sizeof(intended),"%s/%s",a.root,relative);
        // A lower-priority addon may never claim a same-named stock or earlier map.
        if(!filesystem->RelativePathToFullPath(relative,"GAME",resolved,sizeof(resolved))||!SameFile(intended,resolved))
        {Warning("Gabe addons: ignoring shadowed map %s from %s.\n",map,a.id);continue;}
        AddMap(addon,map,map,a.author,"",1000000);
    }
}
void ReadLevels(int addon)
{
    const GabeAddonInfo &a=s_addons[addon];
    char pattern[192];Q_snprintf(pattern,sizeof(pattern),"addons/%s/settings/levels/*.txt",a.id);
    FileFindHandle_t h=FILESYSTEM_INVALID_FIND_HANDLE;
    const char *entry=filesystem->FindFirstEx(pattern,"MOD",&h);
    CUtlVector<LevelFile> files;
    while(entry)
    {
        if(!filesystem->FindIsDirectory(h)&&Ends(entry,".txt")&&PathSafe(entry)&&Q_strlen(entry)<128&&files.Count()<MAX_MANIFESTS)
        {LevelFile f;Q_strncpy(f.name,entry,sizeof(f.name));files.AddToTail(f);}
        entry=filesystem->FindNext(h);
    }
    if(h!=FILESYSTEM_INVALID_FIND_HANDLE)filesystem->FindClose(h);
    files.Sort(CompareFiles);
    int order=0;
    for(int i=0;i<files.Count();++i)
    {
        char path[256];Q_snprintf(path,sizeof(path),"addons/%s/settings/levels/%s",a.id,files[i].name);
        KeyValues *kv=new KeyValues("Levels");
        if(kv->LoadFromFile(filesystem,path,"MOD"))
        {
            // Legacy format: root is a display group, direct child keys are map titles.
            for(KeyValues *m=kv->GetFirstTrueSubKey();m;m=m->GetNextTrueSubKey())
            {
                const char *map=m->GetString("map","");
                if(!NameSafe(map,128))continue;
                GabeAddonMap *old=FindMapMutable(map);
                if(old&&old->addon!=addon)continue;
                // If a loose file was shadowed, do not misattribute its winning map.
                char local[256];Q_snprintf(local,sizeof(local),"addons/%s/maps/%s.bsp",a.id,map);
                if(!old&&filesystem->FileExists(local,"MOD"))continue;
                // Metadata-only catalogs may reference already mounted base-game maps,
                // but not another addon's physical map.
                char rel[160],resolved[1536];Q_snprintf(rel,sizeof(rel),"maps/%s.bsp",map);
                bool other=false;
                if(filesystem->RelativePathToFullPath(rel,"GAME",resolved,sizeof(resolved)))
                    for(int j=0;j<s_addons.Count();++j)
                        if(j!=addon&&RootContains(s_addons[j].root,resolved)){other=true;break;}
                if(other)continue;
                AddMap(addon,map,m->GetName(),m->GetString("credits",a.author),m->GetString("material",""),order++);
            }
        }
        kv->deleteThis();
    }
}
// The installed catalog includes disabled folders without mounting them.
void ReadInstalled()
{
    s_installed.RemoveAll();
    if(!filesystem)return;
    FileFindHandle_t h=FILESYSTEM_INVALID_FIND_HANDLE;
    const char *entry=filesystem->FindFirstEx("addons/*","MOD",&h);
    CUtlVector<Folder> dirs;
    while(entry)
    {
        if(filesystem->FindIsDirectory(h)&&NameSafe(entry,64)&&dirs.Count()<MAX_ADDONS*4)
        {Folder f;Q_strncpy(f.id,entry,sizeof(f.id));dirs.AddToTail(f);}
        entry=filesystem->FindNext(h);
    }
    if(h!=FILESYSTEM_INVALID_FIND_HANDLE)filesystem->FindClose(h);
    dirs.Sort(CompareFolders);
    for(int i=0;i<dirs.Count()&&s_installed.Count()<MAX_ADDONS;++i)
    {
        if(i>0&&!Q_stricmp(dirs[i].id,dirs[i-1].id))continue;
        const char *id=dirs[i].id;
        char path[256];
        Q_snprintf(path,sizeof(path),"addons/%s/ModInfo.txt",id);
        if(!filesystem->FileExists(path,"MOD"))Q_snprintf(path,sizeof(path),"addons/%s/addon.txt",id);
        if(!filesystem->FileExists(path,"MOD"))continue;
        char absolute[1024];
        if(!filesystem->RelativePathToFullPath(path,"MOD",absolute,sizeof(absolute)))continue;
        KeyValues *kv=new KeyValues("ModInfo");
        if(!kv->LoadFromFile(filesystem,path,"MOD")){kv->deleteThis();continue;}
        GabeAddonInstalled record;Q_memset(&record,0,sizeof(record));
        GabeAddonInfo &a=record.info;
        Q_strncpy(a.id,id,sizeof(a.id));CleanText(a.name,sizeof(a.name),kv->GetString("name",id));
        CleanText(a.author,sizeof(a.author),kv->GetString("author_name",kv->GetString("author","Unknown author")));
        if(!a.name[0])Q_strncpy(a.name,id,sizeof(a.name));
        if(!a.author[0])Q_strncpy(a.author,"Unknown author",sizeof(a.author));
        CleanText(a.version,sizeof(a.version),kv->GetString("version","1.0"));
        CleanText(a.email,sizeof(a.email),kv->GetString("author_email",kv->GetString("email","")));
        CleanText(a.website,sizeof(a.website),kv->GetString("author_url",kv->GetString("website",kv->GetString("url",""))));
        MaterialName(a.icon,kv->GetString("icon",""));
        Q_strncpy(a.sharedScript,kv->GetString("shared_script",""),sizeof(a.sharedScript));
        Q_strncpy(a.serverScript,kv->GetString("server_script",""),sizeof(a.serverScript));
        Q_strncpy(a.clientScript,kv->GetString("client_script",""),sizeof(a.clientScript));
        bool manifestEnabled=kv->GetBool("enabled",true);
        kv->deleteThis();
        Normalize(absolute);
        char *slash=Q_strrchr(absolute,'/');if(!slash)continue;*slash=0;
        Q_strncpy(a.root,absolute,sizeof(a.root));
        char disabledFull[1152],enabledFull[1152];
        Q_snprintf(disabledFull,sizeof(disabledFull),"%s/disabled",a.root);
        Q_snprintf(enabledFull,sizeof(enabledFull),"%s/enabled",a.root);
        record.requested=!filesystem->FileExists(disabledFull,NULL)&&
            (manifestEnabled||filesystem->FileExists(enabledFull,NULL));
        for(int j=0;j<s_addons.Count();++j)
            if(!Q_stricmp(s_addons[j].id,a.id)&&SameFile(s_addons[j].root,a.root))
            {
                record.mounted=true;
                for(int m=0;m<s_maps.Count();++m)if(s_maps[m].addon==j)++record.mapCount;
                break;
            }
        s_installed.AddToTail(record);
    }
}
void Discover()
{
    ReadInstalled();
    for(int i=0;i<s_installed.Count();++i)
    {
        const GabeAddonInstalled &record=s_installed[i];
        if(!record.requested)continue;
        filesystem->AddSearchPath(record.info.root,"GAME",PATH_ADD_TO_TAIL);
        s_addons.AddToTail(record.info);
    }
    for(int i=0;i<s_addons.Count();++i)ScanLooseMaps(i);
    for(int i=0;i<s_addons.Count();++i)ReadLevels(i);
    ReadInstalled();
    Msg("Gabe addons: mounted %d enabled packs, registered %d available maps.\n",s_addons.Count(),s_maps.Count());
}
bool WriteMarker(const char *absolute,const char *content)
{
    if(filesystem->FileExists(absolute,NULL))return true;
    FileHandle_t f=filesystem->Open(absolute,"wb",NULL);
    if(f==FILESYSTEM_INVALID_HANDLE)return false;
    int len=Q_strlen(content);
    int written=filesystem->Write(content,len,f);
    filesystem->Close(f);
    if(written!=len){filesystem->RemoveFile(absolute,NULL);return false;}
    return filesystem->FileExists(absolute,NULL);
}

bool ScriptAllowed()
{
#ifdef CLIENT_DLL
    return gabe_addons_client_scripts.GetBool();
#else
    return gabe_addons_server_scripts.GetBool();
#endif
}
bool RunScript(const GabeAddonInfo &a,const char *script,HSCRIPT scope)
{
    if(!script||!*script)return true;
    char prefix[128];Q_snprintf(prefix,sizeof(prefix),"gabe_addons/%s/",a.id);
    if(!PathSafe(script)||!Ends(script,".nut")||Q_strnicmp(script,prefix,Q_strlen(prefix)))
    {Warning("Gabe addon %s: script must be inside %s and end in .nut.\n",a.id,prefix);return false;}
    char rel[320],local[1400],full[1536];
    Q_snprintf(rel,sizeof(rel),"scripts/vscripts/%s",script);
    Q_snprintf(local,sizeof(local),"%s/%s",a.root,rel);
    if(!filesystem->RelativePathToFullPath(rel,"GAME",full,sizeof(full))||!SameFile(local,full))
    {Warning("Gabe addon %s: missing or shadowed script %s.\n",a.id,script);return false;}
    if (!g_pScriptVM)
        return false;

    CUtlBuffer buffer;

    if (!filesystem->ReadFile(rel, "GAME", buffer))
    {
        Warning("Failed to read addon script: %s\n", rel);
        return false;
    }

    // Ensure null-terminated Squirrel source.
    buffer.PutChar('\0');

    HSCRIPT compiled = g_pScriptVM->CompileScript(
        (const char*)buffer.Base(),
        script
    );

    if (!compiled)
    {
        Warning("Failed to compile addon script: %s\n", script);
        return false;
    }

    ScriptStatus_t status = g_pScriptVM->Run(
        compiled, scope, true
    );

    g_pScriptVM->ReleaseScript(compiled);

    return status != SCRIPT_ERROR;
}
bool Call(RunningScript &r,const char *name)
{
    if(!r.scope||!g_pScriptVM)return false;
    HSCRIPT f=g_pScriptVM->LookupFunction(name,r.scope,true);
    if(!f)return true; // callback optional
    ScriptStatus_t status=g_pScriptVM->ExecuteFunction(f,NULL,0,NULL,r.scope,true);
    g_pScriptVM->ReleaseFunction(f);
    return status!=SCRIPT_ERROR;
}
class CGabeAddonSystem : public CAutoGameSystemPerFrame
{
public:
    CGabeAddonSystem():CAutoGameSystemPerFrame("GabeAddonSystem"),m_pending(false),m_nextThink(0),m_vm(NULL){}
    virtual bool Init(){GabeAddons_EnsureMounted();return true;}
    virtual void LevelInitPostEntity(){m_pending=true;m_nextThink=0;}
    virtual void LevelShutdownPreEntity(){Stop();m_pending=false;}
    virtual void Shutdown(){Stop();s_maps.RemoveAll();s_addons.RemoveAll();s_installed.RemoveAll();s_mounted=false;}
#ifdef CLIENT_DLL
    virtual void Update(float frametime){Tick();}
#else
    virtual void FrameUpdatePostEntityThink(){Tick();}
#endif
private:
    bool m_pending;float m_nextThink;IScriptVM *m_vm;
    void Stop()
    {
        if(g_pScriptVM&&g_pScriptVM==m_vm)
            for(int i=0;i<s_running.Count();++i)
            {
                RunningScript &r=s_running[i];
                if(!r.failed)Call(r,"OnAddonEnd");
                if(r.scope)g_pScriptVM->ReleaseScope(r.scope);
            }
        s_running.RemoveAll();m_vm=NULL;
    }
    void Tick()
    {
        if(m_pending&&g_pScriptVM)
        {
            m_pending=false;
            if(!ScriptAllowed())return;
            m_vm=g_pScriptVM;
            for(int i=0;i<s_addons.Count();++i)
            {
                const GabeAddonInfo &a=s_addons[i];
#ifdef CLIENT_DLL
                const char *side=a.clientScript;
#else
                const char *side=a.serverScript;
#endif
                if(!*side&&!*a.sharedScript)continue;
                char scopeName[96];Q_snprintf(scopeName,sizeof(scopeName),"gabe_addon_%d",i);
                RunningScript r;r.addon=i;r.scope=g_pScriptVM->CreateScope(scopeName);r.failed=false;
                if(!r.scope)continue;
                if(!RunScript(a,a.sharedScript,r.scope)||!RunScript(a,side,r.scope)||!Call(r,"OnAddonStart"))r.failed=true;
                s_running.AddToTail(r);
            }
        }
        if(!g_pScriptVM||g_pScriptVM!=m_vm||gpGlobals->curtime<m_nextThink)return;
        m_nextThink=gpGlobals->curtime+0.25f;
        for(int i=0;i<s_running.Count();++i)
        {
            RunningScript &r=s_running[i];
            if(!r.failed&&!Call(r,"OnAddonThink"))
            {r.failed=true;Warning("Gabe addon %s: disabled callbacks after script error.\n",s_addons[r.addon].id);}
        }
    }
};
CGabeAddonSystem s_system;
}
void GabeAddons_EnsureMounted(){if(!s_mounted&&filesystem){s_mounted=true;Discover();}}
void GabeAddons_RefreshInstalled(){GabeAddons_EnsureMounted();ReadInstalled();}
int GabeAddons_InstalledCount(){return s_installed.Count();}
const GabeAddonInstalled *GabeAddons_GetInstalled(int i)
{return i>=0&&i<s_installed.Count()?&s_installed[i]:NULL;}
bool GabeAddons_RestartRequired()
{
    for(int i=0;i<s_installed.Count();++i)
        if(s_installed[i].requested!=s_installed[i].mounted)return true;
    // A previously mounted addon removed from disk still needs a restart.
    for(int i=0;i<s_addons.Count();++i)
    {
        bool found=false;
        for(int j=0;j<s_installed.Count();++j)
            if(s_installed[j].mounted&&!Q_stricmp(s_installed[j].info.id,s_addons[i].id)){found=true;break;}
        if(!found)return true;
    }
    return false;
}
bool GabeAddons_SetEnabled(const char *id,bool enable)
{
    if(!NameSafe(id,64)||!filesystem)return false;
    char safeID[64];Q_strncpy(safeID,id,sizeof(safeID));
    ReadInstalled();
    for(int i=0;i<s_installed.Count();++i)
    {
        const GabeAddonInstalled &r=s_installed[i];
        if(Q_stricmp(r.info.id,safeID))continue;
        if(r.requested==enable)return true;
        char disabled[1152],enabled[1152],content[192];
        Q_snprintf(disabled,sizeof(disabled),"%s/disabled",r.info.root);
        Q_snprintf(enabled,sizeof(enabled),"%s/enabled",r.info.root);
        if(enable)
        {
            // Explicit enabled marker can override enabled=0 in the manifest.
            // Create it first so a failed write cannot silently enable anything.
            Q_snprintf(content,sizeof(content),"\"ENABLED\"\n{\n  \"mod\" \"%s\"\n}\n",safeID);
            if(!WriteMarker(enabled,content))return false;
            if(filesystem->FileExists(disabled,NULL))filesystem->RemoveFile(disabled,NULL);
            if(filesystem->FileExists(disabled,NULL))return false;
        }
        else
        {
            Q_snprintf(content,sizeof(content),"\"DISABLED\"\n{\n  \"mod\" \"%s\"\n}\n",safeID);
            if(!WriteMarker(disabled,content))return false;
        }
        ReadInstalled();
        for(int j=0;j<s_installed.Count();++j)
            if(!Q_stricmp(s_installed[j].info.id,safeID))return s_installed[j].requested==enable;
        return false;
    }
    return false;
}
int GabeAddons_Count(){return s_addons.Count();}
const GabeAddonInfo *GabeAddons_Get(int i){return i>=0&&i<s_addons.Count()?&s_addons[i]:NULL;}
int GabeAddons_MapCount(){return s_maps.Count();}
const GabeAddonMap *GabeAddons_GetMap(int i){return i>=0&&i<s_maps.Count()?&s_maps[i]:NULL;}
const GabeAddonMap *GabeAddons_FindMap(const char *name){return FindMapMutable(name);}
#ifdef CLIENT_DLL
CON_COMMAND(gabe_addons_list,"List mounted local client addons.")
#else
CON_COMMAND(gabe_addons_list_server,"List mounted server addons.")
#endif
{
    GabeAddons_EnsureMounted();
    for(int i=0;i<GabeAddons_Count();++i)
    {
        const GabeAddonInfo *a=GabeAddons_Get(i);int n=0;
        for(int j=0;j<GabeAddons_MapCount();++j)if(GabeAddons_GetMap(j)->addon==i)++n;
        Msg("%s | %s | by %s | v%s | %d maps\n",a->id,a->name,a->author,a->version,n);
    }
    Msg("%d packs, %d available maps; restart to change mounts.\n",GabeAddons_Count(),GabeAddons_MapCount());
}
