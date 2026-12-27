#ifdef UA_SERVER
#include "Resources.hpp"
namespace undead
{
// A dedicated server has no client pack manager or local renderer.
int observedPacks() { return -1; }
int mergedPacks() { return -1; }
int motionIntegration() { return 0; }
std::string loadEvidence() { return "Dedicated server. Check resource loading on the connecting client."; }
void presentationRoot(fs::path const &) {}
void requestPresentation(bool,bool) {}
}
#else
#include <atomic>
#include <mutex>
#include "Resources.hpp"
#include "Priority.hpp"
#include "Presentation.hpp"
#include "MotionRig.hpp"
#include <memory>
#include <mc/deps/core/file/PathView.h>
#include <mc/resources/ResourcePackManager.h>
#include <mc/resources/ResourcePackLoader.h>
#include <mc/deps/core/resource/ResourceLocationPair.h>
#include <mc/resources/PackStats.h>
#include <ll/api/memory/Hook.h>
#include <mc/deps/core/file/Path.h>
#include <mc/module/VanillaGameModuleClient.h>
#include <mc/resources/IResourcePackRepository.h>
#include <mc/resources/Pack.h>
#include <mc/resources/PackInstance.h>
#include <mc/resources/ResourcePack.h>
#include <mc/resources/ResourcePackStack.h>
#include <mc/scripting/modules/PackManifest.h>

