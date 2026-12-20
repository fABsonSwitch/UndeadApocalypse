#include "Awareness.hpp"
#include "Resources.hpp"
#include "Storage.hpp"
#include <deque>
#include <mc/network/packet/PlaySoundPacket.h>
#include <ll/api/command/CommandHandle.h>
#include <ll/api/command/CommandRegistrar.h>
#include <ll/api/event/EventBus.h>
#include <ll/api/event/command/ServerCommandRegisterEvent.h>
#include <ll/api/event/entity/ActorHurtEvent.h>
#include <ll/api/event/entity/MobDieEvent.h>
#include <ll/api/event/player/PlayerDestroyBlockEvent.h>
#include <ll/api/event/player/PlayerInteractBlockEvent.h>
#include <ll/api/event/player/PlayerJumpEvent.h>
#include <ll/api/event/player/PlayerPlaceBlockEvent.h>
#include <ll/api/event/server/ServerStoppingEvent.h>
#include <ll/api/event/world/ServerLevelTickEvent.h>
#include <ll/api/event/world/SpawnMobEvent.h>
#include <ll/api/io/Logger.h>
#include <ll/api/mod/ModManagerRegistry.h>
#include <ll/api/mod/RegisterHelper.h>
#include <mc/deps/vanilla_components/ActorDataDirtyFlagsComponent.h>
#include <mc/entity/components/SynchedActorDataComponent.h>
#include <mc/entity/components/BurnsInDaylightComponent.h>
#include <mc/entity/components_json_legacy/NavigationComponent.h>
#include <mc/server/commands/CommandOrigin.h>
#include <mc/server/commands/CommandOutput.h>
#include <mc/server/commands/CommandOutputParameter.h>
#include <mc/server/commands/CommandPermissionLevel.h>
#include <mc/world/actor/ActorDamageSource.h>
#include <mc/world/actor/ActorDefinitionIdentifier.h>
#include <mc/world/actor/DataItem2.h>
#include <mc/world/actor/ai/navigation/PathNavigation.h>
#include <mc/world/attribute/AttributeInstance.h>
#include <mc/world/attribute/AttributeModifier.h>
#include <mc/world/attribute/MutableAttributeWithContext.h>
#include <mc/world/attribute/SharedAttributes.h>
#include <mc/world/level/BlockDestroySound.h>
#include <mc/world/level/BlockSource.h>
#include <mc/world/level/ShapeType.h>
#include <mc/world/level/Spawner.h>
#include <mc/world/level/block/BlockChangeContext.h>
#include <mc/world/level/storage/GameRuleId.h>
#include <mc/world/level/storage/GameRules.h>
#include <tacz/api/entity/IGunOperator.h>
#include <tacz/api/event/common/GunFirePostEvent.h>
#include <tacz/api/event/common/GunMeleeEvent.h>
#include <tacz/api/event/common/GunReloadEvent.h>
#include <tacz/api/event/server/AmmoHitBlockEvent.h>
#include <mutex>

// Include last. rpcndr.h defines "small", which conflicts with LL's SmallVector.
#include <Windows.h>

