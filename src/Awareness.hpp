#pragma once
#include "Director.hpp"
#include <array>
#include <unordered_map>

namespace undead
{
inline bool woolSurface(std::string_view name)
{
    auto ends = [name](std::string_view suffix) {
        return name.size() >= suffix.size() && name.substr(name.size() - suffix.size()) == suffix;
    };
    return name == "minecraft:wool" || ends("_wool") || name == "minecraft:carpet" || ends("_carpet");
}

inline float climbImpulse(uint64_t seed, unsigned strength, bool baby)
{
    float roll = float(mix(seed) % 1000000) / 1000000.f;
    return std::min(.16f, roll) * (strength / 100.f) * (baby ? 2.f : 1.f);
}

enum class Cause
{
    Blood,
    Steps,
    Break,
    Scent,
    Light,
    Group,
    Shot,
    Reload,
    Impact,
    Melee,
    Jump,
    Explosion
};
inline float shotRadius(int distance, bool silent, const Config &c)
{
    if (!c.enabled || !c.sound || !c.tacz || distance <= 0)
        return 0;
    auto scale = silent && c.suppressors ? c.suppressedPercent : 100;
    return std::min(160.f, distance * c.gunshotPercent / 100.f) * scale / 100.f;
}
inline float awarenessScale(uint64_t day, Config const &cfg)
{
    if (!cfg.progressiveAwareness) return 1.f;
    auto progress = std::min(1.f, float(day) / cfg.awarenessDays);
    return 1.f - (1.f - cfg.awarenessStartPercent / 100.f) * (1.f - progress);
}

inline unsigned demolitionTicks(std::string_view name, unsigned tier)
{
    // Java defaultDestroyTime * 1.5 / 0.05. Unknown blocks stay protected.
    if (name == "minecraft:pointed_dripstone") return 1;
    if (name == "minecraft:dirt" || name == "minecraft:sand" || name == "minecraft:red_sand") return 15;
    if (name == "minecraft:grass_block" || name == "minecraft:gravel") return 18;
    if (tier >= 2)
    {
        if (name == "minecraft:stone" || name == "minecraft:stone_bricks" || name == "minecraft:granite" ||
            name == "minecraft:diorite" || name == "minecraft:andesite") return 45;
        if (name == "minecraft:deepslate") return 90;
        if (name.substr(0,10) == "minecraft:" && name.size() >= 7 && name.substr(name.size()-7) == "_planks")
            return 60;
        if (name == "minecraft:cobblestone" || name == "minecraft:bricks" ||
            name == "minecraft:oak_planks" || name == "minecraft:birch_planks" ||
            name == "minecraft:spruce_planks") return 60;
    }
    if (tier >= 3 && name == "minecraft:deepslate_bricks") return 105;
    return 0;
}

inline unsigned ordinarySight(bool sneaking, const Config &cfg)
{
    if (sneaking && cfg.crouchStealth) return cfg.contactRadius;
    return std::max(cfg.contactRadius, cfg.standingSight);
}

struct Signal
{
    Point pos;
    Cause type;
    int64_t source;
    float radius, priority;
    uint64_t born, expires;
};
struct Memory
{
    Point goal{};
    uint64_t expires = 0, seen = 0;
    float priority = 0;
    bool remember(const Signal &s, uint64_t tick, uint32_t duration)
    {
        if (tick < expires && (s.born < seen || (s.born == seen && s.priority <= priority) ||
                              (s.priority < priority && s.born - seen < 20)))
            return false;
        goal = s.pos;
        expires = tick + duration;
        seen = s.born;
        priority = s.priority;
        return true;
    }
};

// Server-owned overworld index. Each active cell has a fixed upper bound and
// the insertion ring owns the eviction order, even across long teleports.
class Field
{
    static constexpr size_t capacity = 512;
    struct Cell
    {
        std::vector<size_t> indices;
    };
    std::unordered_map<uint64_t, Cell> cells;
    std::array<Signal, capacity> ring{};
    size_t cursor = 0;
    static int coord(float x)
    {
        return static_cast<int>(std::floor(x / 64.f));
    }
    static uint64_t key(int x, int z)
    {
        return (uint64_t(uint32_t(x)) << 32) | uint32_t(z);
    }
    static uint64_t key(Point p)
    {
        return key(coord(p.x), coord(p.z));
    }
    void erase(size_t id)
    {
        auto &old = ring[id];
        if (!old.expires)
            return;
        auto it = cells.find(key(old.pos));
        auto &a = it->second.indices;
        a.erase(std::find(a.begin(), a.end(), id));
        if (a.empty())
            cells.erase(it);
        old.expires = 0;
    }

  public:
    size_t cellCount() const
    {
        return cells.size();
    }
    void emit(Signal s)
    {
        if (!(s.radius > 0) || s.expires <= s.born)
            return;
        s.radius = std::min(160.f, s.radius);
        auto k = key(s.pos);
        size_t slot = cursor;
        if (auto i = cells.find(k); i != cells.end())
        {
            auto &ids = i->second.indices;
            for (auto id : ids)
            {
                auto &a = ring[id];
                if (a.type == s.type && a.source == s.source && s.born <= a.born + 6 && a.pos.distance2(s.pos) <= 9)
                {
                    a = s;
                    return;
                }
            }
            if (ids.size() >= 32)
            {
                slot = *std::min_element(ids.begin(), ids.end(),
                                         [&](auto a, auto b) { return ring[a].expires < ring[b].expires; });
            }
        }
        if (slot == cursor)
            cursor = (cursor + 1) % capacity;
        erase(slot);
        ring[slot] = s;
        cells[k].indices.push_back(slot);
    }
    size_t count(Cause type, uint64_t tick) const
    {
        return std::count_if(ring.begin(), ring.end(), [&](auto const &s) {
            return s.type == type && s.expires > tick;
        });
    }
    void clear(Cause type)
    {
        for (size_t i = 0; i < capacity; ++i)
            if (ring[i].type == type) erase(i);
    }
    std::optional<Signal> best(Point p, uint64_t tick) const
    {
        float score = 0;
        std::optional<Signal> result;
        for (int x = coord(p.x - 160); x <= coord(p.x + 160); ++x)
            for (int z = coord(p.z - 160); z <= coord(p.z + 160); ++z)
            {
                auto it = cells.find(key(x, z));
                if (it == cells.end())
                    continue;
                for (auto id : it->second.indices)
                {
                    auto &s = ring[id];
                    if (tick >= s.expires || tick < s.born)
                        continue;
                    float d = p.distance2(s.pos) / (s.radius * s.radius);
                    if (d >= 1)
                        continue;
                    float value = s.priority * (1 - d) * float(s.expires - tick) / float(s.expires - s.born);
                    if (value > score)
                    {
                        score = value;
                        result = s;
                    }
                }
            }
        return result;
    }
};
} // namespace undead