namespace undead
{
static std::mutex presentationMutex;
using Models=std::array<std::string,3>;
struct Clients { std::array<std::string,5> entity{}; Models models{}; std::string rigInfo; };
static std::atomic<std::shared_ptr<Clients const>> clients;
static std::atomic<unsigned> observedClients{0}, suppliedClients{0}, loaderClients{0}, rebuilds{0};
static std::atomic<bool> topFirst{true};
static thread_local bool scanning=false;
static std::atomic<unsigned> modelReads{0};
static std::atomic<unsigned> assetReads{0}, motionMask{0}, activeMotionPacks{0};
static void recordRead(std::string_view path,std::string const &data)
{
    unsigned bit=0;
    if (path.starts_with("particles/blood") && data.find("ua:blood")!=data.npos) bit=64;
    else if (path.starts_with("textures/ua/bloodx64")) bit=128;
    else if (path.starts_with("animations/ua_bma.")) bit=256;
    else if (path.starts_with("animation_controllers/ua_bma.")) bit=512;
    else if (path.starts_with("models/entity/ua_bma_")) bit=1026;
    else if (path.starts_with("render_controllers/ua_")) bit=1;
    else if (path.starts_with("models/entity/ua_")) bit=2;
    else if (path.starts_with("textures/ua_tzp/")) bit=path.find("/lit_")!=path.npos?8:4;
    else if (path=="sounds/sound_definitions.json")
    {
        if (data.find("sounds/ua/")!=data.npos && data.find("mob.zombie.say")!=data.npos) bit|=16;
        if (data.find("ua.horde")!=data.npos) bit|=32;
    }
    if (bit && (assetReads.load()&bit)!=bit) assetReads.fetch_or(bit);
}
static void cacheDefinitions(fs::path const &root,Config const &cfg,Models models={},std::string rigInfo={})
{
    auto next=std::make_shared<Clients>();
    next->models=std::move(models);
    next->rigInfo=std::move(rigInfo);
    modelReads.store(0);
    if (cfg.animation!=AnimationMode::TextureOnly)
        for (int i=0;i<5;++i)
        {
            if (!visualEnabled(cfg,i==4?3:i)) continue;
            auto path=i==4?root/"resource_packs/ua_visuals/entity/zombie_villager.entity.json":clientPath(root,i);
            auto data=readFile(path).dump();
            if (clientFamily("entity/read.json",data)!=i) throw std::runtime_error("Client definition family mismatch");
            next->entity[i]=std::move(data);
        }
    clients.store(std::move(next));
}
std::string loadEvidence()
{
    auto cached=clients.load();
    return "Stack builds "+std::to_string(rebuilds.load())+(topFirst?" front":" back")+
        " | entity read mask "+std::to_string(observedClients.load())+" | UA supplied "+std::to_string(suppliedClients.load())+
        " | loader UA "+std::to_string(loaderClients.load())+" | zombie 1 husk 2 drowned 4 villager 8/16"+
        " | rigs read "+std::to_string(modelReads.load())+(cached?cached->rigInfo:"")+
        " | motion families "+std::to_string(motionMask.load())+" | active animation packs "+std::to_string(activeMotionPacks.load())+
        " (Smooth Moves 1, Prizma 2, Actions 4) | reads "+std::to_string(assetReads.load())+" (RC 1 rig 2 base 4 mask 8 voices 16 warning 32 blood effect 64 blood PNG 128, BMA clips 256 controllers 512 rigs 1024)";
}
static fs::path modRoot;
static std::atomic<int> integration{0};
int motionIntegration() { return integration.load(); }
void presentationRoot(fs::path const &root)
{
    std::lock_guard lock(presentationMutex);
    modRoot=root;
    cacheDefinitions(root,parseConfig(readFile(root/"config/config.json")));
}
static std::atomic<int> observed{-1}, merged{-1}, requested{3};
int observedPacks() { return observed.load(); }
int mergedPacks() { return merged.load(); }
void requestPresentation(bool visuals,bool voices) { requested.store((visuals?1:0)|(voices?2:0)); }
static auto &manifestOf(PackInstance const &pack)
{
    return *pack.mPack.get()->mImpl->mPack->mManifest;
}
static int kind(PackInstance const &instance)
{
    auto &m=manifestOf(instance);
    static const mce::UUID visual(std::string_view("8c72a1a5-2f5c-4107-8e08-9d862443a351"));
    static const mce::UUID voices(std::string_view("0bd820eb-b1fd-4399-b5ac-efabbe79a9c3"));
    static const mce::UUID effects(std::string_view("c69fd45d-d343-46c8-a39c-4c69676d3797"));
    auto &id=m.mIdentity->mId.get();
    if (id==visual) return 1;
    if (id==voices) return 2;
    if (id==effects) return 4;
    auto const &path=m.mLocation->mPath->value;
    if (path.find("fABsUndeadApocalypse")==std::string::npos) return 0;
    if (path.find("ua_visuals")!=std::string::npos) return 1;
    if (path.find("ua_audio")!=std::string::npos) return 2;
    if (path.find("ua_effects")!=std::string::npos) return 4;
    return 0;
}
// PackReport's assignment operator isn't exported on the client. Keep the
// report, settings, stats and identity together using their typed fields.
static void exchange(PackInstance &a,PackInstance &b)
{
    using std::swap;
    auto &x=a.mPackReport.get();
    auto &y=b.mPackReport.get();
    auto version=[](SemVersion &v,SemVersion &w) {
        using Base=SemVersionBase<Bedrock::StaticOptimizedString>;
        std::swap(static_cast<Base&>(v),static_cast<Base&>(w));
    };
    version(x.mRequiredBaseGameVersion.get(),y.mRequiredBaseGameVersion.get());
    version(x.mIdentity->mVersion.get(),y.mIdentity->mVersion.get());
#define SWAP_REPORT(field) swap(x.field,y.field)
    swap(x.mLocation->mPath->value,y.mLocation->mPath->value);
    SWAP_REPORT(mLocation->mFileSystem);
    SWAP_REPORT(mLocation->mPathHash);
    SWAP_REPORT(mLocation->mFullHash);
    swap(x.mIdentity->mId.get(),y.mIdentity->mId.get());
    SWAP_REPORT(mIdentity->mPackType);
    swap(x.mErrors.get(),y.mErrors.get());
    swap(x.mWarnings.get(),y.mWarnings.get());
    swap(x.mOriginalName.get(),y.mOriginalName.get());
    swap(x.mOriginalVersion.get(),y.mOriginalVersion.get());
    SWAP_REPORT(mPackType);
    SWAP_REPORT(mPackOrigin);
    SWAP_REPORT(mWasUpgraded);
    SWAP_REPORT(mAttemptedUpgrade);
#undef SWAP_REPORT
    swap(a.mPack,b.mPack);
    swap(a.mPackSettings,b.mPackSettings);
    swap(a.mStats.get(),b.mStats.get());
    swap(a.mSubpackIndex,b.mSubpackIndex);
    swap(a.mRevision,b.mRevision);
}

// Scan the selected provider once per stack composition. The resource API
// resolves active subpacks. No external pack is changed or copied to disk.
static void collectRigs(PackInstance const &p,std::array<Json,4> const &motions,unsigned selected,Models &models)
{
    if (!(selected&7)) return;
    std::array<std::string,3> wanted;
    for (int f=0;f<3;++f)
        if (selected&(1u<<f)) wanted[f]=motions[f].at("geometry").value("default","");
    std::vector<std::string> paths;
    p.mPack.get()->forEachIn(Core::Path("models/entity"),[&](Core::Path const &path) {
        auto s=path.getUtf8StringView();
        if (s.ends_with(".json") && paths.size()<2048) paths.emplace_back(s);
    },p.mSubpackIndex,true);
    auto likely=[](std::string const &path) {
        return path.find("zombie")!=path.npos || path.find("husk")!=path.npos || path.find("drowned")!=path.npos;
    };
    std::stable_partition(paths.begin(),paths.end(),likely);
    size_t bytesRead=0;
    for (auto const &path:paths)
    {
        if (!(selected&7) || bytesRead>32*1024*1024) break;
        std::string bytes;
        if (!p.getResource(Core::Path(path),bytes)) continue;
        bytesRead+=bytes.size();
        if (bytes.size()>4*1024*1024) continue;
        Json doc;
        for (int f=0;f<3;++f)
        {
            if (!(selected&(1u<<f)) || wanted[f].empty() || bytes.find(wanted[f])==bytes.npos) continue;
            try
            {
                if (doc.is_null()) doc=Json::parse(bytes,nullptr,false,true);
                auto bones=findMotionBones(doc,wanted[f]);
                if (!bones) continue;
                auto file=modRoot/"resource_packs/ua_visuals/models/entity"/("ua_"+std::string(families[f])+".geo.json");
                auto model=motionGeometry(readFile(file),*bones,families[f]);
                if (model.is_null()) continue;
                models[f]=model.dump();
                selected&=~(1u<<f);
            }
            catch (Json::exception const &) {} // Bad models must not suppress the base skin.
        }
    }
}

// Called only while building the effective resource list. The menu can be
// edited at the title screen where the server tick poll is not running.
static int selectPresentation(std::vector<PackInstance> const &packs,bool front,Config &selectedConfig,unsigned &actions,unsigned &external)
{
    std::lock_guard lock(presentationMutex);
    if (modRoot.empty()) { selectedConfig.enabled=false; return requested.load(); }
    auto &c=selectedConfig;
    c=parseConfig(readFile(modRoot/"config/config.json"));
    integration.store(0);
    motionMask.store(0);
    activeMotionPacks.store(0);
    if (!visualEnabled(c,0))
    {
        requested.store(0);
        clients.store(nullptr);
        prepareResources(modRoot,c);
        activateFile(modRoot/"resource_packs/ua_visuals/manifest.json",true);
        return 0;
    }
    struct ScanGuard { ScanGuard(){scanning=true;} ~ScanGuard(){scanning=false;} } guard;
    std::array<Json,4> motions{};
    Models models{};
    int mode=c.animation==AnimationMode::Bundled?3:0;
    if (mode==3) motionMask.store(15);
    if (c.animation==AnimationMode::Automatic)
    {
        static const mce::UUID actions(std::string_view("d15d1028-e253-42dc-835a-cb74c48de638"));
        static const mce::UUID smooth(std::string_view("3668d966-3c10-4ed5-9821-509712acd499"));
        static const mce::UUID prizma(std::string_view("d23cde19-852f-41a5-b810-c05eaae05bec"));
        for (size_t i=0;i<packs.size();++i)
        {
            auto const &p=packs[front?i:packs.size()-1-i];
            if (kind(p)) continue;
            auto &manifest=manifestOf(p);
            auto &id=manifest.mIdentity->mId.get();
            if (id==smooth) activeMotionPacks.fetch_or(1);
            if (id==prizma) activeMotionPacks.fetch_or(2);
            if (id==actions)
            {
                activeMotionPacks.fetch_or(4);
                if (motions[0].is_null() && fs::exists(modRoot/"library/zombie.actions.template"))
                {
                    c.animation=AnimationMode::Actions;
                    motionMask.store(3);
                    mode=2;
                    break;
                }
                continue;
            }
            if (manifest.mLocation->mPath->value.find("vanilla")!=std::string::npos) continue;
            // ResourcePack exposes the effective subpack, including archived
            // resources. File names need not match entity identifiers.
            unsigned selected=0;
            auto consider=[&](Core::Path const &path) {
                if (motionMask.load()==15 || !path.getUtf8StringView().ends_with(".json")) return;
                std::string bytes;
                if (!p.getResource(path,bytes) || bytes.size()>1024*1024) return;
                int f=clientFamily("entity/entry.json",bytes);
                if (f<0 || f>=4 || !motions[f].is_null()) return;
                auto client=Json::parse(bytes,nullptr,false,true);
                if (client.is_discarded() || !client.contains("minecraft:client_entity")) return;
                auto const &entity=client.at("minecraft:client_entity");
                if (!entity.contains("description")) return;
                auto const &desc=entity.at("description");
                try
                {
                    auto test=readFile(modRoot/"library"/(std::string(families[f])+".template"));
                    if (!adoptMotion(test.at("minecraft:client_entity").at("description"),desc,true)) return;
                    motions[f]=desc;
                    selected|=1u<<f;
                    motionMask.fetch_or(1u<<f);
                    mode=1;
                }
                catch (Json::exception const &) {} // isolate invalid third-party descriptors
            };
            for (int f=0;f<4;++f)
                if (motions[f].is_null()) consider(Core::Path("entity/"+clientPath(modRoot,f).filename().string()));
            if (motionMask.load()!=15)
                p.mPack.get()->forEachIn(Core::Path("entity"),consider,p.mSubpackIndex,true);
            try { collectRigs(p,motions,selected,models); }
            catch (std::exception const &) {} // Keep compatible stock bindings on a failed enumeration.
        }
    }
    if (c.animation==AnimationMode::Actions && fs::exists(modRoot/"library/zombie.actions.template")) mode=2;
    if (c.animation==AnimationMode::Actions)
        for (int f=0; f<4; ++f)
            if (fs::is_regular_file(modRoot/"library"/(std::string(families[f])+".actions.template"))) actions|=1u<<f;
    external=motionMask.load();
    bool voices=c.tissouAudio;
    prepareResources(modRoot,c,&motions);
    std::string rigInfo;
    if (c.animation==AnimationMode::Automatic)
        for (int f=0;f<3;++f)
            if (!motions[f].is_null())
                rigInfo+=" | "+std::string(families[f])+(models[f].empty()?" bindings ":" rig ")+
                    motions[f].at("geometry").value("default","").substr(0,70);
    cacheDefinitions(modRoot,c,std::move(models),std::move(rigInfo));
    integration.store(mode);
    requested.store(voices?3:1);
    return voices?3:1;
}

LL_AUTO_TYPE_INSTANCE_HOOK(
    FinalPacks, ll::memory::HookPriority::Low, ResourcePackManager,
    &ResourcePackManager::composeFullStack, int,
    ResourcePackStack &output, ResourcePackStack const &globalStack, ResourcePackStack const &levelStack)
{
    int result=origin(output,globalStack,levelStack);
    auto &entries=*output.mStack;
    bool ours=false,front=true;
    size_t before=entries.size();
    for (size_t i=0;i<before;++i)
    {
        if (kind(entries[i]))
        {
            manifestOf(entries[i]).mIsHidden=true;
            ours=true;
        }
        auto const &path=manifestOf(entries[i]).mLocation->mPath->value;
        if (path.ends_with("/vanilla") || path.ends_with("\\vanilla")) front=i>=before/2;
    }
    if (!ours) return result;
    ++rebuilds;
    topFirst.store(front);
    int mode=requested.load();
    Config selectedConfig;
    unsigned actions=0,external=0;
    bool valid=false;
    try { mode=selectPresentation(entries,front,selectedConfig,actions,external); valid=true; }
    catch (std::exception const &) { integration.store(-1); mode=0; clients.store(nullptr); }
    int mask=prioritize(entries,kind,exchange,mode&1,mode&2,front);
    merged.store(mask);
    if (valid) presentation::publish(selectedConfig,external,actions,mask);
    else presentation::clear();
    return result;
}

LL_AUTO_TYPE_INSTANCE_HOOK(
    ObservePacks, ll::memory::HookPriority::Low, VanillaGameModuleClient,
    &VanillaGameModuleClient::$initializeResourceStack, void,
    Experiments const *experiments, Bedrock::NotNullNonOwnerPtr<IResourcePackRepository> const &repo,
    ResourcePackStack &stack, BaseGameVersion const &base, GameModuleClient::ResourceLoadingPhase phase,
    bool editor, IEducationOptions const *education)
{
    origin(experiments,repo,stack,base,phase,editor,education);
    int mask=0;
    for (auto const &instance:*stack.mStack)
    {
        if (int bit=kind(instance))
        {
            manifestOf(instance).mIsHidden=true;
            mask|=bit;
        }
    }
    observed.store(mask);
}

// Work only on the returned client-definition bytes. Never edit another
// pack, re-open files during reads, or rewrite player/item/animation data.
static void resolveClient(std::string_view path,std::string &data,bool loader)
{
    if (scanning) return;
    if (!path.starts_with("entity"))
    {
        recordRead(path,data);
        if (path.starts_with("models/entity/ua_") && (requested.load()&1))
        {
            auto cached=clients.load();
            if (cached) for (int f=0;f<3;++f)
            {
                if (cached->models[f].empty() || cached->entity[f].empty()) continue;
                if (path!="models/entity/ua_"+std::string(families[f])+".geo.json") continue;
                data=cached->models[f];
                modelReads.fetch_or(1u<<f);
                break;
            }
        }
        return;
    }
    int f=clientFamily(path,data);
    if (f<0) return;
    unsigned flag=1u<<f;
    observedClients.fetch_or(flag);
    if (!(requested.load()&1)) return;
    int stack=merged.load();
    if (stack<0) stack=observed.load();
    if (stack<0 || !(stack&1)) return;
    auto cached=clients.load();
    if (!cached || cached->entity[f].empty()) return;
    if (data!=cached->entity[f]) data=cached->entity[f];
    suppliedClients.fetch_or(flag);
    if (loader) loaderClients.fetch_or(flag);
}
LL_AUTO_TYPE_INSTANCE_HOOK(
    UndeadPackRead,ll::memory::HookPriority::Low,ResourcePack,&ResourcePack::getResource,bool,
    Core::PathView const &path,std::string &bytes,int index)
{
    bool ok=origin(path,bytes,index);
    if (ok) try { resolveClient(path.getUtf8StringView(),bytes,false); }
    catch (std::exception const &) { integration.store(-1); }
    return ok;
}
using PairRead=bool (ResourcePackLoader::*)(ResourceLocationPair const &,std::string &,gsl::span<std::string const>) const;
LL_AUTO_TYPE_INSTANCE_HOOK(
    UndeadResolvedRead,ll::memory::HookPriority::Low,ResourcePackLoader,
    static_cast<PairRead>(&ResourcePackLoader::$load),bool,
    ResourceLocationPair const &request,std::string &bytes,gsl::span<std::string const> extensions)
{
    bool ok=origin(request,bytes,extensions);
    if (ok) try { resolveClient(request.mResourceLocation->mPath->value,bytes,true); }
    catch (std::exception const &) { integration.store(-1); }
    return ok;
}
} // namespace undead
#endif
