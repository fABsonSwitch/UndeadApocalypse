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
        if (time % 24000 < 11500 || day == checkedDay)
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

struct Point
{
    float x{}, y{}, z{};
    float distance2(Point p) const
    {
        float a = x - p.x, b = y - p.y, c = z - p.z;
        return a * a + b * b + c * c;
    }
};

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
            {"demolition", "minecraft:zombie", c.demolitionDay, c.demolitionWeight, c.demolitionSpeedPercent / 100.f,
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

// A scheduled night takes priority over the optional noon roll.
// Progress is expressed in world ticks, so pausing never consumes a wave.
struct Director
{
    HordeState history;
    bool active = false;
    uint64_t start = 0, end = 0, next = 0, latest = 0;
    uint32_t wave = 0, remaining = 0, size = 0;
    bool update(uint64_t time, uint64_t worldSeed, bool eligible, const Config &c)
    {
        auto day = time / 24000, hour = time % 24000;
        bool changed = false;
        if (active && (time < latest || time >= end || !c.enabled || !c.hordes))
        {
            active = false;
            changed = true;
        }
        latest = time;
        if (!c.enabled || !c.hordes || !eligible || !c.interval)
            return changed;
        if (!active)
        {
            if (history.lastStartedDay && day <= *history.lastStartedDay)
                return changed;
            bool scheduled = day >= c.firstDay && (day - c.firstDay) % c.interval == 0;
            uint64_t when = scheduled ? c.nightStart : 6000;
            auto until = std::min<uint64_t>(when + c.duration, scheduled ? 24000 : 12000);
            if (hour < when || hour >= until)
                return changed;
            if (scheduled)
            {
                if (!history.begin(day, true, c))
                    return changed;
            }
            else
            {
                if (mix(worldSeed ^ day) % 100 >= c.daytimeChancePercent)
                    return changed;
                history.lastStartedDay = day;
            }
            active = true;
            start = next = time;
            end = day * 24000 + until;
            wave = remaining = 0;
            auto stage = scheduled && c.progressive ? (day - c.firstDay) / c.interval : 0;
            size = static_cast<uint32_t>(std::min<uint64_t>(500, c.waveSize * (100 + stage * c.growthPercent) / 100));
            changed = true;
        }
        if (!remaining && time >= next && wave < c.waves)
        {
            ++wave;
            remaining = size;
            changed = true;
        }
        return changed;
    }
    uint32_t budget(uint32_t live, const Config &c) const
    {
        return active && live < c.activeCap ? std::min({remaining, c.spawnPerTick, c.activeCap - live}) : 0;
    }
    void spawned(const Config &c)
    {
        if (!active || !remaining)
            throw std::logic_error("no pending wave");
        if (!--remaining)
            next = latest + c.waveDelay;
    }
};

inline Point candidate(Point center, uint64_t seed, const Config &c)
{
    double angle = 6.28318530718 * (mix(seed) % 65536) / 65536.;
    double radius = c.minSpawn + (c.maxSpawn - c.minSpawn) * (mix(seed + 1) % 65536) / 65535.;
    return {float(std::floor(center.x + radius * std::cos(angle)) + .5), center.y,
            float(std::floor(center.z + radius * std::sin(angle)) + .5)};
}
} // namespace undead