namespace undead
{
using namespace ll::event;
using Id = int64_t;
Point point(Vec3 const &v)
{
    return {v.x, v.y, v.z};
}
Point center(BlockPos const &p)
{
    return {p.x + .5f, p.y + .5f, p.z + .5f};
}
Id uid(Actor &a)
{
    return a.getOrCreateUniqueID().rawID;
}
bool overworld(Actor &a)
{
    return !a.isClientSide() && !a.getLevel().isClientSide() && static_cast<int>(a.getDimensionId()) == 0;
}
bool zombie(Actor &a)
{
    return a.getTypeName() == "minecraft:zombie";
}

// Suppress the daylight source itself. Fire from lava, weapons and blocks
// remains under vanilla control. Only restore components removed by this mod.
void daylight(Actor &actor, bool burns)
{
    auto &context = actor.getEntityContext();
    constexpr auto marker = "ua_daylight_protected";
    if (!burns && context.hasComponent<BurnsInDaylightComponent>())
    {
        if (actor.hasTag(marker) || actor.addTag(marker))
        {
            context.removeComponent<BurnsInDaylightComponent>();
            if (actor.isOnFire() && actor.getLevel().getTime() % 24000 < 12000 &&
                actor.getDimensionBlockSource().canSeeSky(actor.getFeetBlockPos()))
                actor.stopFire();
        }
    }
    else if (burns && actor.hasTag(marker))
    {
        if (!context.hasComponent<BurnsInDaylightComponent>())
            context.getOrAddComponent<BurnsInDaylightComponent>().mProtectionSlot = SharedTypes::Legacy::EquipmentSlot::Head;
        actor.removeTag(marker);
    }
}

// Use only existing, type-checked integer metadata. Never allocate a new
// engine data slot or replace a non-default skin owned by another add-on.
bool publish(Actor &a, ActorDataIDs field, int expected, int value)
{
    auto key = static_cast<ushort>(field);
    auto &data = a.mEntityData.get();
    for (auto const &item : *data.mData->mData->mItemsArray)
    {
        if (!item || item->getId() != key)
            continue;
        auto current = item->getData<int>();
        if (!current)
            return false;
        if (*current == value)
            return true;
        if (*current != expected || !item->setData(int(value)))
            return false;
        data.mData->mData->mDirtyFlags->set(key);
        data.mDirtyFlags->mDirtyFlags->set(key);
        return true;
    }
    return false;
}

struct Brain
{
    Memory memory;
    uint64_t retry = 0;
    bool pursuing = false;
    std::optional<BlockPos> obstacle;
    uint64_t since = 0;
    std::string material;
    bool profiled = false;
    unsigned skinAttempts = 0;
    uint64_t retrySkin = 0;
    bool swinging = false;
};
struct Session
{
    std::string id;
    fs::path file;
    World state;
    uint32_t overworldPlayers = 0;
    Field field;
    uint64_t tick = 0, attempt = 0;
    double daytimeCredit = 0;
    uint32_t sounds = 0;
    size_t turn = 0;
    bool dirty = false;
    std::deque<Id> queue;
    std::unordered_map<Id, Brain> brains;
    std::unordered_map<Id, uint64_t> absent;
    void track(Id key)
    {
        if (queue.size() < 2048 && brains.try_emplace(key).second)
            queue.push_back(key);
    }
    void save()
    {
        if (dirty)
        {
            writeFile(file, state.encode(id));
            dirty = false;
        }
    }
    void forget(Id key)
    {
        brains.erase(key);
        absent.erase(key);
        if (state.members.erase(key))
            dirty = true;
    }
};

class Host
{
    ll::mod::NativeMod &mod = *ll::mod::NativeMod::current();
    std::vector<ListenerPtr> listeners;
    std::unique_ptr<Session> world;
    Config cfg;
    bool failed = false;
    bool privateAssets = false;
    fs::file_time_type configTime{};
    std::vector<Variant> variants;
    // Spawn callbacks can run recursively during a server tick. Leave-game
    // callbacks must finish saving before any new session uses the state.
    std::recursive_mutex gate;

    template <class E, class F> void listen(F f)
    {
        auto p = EventBus::getInstance().emplaceListener<E>([this, f = std::move(f)](E &event) {
            std::lock_guard lock(gate);
            f(event);
        });
        if (p)
            listeners.push_back(p);
        else
            mod.getLogger().warn("Event unavailable: {}", typeid(E).name());
    }
    void config()
    {
        auto path = mod.getConfigDir() / "config.json";
        if (!fs::exists(path))
            writeFile(path, defaults());
        auto stamp = fs::last_write_time(path);
        if (stamp == configTime)
            return;
        auto settings = readFile(path);
        auto next = parseConfig(settings);
        if (!settings.contains("dynamicSpeedScaling"))
        {
            // Migrate the old stock preset as a unit. Preserve edited profiles.
            if (next.hordeSpeedPercent == 100 && next.eliteSpeedPercent == 115 &&
                next.demolitionSpeedPercent == 95 && next.randomSpeedPercent == 5)
                for (auto key : {"hordeSpeedPercent","eliteSpeedPercent","demolitionSpeedPercent","randomSpeedPercent"})
                    settings.erase(key);
            if (!settings.contains("waveMinimum"))
            {
                if (next.waveSize == 50) settings.erase("waveSize");
                if (!next.daytimeChancePercent) settings.erase("daytimeChancePercent");
            }
            auto merged = defaults();
            merged.update(settings);
            next = parseConfig(merged);
            writeFile(path, merged);
        }
        cfg = next;
        variants = registry(cfg);
        configTime = stamp;
        if (world)
        {
            world->field = Field{};
            for (auto &[id, b] : world->brains)
            {
                b.profiled = false;
                b.skinAttempts = 0;
                b.memory = {};
            }
        }
        mod.getLogger().info("Loaded host settings");
    }
    void close()
    {
        try
        {
            if (world)
                world->save();
        }
        catch (std::exception const &ex)
        {
            mod.getLogger().error("Save failed: {}", ex.what());
        }
        world.reset();
        failed = false;
    }
    void open(Level &level)
    {
        auto w = std::make_unique<Session>();
        w->id = level.getLevelId();
        if (w->id.empty())
            throw std::runtime_error("No world ID");
        w->file = mod.getDataDir() / (std::to_string(worldKey(w->id)) + ".json");
        if (fs::exists(w->file))
            w->state = World::decode(w->id, readFile(w->file));
        for (auto &[id, m] : w->state.members)
            w->track(id);
        world = std::move(w);
    }
    bool active() const
    {
        return !failed && world && cfg.enabled;
    }
    void noise(Actor &source, Point pos, Cause type, float radius, float priority)
    {
        if (!overworld(source) || !active() || !cfg.sound || !radius || world->sounds >= cfg.eventBudget)
            return;
        auto &w = *world;
        ++w.sounds;
        w.field.emit({pos, type, uid(source), radius, priority, w.tick, w.tick + cfg.soundTicks});
    }

