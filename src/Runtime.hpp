#pragma once
#include "Awareness.hpp"
#include <string>

namespace undead
{
// Match the typed entries sent by the host. The order of a world's
// registered rules is not a stable ID table across Bedrock builds.
inline bool ruleName(std::string_view name,std::string_view lower)
{
    if (name.size()!=lower.size()) return false;
    for (size_t i=0;i<name.size();++i)
    {
        auto c=name[i];
        if ((c>='A' && c<='Z' ? c+32 : c)!=lower[i]) return false;
    }
    return true;
}
inline bool automaticSpawns(bool worldRule,Config const &c)
{
    return c.independentSpawning || worldRule;
}
inline bool filterHostile(std::string_view id,bool monster,bool overworld,Config const &c)
{
    if (!overworld || !c.enabled || !c.overworldHostileFilter) return false;
    if (id.starts_with("minecraft:")) id.remove_prefix(10);
    if (id=="zombie" || id=="drowned" || id=="husk" || id=="zombie_villager" || id=="zombie_villager_v2" ||
        id=="frostbite" || id=="frostbite_zombie" ||
        id=="pillager" || id=="vindicator" || id=="evocation_illager" || id=="evoker" ||
        id=="illusion_illager" || id=="illusioner" || id=="ravager") return false;
    // Pre-cancel known hostiles. Other hostile definitions are identified by
    // the engine Monster category once the spawn event supplies an actor.
    constexpr std::string_view denied[]={
        "creeper","skeleton","stray","bogged","parched","wither_skeleton",
        "spider","cave_spider","enderman","silverfish","endermite","phantom","slime","magma_cube","witch","vex",
        "guardian","elder_guardian","warden","breeze","creaking","blaze","ghast","hoglin","zoglin","piglin",
        "piglin_brute","zombie_pigman","shulker","wither","ender_dragon","zombie_nautilus","camel_husk"
    };
    return monster || std::find(std::begin(denied),std::end(denied),id)!=std::end(denied);
}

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
    uint64_t next=0, lastDelivered=0;
    bool needsLocal(uint64_t tick,uint64_t time,unsigned nearby,Config const &c) const
    {
        return time%24000<12000 && nearby<std::min(c.daytimeLocalMinimum,c.daytimePopulationCap) &&
               (!lastDelivered || tick-lastDelivered>=20ull*c.daytimeRefillSeconds);
    }
    bool due(uint64_t tick,double perMinute,bool eligible,std::optional<uint64_t> seed={},bool replenish=false)
    {
        if (tick<next) return false;
        next=tick+20;
        if (!eligible || perMinute<=0) return false;
        if (replenish) credit=1;
        if (seed)
        {
            // A successful roll is retained across terrain, filter and cap failures.
            if (credit<1 && chancePassed(perMinute*100./60.,*seed)) credit=1;
            return credit>=1;
        }
        credit=std::min(1.99,credit+perMinute/60.);
        return credit>=1;
    }
    void delivered(uint64_t tick=0) { credit=std::max(0.,credit-1.); lastDelivered=tick; }
    uint64_t wait(uint64_t now,double rate,bool randomize=false) const
    {
        auto delta=next>now?next-now:0;
        if (randomize || rate<=0 || credit>=1) return delta;
        return delta+20*uint64_t(std::max(0.,std::ceil((1-credit)*60./rate-1e-8)-1));
    }
};

