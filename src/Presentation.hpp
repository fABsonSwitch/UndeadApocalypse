#pragma once
#include "../include/UndeadApocalypseApi.h"
#include "Resources.hpp"
#include <atomic>

namespace undead::presentation {
static_assert(sizeof(UaPresentationV1)==16);
inline std::atomic<uint64_t> current{};
inline void clear() { current.store(0); }

// Publish all four families together only after the final stack has been selected.
// No actor, texture or resource handles cross the DLL boundary.
inline void publish(Config const& c, unsigned external, unsigned actions, int packs)
{
    uint64_t snapshot=uint64_t(1)<<63;
    for (int f=0; f<4; ++f) {
        uint32_t flags=c.disableCustomAnimations ? UA_CUSTOM_ANIMATIONS_DISABLED : 0;
        uint32_t motion=UA_MOTION_NONE;
        if ((packs&2) && c.tissouAudio && visualEnabled(c,0)) flags|=UA_VOICES;
        if ((packs&1) && visualEnabled(c,f)) {
            if (c.animation!=AnimationMode::TextureOnly) {
                flags|=UA_SKINS|UA_ENTITY;
                if (c.emissive) flags|=UA_EMISSIVE;
                if (c.missingLimbs && f<3) flags|=UA_MISSING_LIMBS;
                motion=UA_MOTION_VANILLA;
                if (c.animation==AnimationMode::Bundled) motion=UA_MOTION_BUNDLED;
                if (c.animation==AnimationMode::Automatic && (external&(1u<<f))) motion=UA_MOTION_EXTERNAL;
                if (c.animation==AnimationMode::Actions && (actions&(1u<<f))) motion=UA_MOTION_ACTIONS;
            } else if (f<3) flags|=UA_SKINS;
        }
        snapshot|=uint64_t(flags|(motion<<8))<<(12*f);
    }
    current.store(snapshot);
}

inline int32_t query(char const* name,uint32_t count,UaPresentationV1* out,uint32_t capacity)
{
    if (!name || !count || count>64 || !out || capacity<sizeof(*out)) return 0;
    auto const f=familyOf(std::string_view{name,count});
    auto const snapshot=current.load();
    if (f<0 || !snapshot) return 0;
    auto const entry=uint32_t(snapshot>>(12*f));
    auto const flags=entry&255u;
    *out={uint32_t(f),flags,(entry>>8)&15u,(flags&UA_ENTITY) && f<3 ? marker(f) : 0};
    return 1;
}
inline const UaApiV1* api(uint32_t version)
{
    static constexpr UaApiV1 table{UA_PRESENTATION_VERSION,sizeof(UaApiV1),query};
    return version==table.version ? &table : nullptr;
}
}