    void weapons()
    {
        namespace ev = tacz::api::event::common;
        using tacz::api::LogicalSide;
        auto t = ll::mod::ModManagerRegistry::getInstance().getMod("tacz");
        if (!t)
            return;
        auto version = t->getManifest().version;
        auto handle = GetModuleHandleW(L"tacz.dll");
        if (!version || version->to_string() != "1.2.0-beta.3" || !handle ||
            !GetProcAddress(handle, "?getCacheProperty@IGunOperator@entity@api@tacz@@QEBA?AV?$optional@"
                                    "VAttachmentCacheProperty@modifier@api@tacz@@@std@@XZ"))
        {
            mod.getLogger().warn("Skipping unsupported TACZ ABI");
            return;
        }
        listen<ev::GunFirePostEvent>([this](ev::GunFirePostEvent &e) {
            if (e.getLogicalSide() != LogicalSide::SERVER || !active() || !cfg.tacz || !cfg.sound ||
                world->sounds >= cfg.eventBudget)
                return;
            auto &a = e.getShooter();
            if (!overworld(a))
                return;
            auto cache = tacz::api::entity::IGunOperator::fromLivingEntity(a).getCacheProperty();
            auto [distance, silent] = cache ? cache->silence : std::pair<int, bool>{int(cfg.fallbackRadius), false};
            noise(a, point(a.getHeadPos()), Cause::Shot, shotRadius(distance, silent, cfg), 8);
        });
        listen<ev::GunReloadEvent>([this](ev::GunReloadEvent &e) {
            if (e.getLogicalSide() == LogicalSide::SERVER && cfg.tacz && !e.isCancelled())
                noise(e.getEntity(), point(e.getEntity().getPosition()), Cause::Reload, cfg.reloadRadius, 2);
        });
        listen<ev::GunMeleeEvent>([this](ev::GunMeleeEvent &e) {
            if (e.getLogicalSide() == LogicalSide::SERVER && cfg.tacz && !e.isCancelled())
                noise(e.getShooter(), point(e.getShooter().getPosition()), Cause::Melee, cfg.meleeRadius, 3);
        });
        using Hit = tacz::api::event::server::AmmoHitBlockEvent;
        listen<Hit>([this](Hit &e) {
            if (cfg.tacz && !e.isCancelled())
                noise(e.getAmmo(), {e.getHitX(), e.getHitY(), e.getHitZ()}, Cause::Impact, cfg.impactRadius, 2);
        });
    }

    static void adjust(Mob &mob, Attribute const &attr, float ratio, bool maximum = false)
    {
        if (ratio == 1)
            return;
        auto value = mob.getMutableAttribute(attr);
        auto *instance = value.mInstance->mPtr;
        if (!instance || !value.mContext->mAttributeMap)
            return;
        static const auto id = mce::UUID::fromString("81dc8fba-5202-4fe2-b525-7770cab52132");
        auto modifier = std::make_shared<AttributeModifier>(
            id, "Undead Apocalypse", ratio - 1, AttributeModifierOperation::OperationMultiplyTotal,
            maximum ? AttributeOperands::OperandMax : AttributeOperands::OperandCurrent, true);
        instance->addModifier(std::move(modifier), value.mContext.get());
    }

    void scream(Player &viewer)
    {
        if (!privateAssets || !cfg.hordeSound || !cfg.tissouAudio) return;
        auto center = viewer.getFeetPos();
        PlaySoundPacket packet;
        packet.mName = "ua.horde";
        packet.mPos = BlockPos{int(std::floor(center.x * 8)), int(std::floor(center.y * 8)), int(std::floor(center.z * 8))};
        packet.mVolume = 4.f * cfg.volumePercent / 100.f;
        packet.mPitch = 1.f;
        packet.mLoopCount = 0;
        packet.mBypassListenerRangeCheck = true;
        packet.sendTo(viewer);
    }

