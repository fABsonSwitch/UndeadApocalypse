#pragma once
#include "Core.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace undead
{
// Undead Nights checks one-based world days at 11500. The accumulated
// bonus applies once at spawn and survives changes to the scaling interval.
struct SpeedScale
{
    uint64_t checkedDay = 0;
    uint32_t partialDays = 0, bonusPercent = 0;
    bool playerSeen = false;

    bool update(uint64_t time, bool livingPlayer, const Config &c)
    {
        bool changed = livingPlayer && !playerSeen && !c.countWorldDays;
        playerSeen |= livingPlayer;
        auto day = time / 24000 + 1;
        if (time % 24000 < 11500 || day <= checkedDay)
            return changed;
        auto elapsed = checkedDay && day > checkedDay ? day - checkedDay : 1;
        checkedDay = day;
        auto days = c.countWorldDays ? elapsed : uint64_t(playerSeen);
        playerSeen = false;
        if (c.dynamicSpeedScaling && days)
        {
            auto total = days + partialDays;
            auto steps = total / c.speedIntervalDays;
            partialDays = uint32_t(total % c.speedIntervalDays);
            bonusPercent = uint32_t(std::min<uint64_t>(c.maxSpeedBonusPercent,
                bonusPercent + steps * c.speedGainPercent));
        }
        return true;
    }

    float multiplier(uint32_t players, const Config &c) const
    {
        if (!c.dynamicSpeedScaling) return 1.f;
        auto extra = players > 1 ? players - 1 : 0;
        auto total = bonusPercent + uint64_t(extra) * c.speedPerExtraPlayerPercent;
        return 1.f + std::min<uint64_t>(total, c.maxSpeedBonusPercent) / 100.f;
    }
};

inline double daytimeRate(uint64_t day, Config const &cfg)
{
    double progress = std::min(1., double(day) / cfg.daytimeProgressDays);
    return cfg.daytimeMinPerMinute + (double(cfg.daytimeMaxPerMinute) - cfg.daytimeMinPerMinute) * progress;
}

inline double randomHordeChance(uint64_t day, bool night, Config const &c)
{
    unsigned base=night?c.nighttimeChancePercent:c.daytimeChancePercent;
    if (!base || !c.progressive) return base;
    return std::min(100.,base+c.randomGainPoints*std::min(1.,double(day)/c.randomProgressDays));
}
inline bool chancePassed(double percent,uint64_t seed)
{
    return double(mix(seed)%1000000) < percent*10000.;
}
inline constexpr char arrivalMessage[]="§cA horde has appeared!";
// Literal returned by Undead Nights' PlayerEntityBedSleepingMessageMixin.
inline constexpr char bedDeniedMessage[]="§cYou may not rest now; this is a Night of the Undead";
inline constexpr char sunsetMessage[]="§cThe sun is starting to set and you feel uneasy about the coming night...";

struct Point
{
    float x{}, y{}, z{};
    float distance2(Point p) const
    {
        float a = x - p.x, b = y - p.y, c = z - p.z;
        return a * a + b * b + c * c;
    }
};

inline bool canThrow(float distanceSquared, bool visible, int ammo, unsigned cooldown)
{
    return distanceSquared > 5.f && distanceSquared < 18.f && visible && ammo != 0 && cooldown == 0;
}

inline Point throwVelocity(Point feet, Point origin, Point eyes, uint64_t seed)
{
    float x = eyes.x - feet.x, z = eyes.z - feet.z;
    float y = eyes.y - 1.1f - origin.y + .2f * std::sqrt(x*x + z*z);
    float length = std::sqrt(x*x + y*y + z*z);
    if (length == 0) return {};
    auto unit = [&]() { return float(mix(++seed) & 0xffffff) / 16777216.f; };
    auto component = [&](float d) {
        float u = unit();
        return .8f * (d / length + (u - unit()) * .0172275f * 12.f);
    };
    return {component(x), component(y), component(z)};
}

inline bool managedScenario(std::string_view name)
{
    return name == "demolition" || name == "stacking" || name == "climbing" ||
           name == "breaking" || name == "navigation" || name == "speed";
}

struct Variant
{
    std::string name, entity;
    uint32_t first, weight;
    float speed;
    float health = 1, damage = 1;
};
inline std::vector<Variant> registry(const Config &c)
{
    return {{"horde", "minecraft:zombie", 0, c.hordeWeight, c.hordeSpeedPercent / 100.f, c.hordeHealthPercent / 100.f,
             c.hordeDamagePercent / 100.f},
            {"elite", "minecraft:zombie", c.eliteDay, c.eliteWeight, c.eliteSpeedPercent / 100.f,
             c.eliteHealthPercent / 100.f, c.eliteDamagePercent / 100.f},
            {"demolition", "minecraft:zombie", c.demolitionDay, c.demolition ? c.demolitionWeight : 0u, c.demolitionSpeedPercent / 100.f,
             c.demolitionHealthPercent / 100.f, c.demolitionDamagePercent / 100.f}};
}

inline const Variant &choose(const std::vector<Variant> &variants, uint64_t day, uint64_t seed)
{
    uint64_t total = 0;
    for (auto &v : variants)
        if (v.first <= day)
            total += v.weight;
    if (!total)
        throw std::invalid_argument("no eligible zombie");
    auto roll = mix(seed) % total;
    for (auto &v : variants)
        if (v.first <= day)
        {
            if (roll < v.weight)
                return v;
            roll -= v.weight;
        }
    throw std::logic_error("invalid weights");
}

// Random windows have independent history from guaranteed nights.
// Progress is expressed in world ticks, so pausing never consumes a wave.
struct Director
{
    HordeState history;
    bool active = false;
    uint64_t start = 0, end = 0, next = 0, latest = 0;
    uint32_t wave = 0, remaining = 0, size = 0;
    bool random = false, manual = false;
    static uint64_t windowAt(uint64_t time)
    {
        return time / 24000 * 2 + 1 + (time % 24000 >= 12000);
    }
    uint64_t lastWindow = 0, warned = 0;
    uint32_t successes = 0, attempts = 0, stalled = 0, wait = 0;
    bool announced() const { return successes != 0; }
    // A delivered wave can finish long before morning. Keep the night separate
    // from the remaining spawn queue, including across a save and rejoin.
    uint64_t sleepFrom=0, sleepUntil=0;
    bool scheduled(uint64_t day,Config const &c) const
    {
        return c.interval && day>=c.firstDay && (day-c.firstDay)%c.interval==0;
    }
    bool blocksSleep(uint64_t time,bool automatic,Config const &c) const
    {
        if (!c.enabled || !c.hordes || !c.preventSleep) return false;
        if (active && !random && time>=start && time<end && time/24000==start/24000) return true;
        auto day=time/24000;
        if (time%24000<12000) return false;
        if (time>=sleepFrom && time<sleepUntil) return true;
        // Close the dusk gap between the Java warning and the first wave.
        return automatic && scheduled(day,c) && (!history.lastStartedDay || *history.lastStartedDay<day) &&
               time%24000<c.nightStart+c.duration;
    }
    // The first delivered night wave covers manual starts and time skips
    // past dusk. Never repeat the scheduled warning or announce a random horde as a night.
    bool needsNightMessage(Config const &c) const
    {
        return c.warnings && !random && successes==0 && wave==1 &&
               (manual || warned<start/24000+1);
    }
    bool warnAt(uint64_t time,Config const &c) const
    {
        auto day=time/24000;
        return c.enabled && c.hordes && c.warnings && scheduled(day,c) && time%24000>=12000 &&
               time%24000<=c.nightStart && warned<day+1 &&
               (!history.lastStartedDay || *history.lastStartedDay<day);
    }
    void stop(bool completed=false)
    {
        if (!completed && !random) sleepFrom=sleepUntil=0;
        active = manual = false;
        remaining = stalled = wait = 0;
    }
    bool watchDelivery(bool delivered)
    {
        if (!active || !remaining || delivered) stalled = 0;
        // A capped or obstructed queue may expire during an Undead Night.
        // Only an explicit cancellation should release its bed restriction.
        else if (++stalled >= 2400) { stop(true); return true; }
        return false;
    }
    void launch(bool single, uint64_t until, const Config &c)
    {
        active = true;
        manual = false;
        random = single;
        if (!single)
        {
            sleepFrom=latest;
            auto dawn=latest/24000*24000+24000;
            sleepUntil=until>dawn-12000 ? dawn : until;
        }
        start = next = latest;
        end = until;
        wave = remaining = successes = attempts = stalled = wait = 0;
        lastWindow = std::max(lastWindow, windowAt(latest));
        queueWave(c);
    }
    // A command owns the current random window. Only a night command during
    // a due scheduled night can satisfy that calendar entry.
    bool launchManual(bool single, const Config &c)
    {
        if (active || !c.enabled || !c.hordes || !c.interval) return false;
        auto day = latest / 24000;
        auto startTick = day * 24000 + c.nightStart;
        auto until = latest + c.duration;
        if (nextNight(c)==day)
        {
            if (latest < startTick) until = std::min(until,startTick);
            else if (single) return false;
            else history.begin(day,true,c);
        }
        launch(single,until,c);
        manual = true;
        return true;
    }
    void queueWave(const Config &c)
    {
        auto high = random ? c.randomMaximum : c.waveSize;
        auto low = std::min(high, random ? c.randomMinimum : c.waveMinimum);
        auto count = low + mix(start ^ wave) % (high - low + 1);
        auto day = start / 24000;
        auto stage = !random && c.progressive && day >= c.firstDay ? (day - c.firstDay) / c.interval : 0;
        size = remaining = uint32_t(std::min<uint64_t>(500, count * (100 + stage * c.growthPercent) / 100));
        ++wave;
    }
    uint64_t nextNight(const Config &c) const
    {
        uint64_t day = latest / 24000;
        if (latest % 24000 >= c.nightStart + c.duration) ++day;
        if (history.lastStartedDay) day = std::max(day, *history.lastStartedDay + 1);
        auto offset = day > c.firstDay ? day - c.firstDay : 0;
        return c.firstDay + (offset + c.interval - 1) / c.interval * c.interval;
    }
    bool update(uint64_t time, uint64_t worldSeed, bool eligible, const Config &c)
    {
        auto day = time / 24000, hour = time % 24000;
        bool changed = false;
        if (active && (time < latest || time >= end || !c.enabled || !c.hordes))
        {
            stop(time>=end && c.enabled && c.hordes);
            changed = true;
        }
        latest = time;
        if (active && manual && windowAt(time)>lastWindow)
        {
            lastWindow=windowAt(time);
            changed=true;
        }
        if (!c.enabled || !c.hordes || !eligible || !c.interval)
            return changed;
        if (!active)
        {
            bool dueToday = scheduled(day,c);
            bool night = hour >= 12000;
            if (dueToday && night)
            {
                auto until = std::min<uint64_t>(24000, c.nightStart + c.duration);
                if (hour < c.nightStart || hour >= until || !history.begin(day, true, c))
                    return changed;
                launch(false, day * 24000 + until, c);
            }
            else
            {
                auto window = windowAt(time);
                auto chance=randomHordeChance(day,night,c);
                // Random windows begin on Day 0 and are independent of firstDay.
                // Leave a short grace period after sunrise before rolling.
                if ((!night && hour<1000) || window<=lastWindow || chance<=0) return changed;
                lastWindow=window;
                if (!chancePassed(chance,worldSeed^window)) return true;
                launch(true, std::min(time + c.duration, day * 24000 + (night ? 24000 : 12000)), c);
            }
            return true;
        }
        if (!remaining && (random || wave >= c.waves))
        {
            stop(true);
            return true;
        }
        if (!remaining && wait > 0) --wait;
        if (!random && !remaining && (!wait || time >= next) && wave < c.waves)
        {
            queueWave(c);
            changed = true;
        }
        return changed;
    }
    uint32_t budget(uint32_t live, const Config &c) const
    {
        return active && live < c.activeCap ? std::min({remaining, c.spawnPerTick, c.activeCap - live}) : 0;
    }
    bool spawned(const Config &c)
    {
        if (!active || !remaining)
            throw std::logic_error("no pending wave");
        bool first = remaining==size; // first real delivery of this wave
        ++successes;
        if (!--remaining)
        {
            wait = c.waveDelay;
            next = latest + c.waveDelay;
            if (random || wave >= c.waves) stop(true);
        }
        return first;
    }
};

// Search around the player first, then down to ground beneath towers.
// Keep the column scan bounded and let the horizontal/3D caps reject distant sites.
inline int spawnOffset(int probe)
{
    if (probe > 16) return 8 - probe;
    return probe % 2 == 0 ? probe/2 : -(probe+1)/2;
}

inline bool safeFloor(std::string_view name, bool full, bool dry, bool exposed, bool surfacePlayer)
{
    return full && dry && (!surfacePlayer || exposed) && !name.ends_with("leaves") &&
           name != "minecraft:magma" && name != "minecraft:magma_block" &&
           name != "minecraft:cactus" && name != "minecraft:powder_snow" && name != "minecraft:campfire" &&
           name != "minecraft:soul_campfire" && name != "minecraft:lava";
}

// Horizontal distance prevents a cliff or tower from admitting a close column.
struct SpawnRange
{
    unsigned low, high;
    static double distance2(Point a,Point b)
    {
        double x=double(a.x)-b.x, z=double(a.z)-b.z;
        return x*x+z*z;
    }
    bool excludes(Point site,Point player) const { return distance2(site,player)<low*low; }
    double tolerance(Point player) const
    {
        // Bedrock positions use float. Match their precision far from origin.
        return std::clamp(std::max(std::abs(double(player.x)),std::abs(double(player.z)))/8388608.,.001,.5);
    }
    bool contains(Point site,Point player) const
    {
        // Fixed-radius circles allow sub-block rounding only on the outer edge.
        double limit=high+(low==high?tolerance(player):0.);
        return !excludes(site,player) && distance2(site,player)<=limit*limit;
    }
};
inline SpawnRange spawnRange(Config const &c,bool cave)
{
    if (cave) return {c.caveSpawnDistance,c.caveSpawnDistance};
    return {c.minSpawn,c.maxSpawn};
}
// Keep the saved sliders intact. Reserve two chunks for simulation edges
// on larger worlds and extra room for elevation at the four-chunk boundary.
inline SpawnRange effectiveSpawnRange(Config const &c,bool cave,unsigned chunks)
{
    auto requested=spawnRange(c,cave);
    unsigned cap=chunks<=4?40u:std::min(120u,(chunks-2)*16u);
    if (requested.high<=cap) return requested;
    if (requested.low<=cap) return {requested.low,cap};
    auto width=std::min(requested.high-requested.low,chunks<=4?4u:5u);
    return {cap-width,cap};
}
inline bool insideDespawnBuffer(Point site,Point player,unsigned chunks)
{
    // Despawn distance includes height, unlike the horizontal spawn sliders.
    double bound=chunks<=4?42.:124.;
    return site.distance2(player)<=bound*bound;
}
inline bool caveTarget(bool sky,int surfaceY,int feetY)
{
    return !sky && surfaceY>feetY+12;
}
inline bool centered(float x)
{
    return std::abs(x-std::floor(x)-.5f)<=.18f;
}
inline Point candidate(Point center, uint64_t seed, SpawnRange range)
{
    // For equal endpoints sample the circle inside the cleared column, with
    // space for the mob's width. The host checks the final position again.
    Point p{};
    for (unsigned i=0;i<40;++i,seed+=2)
    {
        double angle = 6.28318530718 * (mix(seed) % 65536) / 65536.;
        double radius = range.low + (range.high-range.low)*(mix(seed+1)%65536)/65535.;
        if (range.low==range.high) radius+=range.tolerance(center)*.5;
        double x=center.x+radius*std::cos(angle), z=center.z+radius*std::sin(angle);
        if (range.low!=range.high) { x=std::floor(x)+.5; z=std::floor(z)+.5; }
        p={float(x),center.y,float(z)};
        if (centered(p.x) && centered(p.z) && range.contains(p,center)) break;
    }
    return p;
}
// Java picks a horde origin and varies X and Z independently by up to four
// blocks. Keep that footprint while enforcing the radius on each actor.
struct WaveSite
{
    std::optional<Point> anchor;
    unsigned attempts=0;
    bool underground=false;

    Point choose(Point player,uint64_t seed,SpawnRange range,bool cave)
    {
        // Reselect after sustained obstruction, a changed environment or the
        // player moving beyond reach of every column in the original group.
        if (anchor)
        {
            double r=std::sqrt(SpawnRange::distance2(*anchor,player));
            if (underground!=cave || r+6<range.low || r>range.high+6 || attempts>=32)
                anchor.reset();
        }
        if (!anchor) return candidate(player,seed,range);
        ++attempts;
        for (unsigned i=0;i<48;++i)
        {
            auto x=mix(seed+2*i),z=mix(seed+2*i+1);
            Point p{anchor->x+float(int(x%9)-4),player.y,anchor->z+float(int(z%9)-4)};
            if (range.low==range.high)
            {
                // Follow the configured circle through the nearby columns.
                double radius=range.low+range.tolerance(player)*.5;
                double angle=std::atan2(anchor->z-player.z,anchor->x-player.x)+
                             (double(x%65536)/65535.-.5)*8/radius;
                p.x=float(player.x+radius*std::cos(angle));
                p.z=float(player.z+radius*std::sin(angle));
            }
            if (centered(p.x) && centered(p.z) && range.contains(p,player) &&
                std::abs(p.x-anchor->x)<=4 && std::abs(p.z-anchor->z)<=4) return p;
        }
        return {anchor->x,player.y,anchor->z}; // host rejects an occupied or out-of-range column
    }
    void delivered(Point site,bool cave)
    {
        if (!anchor) anchor=site;
        underground=cave;
        attempts=0;
    }
};
} // namespace undead
