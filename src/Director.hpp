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
    void stop()
    {
        active = manual = false;
        remaining = stalled = wait = 0;
    }
    bool watchDelivery(bool delivered)
    {
        if (!active || !remaining || delivered) stalled = 0;
        else if (++stalled >= 2400) { stop(); return true; }
        return false;
    }
    void launch(bool single, uint64_t until, const Config &c)
    {
        active = true;
        manual = false;
        random = single;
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
            stop();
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
            bool scheduled = day >= c.firstDay && (day - c.firstDay) % c.interval == 0;
            bool night = hour >= 12000;
            if (scheduled && night)
            {
                auto until = std::min<uint64_t>(24000, c.nightStart + c.duration);
                if (hour < c.nightStart || hour >= until || !history.begin(day, true, c))
                    return changed;
                launch(false, day * 24000 + until, c);
            }
            else
            {
                auto window = windowAt(time);
                auto chance = night ? c.nighttimeChancePercent : c.daytimeChancePercent;
                if ((!night && hour < 6000) || window <= lastWindow || mix(worldSeed ^ window) % 100 >= chance)
                    return changed;
                lastWindow = window;
                launch(true, std::min(time + c.duration, day * 24000 + (night ? 24000 : 12000)), c);
            }
            return true;
        }
        if (!remaining && (random || wave >= c.waves))
        {
            stop();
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
        bool first = !announced();
        ++successes;
        if (!--remaining)
        {
            wait = c.waveDelay;
            next = latest + c.waveDelay;
            if (random || wave >= c.waves) stop();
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

inline Point candidate(Point center, uint64_t seed, const Config &c)
{
    double angle = 6.28318530718 * (mix(seed) % 65536) / 65536.;
    double radius = c.minSpawn + (c.maxSpawn - c.minSpawn) * (mix(seed + 1) % 65536) / 65535.;
    return {float(std::floor(center.x + radius * std::cos(angle)) + .5), center.y,
            float(std::floor(center.z + radius * std::sin(angle)) + .5)};
}
} // namespace undead