    bool spawn(Player &target, std::vector<Player *> const &players, bool natural = false)
    {
        auto &w = *world;
        auto &level = target.getLevel();
        auto &region = target.getDimensionBlockSource();
        auto seed = mix(w.state.director.start + ++w.attempt + w.tick * 37);
        auto origin = point(target.getFeetPos());
        auto p = candidate(origin, seed, cfg);
        int x = int(std::floor(p.x)), z = int(std::floor(p.z)), cy = int(std::floor(p.y));
        if (!region.hasChunksAt(BlockPos{x, cy, z}, 0, false))
            return false;
        auto &v = choose(variants, w.state.director.start / 24000, seed + 5);
        for (int i = 0; i <= 16; ++i)
        {
            int y = cy + (i % 2 == 0 ? i / 2 : -(i + 1) / 2);
            if (y <= -64 || y >= 319)
                continue;
            if (!region.isSolidBlockingBlock(x, y - 1, z) || !region.getBlock(BlockPos{x, y, z}).isAir() ||
                !region.getBlock(BlockPos{x, y + 1, z}).isAir())
                continue;
            p.y = float(y);
            if (p.distance2(origin) > cfg.maxSpawn * cfg.maxSpawn)
                continue;
            for (auto *a : players)
                if (point(a->getFeetPos()).distance2(p) < cfg.minSpawn * cfg.minSpawn)
                    return false;
            Vec3 pos{p.x, p.y, p.z};
            if (!region
                     .fetchEntities(nullptr, AABB{{p.x - .35f, p.y, p.z - .35f}, {p.x + .35f, p.y + 1.95f, p.z + .35f}},
                                    true, false)
                     .empty())
                return false;
            ActorDefinitionIdentifier type(v.entity);
            auto *mob = level.getSpawner().spawnMob(region, type, nullptr, pos, false, false, false);
            if (!mob)
                return false;
            auto key = uid(*mob);
            if (!mob->isAlive() || !zombie(*mob))
            {
                mob->remove();
                return false;
            }
            if (natural)
            {
                w.track(key);
                return true;
            }
            mob->addTag("ua_horde");
            mob->addTag("ua_variant_" + v.name);
            auto speed =
                v.speed * w.state.speed.multiplier(w.overworldPlayers, cfg) *
                (1.f + (int(mix(seed + 9) % (2 * cfg.randomSpeedPercent + 1)) - int(cfg.randomSpeedPercent)) / 100.f);
            adjust(*mob, SharedAttributes::MOVEMENT_SPEED(), speed);
            if (cfg.swimmingBoost)
                adjust(*mob, SharedAttributes::UNDERWATER_MOVEMENT_SPEED(), speed * 1.25f);
            adjust(*mob, SharedAttributes::ATTACK_DAMAGE(), v.damage);
            adjust(*mob, SharedAttributes::HEALTH(), v.health, true);
            if (v.health > 1)
                mob->heal(mob->getMaxHealth());
            w.state.members[key] = {uid(target), speed, w.state.director.start / 24000, v.name};
            w.track(key);
            auto entry = w.brains.find(key);
            if (entry == w.brains.end())
            {
                w.state.director.spawned(cfg);
                w.dirty = true;
                return true;
            }
            auto &brain = entry->second;
            brain.memory = {origin, w.tick + cfg.memoryTicks, w.tick, 1};
            w.state.director.spawned(cfg);
            w.dirty = true;
            return true;
        }
        return false;
    }

    // Only a sustained approach to the same door or pane can open a breach.
    // The fixed material set never includes container blocks or iron doors.
    bool silentMovement(Player &player)
    {
        if (cfg.crouchStealth && player.isSneaking()) return true;
        if (!cfg.woolStealth) return false;
        auto feet = player.getFeetBlockPos();
        auto &region = player.getDimensionBlockSource();
        if (woolSurface(region.getBlock(feet).getTypeName())) return true;
        --feet.y;
        return woolSurface(region.getBlock(feet).getTypeName());
    }

    void climb(Level &level, uint64_t day)
    {
        if (!cfg.hordeClimbing || day < cfg.climbStartDay) return;
        auto &w = *world;
        float reach = .225f * cfg.climbStrengthPercent / 100.f;
        for (auto const &[id, member] : w.state.members)
        {
            if ((w.tick + id) % 2) continue;
            auto brain = w.brains.find(id);
            if (brain == w.brains.end() || brain->second.obstacle) continue;
            auto *actor = level.fetchEntity(ActorUniqueID{id}, false);
            if (!actor || !actor->isAlive() || !overworld(*actor) || !zombie(*actor)) continue;
            auto feet = actor->getFeetPos();
            Vec3 extent{reach, .225f, reach};
            auto &region = actor->getDimensionBlockSource();
            for (Actor *other : region.fetchEntities(nullptr, AABB{feet - extent, feet + extent}, true, false))
            {
                if (other == actor || !other->isAlive() || !w.state.members.contains(uid(*other)) ||
                    other->getFeetPos().x == feet.x) continue;
                auto velocity = actor->getPosDelta();
                auto seed = mix(id ^ w.tick);
                float impulse = climbImpulse(seed, cfg.climbStrengthPercent, false);
                velocity.x += impulse * (int(seed % 3) - 1) / 20.f;
                velocity.z += impulse * (int((seed / 3) % 3) - 1) / 20.f;
                velocity.y = actor->getStatusFlag(ActorFlags::Baby) ? impulse * 2 : impulse;
                actor->lerpMotion(velocity);
                break;
            }
        }
    }

