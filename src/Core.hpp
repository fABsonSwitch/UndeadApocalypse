#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
#include <stdexcept>
namespace undead
{
inline bool filteredBaby(std::string_view type, bool baby, bool enabled)
{
    return enabled && baby && (type == "minecraft:zombie" || type == "minecraft:drowned" ||
                               type == "minecraft:husk" || type == "minecraft:frostbite");
}

enum class AnimationMode
{
    Automatic,
    Bundled,
    Vanilla,
    Actions,
    TextureOnly
};
struct Config
{
#define NUMBER(group, name, value, min, max) uint32_t name = value;
#define FLAG(group, name, value) bool name = value;
#include "Settings.def"
#undef FLAG
#undef NUMBER
    bool emissive = true, preserveEyeColors = true;
    AnimationMode animation = AnimationMode::Bundled;
};
inline constexpr unsigned maxHordeMembers = 2048;
inline constexpr unsigned maxTrackedActors = maxHordeMembers + 512;
struct HordeState
{
    std::optional<uint64_t> lastStartedDay;
    bool begin(uint64_t day, bool night, const Config &c)
    {
        if (!c.hordes || !night || !c.interval || day < c.firstDay || (day - c.firstDay) % c.interval ||
            (lastStartedDay && day <= *lastStartedDay))
            return false;
        lastStartedDay = day;
        return true;
    }
};
inline uint32_t spawnBudget(uint32_t active, const Config &c)
{
    if (active >= c.activeCap)
        return 0;
    auto remaining = c.activeCap - active;
    return remaining < c.waveSize ? remaining : c.waveSize;
}
inline uint64_t mix(uint64_t x)
{
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
inline uint32_t appearanceIndex(uint64_t persistentSeed, uint32_t count)
{
    if (!count)
        throw std::invalid_argument("empty appearance catalog");
    // Reject the incomplete interval before reducing to a slot.
    const uint64_t threshold = (uint64_t{0} - count) % count;
    auto value = mix(persistentSeed);
    while (value < threshold) value = mix(++persistentSeed);
    return static_cast<uint32_t>(value % count);
}
// Freeze v1 assignment independently of future additions to the asset catalog.
inline int appearanceSlot(int64_t actorId)
{
    return 1 + static_cast<int>(appearanceIndex(static_cast<uint64_t>(actorId), 1633));
}
} // namespace undead
