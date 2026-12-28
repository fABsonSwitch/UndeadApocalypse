# Physics Pro and Epic Fight

Open **ModMenuBE → fABs Undead Apocalypse → Appearance → Disable custom zombie animations** to use vanilla movement with the selected Tissou features. Save, then rejoin. Restart if Minecraft cached the previous resources. The switch preserves your selected motion mode, including texture-only mode. It does not change AI, combat or the dedicated server's gameplay.

## Client API v1

The optional C interface in [UndeadApocalypseApi.h](../include/UndeadApocalypseApi.h) lets Physics Pro and Epic Fight check which motions and visuals Undead Apocalypse supplies. The server has no local renderer and does not offer this interface. There is no load-order requirement.

Resolve **fABsUndeadApocalypse_GetApi** from the already loaded **fABsUndeadApocalypse.dll**. Hold a module reference during the call. Read the selected stack again after rejoining or changing packs. Fall back to your usual renderer if the module, API or family is unavailable.

~~~cpp
#include <windows.h>
#include "UndeadApocalypseApi.h"

bool zombiePresentation(UaPresentationV1& out) {
    HMODULE module{};
    if (!GetModuleHandleExW(0, L"fABsUndeadApocalypse.dll", &module)) return false;
    auto get = reinterpret_cast<UaGetApiFn>(
        GetProcAddress(module, "fABsUndeadApocalypse_GetApi"));
    auto api = get ? get(UA_PRESENTATION_VERSION) : nullptr;
    constexpr char id[] = "minecraft:zombie";
    bool ok = api && api->version == UA_PRESENTATION_VERSION && api->size >= sizeof(UaApiV1)
        && api->query && api->query(id, sizeof(id)-1, &out, sizeof(out));
    FreeLibrary(module);
    return ok;
}
~~~

Supported IDs are zombie, husk, drowned, zombie_villager and zombie_villager_v2 in the Minecraft namespace. A successful query returns the last selected resource stack. UA_MOTION_NONE means the mod supplies no animation binding for that family. UA_MOTION_VANILLA uses vanilla animation bindings. Check UA_ENTITY separately because a vanilla motion binding can still have custom geometry. UA_EMISSIVE and UA_MISSING_LIMBS report enabled options, not the appearance of any particular actor. A nonzero skinBase identifies the start of a family’s SkinId range. Validate the derived slot before use.

This is a read-only provider. A consumer still needs to support the model it draws. A successful query cannot guarantee a compatible ragdoll, a specific combat pose or resource-pack priority.
