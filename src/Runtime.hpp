#pragma once
#include "Awareness.hpp"
#include <string>

namespace undead
{
struct SpawnLog
{
    uint64_t attempts=0, accepted=0, lastTick=0;
    int64_t actor=0;
    Point last{};
    std::string rejection="none";
    bool reject(std::string_view why)
    {
        rejection=why;
        return false;
    }
    bool accept(int64_t id,Point p,uint64_t tick)
    {
        ++accepted;
        actor=id;
        last=p;
        lastTick=tick;
        return true;
    }
};

struct PopulationClock
{
    // One initial encounter. A failed column cannot spend credit or create a burst.
    double credit=1;
    uint64_t next=0;
    bool due(uint64_t tick,double perMinute,bool eligible,std::optional<uint64_t> seed={})
    {
        if (tick<next) return false;
        next=tick+20;
        if (!eligible || perMinute<=0) return false;
        if (seed)
        {
            // A successful roll is retained across terrain, filter and cap failures.
            if (credit<1 && chancePassed(perMinute*100./60.,*seed)) credit=1;
            return credit>=1;
        }
        credit=std::min(1.99,credit+perMinute/60.);
        return credit>=1;
    }
    void delivered() { credit=std::max(0.,credit-1.); }
    uint64_t wait(uint64_t now,double rate,bool randomize=false) const
    {
        auto delta=next>now?next-now:0;
        if (randomize || rate<=0 || credit>=1) return delta;
        return delta+20*uint64_t(std::max(0.,std::ceil((1-credit)*60./rate-1e-8)-1));
    }
};

inline std::string_view spawnBlocker(bool enabled,bool monsters,bool rule,bool player,unsigned living,unsigned cap)
{
    if (!enabled) return "natural spawns disabled";
    if (!monsters) return "Peaceful difficulty";
    if (!rule) return "doMobSpawning disabled";
    if (!player) return "need a living Overworld Survival or Adventure player";
    if (living>=cap) return "local population cap";
    return {};
}
inline bool liquid(std::string_view id)
{
    return id=="minecraft:water" || id=="minecraft:flowing_water" || id=="minecraft:lava" || id=="minecraft:flowing_lava";
}
inline bool clearSpace(bool air,std::string_view name,std::string_view extra)
{
    return !liquid(extra) && (air || name=="minecraft:short_grass" || name=="minecraft:tallgrass" ||
        name=="minecraft:tall_grass" || name=="minecraft:fern" || name=="minecraft:large_fern");
}
inline bool usableGround(std::string_view id,bool solid)
{
    return solid && safeFloor(id,true,true,true,false) && !id.ends_with("slab") && !id.ends_with("stairs") &&
        !id.ends_with("fence") && !id.ends_with("wall") && !id.ends_with("trapdoor") &&
        !id.ends_with("carpet") && !id.ends_with("farmland") && !id.ends_with("grass_path") &&
        !id.ends_with("chest") && !id.ends_with("bed") && !id.ends_with("fence_gate");
}
inline bool scenarioAllowed(std::string_view role,uint64_t day,bool test,Config const &c)
{
    if (role=="demolition") return c.demolition && (test || day>=c.demolitionDay);
    if (role=="stacking" || role=="climbing") return c.hordeClimbing && (test || day>=c.climbStartDay);
    if (role=="breaking") return c.hordeBlockBreaking && day>=c.blockBreakingDay;
    return true;
}
inline int ammoFor(Config const &c) { return c.demolitionAmmo?int(c.demolitionAmmo):-1; }
inline bool terrainDamage(Config const &c,bool grief,bool tnt) { return c.demolitionTerrain && grief && tnt; }

inline bool supportContact(int64_t id,Point feet,int64_t other,Point base,unsigned strength,bool baby)
{
    float dx=feet.x-base.x,dz=feet.z-base.z;
    float radius=std::min(.85f,.50f+.002f*strength);
    return supportsClimb(id,feet.y,other,base.y) && feet.y-base.y <= (baby?1.f:1.96f) &&
           dx*dx+dz*dz<=radius*radius;
}
inline float assistedClimb(uint64_t seed,unsigned strength,bool baby,float dy)
{
    if (dy<=.5f) return 0;
    return std::min({.20f,std::max(.10f,climbImpulse(seed,strength,baby)),dy*.2f});
}

inline unsigned sightLimit(bool ordinary,bool sneaking,bool moving,Config const &c,uint64_t day=0)
{
    if (!ordinary || !c.blindOrdinary) return c.sightRadius;
    if (sneaking && c.crouchStealth) return std::min(c.contactRadius,c.sightRadius);
    auto range=unsigned(std::lround(ordinarySight(false,c,moving)*awarenessScale(day,c)));
    return std::min(c.sightRadius,std::max(c.contactRadius,range));
}
template<typename Sight>
bool exposed(float d2,unsigned radius,bool eligible,Sight ray)
{
    return eligible && d2<=float(radius)*radius && ray();
}
inline std::string_view causeName(Cause type)
{
    constexpr std::string_view names[]={"blood","steps","block","scent","light","alert","gunshot","reload","impact",
                                        "melee","jump","explosion","sight","retaliation","horde rally"};
    return names[unsigned(type)];
}
} // namespace undead
