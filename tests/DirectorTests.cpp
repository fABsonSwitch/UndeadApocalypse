#include "Runtime.hpp"
#include "Priority.hpp"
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
    {
        Config options;
        CHECK(ruleName("doMobSpawning","domobspawning") && ruleName("mobGriefing","mobgriefing"));
        CHECK(ruleName("tntExplodes","tntexplodes") && !ruleName("tntExplosionDropDecay","tntexplodes"));
        CHECK(automaticSpawns(false,options) && automaticSpawns(true,options));
        options.independentSpawning=false;
        CHECK(!automaticSpawns(false,options) && automaticSpawns(true,options));
        for (auto id:{"minecraft:zombie","minecraft:drowned","minecraft:husk","minecraft:frostbite",
                     "minecraft:zombie_villager","minecraft:zombie_villager_v2","zombie_villager","zombie_villager_v2",
                     "minecraft:pillager","minecraft:evocation_illager","vindicator","illusioner","ravager"})
        {
            CHECK(!filterHostile(id,false,true,options)); // pre-spawn identifier
            CHECK(!filterHostile(id,true,true,options));  // spawned monster and delayed recheck
        }
        CHECK(filterHostile("other:zombie_villager",true,true,options));
        for (auto id:{"minecraft:creeper","spider","phantom","witch","vex","skeleton"})
            CHECK(filterHostile(id,false,true,options) && !filterHostile(id,true,false,options));
        CHECK(filterHostile("mod:hostile",true,true,options) && !filterHostile("minecraft:cow",false,true,options));
        options.overworldHostileFilter=false;
        CHECK(!filterHostile("creeper",true,true,options));
        for (auto cause:{Cause::Shot,Cause::Blood})
        {
            Memory memory;
            CHECK(memory.remember({{12,64,0},cause,1,32,5,1,180},2,120));
            CHECK(!memory.remember({{0,64,4},Cause::Steps,1,14,1,41,180},42,120));
            CHECK(!memory.remember({{0,64,4},Cause::Impact,1,14,2,43,180},44,120));
            CHECK(memory.remember({{0,64,4},Cause::Steps,1,14,1,123,180},124,120));
            Investigation progress;
            progress.begin(cause,144);
            CHECK(!progress.advanced(146) && !progress.advanced(140) && progress.advanced(121) && !progress.advanced(1));
        }
        auto detour=approachPoint({0,64,0},{12,64,0},true,[](int,int y,int z){return y==64 && z>0;},1);
        CHECK(detour && detour->x>0 && detour->z>0);
        CHECK(randomHordeChance(0,false,options)==15 && randomHordeChance(50,true,options)==22.5 &&
              randomHordeChance(200,true,options)==30);
        options.daytimeChancePercent=options.nighttimeChancePercent=100;
        for (unsigned day:{0u,1u,9u,10u,21u,77u})
        {
            Director roll;
            CHECK(roll.update(day*24000+1000,5,true,options) && roll.random && roll.active);
            roll.stop();
            CHECK(!roll.update(day*24000+7000,5,true,options));
        }
    }
    for (bool front:{true,false})
        for (int mode=0;mode<4;++mode)
        {
            std::vector<int> stack{10,1,11,2,12,4,1,13};
            auto k=[](int n){return n<10?n:0;};
            CHECK(prioritize(stack,k,[](int &a,int &b){std::swap(a,b);},mode&1,mode&2,front)==(mode|4));
            auto expected=std::vector<int>{10,11,12,13};
            for (int bit:{4,2,1})
                if (bit&(mode|4)) expected.insert(front?expected.begin():expected.end(),bit);
            CHECK(stack==expected);
        }
    Config c;
    {
        // A long run of missed rolls cannot leave daytime empty. No credit
        // is consumed until the native spawner accepts an actor.
        PopulationClock day;
        uint64_t miss=0;
        while (chancePassed(100./60.,miss)) ++miss;
        CHECK(day.due(1,1,true,miss,day.needsLocal(1,1,0,c)));
        day.delivered(1);
        for (uint64_t tick=21;tick<401;tick+=20)
            CHECK(!day.due(tick,1,true,miss,day.needsLocal(tick,tick,1,c)));
        CHECK(day.due(401,1,true,miss,day.needsLocal(401,401,1,c)));
        CHECK(!day.due(402,1,true,miss,true));
        CHECK(day.due(421,1,true,miss));
        day.delivered(421);
        CHECK(!day.needsLocal(900,900,2,c) && !day.needsLocal(900,12000,0,c));
        CHECK(day.needsLocal(900,24000,0,c));
        CHECK(!day.due(900,0,true,miss,true));
        CHECK(!day.due(920,1,false,miss,true));
        auto custom=c;
        custom.daytimeLocalMinimum=0;
        CHECK(!day.needsLocal(1000,1000,0,custom));
        custom.daytimeLocalMinimum=8;
        custom.daytimePopulationCap=1;
        CHECK(!day.needsLocal(1000,1000,1,custom));
        CHECK(localOrdinary({10,65,10},{0,64,0},c));
        CHECK(!localOrdinary({0,45,0},{0,64,0},c));
        CHECK(!localOrdinary({80,64,0},{0,64,0},c));
        Point origin{-.75f,65.f,-15.2f};
        auto surface=spawnRange(c,false), cave=spawnRange(c,true);
        CHECK(surface.low==70 && surface.high==75 && cave.low==50 && cave.high==50);
        for (auto chunks:{4u,6u,8u,12u})
        {
            auto active=effectiveSpawnRange(c,false,chunks);
            auto caves=effectiveSpawnRange(c,true,chunks);
            CHECK(active.high==(chunks==4?40:chunks==6?64:75));
            CHECK(active.low==(chunks==4?36:chunks==6?59:70));
            CHECK(caves.low==caves.high && caves.high==(chunks==4?40:50));
            WaveSite group;
            for (unsigned i=0;i<1000;++i)
            {
                auto p=candidate(origin,i,active);
                CHECK(active.contains(p,origin) && insideDespawnBuffer(p,origin,chunks));
                auto q=group.choose(origin,i,active,false);
                CHECK(active.contains(q,origin) && insideDespawnBuffer(q,origin,chunks));
                group.delivered(q,false);
            }
        }
        CHECK(localOrdinary({40,0,0},{},c,4));
        CHECK(!localOrdinary({70,0,0},{},c,4));
        CHECK(localOrdinary({70,0,0},{},c,8));
        CHECK(insideDespawnBuffer({40,12,0},{},4));
        CHECK(!insideDespawnBuffer({40,14,0},{},4));
        CHECK(!insideDespawnBuffer({0,0,44},{},4));
        CHECK(c.minSpawn==70 && c.maxSpawn==75 && c.caveSpawnDistance==50);
        Config tuned=c;
        tuned.minSpawn=20; tuned.maxSpawn=30;
        CHECK(effectiveSpawnRange(tuned,false,4).high==30);
        tuned.maxSpawn=48;
        CHECK(effectiveSpawnRange(tuned,false,4).low==20 && effectiveSpawnRange(tuned,false,4).high==40);
        CHECK(c.activeCap==80 && c.playerCap==100);
        CHECK(caveTarget(false,85,60) && !caveTarget(true,85,60) && !caveTarget(false,68,60));
        CHECK(surface.contains({70,-110,0},{}) && surface.contains({75,8,0},{}));
        CHECK(!surface.contains({69.99f,-120,0},{}) && !surface.contains({75.01f,0,0},{}));
        CHECK(surface.excludes({71,40,0},{61,180,0}) && !surface.excludes({71,40,0},{1,40,0}));
        unsigned north=0, fixed=0;
        for (int seed=0;seed<2000;++seed)
        {
            auto p=candidate(origin,seed,surface);
            north+=p.z<origin.z;
            CHECK(surface.contains(p,origin) && localOrdinary(p,origin,c));
            for (auto circle:{cave,SpawnRange{10,10},SpawnRange{256,256}})
            {
                auto q=candidate(origin,seed,circle);
                if (circle.contains(q,origin) && centered(q.x) && centered(q.z)) ++fixed;
            }
            auto carrier=obstacleCandidate(origin,{0,0,1},seed,true);
            auto digger=obstacleCandidate(origin,{1,0,0},seed,false);
            CHECK(carrier.z>origin.z+3 && carrier.distance2(origin)<36);
            CHECK(digger.x>origin.x+4 && digger.distance2(origin)<49);
        }
        CHECK(north>800 && north<1200 && fixed>5800);
        WaveSite wave;
        Point first=wave.choose(origin,45,surface,false);
        wave.delivered(first,false);
        unsigned different=0;
        for (unsigned seed=0;seed<2000;++seed)
        {
            auto q=wave.choose(origin,seed,surface,false);
            CHECK(surface.contains(q,origin) && std::abs(q.x-first.x)<=4 && std::abs(q.z-first.z)<=4);
            if (q.distance2(first)>0) ++different;
            wave.delivered(q,false);
            CHECK(wave.anchor->distance2(first)==0);
        }
        CHECK(different>1800);
        Point moved{origin.x+256,64,origin.z};
        auto fresh=wave.choose(moved,359,surface,false);
        CHECK(!wave.anchor && surface.contains(fresh,moved));
        wave.delivered(fresh,false);
        auto below=wave.choose(moved,489,cave,true);
        CHECK(!wave.anchor && cave.contains(below,moved));
        wave.delivered(below,true);
        for (int i=0;i<100;++i)
        {
            auto p=wave.choose(moved,i,cave,true);
            CHECK(cave.contains(p,moved) && std::abs(p.x-below.x)<=4 && std::abs(p.z-below.z)<=4);
            wave.delivered(p,true);
        }
        for (int i=0;i<33;++i) wave.choose(moved,i,cave,true);
        CHECK(!wave.anchor);
        Point far{70232.25f,70,-45714.f};
        unsigned hits=0;
        for (int seed=0;seed<1000;++seed)
        {
            auto q=candidate(far,seed,cave);
            if (cave.contains(q,far) && centered(q.x) && centered(q.z)) ++hits;
        }
        CHECK(hits>950);
    }
    {
        CHECK(dryCell("minecraft:grass_block","minecraft:air"));
        CHECK(!dryCell("minecraft:stone_slab","minecraft:water"));
        CHECK(!dryCell("minecraft:flowing_lava","minecraft:air"));
        CHECK(floorHeight(63,{},"minecraft:grass_block",true)==64.f);
        CHECK(floorHeight(63,63.5f,"minecraft:stone_slab",false)==63.5f);
        CHECK(!floorHeight(63,{},"minecraft:stone_slab",true));
        CHECK(!floorHeight(63,{},"minecraft:air",false));
        CHECK(!floorHeight(63,{},"minecraft:lava",false));
        CHECK(markLift>0 && markLift<.1f);
        CHECK(shotRadius(0,false,c)==64 && !shotRadius(0,true,c));
        for (auto cause:{Cause::Shot,Cause::Blood})
        {
            Memory lost{{},200,20,10,Cause::Sight,123};
            CHECK(lost.remember({{12,64,8},cause,123,32,4,21,140},22,60));
            CHECK(lost.goal.x==12 && lost.goal.z==8 && lost.cause==cause);
            CHECK(!lost.remember({{},Cause::Steps,123,12,1,23,140},24,60));
        }
    }
    {
        // Reproduce the dev.19 saved carrier with the initial five ticks
        // remaining, five charges and a lost native target behind a barrier.
        int64_t owner=-4294967295LL;
        unsigned timer=5;
        CHECK(!advanceCharge(timer,false) && timer==5);
        CHECK(!chargeTarget(123,-1,owner,9) && !chargeTarget(owner,-1,owner,65));
        for (int t=0;t<5;++t)
            CHECK(advanceCharge(timer,chargeTarget(owner,-1,owner,25))==(t==4));
        CHECK(timer==0);
        CHECK(chargeAction(9,true,false,true,true,5,timer)==ChargeAction::Throw);
        CHECK(chargeAction(9,false,false,true,true,5,0)==ChargeAction::Hold);
        CHECK(chargeAction(25,false,true,true,true,5,0)==ChargeAction::Wall);
        CHECK(chargeAction(4,true,true,true,true,5,0)==ChargeAction::Wall);
        CHECK(chargeAction(9,false,true,false,true,5,0)==ChargeAction::Hold);
        CHECK(chargeAction(9,false,true,true,false,5,0)==ChargeAction::Hold);
        CHECK(chargeAction(9,false,true,true,true,0,0)==ChargeAction::Hold);
        CHECK(chargeAction(9,false,true,true,true,-1,1)==ChargeAction::Hold);
        CHECK(chargeAction(9,true,false,false,true,-1,0)==ChargeAction::Throw);
        CHECK(fuseRoute(true,true,false)==FuseRoute::Native);
        CHECK(fuseRoute(true,true,true)==FuseRoute::Component);
        CHECK(fuseRoute(true,false,true)==FuseRoute::Component);
        CHECK(fuseRoute(true,false,false)==FuseRoute::Blocked);
        CHECK(fuseRoute(false,true,true)==FuseRoute::Blocked && fuseRoute(false,true,false)==FuseRoute::Blocked);
        CHECK(chargeWall("minecraft:dirt",false) && chargeWall("minecraft:stone",false));
        CHECK(!chargeWall("minecraft:dirt",true) && !chargeWall("minecraft:chest",false));
        CHECK(!chargeWall("minecraft:bedrock",false) && !chargeWall("minecraft:diamond_ore",false));
        CHECK(c.hordeBlockBreaking && c.blockBreakingDay==30);
        CHECK(!breachDuration("minecraft:dirt",29,c) && breachDuration("minecraft:dirt",30,c)==15);
        auto disabled=c;
        disabled.breakDoors=disabled.breakGlass=true;
        CHECK(!breachDuration("minecraft:glass",29,disabled));
        disabled.hordeBlockBreaking=false;
        CHECK(!breachDuration("minecraft:glass",30,disabled) && !breachDuration("minecraft:oak_door",100,disabled));
        CHECK(!miningActive(300,disabled) && !scenarioAllowed("breaking",300,true,disabled));
        auto mining=c;
        mining.blockBreakingDay=0;
        CHECK(breachDuration("minecraft:dirt",0,mining)==15);
        CHECK(breachDuration("minecraft:stone",0,mining)==0);
        mining.demolitionTier=2;
        CHECK(breachDuration("minecraft:stone",0,mining)==45);
        CHECK(breachDuration("minecraft:oak_door",0,mining)==90);
        CHECK(!breachDuration("minecraft:chest",0,mining));
        mining.blockBreakingDay=3;
        CHECK(!breachDuration("minecraft:dirt",2,mining));
    }
    {
        // One first opportunity on Day 0, no debt while a cap/rule blocks
        // the session, no spent credit on a failed location.
        PopulationClock clock;
        SpawnLog log;
        CHECK(!clock.due(1,1,false) && clock.credit==1);
        CHECK(!clock.due(20,1,true) && clock.due(21,1,true));
        ++log.attempts;
        CHECK(!log.reject("occupied") && log.accepted==0 && log.rejection=="occupied");
        CHECK(clock.due(41,1,true));
        ++log.attempts;
        CHECK(log.accept(123,{0,62,0},41) && log.accepted==1 && log.lastTick==41);
        clock.delivered();
        CHECK(clock.wait(41,1)>1100 && clock.wait(41,1)<=1200);
        CHECK(spawnBlocker(true,true,true,true,23,24).empty());
        CHECK(!spawnBlocker(true,true,true,true,24,24).empty());
        CHECK(!spawnBlocker(true,false,true,true,0,24).empty());
        CHECK(!spawnBlocker(true,true,false,true,0,24).empty());
        CHECK(!spawnBlocker(true,true,true,false,0,24).empty());
        for (unsigned rate:{1,3,6,60})
        {
            PopulationClock minute;
            unsigned count=0;
            for (int tick=1;tick<=12000;++tick)
                if (minute.due(tick,rate,true)) { ++count; minute.delivered(); }
            CHECK(count>=rate*10 && count<=rate*10+1);
        }
        CHECK(usableGround("minecraft:grass_block",true) && usableGround("minecraft:sand",true));
        CHECK(!usableGround("minecraft:oak_leaves",true) && !usableGround("minecraft:stone_slab",true));
        CHECK(!usableGround("minecraft:stone",false) && !clearSpace(false,"minecraft:stone","minecraft:air"));
        CHECK(clearSpace(false,"minecraft:short_grass","minecraft:air"));
        CHECK(!clearSpace(true,"minecraft:air","minecraft:water"));
        CHECK(!clearSpace(false,"minecraft:flowing_lava","minecraft:air"));
        CHECK(!scenarioAllowed("demolition",0,false,c) && scenarioAllowed("demolition",0,true,c));
        CHECK(scenarioAllowed("demolition",30,false,c) && ammoFor(c)==5);
        CHECK(terrainDamage(c,true,true) && !terrainDamage(c,true,false) && !terrainDamage(c,false,true));
        auto off=c;
        off.demolition=false;
        off.demolitionAmmo=0;
        CHECK(ammoFor(off)==-1 && !scenarioAllowed("demolition",30,true,off));
        CHECK(!scenarioAllowed("breaking",29,true,c) && scenarioAllowed("breaking",30,true,c));
        off.hordeBlockBreaking=true;
        off.blockBreakingDay=10;
        CHECK(!scenarioAllowed("breaking",0,true,off) && scenarioAllowed("breaking",10,false,off));
        CHECK(supportContact(2,{},1,{.60f,0,0},100,false));
        CHECK(!supportContact(2,{},1,{1,0,0},100,false));
        CHECK(!supportContact(2,{0,2,0},1,{},100,false));
        CHECK(!supportContact(2,{0,1.5f,0},1,{},100,true));
        CHECK(!canStack({}, {1,0,0},true,true,false) && !canStack({}, {50,6,0},true,true,false));
        for (auto height:{2,3,5,10})
        {
            Point feet{};
            for (int level=0;level<height;++level)
            {
                Point base{.6f,float(level),0};
                CHECK(canStack(feet,{1,float(height),0},true,true,false));
                CHECK(supportContact(level+2,feet,level+1,base,100,false));
                auto step=assistedClimb(55,200,true,float(height)-feet.y);
                CHECK(step>0 && step<=.20f);
                feet.y+=1;
            }
            CHECK(!canStack(feet,{1,float(height),0},true,true,false));
        }
        CHECK(sightLimit(true,true,false,c)==2 && sightLimit(false,true,false,c)==32);
        int calls=0;
        auto clear=[&]{ ++calls; return true; };
        CHECK(!exposed(17*17,sightLimit(true,false,false,c),true,clear) && calls==0);
        CHECK(!exposed(1,16,false,clear) && calls==0);
        CHECK(!exposed(1,16,true,[]{return false;}));
        CHECK(exposed(1,16,true,clear) && calls==1);
        Memory search;
        Signal shot{{8,1,2},Cause::Shot,41,40,8,1,50};
        CHECK(search.remember(shot,2,20));
        shot.pos.x=40;
        CHECK(!search.remember(shot,3,20) && search.goal.x==8 && search.expires==22);
        CHECK(causeName(search.cause)=="gunshot");
        CHECK(!search.remember(shot,23,20));
    }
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
    {
        CHECK(c.randomizeEncounters && !c.daylightBurning);
        CHECK(randomHordeChance(0,false,c)==15 && randomHordeChance(50,true,c)==22.5);
        CHECK(randomHordeChance(100,false,c)==30 && randomHordeChance(99999,true,c)==30);
        Config odds=c;
        odds.daytimeChancePercent=0;
        odds.nighttimeChancePercent=97;
        CHECK(randomHordeChance(100,false,odds)==0 && randomHordeChance(100,true,odds)==100);
        odds.progressive=false;
        CHECK(randomHordeChance(100,true,odds)==97);
        CHECK(!chancePassed(0,0) && chancePassed(100,0));
        PopulationClock retry;
        CHECK(!retry.due(0,1,false,1) && retry.due(20,1,true,2));
        CHECK(retry.due(40,1,true,3) && retry.wait(41,1,true)==19);
        retry.delivered();
        CHECK(!retry.due(60,0,true,4) && retry.due(80,60,true,5));
        for (auto day:{0u,100u})
        {
            PopulationClock roll;
            roll.delivered();
            int count=0;
            for (unsigned i=1;i<=60000;++i)
                if (roll.due(i*20,daytimeRate(day,c),true,i)) { ++count; roll.delivered(); }
            CHECK(std::abs(count-1000*daytimeRate(day,c)) < 100*daytimeRate(day,c));
        }
        CHECK(awarenessScale(0,c)==1 && awarenessScale(100,c)==1.25f);
        CHECK(sightLimit(true,false,false,c,50)==18 && sightLimit(true,false,true,c,100)==30);
        CHECK(sightLimit(true,true,true,c,100)==2 && sightLimit(false,false,false,c,100)==32);
        odds.progressiveAwareness=false;
        CHECK(sightLimit(true,false,false,odds,100)==16 && awarenessScale(100,odds)==1);
    }
    c.awarenessEndPercent = 100;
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
    CHECK(!scale.update(11500, true, c) && scale.partialDays == 0 && scale.bonusPercent == 10);
    c.countWorldDays = false;
    CHECK(!scale.update(24000 * 10 + 11500, false, c) && scale.partialDays == 0);
    c = Config{};
    CHECK(ordinarySight(true,c) == 2 && ordinarySight(false,c) == 16);
    CHECK(ordinarySight(false,c,true)==24 && ordinarySight(true,c,true)==2);
    CHECK(quietStep(false,true,c) && quietStep(true,false,c) && !quietStep(false,false,c));
    CHECK(shotRadius(80,false,c)==80 && shotRadius(80,true,c)==28);
    CHECK(std::abs(screamVolume(c)-4.8f)<.0001f);
    CHECK(std::string(hordeCue(true,true))=="ua.horde");
    CHECK(std::string(hordeCue(true,false))=="raid.horn" && std::string(hordeCue(false,true))=="raid.horn");
    CHECK(std::string(arrivalMessage)=="§cA horde has appeared!");
    CHECK(std::string(sunsetMessage)=="§cThe sun is starting to set and you feel uneasy about the coming night...");
    c.tissouAudio=false;
    c.volumePercent=0;
    CHECK(std::abs(screamVolume(c)-4.8f)<.0001f);
    c.hordeSound=false;
    CHECK(screamVolume(c)==0);
    c=Config{};
    for (float height : {2.f,3.f,4.f,12.f})
    {
        CHECK(canStack({}, {1,height,0},true,true,false));
        CHECK(canStack({}, {0,height,0},false,true,false));
        CHECK(!canStack({}, {6,height,6},false,true,false));
        CHECK(!canStack({}, {1,height,0},true,false,false));
        CHECK(!canStack({}, {1,height,0},true,true,true));
    }
    CHECK(!canStack({}, {1,0,0},false,true,false));
    CHECK(supportsClimb(2,0,1,0) && !supportsClimb(1,0,2,0));
    CHECK(!supportsClimb(1,0,1,0) && !supportsClimb(2,4,1,0) && supportsClimb(1,1.9f,2,0));
    CHECK(safeFloor("minecraft:grass_block",true,true,true,true));
    CHECK(!safeFloor("minecraft:oak_leaves",true,true,true,true));
    CHECK(!safeFloor("minecraft:stone",true,true,false,true));
    CHECK(!safeFloor("minecraft:stone",true,false,true,false));
    CHECK(!safeFloor("minecraft:magma",true,true,true,false));
    CHECK(hardnessTicks(.6f,1)==18 && hardnessTicks(.61f,1)==0);
    CHECK(hardnessTicks(3,2)==90 && hardnessTicks(3.5f,2)==0 && hardnessTicks(20,3)==600);
    CHECK(!hardnessTicks(-1,3) && !hardnessTicks(21,3));
    CHECK(!demolitionTicks("minecraft:chest",3) && !demolitionTicks("mod:reinforced_planks",3));
    CHECK(!breachReady(5,49,45,2,true) && breachReady(5,50,45,9,true));
    CHECK(!breachReady(5,50,45,10,true) && !breachReady(5,50,45,1,false));
    PlayerTrace alice,bob;
    CHECK(!alice.injury(20,20,0) && !bob.injury(20,20,0));
    CHECK(alice.injury(12,20,1) && !alice.injury(12,20,2));
    CHECK(alice.injury(11,20,3) && !alice.injury(11,20,602));
    CHECK(alice.injury(11,20,603) && !alice.injury(20,20,604));
    CHECK(!bob.injury(20,20,605) && bob.bleedAt==0);
    CHECK(!bob.landed(true) && !bob.landed(false) && bob.landed(true) && !bob.landed(true));
    Field trail;
    trail.emit({{1,0,0},Cause::Blood,1,38,4,1,601});
    trail.emit({{2,0,0},Cause::Blood,1,38,4,10,610});
    CHECK(trail.count(Cause::Blood,11)==1 && trail.best({},11)->pos.x==1);
    trail.emit({{8,0,0},Cause::Blood,1,38,4,30,630});
    CHECK(trail.best({},31,11)->pos.x==8);
    CHECK(!trail.best({30,0,0},600));
    Memory scent;
    auto latest = trail.best({},31,11);
    CHECK(scent.remember(*latest,31,900) && scent.expires==630);
    CHECK(!scent.remember(*latest,630,900));
    trail.rain(580,[](Point p){return p.x>5;});
    CHECK(trail.count(Cause::Blood,591)==1);
    trail.prune(630);
    CHECK(trail.cellCount()==0);
    for (int i=0;i<60;++i) trail.emit({{5,0,0},Cause::Shot,9,64,8,uint64_t(i),uint64_t(i)+100});
    CHECK(trail.count(Cause::Shot,60)==1);
    trail.emit({{2,0,0},Cause::Steps,9,12,10,60,160});
    CHECK(trail.best({},61,0,2,true)->type==Cause::Shot);
    Director run;
    Config waves;
    waves.waveMinimum=waves.waveSize=2;
    waves.waveDelay=2;
    waves.waves=2;
    CHECK(!run.warnAt(251999,waves) && run.warnAt(252000,waves));
    run.warned=11;
    CHECK(!run.warnAt(252001,waves));
    CHECK(!run.blocksSleep(251999,true,waves) && run.blocksSleep(252000,true,waves));
    CHECK(!run.blocksSleep(252000,false,waves));
    CHECK(run.update(253000,1,true,waves));
    CHECK(!run.needsNightMessage(waves));
    Director skippedSunset;
    CHECK(skippedSunset.update(253001,1,true,waves) && skippedSunset.needsNightMessage(waves));
    CHECK(skippedSunset.spawned(waves) && !skippedSunset.needsNightMessage(waves));
    Director manualWarning;
    manualWarning.latest=13000;
    CHECK(manualWarning.launchManual(false,waves) && manualWarning.needsNightMessage(waves));
    CHECK(manualWarning.spawned(waves) && !manualWarning.needsNightMessage(waves));
    manualWarning.stop();
    CHECK(manualWarning.launchManual(true,waves) && !manualWarning.needsNightMessage(waves));
    CHECK(run.spawned(waves) && !run.spawned(waves));
    CHECK(!run.update(253000,1,true,waves));
    CHECK(run.update(253000,1,true,waves) && run.wave==2);
    CHECK(run.spawned(waves) && !run.spawned(waves));
    CHECK(run.blocksSleep(263999,true,waves) && !run.blocksSleep(264000,true,waves));
    waves.preventSleep=false;
    CHECK(!run.blocksSleep(260000,true,waves));
    waves.preventSleep=true;
    Director ordinary;
    ordinary.latest=13000;
    CHECK(ordinary.launchManual(true,waves) && !ordinary.blocksSleep(13000,true,waves));
    ordinary.stop();
    CHECK(ordinary.launchManual(false,waves) && ordinary.blocksSleep(13000,false,waves));
    ordinary.stop();
    CHECK(!ordinary.blocksSleep(13000,true,waves));
    CHECK(!run.active && !run.remaining && run.successes==4);
    CHECK(!run.update(253001,1,true,waves));
    run.launch(true,254000,waves);
    for (int i=0;i<2399;++i) CHECK(!run.watchDelivery(false));
    CHECK(run.watchDelivery(false) && !run.active && run.remaining==0);
    Director capped;
    CHECK(capped.update(253000,0,true,waves));
    for (int i=1;i<2400;++i) CHECK(!capped.watchDelivery(false));
    CHECK(capped.watchDelivery(false) && capped.blocksSleep(263999,true,waves));
    CHECK(!capped.blocksSleep(264000,true,waves));
    Director late;
    late.latest=23000;
    CHECK(late.launchManual(false,waves) && late.blocksSleep(23999,false,waves));
    CHECK(!late.blocksSleep(24000,false,waves));
    Director missed;
    auto seed=uint64_t{};
    while (chancePassed(15,seed^Director::windowAt(6000))) ++seed;
    CHECK(missed.update(6000,seed,true,waves) && !missed.active);
    CHECK(missed.lastWindow==Director::windowAt(6000) && !missed.update(6001,seed,true,waves));
    Config guaranteed;
    guaranteed.daytimeChancePercent=guaranteed.nighttimeChancePercent=100;
    Director command;
    command.latest=240000;
    CHECK(command.launchManual(false,guaranteed) && command.manual);
    CHECK(!command.launchManual(true,guaranteed));
    command.stop();
    CHECK(command.nextNight(guaranteed)==10);
    CHECK(!command.update(246000,0,true,guaranteed));
    CHECK(command.update(253000,0,true,guaranteed) && command.active && !command.manual);
    CHECK(command.nextNight(guaranteed)==20);
    Director afterStop;
    afterStop.latest=38000;
    CHECK(afterStop.launchManual(false,guaranteed));
    afterStop.stop();
    CHECK(!afterStop.update(38001,0,true,guaranteed) && !afterStop.active);
    Director dusk;
    dusk.latest=11999;
    CHECK(dusk.launchManual(true,guaranteed));
    dusk.update(12000,0,true,guaranteed);
    CHECK(dusk.active && dusk.manual && dusk.start==11999);
    dusk.stop();
    CHECK(!dusk.update(12001,0,true,guaranteed));
    Director due;
    due.latest=253000;
    CHECK(!due.launchManual(true,guaranteed));
    CHECK(due.launchManual(false,guaranteed) && due.nextNight(guaranteed)==20);
    Director priority;
    priority.latest=252000;
    CHECK(priority.launchManual(true,guaranteed));
    CHECK(priority.update(253000,0,true,guaranteed) && !priority.random && !priority.manual);
    CHECK(managedScenario("speed") && managedScenario("stacking") && !managedScenario("blindness"));
    for (int height : {2,3,5,10,24})
    {
        bool found=false;
        for (int probe=0;probe<=32;++probe)
            if (spawnOffset(probe)==-height) found=true;
        CHECK(found);
        auto toward=approachPoint({-5.5f,64,.5f},{.5f,64.f+height,.5f},false,
            [](int x,int y,int){return y==64 && x<0;});
        CHECK(toward && toward->y==64 && toward->x==-.5f);
    }
    CHECK(!approachPoint({}, {1,0,0},false,[](int,int,int){return false;}));
    auto leg=approachPoint({}, {50,0,0},true,[](int,int,int){return true;});
    CHECK(leg && leg->x==6);
    Field rain;
    rain.emit({{10,0,0},Cause::Blood,1,38,4,1,601});
    Memory remembered;
    auto stain=rain.best({9,0,0},465);
    CHECK(stain && remembered.remember(*stain,465,180));
    CHECK(rain.live(remembered,465));
    for (uint64_t tick=480;tick<=520;tick+=20) rain.rain(tick,[](Point){return true;});
    CHECK(!rain.live(remembered,530) && !rain.count(Cause::Blood,530));
    Field signals;
    signals.emit({{1,0,0},Cause::Shot,1,64,8,42,142});
    signals.emit({{3,0,0},Cause::Steps,1,12,1,75,175});
    CHECK(signals.best({},76,42,0,false,8)->type==Cause::Steps);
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
    CHECK(d.budget(80, c) == 0 && d.budget(79, c) == 1 && d.budget(0, c) == 2);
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
        scene.emit({candidate({}, i, spawnRange(c,false)), Cause::Shot, i, 64, 4, 0, 2000});
    for (int n : {10, 24, 25, 50, 100, 150, 200})
    {
        std::vector<Point> positions;
        for (int j = 0; j < n; ++j)
            positions.push_back(candidate({}, 1234 + j, spawnRange(c,false)));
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