    void obstacle(Mob &mob, Brain &b, Member const &member)
    {
        auto &w = *world;
        if (b.memory.expires <= w.tick)
        {
            b.obstacle.reset();
            return;
        }
        auto pos = mob.getFeetBlockPos();
        auto p = point(mob.getFeetPos());
        auto dx = b.memory.goal.x - p.x, dz = b.memory.goal.z - p.z;
        if (std::abs(dx) + std::abs(dz) < .6f)
        {
            b.obstacle.reset();
            return;
        }
        if (std::abs(dx) > std::abs(dz))
            pos.x += dx > 0 ? 1 : -1;
        else
            pos.z += dz > 0 ? 1 : -1;
        auto &region = mob.getDimensionBlockSource();
        if (!region.hasChunksAt(pos, 0, false))
        {
            b.obstacle.reset();
            return;
        }
        auto name = region.getBlock(pos).getTypeName();
        if (cfg.jumpObstacles && mob.isOnGround() && region.isSolidBlockingBlock(pos) &&
            region.getBlock(BlockPos{pos.x, pos.y + 1, pos.z}).isAir())
            mob.jumpFromGround();
        bool allowed = (cfg.breakDoors && (name == "minecraft:wooden_door" || name == "minecraft:birch_door" ||
                                           name == "minecraft:spruce_door" || name == "minecraft:dark_oak_door" ||
                                           name == "minecraft:acacia_door" || name == "minecraft:jungle_door")) ||
                       (cfg.breakGlass && (name == "minecraft:glass" || name == "minecraft:glass_pane"));
        if (!allowed || w.state.breaches >= cfg.breachLimit)
        {
            b.obstacle.reset();
            return;
        }
        if (!b.obstacle || *b.obstacle != pos || b.material != name)
        {
            b.obstacle = pos;
            b.material = name;
            b.since = w.tick;
            return;
        }
        if (w.tick - b.since < cfg.breachTicks / (member.variant == "demolition" ? 2 : 1))
            return;
        auto &level = mob.getLevel();
        GameRuleId rule{};
        rule.mValue = int(GameRules::GameRulesIndex::MobGriefing);
        if (level.getGameRules().getBool(rule, false) &&
            level.destroyBlock(region, pos, false, BlockChangeContext{}, BlockDestroySound::Play))
        {
            ++w.state.breaches;
            w.dirty = true;
        }
        b.obstacle.reset();
    }

    void think(Level &level, std::vector<Player *> const &players)
    {
        auto &w = *world;
        auto budget = std::min<size_t>(cfg.aiBudget, w.queue.size());
        unsigned paths = 0;
        while (budget--)
        {
            auto key = w.queue.front();
            w.queue.pop_front();
            auto it = w.brains.find(key);
            if (it == w.brains.end())
                continue;
            auto member = w.state.members.find(key);
            bool managed = member != w.state.members.end();
            auto *a = level.fetchEntity(ActorUniqueID{key}, false);
            if (!a)
            {
                it->second.profiled = false;
                it->second.skinAttempts = 0;
                if (!managed || w.tick - w.absent.try_emplace(key, w.tick).first->second > 1200)
                {
                    w.forget(key);
                    continue;
                }
                w.queue.push_back(key);
                continue;
            }
            w.absent.erase(key);
            if (!a->isAlive() || !zombie(*a))
            {
                w.forget(key);
                continue;
            }
            if (managed && !cfg.keepSurvivors && uint64_t(std::max(0, level.getTime())) / 24000 > member->second.day)
            {
                w.forget(key);
                a->remove();
                continue;
            }
            w.queue.push_back(key);
            if (!overworld(*a))
                continue;
            auto &b = it->second;
            if (privateAssets && cfg.publishSkinId && !b.profiled && b.skinAttempts < 5 && w.tick >= b.retrySkin)
            {
                int slot = appearanceSlot(key);
                if (publish(*a, ActorDataIDs::SkinId, 0, slot) ||
                    (cfg.animation != AnimationMode::Automatic && publish(*a, ActorDataIDs::Variant, 0, slot)))
                {
                    b.profiled = true;
                    std::string tag = "ua_skin_v1_" + std::to_string(slot);
                    if (!a->hasTag(tag))
                        a->addTag(tag);
                }
                else
                {
                    b.retrySkin = w.tick + 40;
                    if (++b.skinAttempts == 5 && cfg.debug)
                        mod.getLogger().warn("SkinId unavailable for {}", key);
                }
            }
            if (b.swinging &&
                (!cfg.publishSkinId || !w.state.director.active || !b.obstacle || w.tick > b.retry + cfg.pathDelay))
            {
                publish(*a, ActorDataIDs::MarkVariant, 31701, 0);
                b.swinging = false;
            }
            daylight(*a, cfg.daylightBurning);
            if (w.tick < b.retry || paths >= cfg.pathBudget)
                continue;
            auto p = point(a->getFeetPos());
            Player *visible = nullptr;
            float best = cfg.sightRadius * cfg.sightRadius;
            bool nearby = false;
            for (auto *player : players)
            {
                float d = p.distance2(point(player->getFeetPos()));
                if (d <= cfg.simulationRadius * cfg.simulationRadius)
                    nearby = true;
                if (d < best && a->canSee(player->getHeadPos(), ShapeType::Collision))
                {
                    best = d;
                    visible = player;
                }
            }
            if (!nearby)
            {
                b.obstacle.reset();
                continue;
            }
            if (visible)
            {
                if (!b.pursuing || a->mTargetId->rawID != uid(*visible))
                    a->setTarget(visible);
                b.pursuing = true;
                auto goal = point(visible->getFeetPos());
                b.memory = {goal, w.tick + cfg.memoryTicks, w.tick, 10};
                if (cfg.groupAlerts)
                    w.field.emit({goal, Cause::Group, uid(*visible), float(cfg.groupRadius), 4, w.tick,
                                  w.tick + cfg.soundTicks});
            }
            else
            {
                if (b.pursuing)
                {
                    a->setTarget(nullptr);
                    b.pursuing = false;
                }
                if (auto s = w.field.best(p, w.tick))
                    b.memory.remember(*s, w.tick, cfg.memoryTicks);
                if (w.tick >= b.memory.expires || p.distance2(b.memory.goal) < 2)
                {
                    b.retry = w.tick + 5;
                    b.obstacle.reset();
                    continue;
                }
                auto dest = b.memory.goal;
                auto &region = a->getDimensionBlockSource();
                BlockPos check{int(std::floor(dest.x)), int(std::floor(dest.y)), int(std::floor(dest.z))};
                if (region.hasChunksAt(check, 0, false))
                {
                    auto nav = a->getEntityContext().tryGetComponent<NavigationComponent>();
                    if (nav && nav->mNavigation.get())
                    {
                        nav->mNavigation.get()->moveTo(*nav, static_cast<Mob &>(*a), Vec3{dest.x, dest.y, dest.z}, 1.f);
                    }
                }
            }
            if (managed && w.state.director.active)
                obstacle(static_cast<Mob &>(*a), b, member->second);
            if (privateAssets && cfg.publishSkinId && b.obstacle && !b.swinging)
                b.swinging = publish(*a, ActorDataIDs::MarkVariant, 0, 31701);
            ++paths;
            b.retry = w.tick + cfg.pathDelay;
        }
    }

