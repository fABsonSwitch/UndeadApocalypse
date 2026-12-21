#include <atomic>
#include <mutex>
#include "Resources.hpp"
#include "Priority.hpp"
#include <mc/resources/ResourcePackManager.h>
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
static fs::path modRoot;
static std::atomic<int> integration{0};
int motionIntegration() { return integration.load(); }
void presentationRoot(fs::path const &root)
{
    std::lock_guard lock(presentationMutex);
    modRoot=root;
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
    auto const &path=manifestOf(instance).mLocation->mPath->value;
    if (path.find("UndeadApocalypse")==std::string::npos) return 0;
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

// Called only while building the effective resource list. The menu can be
// edited at the title screen where the server tick poll is not running.
static int selectPresentation(std::vector<PackInstance> const &packs,bool front)
{
    std::lock_guard lock(presentationMutex);
    if (modRoot.empty()) return requested.load();
    auto c=parseConfig(readFile(modRoot/"config/config.json"));
    integration.store(0);
    if (!visualEnabled(c,0)) return 0;
    std::array<Json,4> motions{};
    int mode=0;
    if (c.animation==AnimationMode::Automatic)
    {
        static const mce::UUID actions(std::string_view("d15d1028-e253-42dc-835a-cb74c48de638"));
        for (size_t i=0;i<packs.size();++i)
        {
            auto const &p=packs[front?i:packs.size()-1-i];
            if (kind(p)) continue;
            auto &manifest=manifestOf(p);
            if (manifest.mIdentity->mId.get()==actions && fs::exists(modRoot/"library/zombie.actions.template"))
            {
                c.animation=AnimationMode::Actions;
                mode=2;
                break;
            }
            if (manifest.mLocation->mPath->value.find("vanilla")!=std::string::npos) continue;
            for (int f=0;f<4;++f)
            {
                if (!motions[f].is_null()) continue;
                std::string bytes;
                auto path="entity/"+clientPath(modRoot,f).filename().string();
                if (!p.getResource(Core::Path(path),bytes) || bytes.size()>1024*1024) continue;
                auto client=Json::parse(bytes,nullptr,false,true);
                if (client.is_discarded() || !client.contains("minecraft:client_entity")) continue;
                auto const &entity=client.at("minecraft:client_entity");
                if (!entity.contains("description")) continue;
                auto const &desc=entity.at("description");
                auto test=readFile(modRoot/"library"/(std::string(families[f])+".template"));
                if (adoptMotion(test.at("minecraft:client_entity").at("description"),desc))
                {
                    motions[f]=desc;
                    mode=1;
                }
            }
        }
    }
    if (c.animation==AnimationMode::Actions && fs::exists(modRoot/"library/zombie.actions.template")) mode=2;
    bool voices=c.tissouAudio;
    c.tissouAudio=true;
    prepareResources(modRoot,c,&motions);
    integration.store(mode);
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
        if (kind(entries[i])) ours=true;
        auto const &path=manifestOf(entries[i]).mLocation->mPath->value;
        if (path.ends_with("/vanilla") || path.ends_with("\\vanilla")) front=i>=before/2;
    }
    if (!ours) return result;
    int mode=requested.load();
    try { mode=selectPresentation(entries,front); }
    catch (std::exception const &) { integration.store(-1); }
    int mask=prioritize(entries,kind,exchange,mode&1,mode&2,front);
    merged.store(mask);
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
} // namespace undead