// Only constrain ordinary daytime encounters. Try open ground in the player's
// field of view first, varying the bearing and falling back to the normal ring.
inline unsigned nearBand(Config const &c) { return std::min(c.maxSpawn,c.minSpawn+6u); }
inline bool localOrdinary(Point feet,Point player,Config const &c)
{
    auto r=nearBand(c)+4;
    return std::abs(feet.y-player.y)<=8 && feet.distance2(player)<=r*r;
}
inline Point localCandidate(Point player,Point look,uint64_t seed,Config const &c)
{
    double arc=(mix(seed)%65536)/65535.*2.-1.;
    double angle=std::atan2(look.z,look.x)+arc*.88;
    double radius=c.minSpawn+(nearBand(c)-c.minSpawn)*(.15+.85*(mix(seed+1)%65536)/65535.);
    return {float(std::floor(player.x+radius*std::cos(angle))+.5),player.y,
            float(std::floor(player.z+radius*std::sin(angle))+.5)};
}
// Aim the two one-actor obstacle checks along the player's horizontal view.
// The host still validates the floor, occupancy and every player's exclusion zone.
inline Point obstacleCandidate(Point player,Point look,uint64_t seed,bool demolition)
{
    double angle=std::atan2(look.z,look.x)+((mix(seed)%2001)/1000.-1.)*.1;
    double radius=(demolition?4.:5.)+(mix(seed+1)%1001)/1000.;
    return {float(std::floor(player.x+radius*std::cos(angle))+.5),player.y,
            float(std::floor(player.z+radius*std::sin(angle))+.5)};
}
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
inline bool dryCell(std::string_view main,std::string_view extra)
{
    return !liquid(main) && !liquid(extra);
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
inline constexpr float markLift=.035f;
inline std::optional<float> floorHeight(int y,std::optional<float> collision,std::string_view id,bool solid)
{
    if (collision && *collision>y && *collision<=y+1.01f) return collision;
    // The collision ray can hit tall grass first. Restore full solid support
    // without guessing a top for partial blocks, water, or a hole.
    if (usableGround(id,solid) && !id.ends_with("_path") && !id.ends_with("snow_layer"))
        return float(y)+1.f;
    return {};
}
inline bool miningActive(uint64_t day, Config const &c)
{
    return c.enabled && c.hordeBlockBreaking && day>=c.blockBreakingDay;
}
inline bool scenarioAllowed(std::string_view role,uint64_t day,bool test,Config const &c)
{
    if (role=="demolition") return c.demolition && (test || day>=c.demolitionDay);
    if (role=="stacking" || role=="climbing") return c.hordeClimbing && (test || day>=c.climbStartDay);
    if (role=="breaking") return miningActive(day,c);
    return true;
}
inline int ammoFor(Config const &c) { return c.demolitionAmmo?int(c.demolitionAmmo):-1; }
inline bool terrainDamage(Config const &c,bool grief,bool tnt) { return c.demolitionTerrain && grief && tnt; }

enum class ChargeAction { Hold, Throw, Wall };
enum class FuseRoute { Blocked, Native, Component };
inline FuseRoute fuseRoute(bool enabled,bool terrain,bool hasComponent)
{
    if (!enabled) return FuseRoute::Blocked;
    if (hasComponent) return FuseRoute::Component;
    // Bedrock's native PrimedTnt has no per-charge terrain toggle.
    return terrain ? FuseRoute::Native : FuseRoute::Blocked;
}
inline constexpr int chargeFuseTicks=80;
inline bool chargeTarget(int64_t id,int64_t native,int64_t owner,float distance2)
{
    return (id==native || id==owner) && distance2<=64.f;
}
inline bool advanceCharge(unsigned &cooldown,bool eligible)
{
    if (!eligible) return false;
    if (cooldown) --cooldown;
    return !cooldown;
}
inline ChargeAction chargeAction(float d2,bool visible,bool wall,bool terrain,bool tnt,int ammo,unsigned cooldown)
{
    if (!tnt || !ammo || cooldown || d2>64.f) return ChargeAction::Hold;
    if (wall && terrain) return ChargeAction::Wall;
    return canThrow(d2,visible,ammo,cooldown) ? ChargeAction::Throw : ChargeAction::Hold;
}
inline bool breakableDoor(std::string_view id)
{
    return id.starts_with("minecraft:") && id.ends_with("_door") && id!="minecraft:iron_door" &&
           id.find("copper")==std::string_view::npos;
}
inline bool breakableGlass(std::string_view id)
{
    return id.starts_with("minecraft:") && (id.ends_with("glass") || id.ends_with("glass_pane"));
}
inline bool chargeWall(std::string_view id,bool blockEntity)
{
    return !blockEntity && (breakableDoor(id) || breakableGlass(id) || demolitionTicks(id,3)>0);
}
inline unsigned breachDuration(std::string_view id,uint64_t day,Config const &c)
{
    if (!miningActive(day,c)) return 0;
    bool door=breakableDoor(id),glass=breakableGlass(id);
    if ((c.breakDoors && door) || (c.breakGlass && glass)) return c.breachTicks;
    return door ? 90u : glass ? 9u : demolitionTicks(id,c.demolitionTier);
}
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
