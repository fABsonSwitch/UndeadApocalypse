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
    Explosion,
    Sight,
    Retaliation,
    Rally
};
inline float shotRadius(int distance, bool silent, const Config &c)
{
    if (!c.enabled || !c.sound || !c.tacz) return 0;
    if (distance<=0)
    {
        if (silent) return 0;
        distance=int(c.fallbackRadius);
    }
    auto scale = silent && c.suppressors ? c.suppressedPercent : 100;
    return std::min(160.f, distance * c.gunshotPercent / 100.f) * scale / 100.f;
}
inline float awarenessScale(uint64_t day, Config const &cfg)
{
    if (!cfg.progressiveAwareness) return 1.f;
    auto progress = std::min(1.f, float(day) / cfg.awarenessDays);
    return (cfg.awarenessStartPercent + (float(cfg.awarenessEndPercent)-cfg.awarenessStartPercent)*progress)/100.f;
}

// Bedrock and Java disagree on the mining time of some blocks. Only known,
// non-inventory, vanilla materials can enter the Java break goal.
inline unsigned hardnessTicks(float hardness, unsigned tier)
{
    float limit = tier == 1 ? .6f : tier == 2 ? 3.f : 20.f;
    if (!(hardness > 0 && hardness <= limit)) return 0;
    return std::max(1u, unsigned(std::lround(hardness * 30.f)));
}

inline unsigned demolitionTicks(std::string_view name, unsigned tier)
{
    if (!name.starts_with("minecraft:")) return 0;
    name.remove_prefix(10);
    if (name == "pointed_dripstone") return 1;
    if (name == "dirt" || name == "coarse_dirt" || name == "sand" || name == "red_sand" ||
        name == "packed_mud" || name == "mud") return hardnessTicks(.5f,tier);
    if (name == "grass" || name == "grass_block" || name == "gravel" || name == "clay" ||
        name == "farmland" || name == "grass_path" || name == "sponge") return hardnessTicks(.6f,tier);
    if (name == "netherrack") return hardnessTicks(.4f,tier);
    if (name == "sandstone" || name == "red_sandstone" || name.ends_with("_wool") ||
        name == "wool" || name.ends_with("_terracotta")) return hardnessTicks(name.ends_with("_terracotta") ? 1.25f : .8f,tier);
    if (name == "stone" || name == "stone_bricks" || name == "stonebrick" || name == "granite" ||
        name == "diorite" || name == "andesite" || name == "tuff" || name == "blackstone" ||
        name == "mossy_stone_bricks" || name == "cracked_stone_bricks") return hardnessTicks(1.5f,tier);
    if (name == "cobblestone" || name == "mossy_cobblestone" || name == "bricks" ||
        name == "brick_block" || name == "planks" || name == "log" || name.ends_with("_log") ||
        name.ends_with("_wood") || name.ends_with("_planks") || name.ends_with("_fence") ||
        name.ends_with("_fence_gate") || name == "nether_brick") return hardnessTicks(2.f,tier);
    if (name == "deepslate" || name.ends_with("_concrete")) return hardnessTicks(name=="deepslate" ? 3.f : 1.8f,tier);
    if (name.starts_with("deepslate_") && !name.ends_with("_ore")) return hardnessTicks(3.5f,tier);
    if (name == "cobbled_deepslate" || name == "polished_deepslate") return hardnessTicks(3.5f,tier);
    if (name == "iron_bars" || name == "iron_block" || name == "copper_block") return hardnessTicks(5.f,tier);
    return 0;
}

inline bool breachReady(uint64_t since, uint64_t tick, unsigned duration, float distance2, bool sameGoal)
{
    return sameGoal && duration && distance2 <= 9 && tick >= since && tick-since >= duration;
}

inline const char *hordeCue(bool original,bool effects)
{
    return original && effects ? "ua.horde" : "raid.horn";
}
inline float screamVolume(const Config &cfg)
{
    return cfg.enabled && cfg.hordeSound ? 4.f*(cfg.hordeVolumePercent/100.f) : 0.f;
}

inline bool quietStep(bool sneaking, bool wool, const Config &cfg)
{
    return (cfg.crouchStealth && sneaking) || (cfg.woolStealth && wool);
}

inline unsigned ordinarySight(bool sneaking, const Config &cfg, bool moving = false)
{
    if (sneaking && cfg.crouchStealth) return cfg.contactRadius;
    auto radius = std::max(cfg.contactRadius, cfg.standingSight);
    return moving ? std::max(radius,std::min(cfg.sightRadius, radius + radius / 2)) : radius;
}

inline bool canStack(Point feet, Point goal, bool blocked, bool headroom, bool breaking)
{
    float x = feet.x - goal.x, z = feet.z - goal.z;
    return !breaking && headroom && goal.y > feet.y + .5f && x*x + z*z <= (blocked ? 16.f : 6.25f);
}
inline bool supportsClimb(int64_t climber, float y, int64_t support, float base)
{
    // Keep the lower mob grounded. Break ties deterministically on level ground.
    return climber != support && y >= base && y - base <= 2.15f && (y - base > .05f || climber > support);
}

