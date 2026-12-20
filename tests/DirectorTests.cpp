#include "Awareness.hpp"
#include <chrono>
#include <iostream>
using namespace undead;
#define CHECK(x)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(x))                                                                                                      \
        {                                                                                                              \
            std::cerr << "Failed line " << __LINE__ << std::endl;                                                      \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (false)
int main()
{
    Config c;
    for (auto type : {"minecraft:zombie","minecraft:husk","minecraft:drowned","minecraft:frostbite"})
    {
        CHECK(filteredBaby(type, true, c.removeBabyUndead));
        CHECK(!filteredBaby(type, false, true));
        CHECK(!filteredBaby(type, true, false));
    }
    CHECK(!filteredBaby("minecraft:villager", true, true));
    CHECK(woolSurface("minecraft:white_wool") && woolSurface("minecraft:red_carpet"));
    CHECK(!woolSurface("minecraft:stone"));
    for (int seed = 0; seed < 100; ++seed)
    {
        auto force = climbImpulse(seed, 100, false);
        CHECK(force >= 0 && force <= .16f);
        CHECK(climbImpulse(seed, 100, true) == force * 2);
    }
    CHECK(daytimeRate(0,c) == 1 && daytimeRate(50,c) == 3.5);
    CHECK(daytimeRate(100,c) == 6 && daytimeRate(101,c) == 6);
    CHECK(demolitionTicks("minecraft:stone", 1) == 0);
    CHECK(demolitionTicks("minecraft:stone", 2) == 45);
    CHECK(!demolitionTicks("minecraft:bedrock", 3));
    c.awarenessStartPercent = 50;
    CHECK(awarenessScale(50,c) == .75f && awarenessScale(150,c) == 1.f);
    Field blood;
    blood.emit({{}, Cause::Blood, 1, 20, 3, 1, 30});
    blood.emit({{}, Cause::Steps, 1, 20, 1, 1, 30});
    CHECK(blood.count(Cause::Blood, 2) == 1 && blood.count(Cause::Blood, 30) == 0);
    blood.clear(Cause::Blood);
    CHECK(blood.best({},2)->type == Cause::Steps);
    CHECK(!canThrow(5, true, 1, 0) && !canThrow(18, true, 1, 0));
    CHECK(canThrow(9, true, -1, 0) && canThrow(12, true, 1, 0));
    CHECK(!canThrow(10, false, 5, 0) && !canThrow(12, true, 0, 0) && !canThrow(9, true, 1, 1));
    auto launch = throwVelocity({}, {.5f,.5f,.5f}, {3,1.6f,0}, 100);
    CHECK(launch.x > .5f && launch.x < 1.f && std::abs(launch.z) < .17f);
    SpeedScale scale;
    CHECK(!scale.update(11499, true, c));
    CHECK(scale.update(11500, true, c));
    CHECK(scale.multiplier(4, c) == 1.f && scale.partialDays == 0);
    c.dynamicSpeedScaling = true;
    c.speedGainPercent = 5;
    c.speedPerExtraPlayerPercent = 2;
    c.maxSpeedBonusPercent = 15;
    CHECK(scale.update(24000 * 20 + 11500, true, c));
    CHECK(scale.bonusPercent == 10 && scale.partialDays == 0);
    CHECK(!scale.update(24000 * 20 + 11501, true, c));
    CHECK(scale.multiplier(2, c) == 1.12f && scale.multiplier(10,c) == 1.15f);
    CHECK(scale.update(11500, true, c) && scale.partialDays == 1);
    c.countWorldDays = false;
    CHECK(scale.update(24000 * 10 + 11500, false, c) && scale.partialDays == 1);
    c = Config{};
    CHECK(ordinarySight(true,c) == 2 && ordinarySight(false,c) == 8);
    Director schedule;
    CHECK(schedule.nextNight(c) == 10);
    schedule.latest = 10 * 24000 + 11500;
    CHECK(schedule.nextNight(c) == 10);
    schedule.history.lastStartedDay = 10;
    CHECK(schedule.nextNight(c) == 20);
    schedule.latest = 100 * 24000 + 23500;
    CHECK(schedule.nextNight(c) == 110);
    Director sameDay;
    c.daytimeChancePercent = 100;
    CHECK(sameDay.update(246000, 1, true, c) && sameDay.random);
    CHECK(sameDay.remaining >= 10 && sameDay.remaining <= 24);
    auto pending = sameDay.remaining;
    CHECK(!sameDay.update(247000, 1, true, c) && sameDay.remaining == pending);
    CHECK(sameDay.update(253000, 1, true, c) && !sameDay.random && sameDay.active);
    c.nighttimeChancePercent = c.daytimeChancePercent = 0;
    c.waveMinimum = c.waveSize = 50;
    Director d;
    for (int i = -5000; i <= 5000; ++i)
        CHECK(appearanceSlot(i) >= 1 && appearanceSlot(i) <= 1633);
    auto entries = registry(c);
    for (int i = 0; i < 1000; ++i)
        CHECK(choose(entries, 10, i).name == "horde");
    constexpr auto t = 253000;
    CHECK(!d.update(t - 1, 0, true, c));
    CHECK(!d.update(t, 0, false, c));
    CHECK(d.update(t, 0, true, c) && d.remaining == 50 && d.wave == 1);
    CHECK(d.budget(100, c) == 0 && d.budget(99, c) == 1 && d.budget(0, c) == 2);
    for (int i = 0; i < 50; ++i)
        d.spawned(c);
    CHECK(!d.update(t + 599, 0, true, c) && d.remaining == 0);
    auto restored = d;
    CHECK(restored.update(t + 600, 0, true, c) && restored.wave == 2);
    CHECK(restored.update(t, 0, true, c) && !restored.active);
    CHECK(!restored.update(t + 601, 0, true, c));
    CHECK(d.update(t + 10000, 0, true, c) && !d.active);
    CHECK(!d.update(t + 1, 0, true, c));
    CHECK(d.update(t + 240000, 0, true, c) && d.size == 55);
    c.daytimeChancePercent = 100;
    CHECK(d.update(21 * 24000 + 6000, 12, true, c) && d.active);
    CHECK(!d.update(21 * 24000 + 7000, 12, true, c));
    CHECK(d.update(21 * 24000 + 12000, 12, true, c) && !d.active);
    CHECK(d.update(30 * 24000 + 6000, 12, true, c) && d.random);
    std::vector<Variant> v = {{"a", "z", 0, 1, 1}, {"b", "z", 20, 999, 1}};
    CHECK(choose(v, 19, 1).name == "a" && choose(v, 20, 1).name == "b");
    Field f;
    Point p{-65, 0, -64};
    f.emit({p, Cause::Shot, 1, shotRadius(64, true, c), 5, 1, 21});
    CHECK(!f.best({-20, 0, -64}, 2));
    f.emit({p, Cause::Shot, 1, shotRadius(64, false, c), 5, 2, 22});
    CHECK(f.best({-20, 0, -64}, 2) && !f.best(p, 22));
    f.emit({p, Cause::Scent, 2, 20, 1, 3, 40});
    CHECK(f.best(p, 4)->type == Cause::Shot && f.best(p, 24)->source == 2);
    Memory m;
    CHECK(m.remember(*f.best(p, 4), 4, 40));
    CHECK(!m.remember(*f.best(p, 4), 5, 40) && m.expires == 44);
    c.sound = false;
    CHECK(shotRadius(64, false, c) == 0);
    for (int i = 0; i < 3000; ++i)
        f.emit({{i * 128.f, 0, 0}, Cause::Shot, i, 64, 4, 0, 200});
    CHECK(f.cellCount() <= 512);
    Field scene;
    for (int i = 0; i < 256; i++)
        scene.emit({candidate({}, i, c), Cause::Shot, i, 64, 4, 0, 2000});
    for (int n : {10, 24, 25, 50, 100, 150, 200})
    {
        std::vector<Point> positions;
        for (int j = 0; j < n; ++j)
            positions.push_back(candidate({}, 1234 + j, c));
        auto start = std::chrono::steady_clock::now();
        int hits = 0;
        for (int tick = 0; tick < 1000; ++tick)
            for (auto pt : positions)
                hits += scene.best(pt, tick).has_value();
        std::cout << n << " agents: "
                  << std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 1000
                  << " us/pass, " << hits << " hits\n";
        CHECK(hits == n * 1000);
    }
}
