#include <atomic>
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
// Observe the completed stack. LeviLamina owns all additions, settings and order.
// Never keep borrowed game objects or touch the repository from a server command.
static std::atomic<int> observed{-1};
int observedPacks() { return observed.load(); }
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
        auto const &path=instance.mPack.get()->mImpl->mPack->mManifest->mLocation->mPath->value;
        if (path.find("UndeadApocalypse")==std::string::npos) continue;
        if (path.find("ua_visuals")!=std::string::npos) mask|=1;
        if (path.find("ua_audio")!=std::string::npos) mask|=2;
        if (path.find("ua_effects")!=std::string::npos) mask|=4;
    }
    observed.store(mask);
}
} // namespace undead