// Path to a walkable point on this side of the obstruction. The target can be
// on top of a tall pillar, so do not search only around the target's feet.
template<class Walkable>
std::optional<Point> approachPoint(Point from, Point goal, bool retry, Walkable walkable, int side=0)
{
    float dx=goal.x-from.x, dz=goal.z-from.z;
    float distance=std::sqrt(dx*dx+dz*dz);
    if (distance < .01f) return {};
    float reach=std::min(distance,retry ? 6.f : 14.f);
    bool high=goal.y>from.y+1.25f;
    float y=high ? from.y : from.y+(goal.y-from.y)*reach/distance;
    for (int step=0; step<=3 && reach>step; ++step)
    {
        float t=(reach-step)/distance;
        float offset=side*std::min(2.f,reach*.5f)/distance;
        float x=from.x+dx*t-dz*offset, z=from.z+dz*t+dx*offset;
        for (int offset : {0,-1,1,-2,2,-3,3})
        {
            if (high && offset>1) continue;
            int by=int(std::floor(y))+offset;
            if (by<=-64 || by>=319) continue;
            if (walkable(int(std::floor(x)),by,int(std::floor(z))))
                return Point{x,float(by),z};
        }
    }
    return {};
}

struct PlayerTrace
{
    int health = -1;
    uint64_t bleedAt = 0;
    bool grounded = true, initialized = false;
    bool injury(int now, int maximum, uint64_t tick)
    {
        bool hit = health >= 0 && now < health;
        health = now;
        bool low = now > 0 && now * 5 < maximum * 3;
        if (low && tick >= bleedAt)
        {
            bleedAt = tick + 600;
            return true;
        }
        return hit;
    }
    bool landed(bool onGround)
    {
        bool landing = initialized && onGround && !grounded;
        initialized = true;
        grounded = onGround;
        return landing;
    }
};

struct Signal
{
    Point pos;
    Cause type;
    int64_t source;
    float radius, priority;
    uint64_t born, expires;
};
inline bool investigationCue(Cause type) { return type==Cause::Shot || type==Cause::Blood; }
struct Investigation
{
    Cause cue=Cause::Group;
    float startDistance=0;
    bool moved=false;
    void begin(Cause type,float d2)
    {
        cue=type;
        startDistance=std::sqrt(d2);
        moved=false;
    }
    bool advanced(float d2)
    {
        if (moved || !investigationCue(cue) || std::sqrt(d2)>startDistance-1.f) return false;
        moved=true;
        return true;
    }
};

struct Memory
{
    Point goal{};
    uint64_t expires = 0, seen = 0;
    float priority = 0;
    Cause cause = Cause::Group;
    int64_t source = 0;
    bool scent() const { return cause == Cause::Blood || cause == Cause::Scent; }
    bool remember(const Signal &s, uint64_t tick, uint32_t duration)
    {
        // Only called when live sight has already been lost. A gunshot or a
        // new blood spot must be usable immediately after losing the target.
        bool freshCue=(cause==Cause::Sight || cause==Cause::Rally) && (s.type==Cause::Shot || s.type==Cause::Blood);
        if (tick >= s.expires || tick < s.born || s.born < seen ||
            (s.born == seen && s.priority <= priority && !freshCue) ||
            (tick < expires && investigationCue(cause) && !investigationCue(s.type) && s.priority<=priority) ||
            (!freshCue && tick < expires && s.priority < priority && s.born - seen < 20))
            return false;
        goal = s.pos;
        cause = s.type;
        source = s.source;
        expires = scent() ?
            std::min(tick + duration,s.expires) : tick + duration;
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
                if (a.type == s.type && a.source == s.source && s.born < a.expires &&
                    (s.type == Cause::Blood || s.born <= a.born + 6) && a.pos.distance2(s.pos) <= 9)
                {
                    if (s.type == Cause::Blood)
                    {
                        // Refresh a nearby blood node at its original location.
                        s.pos = a.pos;
                        s.radius = std::max(s.radius, a.radius);
                        if (s.born < a.born + 20) s.radius = std::min(160.f,s.radius * 1.1f);
                    }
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
    template<class Exposed> void rain(uint64_t tick, Exposed exposed)
    {
        for (auto &signal : ring)
            if (signal.expires > tick && (signal.type==Cause::Blood || signal.type==Cause::Scent) && exposed(signal.pos))
                signal.expires -= std::min<uint64_t>(40,signal.expires-tick);
    }
    bool live(const Memory &memory, uint64_t tick) const
    {
        if (tick>=memory.expires) return false;
        if (!memory.scent()) return true;
        auto cell = cells.find(key(memory.goal));
        if (cell==cells.end()) return false;
        for (auto id : cell->second.indices)
        {
            auto const &s=ring[id];
            if (s.type==memory.cause && s.source==memory.source && s.born==memory.seen && s.expires>tick &&
                s.pos.distance2(memory.goal)<.001f) return true;
        }
        return false;
    }
    void prune(uint64_t tick)
    {
        for (size_t i = 0; i < capacity; ++i)
            if (ring[i].expires && ring[i].expires <= tick) erase(i);
    }
    std::optional<Signal> best(Point p, uint64_t tick, uint64_t since = 0, float minDistance2 = 0,
                               bool ignoreMuffled = false, float previousPriority = 0) const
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
                    if (s.born < since || (s.born==since && s.priority<=previousPriority) || (ignoreMuffled && (s.type==Cause::Steps || s.type==Cause::Break || s.type==Cause::Jump))) continue;
                    float distance = p.distance2(s.pos);
                    if (distance < minDistance2) continue;
                    float age = float(s.expires - tick) / float(s.expires - s.born);
                    float r = s.radius * (s.type==Cause::Blood || s.type==Cause::Scent ? age : 1.f);
                    float d = distance / (r*r);
                    if (d >= 1)
                        continue;
                    float value = s.priority * (1 - d) * age;
                    // A nearby footstep, impact or reload must not hide the muzzle or a fresh stain.
                    if (investigationCue(s.type)) value+=s.type==Cause::Shot ? 16.f : 8.f;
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