    void commands()
    {
        auto &cmd = ll::command::CommandRegistrar::getServerInstance().getOrCreateCommand(
            "undead", "Undead Apocalypse host controls", CommandPermissionLevel::GameDirectors);
        cmd.overload().text("status").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active())
                return out.error("Undead Apocalypse inactive");
            auto &d = world->state.director;
            out.success(
                std::string(d.active ? "Active" : "Idle") + " | day " + std::to_string(d.latest / 24000) + " | wave " +
                std::to_string(d.wave) + " | pending " + std::to_string(d.active ? d.remaining : 0) + " | managed " +
                std::to_string(world->state.members.size()) + " | tracked " + std::to_string(world->brains.size()) +
                " | attempts " + std::to_string(d.attempts) + " | spawned " + std::to_string(d.successes) +
                " | unavailable " + std::to_string(world->absent.size()));
        });
        cmd.overload().text("stop").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !world->state.director.active)
                return out.error("No active horde");
            world->state.director.active = false;
            world->dirty = true;
            out.success("Further waves stopped. Spawned zombies remain.");
        });
        cmd.overload().text("spawning").text("rate").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !cfg.naturalDaytime) return out.error("Daytime spawning inactive");
            out.success("Daytime spawns/min " + std::to_string(daytimeRate(world->state.director.latest / 24000, cfg)));
        });
        cmd.overload().text("help").execute([](CommandOrigin const &, CommandOutput &out) {
            out.success("/undead help | status | next | night | start | horde | stop | debug | spawning rate");
        });
        cmd.overload().text("debug").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            cfg.debug = !cfg.debug;
            out.success(cfg.debug ? "Logging enabled" : "Logging disabled");
        });
        cmd.overload().text("next").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !cfg.hordes) return out.error("Hordes inactive");
            auto &d = world->state.director;
            auto day = d.latest / 24000;
            if (d.latest % 24000 >= cfg.nightStart + cfg.duration) ++day;
            if (d.history.lastStartedDay) day = std::max(day, *d.history.lastStartedDay + 1);
            auto offset = day > cfg.firstDay ? day - cfg.firstDay : 0;
            out.success("Scheduled day " + std::to_string(cfg.firstDay + (offset + cfg.interval - 1) / cfg.interval * cfg.interval));
        });
        for (std::string name : {"start", "night", "horde"})
        cmd.overload().text(name).execute([this, single = name == "horde"](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !cfg.hordes)
                return out.error("Hordes inactive");
            auto &d = world->state.director;
            auto day = d.latest / 24000;
            if (d.active) return out.error("Horde already active");
            auto until = (day + 1) * 24000;
            if (single && d.latest % 24000 < 12000) until -= 12000;
            d.launch(single, std::min(d.latest + cfg.duration, until), cfg);
            if (!single) d.history.lastStartedDay = day;
            world->state.breaches = 0;
            world->dirty = true;
            try
            {
                world->save();
                out.success("Spawn queue started. Use /undead status to check delivery.");
            }
            catch (std::exception const &)
            {
                failed = true;
                out.error("Unable to save. Simulation suspended.");
            }
        });
    }

    void tick(Level &level)
    {
        if (level.isClientSide() || failed)
            return;
        if (!world)
            open(level);
        auto &w = *world;
        ++w.tick;
        w.sounds = 0;
        if (w.tick % 40 == 0)
        {
            try
            {
                config();
            }
            catch (std::exception const &ex)
            {
                mod.getLogger().warn("Keeping prior settings: {}", ex.what());
            }
        }
        if (!cfg.enabled)
        {
            if (w.tick % 40 == 0)
                for (auto &[id, brain] : w.brains)
                    if (auto *a = level.fetchEntity(ActorUniqueID{id}, false); a && zombie(*a) && overworld(*a))
                        daylight(*a, true);
            return;
        }
        std::vector<Player *> players;
        w.overworldPlayers = 0;
        bool livingPlayer = false;
        level.forEachPlayer([&](Player &p) {
            if (!overworld(p)) return true;
            ++w.overworldPlayers;
            livingPlayer |= p.isAlive() && !p.isSpectator();
            if (p.isAlive() && !p.isSpectator() && !p.isCreative())
                players.push_back(&p);
            return true;
        });
        // Restored chunks and command summons can bypass SpawnedMobEvent.
        if (!players.empty() && (w.tick == 1 || w.tick % 40 == 0))
        {
            auto &player = *players[(w.tick / 40) % players.size()];
            auto pos = player.getFeetPos();
            Vec3 range{64, 32, 64};
            auto &region = player.getDimensionBlockSource();
            for (auto actor : region.fetchEntities(nullptr, AABB{pos - range, pos + range}, true, false))
                if (zombie(*actor) && actor->isAlive())
                    w.track(uid(*actor));
        }
        unsigned scents = 0;
        for (auto *p : players)
        {
            auto pos = point(p->getFeetPos());
            if ((w.tick + mix(uid(*p))) % 10 == 0)
            {
                auto vel = p->getPosDelta();
                if (p->isOnGround() && vel.x * vel.x + vel.z * vel.z > .0025f && !silentMovement(*p))
                    noise(*p, pos, Cause::Steps, p->isSprinting() ? cfg.sprintRadius : cfg.stepRadius, 1);
                if (cfg.scent && scents < cfg.scentBudget && p->getHealth() < p->getMaxHealth())
                {
                    float loss = 1.f - float(p->getHealth()) / std::max(1, p->getMaxHealth());
                    w.field.emit({pos, Cause::Scent, uid(*p), cfg.scentRadius * (.5f + .5f * loss), 1 + 2 * loss,
                                  w.tick, w.tick + cfg.scentTicks});
                    ++scents;
                }
            }
        }
        auto time = level.getTime();
        if (time < 0)
            return;
        auto &d = w.state.director;
        w.dirty |= w.state.speed.update(time, livingPlayer, cfg);
        auto day = time / 24000;
        if (cfg.hordes && cfg.warnings && !players.empty() && day >= cfg.firstDay &&
            (day - cfg.firstDay) % cfg.interval == 0 && time % 24000 >= 11500 &&
            time % 24000 < cfg.nightStart && d.warned < day + 1 && d.history.lastStartedDay != day)
        {
            d.warned = day + 1;
            w.dirty = true;
            for (auto *p : players)
                p->sendMessage("§cThe sun is starting to set and you feel uneasy about the coming night...");
        }
        if (d.update(time, worldKey(w.id), !players.empty(), cfg))
        {
            if (d.active && d.wave == 1) w.state.breaches = 0;
            w.dirty = true;
            w.save();

        }
        if (cfg.naturalDaytime && time % 24000 < 12000 && !players.empty() &&
            w.brains.size() < cfg.daytimePopulationCap && w.tick % 20 == 0)
        {
            w.daytimeCredit = std::min(1.99, w.daytimeCredit + daytimeRate(day, cfg) / 60.);
            if (w.daytimeCredit >= 1 && spawn(*players[w.turn++ % players.size()], players, true))
                w.daytimeCredit -= 1;
        }
        think(level, players);
        if (!players.empty()) climb(level, day);
        auto limit = d.budget(uint32_t(w.state.members.size()), cfg);
        if (limit && !players.empty())
        {
            std::unordered_map<Id, unsigned> counts;
            for (auto &[id, m] : w.state.members)
                ++counts[m.owner];
            for (unsigned n = 0; n < cfg.spawnAttempts && limit; ++n)
            {
                auto &p = *players[w.turn++ % players.size()];
                if (counts[uid(p)] >= cfg.playerCap)
                    continue;
                ++d.attempts;
                if (spawn(p, players))
                {
                    if (d.successes == 1)
                        for (auto *recipient : players)
                        {
                            if (cfg.warnings)
                                recipient->sendMessage(d.random ? "§cA horde spawned!" : "§cA horde has spawned!");
                            scream(*recipient);
                        }
                    --limit;
                    ++counts[uid(p)];
                }
            }
        }
        if (w.tick % 20 == 0 || !d.remaining)
            w.save();
        if (cfg.debug && w.tick % 200 == 0)
            mod.getLogger().info("World tick {}, wave {}, pending {}, managed {}, tracked {}", time, d.wave,
                                 d.remaining, w.state.members.size(), w.brains.size());
    }

  public:
    static Host &get()
    {
        static Host h;
        return h;
    }
    bool load()
    {
        try
        {
            config();
            privateAssets = prepareResources(mod.getModDir(), cfg);
            return true;
        }
        catch (std::exception const &ex)
        {
            mod.getLogger().error("Configuration failure: {}", ex.what());
            return false;
        }
    }
    bool enable()
    {
        listen<ServerLevelTickEvent>([this](ServerLevelTickEvent &e) {
            try
            {
                tick(e.level());
            }
            catch (std::exception const &ex)
            {
                failed = true;
                mod.getLogger().error("Host simulation suspended: {}", ex.what());
            }
        });
        if (listeners.empty())
            return false;
        listen<ServerStoppingEvent>([this](auto &) { close(); });
        if (listeners.size() != 2)
        {
            disable();
            return false;
        }
        listen<ServerCommandRegisterEvent>([this](ServerCommandRegisterEvent &) { commands(); });
        listen<SpawnedMobEvent>([this](SpawnedMobEvent &e) {
            if (auto m = e.mob(); m && overworld(*m) && active() && zombie(*m))
            {
                daylight(*m, cfg.daylightBurning);
                world->track(uid(*m));
            }
        });
        listen<MobDieEvent>([this](MobDieEvent &e) {
            if (!e.self().isClientSide() && !e.self().getLevel().isClientSide() && active())
                world->forget(uid(e.self()));
        });
        listen<ActorHurtEvent>([this](ActorHurtEvent &e) {
            using Hurt = SharedTypes::Legacy::ActorDamageCause;
            auto &a = e.self();
            if (!overworld(a) || !active() || e.isCancelled())
                return;
            auto cause = e.source().mCause;
            if (cause == Hurt::EntityAttack)
                noise(a, point(a.getPosition()), Cause::Melee, cfg.combatRadius, 3);
            if (cause == Hurt::BlockExplosion || cause == Hurt::EntityExplosion)
                noise(a, point(a.getPosition()), Cause::Explosion, cfg.explosionRadius, 7);
        });
        listen<PlayerJumpEvent>([this](PlayerJumpEvent &e) {
            if (!active() || !overworld(e.self()) || silentMovement(e.self())) return;
            noise(e.self(), point(e.self().getFeetPos()), Cause::Jump, cfg.sprintRadius, 2);
        });
        listen<PlayerDestroyBlockEvent>([this](PlayerDestroyBlockEvent &e) {
            if (!e.isCancelled() && active() && overworld(e.self()) &&
                !(cfg.woolStealth && woolSurface(e.self().getDimensionBlockSource().getBlock(e.pos()).getTypeName())))
                noise(e.self(), center(e.pos()), Cause::Break, cfg.miningRadius, 3);
        });
        listen<PlayerPlacedBlockEvent>([this](PlayerPlacedBlockEvent &e) {
            if (!overworld(e.self()) || !active() || !cfg.light)
                return;
            auto &name = e.placedBlock().getTypeName();
            if (name.ends_with("torch") || name.ends_with("lantern") || name == "minecraft:glowstone")
                world->field.emit({center(e.pos()), Cause::Light, uid(e.self()), float(cfg.lightRadius), 1, world->tick,
                                   world->tick + cfg.memoryTicks});
        });
        listen<PlayerInteractBlockEvent>([this](PlayerInteractBlockEvent &e) {
            if (!overworld(e.self()) || !active() || !e.block())
                return;
            auto &name = e.block()->getTypeName();
            if (name == "minecraft:bed" && cfg.preventSleep && cfg.hordes && world->state.director.active && !world->state.director.random)
                e.cancel();
            if (name.ends_with("door"))
                noise(e.self(), center(e.blockPos()), Cause::Break, cfg.sprintRadius, 2);
        });
        weapons();
        return true;
    }
    bool disable()
    {
        for (auto &p : listeners)
            EventBus::getInstance().removeListener(p);
        listeners.clear();
        std::lock_guard lock(gate);
        close();
        return true;
    }
};
} // namespace undead
LL_REGISTER_MOD(undead::Host, undead::Host::get());
