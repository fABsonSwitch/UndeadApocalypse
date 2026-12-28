#define UA_STR_IMPL(value) #value
#define UA_STR(value) UA_STR_IMPL(value)
#include "Runtime.hpp"
#include <ll/api/memory/Hook.h>
#include "Resources.hpp"
#ifndef UA_SERVER
#include "Presentation.hpp"
#endif
#include "Storage.hpp"
#ifndef UA_SERVER
#include "Menu.hpp"
#endif
#include <deque>
#include <charconv>
#include <chrono>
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
#include <mc/world/actor/player/BedSleepingResult.h>
#include <mc/world/effect/MobEffectIds.h>
#include <mc/world/effect/MobEffectInstance.h>
#include <mc/world/phys/HitResult.h>
#include <mc/deps/ecs/gamerefs_entity/GameRefsEntity.h>
#include <mc/world/actor/ActorFactory.h>
#include <mc/world/actor/ActorSwingSource.h>
#include <mc/world/item/HandSlot.h>
#include <mc/world/item/ItemStack.h>
#include <mc/deps/nbt/CompoundTag.h>
#include <mc/deps/shared_types/legacy/LevelEvent.h>
#include <mc/entity/components_json_legacy/ExplodeComponent.h>
#include <mc/world/level/pathfinder/Path.h>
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
#include <mc/world/level/Weather.h>
#include <mc/world/level/dimension/Dimension.h>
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
int observedPacks();
std::string loadEvidence();
int mergedPacks();
int motionIntegration();
void presentationRoot(fs::path const &);
void requestPresentation(bool,bool);
struct SkinArgs { int variant; };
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
bool removeBaby(Actor &actor, Config const &cfg)
{
    return cfg.removeBabyUndead && filteredBaby(actor.getTypeName(), actor.getStatusFlag(ActorFlags::Baby), true);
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
            // Do not extinguish fire already applied by lava, weapons or fire blocks.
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
    bool pursuing = false, suppressed = false, stackingTest=false;
    uint64_t lifted=0, checkMotion=0;
    std::optional<Point> previous;
    std::optional<Signal> heard, smelled;
    std::optional<Point> seen;
    Id lastTarget = -1;
    uint64_t seenTargetUntil = 0;
    uint64_t alertAfter = 0, pathAfter = 0;
    unsigned failedPaths = 0;
    std::optional<Point> lastInvestigation;
    Investigation investigation;
    std::optional<BlockPos> obstacle;
    uint64_t since = 0;
    Id breakingTarget = -1;
    std::string material;
};
struct Stain
{
    Vec3 position;
    BlockPos support;
    uint64_t expires, refresh;
    Id source;
    bool small;
};
struct CountArgs { int count; };
struct DayArgs { int day; };
struct Session
{
    std::string id;
    fs::path file;
    World state;
    uint32_t overworldPlayers = 0;
    Field field;
    std::deque<Stain> stains;
    std::optional<uint64_t> testDay;
    uint64_t day() const { return testDay.value_or(state.director.latest / 24000); }
    std::string scenario;
    unsigned testPending = 0;
    uint64_t testDeadline = 0;
    std::vector<Id> testActors;
    uint64_t micros = 0;
    bool throttled = false;
    uint64_t tick = 0, attempt = 0;
    std::unordered_map<Id, Point> stepPositions;
    std::unordered_map<Id, PlayerTrace> traces;
    std::unordered_map<Id, uint64_t> nextBedNotice;
    uint64_t climbs = 0, shots = 0, landings = 0;
    uint64_t acceptedPaths = 0, rejectedPaths = 0;
    uint64_t daytimeCreated=0, nightCreated=0, manualCreated=0, chargeFailures=0, wallCharges=0;
    uint64_t shotApproaches=0, bloodApproaches=0, shotArrivals=0, bloodArrivals=0;
    struct WallReceipt { BlockPos pos; std::string material; uint64_t due; };
    std::deque<WallReceipt> wallReceipts;
    uint64_t clearedWalls=0, unchangedWalls=0;
    std::string lastChargeFailure="none";
    uint64_t marksMade=0, markBroadcasts=0, markFailures=0, shotInvestigations=0, bloodInvestigations=0;
    std::string lastBlood="none",lastBreak="none";
    uint64_t throws = 0, detonations = 0, arrivals = 0;
    std::vector<Id> burning;
    struct Receipt { Id id; uint64_t due; };
    std::deque<Receipt> receipts;
    unsigned earlyLoss=0,retained=0,callbacks=0;
    bool confirm(SpawnLog &log,Id id,Point pos,Point origin)
    {
        if (receipts.size()<512) receipts.push_back({id,tick+4});
        log.lastDistance=std::sqrt(SpawnRange::distance2(pos,origin));
        return log.accept(id,pos,tick);
    }
    PopulationClock population;
    SpawnLog ambient, horde, demo;
    std::unordered_map<Id,WaveSite> waveSites;
    std::vector<unsigned> nearbyOrdinary;
    unsigned living=0,eligible=0,packets=0,events=0,stackEligible=0,stackTrying=0,supports=0;
    uint64_t stackRejected=0, vetoes=0, nextDelivery=0;
    float height=0;
    std::string stackReason="none", commandResult="none", lastHorde="none", lastTest="none", lastTnt="none", blocked="waiting for tick";
    bool tnt=false,grief=false,automatic=false;
    uint32_t sounds = 0;
    size_t turn = 0;
    bool dirty = false;
    std::deque<Id> queue;
    std::deque<Id> pendingBabies, pendingHostiles;
    std::unordered_map<Id, Brain> brains;
    std::unordered_map<Id, uint64_t> absent;
    void track(Id key)
    {
        if (queue.size() < maxTrackedActors && brains.try_emplace(key).second)
            queue.push_back(key);
    }
    void save()
    {
        if (dirty)
        {
            for (auto &[key,m] : state.members)
            {
                m.recall=0;
                auto found=brains.find(key);
                if (found==brains.end()) continue;
                auto const &b=found->second;
                if (b.lastTarget==-1 || (b.memory.cause!=Cause::Sight && b.memory.cause!=Cause::Rally && b.memory.cause!=Cause::Retaliation) ||
                    b.memory.expires<=tick || b.seenTargetUntil<=tick) continue;
                auto p=b.memory.goal;
                m.goal={p.x,p.y,p.z};
                m.recall=unsigned(std::min(b.memory.expires,b.seenTargetUntil)-tick);
                m.lastTarget=b.lastTarget;
            }
            writeFile(file, state.encode(id));
            dirty = false;
        }
    }
    void forget(Id key)
    {
        if (brains.erase(key)) std::erase(queue,key);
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
#ifndef UA_SERVER
    SettingsMenu settingsMenu;
#endif
    Config cfg;
    bool failed = false;
    bool bundledScream = false;
    Skins skins;
    Config startup;
    std::string assetError,configError,gameError;
    unsigned missingEvents=0;
    bool registered=false,taczEvents=false;
    unsigned skinFailures=0;
    fs::file_time_type configTime{};
    std::vector<Variant> variants;
    // Spawn callbacks can run recursively during a server tick. Leave-game
    // callbacks must finish saving before any new session uses the state.
    std::recursive_mutex gate;

    template <class E, class F> void listen(F f)
    {
        auto p = EventBus::getInstance().emplaceListener<E>([this, f = std::move(f)](E &event) {
            std::lock_guard lock(gate);
            try { f(event); }
            catch (std::exception const &ex)
            {
                if (gameError!=ex.what()) mod.getLogger().error("Event {} failed: {}",typeid(E).name(),ex.what());
                gameError=ex.what();
            }
        });
        if (p)
            listeners.push_back(p);
        else
        {
            ++missingEvents;
            mod.getLogger().warn("Event unavailable: {}", typeid(E).name());
        }
    }
    void config()
    {
#ifndef UA_SERVER
        std::unique_lock menuLock(settingsMenu.mutex);
        if (!settingsMenu.error.empty())
        {
            mod.getLogger().warn("ModMenuBE settings save failed: {}",settingsMenu.error);
            settingsMenu.error.clear();
        }
#endif
        auto path = mod.getConfigDir() / "config.json";
        if (!fs::exists(path))
            writeFile(path, defaults());
        auto stamp = fs::last_write_time(path);
        if (stamp == configTime)
            return;
        auto original = readFile(path);
        auto settings = migrateSpawnSettings(original);
        auto next = parseConfig(settings);
        if (!settings.contains("dynamicSpeedScaling"))
        {
            // Migrate the old stock preset as a unit. Preserve edited profiles.
            if (next.hordeSpeedPercent == 100 && next.eliteSpeedPercent == 115 &&
                next.demolitionSpeedPercent == 95 && next.randomSpeedPercent == 5)
                for (auto key : {"hordeSpeedPercent","eliteSpeedPercent","demolitionSpeedPercent","randomSpeedPercent"})
                    settings.erase(key);
        }
        if (!settings.contains("waveMinimum"))
        {
            if (next.waveSize == 50) settings.erase("waveSize");
            if (!next.daytimeChancePercent) settings.erase("daytimeChancePercent");
        }
        auto merged = normalizeSettings(settings);
        next = parseConfig(merged);
        if (merged != original)
        {
            writeFile(path, merged);
            stamp = fs::last_write_time(path);
        }
#ifndef UA_SERVER
        settingsMenu.syncLocked(merged);
        menuLock.unlock();
#endif
        configError.clear();
        cfg = next;
        startup.vanillaSkins=cfg.vanillaSkins;
        startup.tissouTextures=cfg.tissouTextures;
        startup.tissouAudio=cfg.tissouAudio;
        requestPresentation(visualEnabled(cfg,0),visualEnabled(cfg,0) && cfg.tissouAudio);
        variants = registry(cfg);
        configTime = stamp;
        if (world)
        {
            world->field = Field{};
            if (!cfg.enabled || !cfg.hordes)
            {
                world->state.director.stop();
                world->dirty = true;
                world->save();
            }
            if (!cfg.bloodSplatter || !cfg.enabled) world->stains.clear();
            if (!cfg.enabled) world->traces.clear();
            for (auto &[id, b] : world->brains)
            {
                if (!b.pursuing && b.memory.cause!=Cause::Rally && b.memory.cause!=Cause::Sight) b.memory = {};
                b.retry = 0;
                b.lastInvestigation.reset();
            }
        }
        mod.getLogger().info("Loaded host settings");
    }
    void logSession(Session const &w)
    {
        mod.getLogger().info("Presentation {}",loadEvidence());
        mod.getLogger().info("Ordinary spawns day={} night={} forced={} attempts={} local={} blocked={} lastReject={} disappeared(all)={}",
            w.daytimeCreated,w.nightCreated,w.manualCreated,w.ambient.attempts,w.living,w.blocked.empty()?"none":w.blocked,
            w.ambient.rejection,w.earlyLoss);
        mod.getLogger().info("Blood made={} broadcasts={} rejected={} last={} investigated={} TACZ attached={} shots={} investigated={} packMask={}",
            w.marksMade,w.markBroadcasts,w.markFailures,w.lastBlood,w.bloodInvestigations,taczEvents,w.shots,w.shotInvestigations,mergedPacks());
        mod.getLogger().info("Investigations gunfire moved={} arrived={} blood moved={} arrived={} automatic={} independent={} filter={}",
            w.shotApproaches,w.shotArrivals,w.bloodApproaches,w.bloodArrivals,w.automatic,cfg.independentSpawning,cfg.overworldHostileFilter);
        mod.getLogger().info("Demolition primed={} wall={} failures={} last={} tntExplodes={} mobGriefing={} terrain={} mining={} breaches={} lastBreak={}",
            w.throws,w.wallCharges,w.chargeFailures,w.lastTnt,w.tnt,w.grief,cfg.demolitionTerrain,miningActive(w.day(),cfg),
            w.state.breaches,w.lastBreak);
    }
    void close()
    {
        try
        {
            if (world)
            {
                logSession(*world);
                if (world->state.director.active || !world->state.members.empty()) world->dirty = true;
                world->save();
            }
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
        {
            w->track(id);
            if (m.benchmark) w->testActors.push_back(id);
            if (!m.recall) continue;
            auto &b=w->brains.at(id);
            b.lastTarget=m.lastTarget;
            b.seenTargetUntil=std::min(m.recall,cfg.memoryTicks);
            b.memory={{m.goal[0],m.goal[1],m.goal[2]},b.seenTargetUntil,0,1,Cause::Rally,m.lastTarget};
        }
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
        radius *= awarenessScale(w.day(), cfg);
        ++w.sounds;
        w.field.emit({pos, type, uid(source), radius, priority, w.tick, w.tick + cfg.soundTicks});
    }

    // Raycast the actual support under the injured player. Never draw a mark
    // on the assumed top of a slab, in water, or over an unloaded column.
    static std::optional<float> surface(BlockSource &region, BlockPos pos, Vec3 feet)
    {
        if (!region.hasChunksAt(pos,0,false)) return {};
        auto const &block = region.getBlock(pos);
        if (block.isAir() || !dryCell(block.getTypeName(),region.getExtraBlock(pos).getTypeName())) return {};
        Vec3 from{feet.x, float(pos.y)+1.1f, feet.z};
        Vec3 to{feet.x, float(pos.y)-.1f, feet.z};
        auto hit = region.clip(from,to,false,ShapeType::Collision,4,false,false,nullptr,
                               [](BlockSource const &,Block const &b,bool) { return !b.isAir(); },false);
        std::optional<float> collision;
        if (hit.mType==HitResultType::Tile && hit.mBlock==pos) collision=hit.mPos.y;
        return floorHeight(pos.y,collision,block.getTypeName(),region.isSolidBlockingBlock(pos));
    }

    bool injury(Actor &player, bool scentOnly = false)
    {
        auto &w = *world;
        auto &region = player.getDimensionBlockSource();
        auto feet = player.getFeetPos();
        auto pos = player.getFeetBlockPos();
        bool scent = cfg.scent && (scentOnly || cfg.bloodScent);
        w.lastBlood="disabled";
        if (scentOnly && scent)
        {
            w.field.emit({point(feet),Cause::Scent,uid(player),cfg.scentRadius*awarenessScale(w.day(),cfg),4,w.tick,
                          w.tick+cfg.scentTicks});
            w.lastBlood="scent placed";
            return true;
        }
        if (!scent && (!cfg.bloodSplatter || scentOnly)) return false;
        for (int i = 0; i < 6 && pos.y >= -64; ++i, --pos.y)
        {
            if (!region.hasChunksAt(pos,0,false)) break;
            if (!dryCell(region.getBlock(pos).getTypeName(),region.getExtraBlock(pos).getTypeName())) break;
            auto height = surface(region,pos,feet);
            if (!height) continue;
            if (*height > feet.y+.15f) break;
            feet.y = *height + markLift;
            if (cfg.bloodSplatter && !scentOnly)
            {
                bool narrow = *height < pos.y + .99f;
                for (int x=-1; x<=1 && !narrow; ++x)
                    for (int z=-1; z<=1; ++z)
                    {
                        BlockPos neighbor{pos.x+x,pos.y,pos.z+z};
                        if (!region.hasChunksAt(neighbor,0,false) || !region.isSolidBlockingBlock(neighbor) ||
                            !dryCell(region.getBlock(neighbor).getTypeName(),region.getExtraBlock(neighbor).getTypeName()))
                        {
                            narrow = true;
                            break;
                        }
                    }
                auto draw = feet;
                if (narrow && *height>=pos.y+.99f)
                {
                    draw.x=pos.x+.5f;
                    draw.z=pos.z+.5f;
                }
                std::erase_if(w.stains,[&](auto const &s){ return s.source==uid(player) && s.support==pos; });
                while (w.stains.size() >= cfg.bloodCap) w.stains.pop_front();
                w.stains.push_back({draw,pos,w.tick+cfg.bloodTicks,w.tick,uid(player),narrow});
                ++w.marksMade;
                w.lastBlood=narrow?"small mark queued":"mark queued";
                if (w.marksMade==1) mod.getLogger().info("First blood mark on {} at {} {} {}, scent {}",
                    region.getBlock(pos).getTypeName(),pos.x,pos.y,pos.z,scent);
            }
            if (scent) w.field.emit({point(feet),Cause::Blood,uid(player),
                cfg.scentRadius*awarenessScale(w.day(),cfg),4,w.tick,w.tick+cfg.bloodTicks});
            if (!cfg.bloodSplatter) w.lastBlood="scent only, blood splatter disabled";
            return true;
        }
        // A failed surface lookup must not also erase the olfactory cue.
        if (scent) w.field.emit({point(feet),Cause::Blood,uid(player),
            cfg.scentRadius*awarenessScale(w.day(),cfg),4,w.tick,w.tick+cfg.bloodTicks});
        w.lastBlood=scent?"no dry support, scent only":"no dry support";
        if (++w.markFailures==1) mod.getLogger().warn("Blood surface rejected, {}",w.lastBlood);
        return false;
    }

    void effects(Level &level)
    {
        auto &w = *world;
        std::erase_if(w.stains, [&](auto const &mark) { return mark.expires <= w.tick; });
        if (w.stains.empty() || !cfg.bloodSplatter) return;
        for (auto &mark : w.stains)
        {
            if (mark.refresh > w.tick) continue;
            mark.refresh = w.tick + 20;
            // One native server broadcast per mark, always in the Overworld.
            // Select the dimension first so broadcasting cannot nest player iteration.
            Dimension *dimension=nullptr;
            level.forEachPlayer([&](Player &viewer) {
                if (!overworld(viewer) || point(viewer.getFeetPos()).distance2(point(mark.position))>=48*48) return true;
                auto &region=viewer.getDimensionBlockSource();
                if (!region.hasChunksAt(mark.support,0,false)) return true;
                auto height=surface(region,mark.support,mark.position);
                if (!height || std::abs(*height+markLift-mark.position.y)>.02f)
                {
                    mark.expires=w.tick;
                    ++w.markFailures;
                    w.lastBlood="support changed";
                    return false;
                }
                dimension=&region.getDimension();
                return false;
            });
            if (!dimension) continue;
            try
            {
                level.spawnParticleEffect(mark.small?"ua:blood_small":"ua:blood",mark.position,dimension);
                ++w.markBroadcasts;
                w.lastBlood="broadcast";
            }
            catch (std::exception const &ex)
            {
                if (!w.markFailures++) mod.getLogger().warn("Blood broadcast failed {}",ex.what());
                w.lastBlood="broadcast failed";
            }
        }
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
        auto before=listeners.size();
        listen<ev::GunFirePostEvent>([this](ev::GunFirePostEvent &e) {
            if (e.getLogicalSide() != LogicalSide::SERVER || !active() || !cfg.tacz || !cfg.sound ||
                world->sounds >= cfg.eventBudget)
                return;
            auto &a = e.getShooter();
            if (!overworld(a))
                return;
            auto cache = tacz::api::entity::IGunOperator::fromLivingEntity(a).getCacheProperty();
            auto [distance, silent] = cache ? cache->silence : std::pair<int, bool>{int(cfg.fallbackRadius), false};
            auto radius = shotRadius(distance,silent,cfg);
            if (radius>0 && ++world->shots==1) mod.getLogger().info("First TACZ shot event, radius {}, suppressed {}",radius,silent);
            noise(a, point(a.getFeetPos()), Cause::Shot, radius, 8);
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
        taczEvents=listeners.size()==before+4;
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
        if (!instance->hasModifier(*modifier))
            instance->addModifier(std::move(modifier), value.mContext.get());
    }

    const char *warningSound() const
    {
        auto mask=mergedPacks();
        return hordeCue(bundledScream,mask<0 || (mask&4));
    }
    void scream(Player &viewer)
    {
        auto volume=screamVolume(cfg);
        if (volume<=0) return;
        playClip(viewer,warningSound(),volume);
        if (world) ++world->packets;
    }
    static void playClip(Player &viewer,std::string const &name,float volume)
    {
        auto center = viewer.getFeetPos();
        PlaySoundPacket packet;
        packet.mName = name;
        packet.mPos = BlockPos{int(std::floor(center.x * 8)), int(std::floor(center.y * 8)), int(std::floor(center.z * 8))};
        packet.mVolume = volume;
        packet.mPitch = 1.f;
        packet.mLoopCount = 0;
        packet.mBypassListenerRangeCheck = true;
        packet.sendTo(viewer);
    }

    static bool rule(Level &level, GameRules::GameRulesIndex index)
    {
        std::string_view key;
        switch (index)
        {
        case GameRules::GameRulesIndex::DoMobSpawning: key="domobspawning"; break;
        case GameRules::GameRulesIndex::DoTntExplode: key="tntexplodes"; break;
        case GameRules::GameRulesIndex::MobGriefing: key="mobgriefing"; break;
        default: return false;
        }
        for (auto const &entry:level.getGameRules().mGameRules.get())
        {
            if (!ruleName(entry.mName.get(),key)) continue;
            auto value=std::get_if<bool>(&entry.mValue.get());
            return value && *value;
        }
        return false; // Never authorize terrain damage from an unknown rule.
    }

    static bool equipTnt(Mob &mob, int ammo)
    {
        if (!ammo)
            mob.setCarriedItem(ItemStack::EMPTY_ITEM());
        else
        {
            CompoundTag tag;
            tag.putString("Name", "minecraft:tnt");
            tag.putByte("Count", uchar(ammo < 0 ? 1 : ammo));
            tag.putShort("Damage", 0);
            auto item = ItemStack::fromTag(tag);
            if (item.isNull() || item.getTypeName() != "minecraft:tnt") return false;
            mob.setCarriedItem(item);
        }
        mob.sendInventory(false);
        return !ammo || (!mob.getCarriedItem().isNull() && mob.getCarriedItem().getTypeName()=="minecraft:tnt");
    }

    // Check the actual collision faces along the approach, including diagonal
    // walls. Never treat the floor under an elevated player as an obstruction.
    static std::optional<BlockPos> blockingFace(Mob &mob,Point goal)
    {
        auto &region=mob.getDimensionBlockSource();
        auto feet=mob.getFeetPos();
        float x=goal.x-feet.x,z=goal.z-feet.z,dist=std::sqrt(x*x+z*z);
        if (dist<.4f) return {};
        auto t=std::min(1.f,1.85f/dist);
        for (float height:{1.35f,.42f})
        {
            Vec3 from{feet.x,feet.y+height,feet.z};
            Vec3 to{feet.x+t*x,feet.y+height,feet.z+t*z};
            BlockPos end{int(std::floor(to.x)),int(std::floor(to.y)),int(std::floor(to.z))};
            if (!region.hasChunksAt(end,0,false)) continue;
            auto hit=region.clip(from,to,false,ShapeType::Collision,6,false,false,nullptr,
                                 [](BlockSource const &,Block const &b,bool){return !b.isAir();},false);
            if (hit.mType==HitResultType::Tile && region.hasChunksAt(hit.mBlock,0,false) &&
                point(feet).distance2(center(hit.mBlock))<=9.f) return hit.mBlock;
        }
        return {};
    }

    bool launchTnt(Level &level, Mob &mob, Player &target,std::optional<BlockPos> wall)
    {
        auto p = center(mob.getFeetBlockPos());
        Vec3 origin{p.x,p.y,p.z};
        auto velocity = throwVelocity(point(mob.getFeetPos()), p, point(target.getHeadPos()), uid(mob) ^ world->tick);
        if (wall)
        {
            // Place the charge on the carrier's side and push gently into the
            // obstruction. The normal fuse and Bedrock explosion handle damage.
            auto aim=center(*wall);
            auto feet=mob.getFeetPos();
            p={feet.x,feet.y+.5f,feet.z};
            origin=Vec3{p.x,p.y,p.z};
            velocity={(aim.x-p.x)*.12f,.035f,(aim.z-p.z)*.12f};
        }
        auto entity = level.getActorFactory().createSpawnedActor(
            ActorDefinitionIdentifier("minecraft:tnt"), &mob, origin, Vec2{0,0});
        if (!entity) { world->lastTnt="TNT factory refused"; return false; }
        // Native minecraft:tnt is a PrimedTnt projectile on 26.60. The
        // legacy JSON ExplodeComponent is optional, not a spawn prerequisite.
        auto explosive=entity->tryGetComponent<ExplodeComponent>();
        bool enabled=rule(level,GameRules::GameRulesIndex::DoTntExplode);
        bool terrain=terrainDamage(cfg,rule(level,GameRules::GameRulesIndex::MobGriefing),enabled);
        auto route=fuseRoute(enabled,terrain,!!explosive);
        if (route==FuseRoute::Blocked)
        {
            world->lastTnt=enabled?"native charge blocked by terrain rules":"TNT disabled";
            return false;
        }
        if (explosive)
        {
            explosive->mExplosionPower=4.f;
            explosive->mMaxResistance=std::numeric_limits<float>::max();
            explosive->mDestroyAffectedByGriefing=true;
            explosive->mFireAffectedByGriefing=true;
            explosive->mRequiresTntExplodeGameRuleEnabled=true;
            explosive->mBreaksBlocks=terrain;
            explosive->mCausesFire=false;
            explosive->mInitialFuseLength=chargeFuseTicks;
            explosive->mFuseLength=chargeFuseTicks;
            explosive->mIsFuseLit=true;
        }
        auto &region=mob.getDimensionBlockSource();
        auto *primed=level.addEntity(region,std::move(entity));
        if (!primed) { world->lastTnt="level rejected TNT"; return false; }
        if (route==FuseRoute::Native && !primed->isType(ActorType::PrimedTnt))
        {
            primed->remove();
            world->lastTnt="unexpected TNT actor type";
            return false;
        }
        // Use the engine's own fuse tick and detonation. Some versions set
        // FuseTime during addEntity, others leave its initial value at zero.
        int fuse=-1;
        for (auto const &item:*primed->mEntityData->mData->mData->mItemsArray)
        {
            if (!item || item->getId()!=static_cast<ushort>(ActorDataIDs::FuseTime)) continue;
            if (auto current=item->getData<int>())
            {
                fuse=*current;
                if (route==FuseRoute::Native && publish(*primed,ActorDataIDs::FuseTime,fuse,chargeFuseTicks))
                    fuse=chargeFuseTicks;
            }
            break;
        }
        if (wall && world->wallReceipts.size()<256)
            world->wallReceipts.push_back({*wall,std::string(region.getBlock(*wall).getTypeName()),world->tick+chargeFuseTicks+10});
        world->lastTnt=std::string(wall?"wall charge ":"throw ")+std::to_string(uid(*primed));
        mod.getLogger().info("Demolition {} primed, terrain={} route={} fuse={}",wall?"wall charge":"throw",terrain,
            route==FuseRoute::Native?"native":"component",fuse);
        primed->lerpMotion(Vec3{velocity.x,velocity.y,velocity.z});
        mob.swing(ActorSwingSource::ThrowItem, HandSlot::Mainhand);
        PlaySoundPacket sound;
        sound.mName = "random.fuse";
        sound.mPos = BlockPos{int(std::floor(p.x*8)), int(std::floor(p.y*8)), int(std::floor(p.z*8))};
        sound.mVolume = 1.f;
        sound.mPitch = 1.f;
        sound.mLoopCount = 0;
        sound.mBypassListenerRangeCheck = false;
        level.forEachPlayer([&](Player &viewer) {
            if (overworld(viewer) && point(viewer.getFeetPos()).distance2(p) <= 256) sound.sendTo(viewer);
            return true;
        });
        return true;
    }

    void smashDripstone(Level &level,Id id)
    {
        auto &w = *world;
        auto *actor = level.fetchEntity(ActorUniqueID{id},false);
        if (!actor || !actor->isAlive() || !zombie(*actor) || !overworld(*actor) ||
            actor->mTargetId->rawID==-1 || !rule(level,GameRules::GameRulesIndex::MobGriefing)) return;
        auto p = actor->getFeetPos();
        auto &region = actor->getDimensionBlockSource();
        int height = actor->getStatusFlag(ActorFlags::Baby) ? 0 : 1;
        for (int x=int(std::floor(p.x-.55f)); x<=int(std::floor(p.x+.55f)); ++x)
            for (int z=int(std::floor(p.z-.55f)); z<=int(std::floor(p.z+.55f)); ++z)
                for (int y=0; y<=height; ++y)
                {
                    BlockPos pos{x,int(std::floor(p.y))+y,z};
                    if (w.state.breaches>=cfg.breachLimit) return;
                    if (region.hasChunksAt(pos,0,false) && region.getBlock(pos).getTypeName()=="minecraft:pointed_dripstone" &&
                        level.destroyBlock(region,pos,true,BlockChangeContext{},BlockDestroySound::Play))
                    {
                        ++w.state.breaches;
                        w.dirty=true;
                    }
                }
    }

    void demolitionTick(Level &level, std::vector<Player *> const &players)
    {
        auto &w = *world;
        // Observe the original face after the fuse. Do not cause a second
        // explosion or replace protected blocks when a charge misses.
        while (!w.wallReceipts.empty() && w.wallReceipts.front().due<=w.tick)
        {
            auto &r=w.wallReceipts.front();
            if (!players.empty())
            {
                auto &region=players.front()->getDimensionBlockSource();
                if (region.hasChunksAt(r.pos,0,false))
                {
                    auto &block=region.getBlock(r.pos);
                    if (block.isAir()) ++w.clearedWalls;
                    else if (block.getTypeName()==r.material) ++w.unchangedWalls;
                    mod.getLogger().info("Demolition wall check {} -> {}",r.material,block.getTypeName());
                }
            }
            w.wallReceipts.pop_front();
        }
        auto burning = std::move(w.burning);
        w.burning.clear();
        if (!cfg.demolition && !miningActive(w.day(),cfg)) return;
        bool enabled = rule(level, GameRules::GameRulesIndex::DoTntExplode);
        for (auto id : burning)
        {
            if (!cfg.demolition || !cfg.burningDetonation) break;
            auto *a = level.fetchEntity(ActorUniqueID{id},false);
            if (!a || !a->isAlive() || !overworld(*a) || !w.state.members.contains(id) || !enabled ||
                !zombie(*a) || w.state.members.at(id).variant!="demolition") continue;
            auto pos = a->getFeetPos();
            noise(*a,point(pos),Cause::Explosion,cfg.explosionRadius,7);
            auto &region = a->getDimensionBlockSource();
            bool terrain = cfg.demolitionTerrain && rule(level,GameRules::GameRulesIndex::MobGriefing);
            w.forget(id);
            a->remove();
            level.explode(region, nullptr, pos, 5.f, terrain, terrain, std::numeric_limits<float>::max(), false);
            ++w.detonations;
        }
        if (players.empty()) return;
        for (auto &[id, member] : w.state.members)
        {
            if (member.variant != "demolition" || member.ammo == 0 || !cfg.demolition)
            {
                if (member.variant != "demolition" && miningActive(w.day(),cfg) &&
                    (w.tick+id)%4==0 && w.state.breaches<cfg.breachLimit)
                    smashDripstone(level,id);
                continue;
            }
            auto *a = level.fetchEntity(ActorUniqueID{id},false);
            if (!a || !overworld(*a) || !zombie(*a) || !a->isAlive()) continue;
            auto &mob = static_cast<Mob &>(*a);
            if (member.ammo==-2)
            {
                member.ammo=ammoFor(cfg);
                w.dirty=true;
            }
            if ((!member.cooldown || w.tick%20==0) &&
                (mob.getCarriedItem().isNull() || mob.getCarriedItem().getTypeName()!="minecraft:tnt") &&
                !equipTnt(mob,member.ammo))
            {
                w.lastTnt="equip refused";
                member.cooldown=40;
                continue;
            }
            if (!enabled || !member.ammo)
            {
                w.lastTnt=enabled?"out of charges":"tntExplodes disabled";
                continue;
            }
            // Bedrock clears mTargetId on loss of sight. Only the assigned
            // horde player or current native target can arm a charge.
            Player *target=nullptr;
            auto feet=point(mob.getFeetPos());
            auto native=mob.mTargetId->rawID;
            for (auto *p:players)
            {
                auto d=feet.distance2(point(p->getFeetPos()));
                if (!chargeTarget(uid(*p),native,member.owner,d)) continue;
                target=p;
                if (uid(*p)==native) break;
            }
            if (!target) { w.lastTnt="waiting for assigned player within 8 blocks"; continue; }
            if (member.cooldown) w.dirty=true;
            if (!advanceCharge(member.cooldown,true)) { w.lastTnt="arming"; continue; }
            auto goal=point(target->getFeetPos());
            auto d=feet.distance2(goal);
            bool terrain=terrainDamage(cfg,w.grief,enabled);
            if (d>=18.f && (!terrain || (w.tick+id)%5!=0))
            {
                w.lastTnt="approaching throw range or wall";
                continue;
            }
            bool clear=mob.canSee(target->getHeadPos(),ShapeType::Collision);
            // A one-block barrier can stop the feet while the head still sees the player.
            auto wall=terrain && (!clear || d<=5.f || d>=18.f) ? blockingFace(mob,goal) : std::nullopt;
            if (wall)
            {
                auto const &source=static_cast<BlockSource const &>(mob.getDimensionBlockSource());
                if (!chargeWall(source.getBlock(*wall).getTypeName(),source.getBlockEntity(*wall)!=nullptr))
                    wall.reset();
            }
            auto action=chargeAction(d,clear,wall.has_value(),terrain,enabled,member.ammo,member.cooldown);
            if (action==ChargeAction::Hold)
            {
                w.lastTnt=clear?"outside throw range":terrain?"no eligible wall in reach":"target hidden, terrain disabled";
                continue;
            }
            if (!launchTnt(level,mob,*target,wall))
            {
                member.cooldown=20;
                w.dirty=true;
                ++w.chargeFailures;
                if (w.lastChargeFailure!=w.lastTnt) mod.getLogger().warn("Demolition {}",w.lastTnt);
                w.lastChargeFailure=w.lastTnt;
                continue;
            }
            member.cooldown=cfg.throwCooldownTicks;
            if (member.ammo>0) equipTnt(mob,--member.ammo);
            ++w.throws;
            if (action==ChargeAction::Wall) ++w.wallCharges;
            w.dirty=true;
        }
    }

    bool spawn(Player &target, bool natural = false, bool benchmark = false, bool facePlayerView = false)
    {
        auto &w = *world;
        auto &level = target.getLevel();
        auto &region = target.getDimensionBlockSource();
        auto seed = mix(w.state.director.start + ++w.attempt + w.tick * 37);
        auto origin = point(target.getFeetPos());
        auto &log=benchmark?w.demo:natural?w.ambient:w.horde;
        ++log.attempts;
        const bool controlled=benchmark && managedScenario(w.scenario);
        auto feet=target.getFeetBlockPos();
        bool cave=!controlled &&
                  caveTarget(region.canSeeSky(feet),region.getHeightmapPos(feet).y,feet.y);
        const unsigned chunks=level.getChunkTickRange();
        auto distances=effectiveSpawnRange(cfg,cave,chunks);
        if (controlled)
            distances=w.scenario=="demolition"?SpawnRange{3,6}:SpawnRange{4,10};
        bool obstacleTest=facePlayerView && controlled && (w.scenario=="demolition" || w.scenario=="breaking");
        WaveSite *group=!natural && !benchmark?&w.waveSites[uid(target)]:nullptr;
        auto p=obstacleTest ? obstacleCandidate(origin,point(target.getViewVector(1.f)),seed,w.scenario=="demolition") :
               group ? group->choose(origin,seed,distances,cave) : candidate(origin,seed,distances);
        if (!centered(p.x) || !centered(p.z) || !distances.contains(p,origin))
            return log.reject("outside spawn radius");
        // Include non-targets such as creative players. Only the caller of a
        // controlled obstacle test has a shorter exclusion distance.
        auto nearOtherPlayer=[&](Point site) {
            bool tooClose=false;
            level.forEachPlayer([&](Player &other) {
                if (&other!=&target && overworld(other) && other.isAlive() && !other.isSpectator())
                {
                    auto range=controlled?effectiveSpawnRange(cfg,false,chunks):distances;
                    tooClose|=range.excludes(site,point(other.getFeetPos()));
                }
                return !tooClose;
            });
            return tooClose;
        };
        if (nearOtherPlayer(p)) return log.reject("inside player exclusion radius");
        int x=int(std::floor(p.x)),z=int(std::floor(p.z)),cy=int(std::floor(p.y));
        if (!region.hasChunksAt(BlockPos{x,cy,z},0,false)) return log.reject("unloaded column - check simulation distance or spawn range");
        // Work from the terrain down. A heightmap may point at foliage, a roof or
        // the first air cell. Do not demand direct skylight under a tree.
        int top=region.getHeightmapPos(BlockPos{x,cy,z}).y;
        bool outdoor=!cave;
        int high=std::min(318,cy+(cave?8:24)),low=std::max(-63,cy-(cave?8:32));
        if (outdoor && top>=low && top<=high) high=std::min(high,top+2);
        auto const &v=controlled?variants.at(w.scenario=="demolition"?2:0):
                      natural?variants.front():choose(variants,w.day(),seed+5);
        auto passable=[&](BlockPos at){
            auto const &b=region.getBlock(at);
            return clearSpace(b.isAir(),b.getTypeName(),region.getExtraBlock(at).getTypeName());
        };
        std::string_view why="no dry solid surface in vertical range";
        for (int y=high;y>=low;--y)
        {
            BlockPos below{x,y-1,z};
            auto const &floor=region.getBlock(below);
            if (floor.isAir() || !usableGround(floor.getTypeName(),region.isSolidBlockingBlock(below))) continue;
            if (!passable({x,y,z}) || !passable({x,y+1,z})) { why="blocked feet or head"; continue; }
            if (outdoor && top>y+2 && !region.canSeeSky(BlockPos{x,y+1,z}))
            {
                bool covered=false;
                for (int k=y+2;k<=std::min({top,y+18,319});++k)
                {
                    BlockPos roof{x,k,z};
                    auto const &block=region.getBlock(roof);
                    if (region.isSolidBlockingBlock(roof) && !block.getTypeName().ends_with("leaves"))
                    { covered=true; break; }
                }
                if (covered || top>y+18) { why="covered cave or roof"; continue; }
            }
            if (cave && (top<=y+2 || region.canSeeSky(BlockPos{x,y+1,z})))
            { why="no covered cave floor"; continue; }
            p.y=float(y);
            if (!controlled && !insideDespawnBuffer(p,origin,chunks))
            { why="outside simulation distance buffer"; continue; }
            if (obstacleTest && std::abs(p.y-origin.y)>1.25f) return log.reject("test column at different height");
            Vec3 pos{p.x,p.y,p.z};
            for (Actor *occupant:region.fetchEntities(nullptr,AABB{{p.x-.35f,p.y,p.z-.35f},{p.x+.35f,p.y+1.98f,p.z+.35f}},true,false))
                if (occupant && occupant->isAlive()) return log.reject("occupied spawn box");
            ActorDefinitionIdentifier type(v.entity);
            auto *mob = level.getSpawner().spawnMob(region, type, nullptr, pos, false, false, false);
            if (!mob) return log.reject("native spawn returned null (check spawn filters)");
            auto key = uid(*mob);
            if (mob->mRemoved) { w.forget(key); return log.reject("removed on spawn, check mob filters"); }
            auto discard=[&](std::string_view reason){ w.forget(key); mob->remove(); return log.reject(reason); };
            p=point(mob->getFeetPos());
            if (!distances.contains(p,origin) || (!controlled && !insideDespawnBuffer(p,origin,chunks)) || ((p.x!=pos.x || p.z!=pos.z) && nearOtherPlayer(p)))
                return discard("spawn position adjusted outside radius");
            if (!mob->isAlive() || !zombie(*mob) || removeBaby(*mob, cfg))
            {
                return discard(!mob->isAlive()?"spawn removed":!zombie(*mob)?"unexpected actor type":"baby excluded");
            }
            daylight(*mob, cfg.daylightBurning);
            if (v.name!="demolition") assignSkin(*mob);
            if (benchmark)
            {
                if (!mob->addTag("ua_benchmark") && !mob->hasTag("ua_benchmark"))
                {
                    return discard("test tag refused");
                }
            }
            if (natural && !controlled)
            {
                w.track(key);
                if (!w.brains.contains(key)) return discard("tracking capacity");
                if (benchmark) w.testActors.push_back(key);
                return w.confirm(log,key,p,origin);
            }
            if (!mob->addTag("ua_horde") && !mob->hasTag("ua_horde"))
            {
                return discard("horde tag refused");
            }
            if (!mob->addTag("ua_variant_"+v.name) && !mob->hasTag("ua_variant_"+v.name))
                return discard("variant tag refused");
            if (v.name=="demolition" && !equipTnt(*mob,ammoFor(cfg)))
                return discard("TNT equip failed");
            if (v.name=="demolition") assignSkin(*mob);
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
            w.state.members[key] = {uid(target), speed, w.state.director.latest / 24000, v.name};
            w.state.members[key].benchmark=benchmark;
            if (v.name=="demolition") w.state.members[key].ammo=ammoFor(cfg);
            w.track(key);
            auto entry = w.brains.find(key);
            if (entry == w.brains.end())
            {
                return discard("tracking capacity");
            }
            auto &brain = entry->second;
            if (benchmark) w.testActors.push_back(key);
            brain.stackingTest=controlled && (w.scenario=="stacking" || w.scenario=="climbing");
            brain.memory={origin,w.tick+cfg.memoryTicks,w.tick,1,Cause::Rally,uid(target)};
            brain.lastTarget=uid(target);
            brain.seenTargetUntil=w.tick+cfg.memoryTicks;
            mob->setTarget(&target);
            brain.pursuing=true;
            if (group) group->delivered(p,cave);
            w.dirty=true;
            return w.confirm(log,key,p,origin);
        }
        return log.reject(why);
    }

    // Only a sustained approach to the same door or pane can open a breach.
    // The fixed material set never includes container blocks or iron doors.
    bool silentMovement(Player &player)
    {
        auto feet = player.getFeetBlockPos();
        auto &region = player.getDimensionBlockSource();
        bool wool = woolSurface(region.getBlock(feet).getTypeName());
        --feet.y;
        return quietStep(player.isSneaking(), wool || woolSurface(region.getBlock(feet).getTypeName()),cfg);
    }

    static BlockPos ahead(Actor &actor, Point goal)
    {
        auto pos = actor.getFeetBlockPos();
        auto feet = actor.getFeetPos();
        float dx = goal.x-feet.x, dz = goal.z-feet.z;
        if (std::abs(dx) > std::abs(dz)) pos.x += dx > 0 ? 1 : -1;
        else pos.z += dz > 0 ? 1 : -1;
        return pos;
    }

    void climb(Level &level, uint64_t day)
    {
        auto &w=*world;
        w.stackEligible=w.stackTrying=w.supports=0;
        w.height=0;
        if (!cfg.hordeClimbing || w.state.members.empty()) return;
        auto reject=[&](char const *why) { ++w.stackRejected; w.stackReason=why; };
        // Rotate even at the maximum configured population. The lower actor is
        // the support and never receives a matching reciprocal impulse.
        unsigned checks=0;
        size_t index=0, total=w.state.members.size();
        for (auto const &[id,member]:w.state.members)
        {
            auto slot=(index++ + w.tick*64)%total;
            auto it=w.brains.find(id);
            if (it==w.brains.end()) continue;
            auto &b=it->second;
            if (day<cfg.climbStartDay && !b.stackingTest) continue;
            if (b.memory.expires<=w.tick || b.lastTarget==-1 || b.seenTargetUntil<=w.tick) continue;
            auto *actor=level.fetchEntity(ActorUniqueID{id},false);
            if (!actor || !actor->isAlive() || !overworld(*actor) || !zombie(*actor)) continue;
            ++w.stackEligible;
            auto feet=actor->getFeetPos();
            auto goal=b.memory.goal;
            auto dy=goal.y-feet.y;
            w.height=std::max(w.height,dy);
            if (dy<=.5f || slot>=64 || checks>=512) continue;
            auto &region=actor->getDimensionBlockSource();
            auto pos=actor->getFeetBlockPos();
            auto face=ahead(*actor,goal);
            if (!region.hasChunksAt(face,0,false)) { reject("unloaded"); continue; }
            auto wall=region.isSolidBlockingBlock(face.x,face.y+1,face.z);
            bool free=!region.isSolidBlockingBlock(pos.x,pos.y+2,pos.z);
            if (!canStack(point(feet),goal,wall,free,b.obstacle.has_value()))
            { reject(!free?"ceiling":b.obstacle?"breaking":"approaching"); continue; }
            ++w.stackTrying;
            bool supported=false;
            float baseY=feet.y-2.f;
            unsigned local=0;
            for (Actor *other:region.fetchEntities(nullptr,AABB{feet-Vec3{.62f,2.f,.62f},feet+Vec3{.62f,.24f,.62f}},true,false))
            {
                if (++local>32 || ++checks>512) break;
                if (!other || other==actor || !other->isAlive() || !zombie(*other)) continue;
                auto key=uid(*other);
                auto base=point(other->getFeetPos());
                if (!w.state.members.contains(key) || !supportContact(id,point(feet),key,base,cfg.climbStrengthPercent,
                    other->getStatusFlag(ActorFlags::Baby))) continue;
                supported=true;
                baseY=std::max(baseY,base.y);
            }
            if (!supported) { reject("no lower horde contact"); continue; }
            ++w.supports;
            auto velocity=actor->getPosDelta();
            auto impulse=assistedClimb(id^w.tick,cfg.climbStrengthPercent,actor->getStatusFlag(ActorFlags::Baby),dy);
            if (feet.y-baseY>1.76f) impulse=std::min(impulse,std::max(.015f,(1.9f-(feet.y-baseY))*.5f));
            if (velocity.y>=impulse) continue;
            auto dx=goal.x-feet.x,dz=goal.z-feet.z;
            float factor=.035f/std::max(1.f,std::sqrt(dx*dx+dz*dz));
            if (std::abs(velocity.x)<.05f) velocity.x+=factor*dx;
            if (std::abs(velocity.z)<.05f) velocity.z+=factor*dz;
            velocity.y=impulse;
            actor->lerpMotion(velocity);
            actor->setFallDistance(0);
            if (!b.lifted || w.tick-b.lifted>=5)
            {
                auto slow=uint(MobEffectIds::SlowFalling);
                if (!actor->getEffect(slow))
                {
                    EffectDuration duration{};
                    duration.mValue=5;
                    MobEffectInstance effect(slow,duration);
                    effect.mEffectVisible=false;
                    effect.mDisplayOnScreenTextureAnimation=false;
                    actor->addEffect(effect);
                }
                b.lifted=w.tick;
            }
            ++w.climbs;
        }
    }

    bool occluded(Actor &actor, Point from, Signal const &signal)
    {
        if (!cfg.woolOcclusion || !cfg.woolStealth) return false;
        if (signal.type != Cause::Steps && signal.type != Cause::Jump && signal.type != Cause::Break)
            return false;
        auto &region = actor.getDimensionBlockSource();
        auto to = signal.pos;
        auto length = std::sqrt(from.distance2(to));
        if (length < 1) return false;
        for (float distance = .5f; distance < length && distance <= cfg.woolCheckDistance; distance += .5f)
        {
            auto t = distance / length;
            BlockPos pos{int(std::floor(from.x + t * (to.x - from.x))),
                         int(std::floor(from.y + t * (to.y - from.y) + .25f)),
                         int(std::floor(from.z + t * (to.z - from.z)))};
            if (!region.hasChunksAt(pos, 0, false)) break;
            if (woolSurface(region.getBlock(pos).getTypeName())) return true;
        }
        return false;
    }

    static void stopBreaking(Level &level, Brain &b)
    {
        if (!b.obstacle) return;
        auto p = center(*b.obstacle);
        level.broadcastLevelEvent(SharedTypes::Legacy::LevelEvent::StopBlockCracking,
                                  Vec3{p.x,p.y,p.z}, 0, nullptr);
        b.obstacle.reset();
        b.breakingTarget = -1;
    }

    void obstacle(Mob &mob, Brain &b, Member const &member)
    {
        auto &w = *world;
        auto &level = mob.getLevel();
        auto target = b.lastTarget;
        auto p = point(mob.getFeetPos());
        if (b.memory.expires <= w.tick ||
            std::abs(b.memory.goal.x-p.x)+std::abs(b.memory.goal.z-p.z)<.6f)
        {
            stopBreaking(level,b);
            return;
        }
        auto pos = ahead(mob,b.memory.goal);
        auto &region = mob.getDimensionBlockSource();
        if (!region.hasChunksAt(pos, 0, false))
        {
            stopBreaking(level,b);
            return;
        }
        ++pos.y;
        if (region.getBlock(pos).isAir())
        {
            auto dy = b.memory.goal.y - p.y;
            pos.y += dy > 2 ? 1 : dy < -2 ? -2 : -1;
        }
        auto name = region.getBlock(pos).getTypeName();
        if (cfg.jumpObstacles && pos.y == mob.getFeetBlockPos().y && mob.isOnGround() && region.isSolidBlockingBlock(pos) &&
            region.getBlock(BlockPos{pos.x, pos.y + 1, pos.z}).isAir())
            mob.jumpFromGround();
        if (target == -1 || b.seenTargetUntil <= w.tick || member.variant == "demolition" ||
            !miningActive(w.day(),cfg) ||
            w.state.breaches >= cfg.breachLimit || !rule(level,GameRules::GameRulesIndex::MobGriefing) ||
            static_cast<BlockSource const &>(region).getBlockEntity(pos))
        {
            stopBreaking(level,b);
            return;
        }
        // A cardinal probe can miss diagonal walls or hit tall grass.
        // Check the collision ray after a stalled approach, keeping active
        // mining on the same face until it actually changes.
        if ((b.failedPaths>=2 || b.obstacle) && !b.stackingTest)
        {
            if (auto hit=blockingFace(mob,b.memory.goal))
            {
                pos=*hit;
                if (static_cast<BlockSource const &>(region).getBlockEntity(pos))
                {
                    stopBreaking(level,b);
                    return;
                }
                name=region.getBlock(pos).getTypeName();
            }
        }
        auto duration=breachDuration(name,w.day(),cfg);
        if (!duration || p.distance2(center(pos)) > 9)
        {
            if (b.failedPaths>=2 && !duration && !region.getBlock(pos).isAir())
                w.lastBreak="ineligible "+std::string(name)+" tier "+std::to_string(cfg.demolitionTier);
            stopBreaking(level,b);
            return;
        }
        if (!b.obstacle || *b.obstacle != pos || b.material != name || b.breakingTarget != target)
        {
            stopBreaking(level,b);
            auto nav = mob.getEntityContext().tryGetComponent<NavigationComponent>();
            if (b.failedPaths < 2 && nav && nav->mPath.get() && nav->mPath.get()->mIndex < nav->mPath.get()->mNodes->size())
                return;
            if (b.failedPaths<2 && mix(uid(mob) ^ w.tick) % 10 < 4) return;
            auto middle = center(pos);
            level.broadcastLevelEvent(SharedTypes::Legacy::LevelEvent::StartBlockCracking,
                                      Vec3{middle.x,middle.y,middle.z}, int(65535 / duration), nullptr);
            mob.swing(ActorSwingSource::Mine,HandSlot::Mainhand);
            w.lastBreak="cracking "+std::string(name);
            b.breakingTarget = target;
            b.obstacle = pos;
            b.material = name;
            b.since = w.tick;
            return;
        }
        if ((w.tick-b.since)%5==0) mob.swing(ActorSwingSource::Mine, HandSlot::Mainhand);
        if (!breachReady(b.since,w.tick,duration,p.distance2(center(pos)),b.breakingTarget==target)) return;
        stopBreaking(level,b);
        if (level.destroyBlock(region, pos, true, BlockChangeContext{}, BlockDestroySound::Play))
        {
            ++w.state.breaches;
            w.lastBreak="broke "+std::string(name);
            w.dirty = true;
        }
        else w.lastBreak="native destruction refused";
        b.retry = w.tick;
    }

    static bool approach(Mob &mob, NavigationComponent &nav, Point from, Point goal, unsigned failures)
    {
        auto &region=mob.getDimensionBlockSource();
        auto walkable=[&](int x,int y,int z){
            return region.hasChunksAt(BlockPos{x,y,z},0,false) &&
                   region.isSolidBlockingBlock(x,y-1,z) && !region.isSolidBlockingBlock(x,y,z) &&
                   !region.isSolidBlockingBlock(x,y+1,z) &&
                   dryCell(region.getBlock(BlockPos{x,y,z}).getTypeName(),region.getExtraBlock(BlockPos{x,y,z}).getTypeName());
        };
        // Alternate short left/right waypoints after a blocked route. Spend at
        // most one native path request per actor and keep the original goal.
        int side=failures<2 || failures%3==1 ? 0 : failures%3==2 ? 1 : -1;
        auto step=approachPoint(from,goal,failures!=0,walkable,side);
        if (!step && side) step=approachPoint(from,goal,true,walkable);
        return step && nav.mNavigation.get()->moveTo(nav,mob,Vec3{step->x,step->y,step->z},1.f);
    }

    unsigned sight(Player &p,bool ordinary) const
    {
        auto v=p.getPosDelta();
        return sightLimit(ordinary,p.isSneaking(),p.isSprinting() || v.x*v.x+v.z*v.z>.0025f,cfg,world->day());
    }
    static void stopPath(Actor &a)
    {
        auto nav=a.getEntityContext().tryGetComponent<NavigationComponent>();
        if (nav && nav->mNavigation.get()) nav->mNavigation.get()->stop(*nav,static_cast<Mob &>(a));
    }
    void think(Level &level, std::vector<Player *> const &players)
    {
        auto &w = *world;
        auto budget = std::min<size_t>(w.throttled ? std::max(1u,cfg.aiBudget / 2) : cfg.aiBudget, w.queue.size());
        unsigned paths = 0;
        while (budget-- && !w.queue.empty())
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
                stopBreaking(level,it->second);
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
                stopBreaking(level,it->second);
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
            {
                stopBreaking(level,it->second);
                continue;
            }
            auto &b = it->second;
            daylight(*a, cfg.daylightBurning);
            if (w.tick < b.retry && !b.pursuing && a->mTargetId->rawID==-1 && !b.obstacle && (!b.memory.scent() || w.field.live(b.memory,w.tick))) continue;
            auto p = point(a->getFeetPos());
            Player *visible = nullptr, *owner=nullptr;
            float best = std::numeric_limits<float>::max();
            bool nearby = false, targetPresent = false, nativePlayer = false;
            for (auto *player : players)
            {
                auto id = uid(*player);
                nativePlayer |= a->mTargetId->rawID == id;
                float d = p.distance2(point(player->getFeetPos()));
                bool assigned=managed && id==member->second.owner;
                auto radius=assigned?std::max({cfg.simulationRadius,cfg.maxSpawn+12,cfg.caveSpawnDistance+12}):cfg.simulationRadius;
                if (d > radius*radius) continue;
                nearby = true;
                targetPresent |= id == b.lastTarget;
                if (assigned) owner=player;
                if (d >= best) continue;
                if (exposed(d,sight(*player,!managed),true,[&]{return a->canSee(player->getHeadPos(),ShapeType::Collision);}))
                {
                    best = d;
                    visible = player;
                }
            }
            if (!targetPresent) { b.lastTarget=-1; b.seenTargetUntil=0; }
            // Java horde members can pursue an assigned player without a sight
            // check. Never relay that player's hidden position to ordinary mobs.
            bool rally=!visible && owner && managed;
            if (rally) { visible=owner; best=p.distance2(point(owner->getFeetPos())); }
            if (!nearby)
            {
                stopBreaking(level,b);
                if (b.pursuing || nativePlayer) { a->setTarget(nullptr); stopPath(*a); }
                if (b.lastInvestigation) stopPath(*a);
                b.lastInvestigation.reset();
                b.pursuing = false;
                b.retry = w.tick + 10;
                continue;
            }
            if (b.lastInvestigation && investigationCue(b.memory.cause) && w.tick<b.memory.expires)
            {
                auto d2=p.distance2(b.memory.goal);
                bool shot=b.memory.cause==Cause::Shot;
                if (b.investigation.advanced(d2)) ++(shot?w.shotApproaches:w.bloodApproaches);
                if (d2<2) ++(shot?w.shotArrivals:w.bloodArrivals);
            }
            if (visible)
            {
                if (managed && w.tick>=b.checkMotion)
                {
                    b.failedPaths=b.previous && p.distance2(*b.previous)<.04f ? std::min(20u,b.failedPaths+1) : 0;
                    b.previous=p;
                    b.checkMotion=w.tick+10;
                }
                if (!b.pursuing || a->mTargetId->rawID != uid(*visible))
                    a->setTarget(visible);
                b.pursuing = true;
                b.lastTarget = uid(*visible);
                b.seenTargetUntil = w.tick+cfg.memoryTicks;
                b.lastInvestigation.reset();
                auto goal = point(visible->getFeetPos());
                if (!rally) b.seen=goal;
                b.memory={goal,w.tick+cfg.memoryTicks,w.tick,10,rally?Cause::Rally:Cause::Sight,b.lastTarget};
                if (best > 4 && !b.obstacle && w.tick>=b.pathAfter)
                {
                    // Bedrock may have a target but no active attack path outside its normal follow range.
                    auto nav = a->getEntityContext().tryGetComponent<NavigationComponent>();
                    if (nav && nav->mNavigation.get() &&
                        (b.failedPaths>=2 || !nav->mPath.get() || nav->mPath.get()->mIndex >= nav->mPath.get()->mNodes->size()))
                    {
                        ++paths;
                        auto &mob=static_cast<Mob &>(*a);
                        bool moved = managed && (goal.y>p.y+1.25f || best>32*32) ?
                            approach(mob,*nav,p,goal,b.failedPaths) : nav->mNavigation.get()->moveTo(*nav,mob,*visible,1.f);
                        if (moved)
                            ++w.acceptedPaths;
                        else ++w.rejectedPaths;
                    }
                    b.pathAfter = w.tick + cfg.pathDelay;
                }
                if (!rally && cfg.groupAlerts && w.tick >= b.alertAfter)
                {
                    b.alertAfter = w.tick + 20;
                    w.field.emit({goal, Cause::Group, uid(*visible), cfg.groupRadius * awarenessScale(w.day(), cfg), 4, w.tick,
                                  w.tick + cfg.soundTicks});
                }
            }
            else
            {
                if (b.pursuing || nativePlayer)
                {
                    a->setTarget(nullptr);
                    stopPath(*a);
                    if (!managed) b.suppressed=true;
                    b.pursuing = false;
                }
                if (b.memory.scent() && !w.field.live(b.memory,w.tick)) b.memory.expires=0;
                auto since = b.memory.seen;
                auto cue = w.field.best(p,w.tick,since,2.f,false,b.memory.priority);
                if (cue && occluded(*a,p,*cue)) cue = w.field.best(p,w.tick,since,2.f,true,b.memory.priority);
                bool continuing=cue && b.lastInvestigation && b.memory.cause==cue->type &&
                    b.memory.goal.distance2(cue->pos)<1 && b.memory.expires>w.tick;
                if (cue && !b.obstacle && b.memory.remember(*cue,w.tick,cfg.memoryTicks))
                {
                    if (cue->type==Cause::Shot) ++w.shotInvestigations;
                    if (cue->type==Cause::Blood) ++w.bloodInvestigations;
                    if (b.memory.scent()) b.smelled=*cue;
                    else if (cue->type!=Cause::Group && cue->type!=Cause::Light) b.heard=*cue;
                    if (cue->source != b.lastTarget) b.seenTargetUntil = 0;
                    if (!continuing)
                    {
                        b.investigation.begin(cue->type,p.distance2(cue->pos));
                        b.lastInvestigation.reset();
                        b.failedPaths=0;
                    }
                }
                if (w.tick >= b.memory.expires || p.distance2(b.memory.goal) < 2)
                {
                    if (b.lastInvestigation && p.distance2(b.memory.goal) < 2) ++w.arrivals;
                    if (b.lastInvestigation) stopPath(*a);
                    b.lastInvestigation.reset();
                    b.memory.expires = 0;
                    b.retry = w.tick + 5;
                    stopBreaking(level,b);
                    continue;
                }
                if (b.obstacle && managed)
                {
                    obstacle(static_cast<Mob &>(*a),b,member->second);
                    b.retry = w.tick+1;
                    continue;
                }
                bool stationary = b.lastInvestigation && p.distance2(*b.lastInvestigation) < .04f;
                if (stationary) ++b.failedPaths;
                b.lastInvestigation = p;
                ++paths;
                auto nav=a->getEntityContext().tryGetComponent<NavigationComponent>();
                bool accepted=nav && nav->mNavigation.get() &&
                    approach(static_cast<Mob &>(*a),*nav,p,b.memory.goal,b.failedPaths);
                if (accepted)
                {
                    ++w.acceptedPaths;
                    if (!stationary) b.failedPaths = 0;
                }
                else
                {
                    ++w.rejectedPaths;
                    ++b.failedPaths;
                }
            }
            if (managed && (cfg.jumpObstacles || miningActive(w.day(),cfg) || b.obstacle))
                obstacle(static_cast<Mob &>(*a), b, member->second);
            b.retry = w.tick + (b.obstacle ? 1u : visible ? std::min(5u,cfg.pathDelay) :
                                std::min(b.failedPaths ? 6u : 12u,cfg.pathDelay));
            // Resume at the next actor next tick, even when the queue length divides the AI budget.
            if (paths >= cfg.pathBudget) break;
        }
    }

    static int wireSkin(Actor &actor)
    {
        auto &data=actor.mEntityData.get();
        for (auto const &item:*data.mData->mData->mItemsArray)
            if (item && item->getId()==static_cast<ushort>(ActorDataIDs::SkinId))
            {
                if (auto value=item->getData<int>()) return *value;
                break;
            }
        return -1;
    }
    static int savedSkin(Actor &actor)
    {
        constexpr std::string_view prefix="ua_tzp2_";
        for (std::string_view tag:actor.getTags())
        {
            if (!tag.starts_with(prefix)) continue;
            tag.remove_prefix(prefix.size());
            int value=0;
            auto end=tag.data()+tag.size();
            auto result=std::from_chars(tag.data(),end,value);
            if (result.ec==std::errc{} && result.ptr==end && value>marker(0) && value<marker(4)) return value;
        }
        return 0;
    }
    bool assignSkin(Actor &actor,int requested=0)
    {
        if (!assetError.empty()) return false;
        try { return applySkin(actor,requested); }
        catch (std::exception const &ex)
        {
            assetError=ex.what();
            mod.getLogger().warn("Visual selection failed: {}",assetError);
            return false;
        }
    }
    bool applySkin(Actor &actor,int requested)
    {
        int f=familyOf(actor.getTypeName());
        if (!assetError.empty() || !visualEnabled(startup,f) || !startup.publishSkinId ||
            startup.animation==AnimationMode::TextureOnly || actor.isClientSide()) return false;
        if (f==3) return requested<=1; // Render the Tissou base and clothing from the original profession and biome data.
        int current=wireSkin(actor);
        bool carrier=f==0 && actor.hasTag("ua_variant_demolition");
        if (carrier) requested=skins.choose(f,uid(actor),true);
        if ((!requested || current==marker(f)+requested) && skins.valid(f,current-marker(f)) &&
            actor.hasTag("ua_tzp2_"+std::to_string(current))) return true;
        if (current<0 && (!requested || carrier) && actor.hasTag("ua_tzp2_"+std::to_string(marker(f)+skins.choose(f,uid(actor),carrier))))
            return false;
        int previous=savedSkin(actor);
        int slot=previous-marker(f);
        if (requested) slot=requested;
        else if (!skins.valid(f,slot)) slot=skins.choose(f,uid(actor));
        if (!skins.valid(f,slot)) return false;
        int value=marker(f)+slot;
        std::string tag="ua_tzp2_"+std::to_string(value);
        if (previous!=value)
        {
            if (!actor.addTag(tag) && !actor.hasTag(tag)) return false;
            if (previous) actor.removeTag("ua_tzp2_"+std::to_string(previous));
        }
        // Only update an existing integer slot whose value is ours or vanilla zero.
        if ((current==0 || (previous && current==previous)) &&
            publish(actor,ActorDataIDs::SkinId,current,value)) return true;
        if (startup.visualLogging && skinFailures<5)
            mod.getLogger().warn("SkinId unavailable or occupied for {} ({}), using client fallback",uid(actor),current);
        ++skinFailures;
        return false;
    }
    std::string describeSkin(Actor &actor)
    {
        int f=familyOf(actor.getTypeName());
        if (f<0) return "Unsupported family";
        if (!visualEnabled(startup,f) || startup.animation==AnimationMode::TextureOnly) return "No variant renderer";
        if (f==3) return "zombie_villager 1 | Tissou base with biome and profession layers";
        int stored=savedSkin(actor), wire=wireSkin(actor);
        return std::string(families[f])+" | saved "+(skins.valid(f,stored-marker(f))?std::to_string(stored-marker(f)):"none")+
            " | SkinId "+(wire<0?"absent":std::to_string(wire))+
            (stored && stored==wire?" | published, check client":" | client fallback (not synced)");
    }

    void sample(CommandOrigin const &origin,CommandOutput &out,int f,std::vector<int> const &ids)
    {
        auto *player=origin.getEntity();
        if (!active() || !player || !player->isPlayer() || !overworld(*player)) return out.error("Overworld player required");
        if (!assetError.empty() || !visualEnabled(startup,f) || !startup.publishSkinId ||
            startup.animation==AnimationMode::TextureOnly) return out.error("Check /undead assets status and restart after changes");
        for (int id:ids)
            if (id && !skins.valid(f,id)) return out.error("Invalid or disabled appearance. Use /undead assets count");
        auto &region=player->getDimensionBlockSource();
        auto &level=player->getLevel();
        auto pos=player->getFeetPos();
        auto view=player->getViewVector(1.f);
        auto len=std::sqrt(view.x*view.x+view.z*view.z);
        if (len<.1f) return out.error("Look toward a flat, open area");
        std::string type="minecraft:"+std::string(families[f])+(f==3?"_v2":"");
        ActorDefinitionIdentifier definition(type);
        unsigned placed=0, sync=0;
        for (size_t i=0;i<ids.size();++i)
        {
            float side=(float(i)-.5f*float(ids.size()-1))*1.65f;
            auto at=Vec3{pos.x+(4.5f*view.x-side*view.z)/len,pos.y,pos.z+(4.5f*view.z+side*view.x)/len};
            BlockPos feet{int(std::floor(at.x)),int(std::floor(at.y+.05f)),int(std::floor(at.z))};
            if (!region.hasChunksAt(feet,0,false) || !region.isSolidBlockingBlock(feet.x,feet.y-1,feet.z) ||
                !region.getBlock(feet).isAir() || !region.getBlock(BlockPos{feet.x,feet.y+1,feet.z}).isAir()) continue;
            at.y=float(feet.y);
            auto *mob=level.getSpawner().spawnMob(region,definition,nullptr,at,false,false,false);
            if (!mob || !mob->isAlive() || familyOf(mob->getTypeName())!=f || removeBaby(*mob,cfg)) continue;
            ++placed;
            mob->addTag("ua_visual_test");
            if (assignSkin(*mob,ids[i])) ++sync;
        }
        if (!placed) return out.error("No sample placed. Use a clear flat floor, face forward and retry");
        out.success("Placed "+std::to_string(placed)+"/"+std::to_string(ids.size())+" "+families[f]+
                    (f==3?" | Tissou base and clothing requested":" | SkinId published "+std::to_string(sync)+
                     (sync<placed?" | unsynced clients choose locally":"")));
    }

    void visualCommands(ll::command::CommandHandle &cmd)
    {
        cmd.overload().text("version").execute([](CommandOrigin const &,CommandOutput &out) {
            out.success("fABsUndeadApocalypse " UA_STR(UA_VERSION) " | Tissou 2.7");
        });
        for (std::string name:{"status","count","validate","errors","priority","resolve"})
            cmd.overload().text("assets").text(name).execute([this,name](CommandOrigin const &,CommandOutput &out) {
                std::lock_guard lock(gate);
                if (name=="count")
                {
                    for (int i=0;i<4;++i)
                        out.success(std::string(families[i])+" | slots "+std::to_string(skins.pools[i].count)+
                            " | unique eligible "+std::to_string(skins.pools[i].natural.size()));
                    return;
                }
                if (name=="validate")
                {
                    try
                    {
                        if (!assetError.empty()) return out.error(assetError);
                        auto root=mod.getModDir();
                        Skins copy;
                        copy.load(readFile(root/"library/registry.json"),startup.missingLimbs);
                        validateAssets(root);
                        for (int i=0;i<4;++i)
                            if (visualEnabled(startup,i) && startup.animation!=AnimationMode::TextureOnly)
                            {
                                auto client=readFile(clientPath(root,i));
                                auto &d=client.at("minecraft:client_entity").at("description");
                                for (auto const &file:d.at("textures"))
                                    if (file.get<std::string>().starts_with("textures/ua_tzp/") &&
                                        !fs::is_regular_file(root/"resource_packs/ua_visuals"/(file.get<std::string>()+".png")))
                                        return out.error("Missing skin file");
                            }
                        out.success("Registry, immutable file sizes and active client references passed. Check rendering separately.");
                    }
                    catch (std::exception const &e) { out.error(std::string(e.what())); }
                    return;
                }
                if (name=="errors")
                    return out.success((assetError.empty()?std::string("No startup asset exception"):assetError)+
                        " | SkinId fallback attempts "+std::to_string(skinFailures)+" | check content log for renderer errors");
                int seen=mergedPacks();
                if (name=="priority" || name=="resolve") out.success(loadEvidence());
                out.success("Base stack mask "+std::to_string(observedPacks())+" | merged "+std::to_string(seen)+
                    " | requested "+(visualEnabled(cfg,0)?"Tissou":"vanilla")+" | rejoin to refresh");
                auto present=[seen](int bit) {return seen<0?"unknown":(seen&bit)?"seen":"absent";};
                int motion=motionIntegration();
                bool enhanced=motion==2;
                if (motion<0) out.error("Compatibility scan failed. Restart with standard mode 2.");
                if (motion==1) out.success("Compatible external animation bindings detected");
                out.success(std::string("LL client stack | visual ")+present(1)+" | audio "+present(2)+" | blood "+present(4));
                out.success(std::string("Startup mode ")+(!visualEnabled(startup,0)?"vanilla":enhanced?"Actions bridge":
                    startup.animation==AnimationMode::Bundled?"Better Mob Animations":
                    startup.animation==AnimationMode::TextureOnly?"static":"standard")+" | masks "+(startup.emissive?"on":"off")+
                    " | registration "+(assetError.empty()?"files prepared":"failed")+" | priority and pixels unverified");
            });
        for (int f=0;f<4;++f)
            cmd.overload<SkinArgs>().text("visual").text("spawn").text(families[f]).required("variant").execute(
                [this,f](CommandOrigin const &origin,CommandOutput &out,SkinArgs const &args) {
                    std::lock_guard lock(gate);
                    if (args.variant<1) return out.error("IDs start at 1");
                    sample(origin,out,f,{args.variant});
                });
        for (std::string name:{"random","emissive","white","yellow","single","none","body","left","right","armless","limbs"})
            cmd.overload().text("visual").text("test").text(name).execute([this,name](CommandOrigin const &origin,CommandOutput &out) {
                std::lock_guard lock(gate);
                if (name=="random") return sample(origin,out,0,{0,0,0,0,0});
                int f=name=="body"?2:0;
                auto const &tests=skins.pools[f].tests;
                std::string key=name=="limbs"?"armless":name;
                if (!tests.contains(key)) return out.error("No matching eligible source variant. Check missing-limb settings and Tissou report.");
                auto const &rows=tests.at(key);
                std::vector<int> ids{rows.front()};
                if (name=="limbs") ids.insert(ids.begin(),1);
                if (name=="emissive")
                    for (auto flag:{"white","yellow","single","none"})
                        if (tests.contains(flag)) ids.push_back(tests.at(flag).front());
                sample(origin,out,f,ids);
            });
        for (std::string inspect:{"visual","awareness"})
        cmd.overload().text(inspect).text("inspect").execute([this,inspect](CommandOrigin const &origin,CommandOutput &out) {
            std::lock_guard lock(gate);
            auto *player=origin.getEntity();
            if (!active() || !player || !overworld(*player)) return out.error("Overworld player required");
            auto head=player->getHeadPos(),dir=player->getViewVector(1.f);
            Actor *best=nullptr;
            float range=24;
            Vec3 radius{24,24,24};
            for (auto a:player->getDimensionBlockSource().fetchEntities(nullptr,AABB{head-radius,head+radius},true,false))
            {
                if (!a->isAlive() || familyOf(a->getTypeName())<0) continue;
                auto p=a->getFeetPos();
                float height=a->getStatusFlag(ActorFlags::Baby)?1.f:2.f;
                auto offset=p-head;
                float t=(offset.x*dir.x+offset.z*dir.z)/std::max(.001f,dir.x*dir.x+dir.z*dir.z);
                float x=offset.x-t*dir.x, z=offset.z-t*dir.z, y=t*dir.y-offset.y;
                if (t<=0 || t>=range || x*x+z*z>.36f || y<-.1f || y>height+.1f ||
                    !player->canSee(a->getHeadPos(),ShapeType::Collision)) continue;
                best=a;
                range=t;
            }
            if (!best) return out.error("Aim at an unobstructed undead mob within 24 blocks");
            if (inspect=="visual")
            {
                out.success("Actor "+std::to_string(uid(*best))+" | "+describeSkin(*best));
                out.success(loadEvidence());
                int f=familyOf(best->getTypeName());
                if (!visualEnabled(cfg,f) || cfg.animation==AnimationMode::TextureOnly) return;
                try
                {
                    auto d=readFile(clientPath(mod.getModDir(),f)).at("minecraft:client_entity").at("description");
                    auto id=wireSkin(*best)-marker(f);
                    out.success("Prepared rig "+d.at("geometry").at("default").get<std::string>()+
                        " | passes "+std::to_string(d.at("render_controllers").size())+(cfg.tissouAudio?" | voices requested":" | external voices"));
                    if (f<3 && skins.valid(f,id))
                    {
                        auto slot=std::to_string(id);
                        out.success("Requested "+d["textures"]["base"+slot].get<std::string>()+
                            " | "+(cfg.emissive?d["textures"]["lit"+slot].get<std::string>():"mask off")+
                            (d.at("geometry").at("default").get<std::string>().starts_with("geometry.ua_bma.")?
                                " | controller.render.ua_bma.":" | controller.render.ua.")+families[f]+".base_"+std::to_string((id-1)/64*64));
                    }
                    else if (f!=3) out.success("Client-selected variant unknown");
                }
                catch (std::exception const &ex) { out.error(std::string(ex.what())); }
                return;
            }
            if (!player->isPlayer() || !zombie(*best)) return out.error("Aim at a zombie");
            auto &w=*world;
            auto key=uid(*best);
            if (!w.brains.contains(key)) return out.error("Zombie not yet tracked");
            auto &b=w.brains.at(key);
            bool managed=w.state.members.contains(key);
            auto &p=static_cast<Player &>(*player);
            auto ttl=b.memory.expires>w.tick?b.memory.expires-w.tick:0;
            auto signal=[](std::optional<Signal> const &s){
                return s?std::string(causeName(s->type))+" "+std::to_string(s->source)+" at "+coords(s->pos):"none";
            };
            out.success("minecraft:zombie "+std::to_string(key)+(managed?" "+w.state.members.at(key).variant:" ordinary")+
                " | target "+std::to_string(best->mTargetId->rawID)+" | "+(ttl?std::string(causeName(b.memory.cause)):"idle")+
                " | distance "+std::to_string(std::sqrt(point(best->getFeetPos()).distance2(point(p.getFeetPos())))));
            out.success("Sight configured/effective "+std::to_string(managed?cfg.sightRadius:cfg.standingSight)+"/"+std::to_string(sight(p,!managed))+
                (best->canSee(p.getHeadPos(),ShapeType::Collision)?" | clear":" | occluded")+(b.suppressed?" | native suppressed":" | no suppression recorded"));
            out.success("Last sound "+signal(b.heard)+" | last scent "+signal(b.smelled)+" | last seen "+(b.seen?coords(*b.seen):"none"));
            out.success(std::string(b.pursuing?"Pursuing":b.lastInvestigation?"Investigating":"Idle")+" | goal "+(ttl?coords(b.memory.goal):"none")+
                " | memory ticks "+std::to_string(ttl));

        });
        cmd.overload().text("sound").text("test").execute([this](CommandOrigin const &origin,CommandOutput &out) {
            std::lock_guard lock(gate);
            auto *p=origin.getEntity();
            if (!active() || !p || !p->isPlayer() || !visualEnabled(cfg,0) || !startup.tissouAudio) return out.error("Player with Tissou audio required");
            playClip(static_cast<Player &>(*p),"mob.zombie.say",1.f);
            out.success("Requested ambient zombie voice | /undead test sound for the horde warning");
        });
    }

    static bool participant(Player &p)
    {
        return overworld(p) && p.isAlive() && !p.isSpectator() && !p.isCreative();
    }
    static std::vector<Player *> participants(Level &level,Actor *caller)
    {
        std::vector<Player *> players;
        level.forEachPlayer([&](Player &p) {
            if (participant(p)) players.push_back(&p);
            return true;
        });
        auto it=std::find(players.begin(),players.end(),caller);
        if (it!=players.end()) std::iter_swap(it,players.begin());
        return players;
    }
    static std::string coords(Point p)
    {
        return std::to_string(int(std::floor(p.x)))+","+std::to_string(int(std::floor(p.y)))+","+std::to_string(int(std::floor(p.z)));
    }
    static std::string spawnDistance(SpawnLog const &entry)
    {
        if (!entry.accepted) return "none";
        auto tenths=std::lround(entry.lastDistance*10);
        return std::to_string(tenths/10)+"."+std::to_string(tenths%10)+" blocks";
    }
    void population(Level &level,std::vector<Player *> const &players)
    {
        auto &w=*world;
        w.living=0;
        w.nearbyOrdinary.assign(players.size(),0u);
        auto chunks=level.getChunkTickRange();
        for (auto const &[id,brain]:w.brains)
        {
            if (w.state.members.contains(id)) continue;
            auto *a=level.fetchEntity(ActorUniqueID{id},false);
            if (!a || !a->isAlive() || !overworld(*a) || !zombie(*a)) continue;
            if (a->mRemoved) continue;
            auto p=point(a->getFeetPos());
            bool counted=false;
            for (size_t n=0;n<players.size();++n)
            {
                auto q=point(players[n]->getFeetPos());
                auto radius=std::max({cfg.simulationRadius,cfg.maxSpawn+4,cfg.caveSpawnDistance+4});
                if (std::abs(p.y-q.y)>32 || SpawnRange::distance2(p,q)>radius*radius) continue;
                if (!counted)
                {
                    auto &region=a->getDimensionBlockSource();
                    auto at=a->getFeetBlockPos();
                    if (!region.hasChunksAt(at,0,false)) break;
                    if (caveTarget(region.canSeeSky(at),region.getHeightmapPos(at).y,at.y))
                    {
                        auto feet=players[n]->getFeetBlockPos();
                        if (!caveTarget(region.canSeeSky(feet),region.getHeightmapPos(feet).y,feet.y)) continue;
                    }
                    ++w.living;
                    counted=true;
                }
                if (localOrdinary(p,q,cfg,chunks)) ++w.nearbyOrdinary[n];
            }
        }
        w.blocked=spawnBlocker(cfg.naturalDaytime,int(level.getDifficulty())!=0,
            automaticSpawns(rule(level,GameRules::GameRulesIndex::DoMobSpawning),cfg),!players.empty(),w.living,cfg.daytimePopulationCap);
        if (w.blocked.empty() && daytimeRate(w.day(),cfg)<=0) w.blocked="configured rate is zero";
    }
    bool encounter(Level &level,std::vector<Player *> const &players,bool immediate)
    {
        auto &w=*world;
        population(level,players);
        auto rate=daytimeRate(w.day(),cfg);
        std::optional<uint64_t> seed;
        if (cfg.randomizeEncounters) seed=worldKey(w.id)^mix(w.tick)^w.state.director.latest;
        size_t chosen=0;
        if (!players.empty() && !immediate)
        {
            chosen=w.turn%players.size();
            for (size_t n=1;n<players.size();++n)
            {
                auto j=(w.turn+n)%players.size();
                if (w.nearbyOrdinary[j]<w.nearbyOrdinary[chosen]) chosen=j;
            }
        }
        auto time=w.state.director.latest;
        bool refill=!players.empty() && w.population.needsLocal(w.tick,time,w.nearbyOrdinary[chosen],cfg);
        if (!immediate && !w.population.due(w.tick,rate,w.blocked.empty(),seed,refill)) return false;
        if (!w.blocked.empty()) return false;
        unsigned budget=immediate?std::max(12u,cfg.spawnAttempts):std::min(8u,cfg.spawnAttempts);
        if (!immediate) ++w.turn;
        for (unsigned n=0;n<budget;++n)
        {
            auto *target=players[(chosen+(immediate?0:n))%players.size()];
            if (!spawn(*target,true)) continue;
            ++w.living;
            w.population.delivered(w.tick);
            if (immediate) ++w.manualCreated;
            else if (time%24000<12000) ++w.daytimeCreated;
            else ++w.nightCreated;
            if (w.ambient.accepted==1)
                mod.getLogger().info("First ordinary spawn day={} forced={} position={} attempts={}",w.day(),immediate,coords(w.ambient.last),w.ambient.attempts);
            return true;
        }
        return false;
    }

    // Count loaded members only. Keep unavailable ids for reattachment but
    // never let a save exceed its checkpoint capacity.
    unsigned countMembers(Level &level,std::unordered_map<Id,unsigned> &owners)
    {
        unsigned loaded=0;
        for (auto const &[id,m]:world->state.members)
        {
            auto *a=level.fetchEntity(ActorUniqueID{id},false);
            if (!a || !a->isAlive() || !overworld(*a) || !zombie(*a)) continue;
            ++loaded;
            ++owners[m.owner];
        }
        return loaded;
    }
    bool deliver(Level &level,std::vector<Player *> const &players,bool immediate)
    {
        auto &w=*world;
        auto &d=w.state.director;
        if (!d.active || !d.remaining || (!immediate && w.tick<w.nextDelivery)) return false;
        if (players.empty()) { w.lastHorde="no eligible players"; return false; }
        std::unordered_map<Id,unsigned> counts;
        auto limit=d.budget(countMembers(level,counts),cfg);
        if (!limit || w.state.members.size()>=maxHordeMembers)
        {
            w.lastHorde="horde population cap";
            w.nextDelivery=w.tick+10;
            return false;
        }
        if (d.remaining==d.size) w.waveSites.clear();
        auto before=d.successes;
        unsigned tries=immediate?std::max(16u,cfg.spawnAttempts):cfg.spawnAttempts;
        for (unsigned n=0;n<tries && limit && w.state.members.size()<maxHordeMembers;++n)
        {
            Player *p=nullptr;
            for (size_t i=0;i<players.size();++i)
            {
                auto *candidate=players[w.turn++%players.size()];
                if (counts[uid(*candidate)]<cfg.playerCap) { p=candidate; break; }
            }
            if (!p) { w.lastHorde="per-player horde cap"; break; }
            ++d.attempts;
            if (!spawn(*p)) { w.lastHorde=w.horde.rejection; continue; }
            --limit;
            ++counts[uid(*p)];
            bool nightMessage=d.needsNightMessage(cfg);
            if (d.spawned(cfg))
            {
                ++w.events;
                if (nightMessage && !d.manual) d.warned=d.start/24000+1;
                for (auto *recipient:players)
                {
                    // One packet per listener on the first delivery of each wave.
                    // An unavailable listener must not interrupt the rest of the wave.
                    if (nightMessage) try { recipient->sendMessage(sunsetMessage); }
                    catch (std::exception const &ex) { gameError=ex.what(); }
                    try { scream(*recipient); }
                    catch (std::exception const &ex) { gameError=ex.what(); }
                    if (cfg.warnings) try { recipient->sendMessage(arrivalMessage); }
                    catch (std::exception const &ex) { gameError=ex.what(); }
                }
            }
            if (immediate) break;
        }
        bool success=d.successes!=before;
        if (success) w.lastHorde="spawned "+std::to_string(w.horde.actor)+" at "+coords(w.horde.last);
        w.nextDelivery=w.tick+(success?1:5);
        w.dirty=true;
        return success;
    }

    void commands()
    {
        auto &cmd = ll::command::CommandRegistrar::getServerInstance().getOrCreateCommand(
            "undead", "Undead Apocalypse host controls", CommandPermissionLevel::GameDirectors);
        visualCommands(cmd);
        cmd.overload().text("diagnose").execute([this](CommandOrigin const &,CommandOutput &out){
            std::lock_guard lock(gate);
            out.success("fABsUndeadApocalypse " UA_STR(UA_VERSION) " | native loaded | commands "+
                std::string(registered?"registered":"pending")+" | listeners "+std::to_string(listeners.size())+
                " | missing "+std::to_string(missingEvents)+(taczEvents?" | TACZ attached":" | TACZ unavailable"));
            out.success("Config "+(configError.empty()?std::string(cfg.enabled?"enabled":"disabled"):configError)+
                " | gameplay "+(gameError.empty()?"no recorded exceptions":gameError)+" | resource "+
                (assetError.empty()?"prepared":assetError));
            out.success("Stack base/merged "+std::to_string(observedPacks())+"/"+std::to_string(mergedPacks())+
                " | motion "+std::to_string(motionIntegration())+(visualEnabled(cfg,0)?" | Tissou requested":" | vanilla requested"));
            out.success(loadEvidence());
            if (!world || failed) return out.error(failed?"Simulation suspended":"Waiting for server session");
            auto &w=*world;
            auto &d=w.state.director;
            out.success("Session tick "+std::to_string(w.tick)+" | eligible "+std::to_string(w.eligible)+
                " | tracked "+std::to_string(w.brains.size())+" | ordinary attempts/created "+
                std::to_string(w.ambient.attempts)+"/"+std::to_string(w.ambient.accepted)+" | "+(w.blocked.empty()?w.ambient.rejection:w.blocked));
            out.success("Spawn callbacks "+std::to_string(w.callbacks)+" | present after four ticks "+std::to_string(w.retained)+
                " | absent "+std::to_string(w.earlyLoss));
            out.success(std::string(d.active?"Active":"Idle")+" | wave "+std::to_string(d.wave)+" pending "+std::to_string(d.remaining)+
                " | command "+w.commandResult+" | delivery "+w.lastHorde+" | rejected "+w.horde.rejection);
            out.success(std::string(screamVolume(cfg)>0?warningSound():"Horde warning muted")+" "+std::to_string(cfg.hordeVolumePercent)+
                "% | waves announced "+std::to_string(w.events)+" | sound packets "+std::to_string(w.packets)+
                (cfg.hordeClimbing?" | climb enabled":" | climb disabled")+(cfg.demolition?" | demolition on":" | demolition off")+
                (cfg.blindOrdinary?" | limited sight":" | ordinary sight unrestricted")+" | vetoes "+std::to_string(w.vetoes));
        });
        cmd.overload<DayArgs>().text("day").required("day").execute(
            [this](CommandOrigin const &, CommandOutput &out, DayArgs const &args) {
                std::lock_guard lock(gate);
                if (!active() || args.day < 0 || args.day > 80000) return out.error("Expected day 0-80000 in a world");
                world->testDay = args.day;
                out.success("Profile, awareness and daytime test day " + std::to_string(args.day));
            });
        cmd.overload().text("day").text("reset").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            world->testDay.reset();
            out.success("Natural progression restored");
        });
        cmd.overload().text("clear").execute([this](CommandOrigin const &origin, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !origin.getLevel()) return out.error("World required");
            std::vector<Id> removed;
            for (auto const &[id, member] : world->state.members)
                if (auto *a = origin.getLevel()->fetchEntity(ActorUniqueID{id}, false);
                    a && zombie(*a) && a->hasTag("ua_horde"))
                    removed.push_back(id);
            for (auto id : removed)
            {
                world->forget(id);
                std::erase(world->testActors,id);
                if (auto *a = origin.getLevel()->fetchEntity(ActorUniqueID{id},false)) a->remove();
            }
            world->commandResult="Loaded horde zombies removed " + std::to_string(removed.size());
            out.success(world->commandResult);
        });
        cmd.overload().text("blood").text("cleanup").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            world->field.clear(Cause::Blood);
            world->field.clear(Cause::Scent);
            world->stains.clear();
            for (auto &[id,b] : world->brains)
                if (b.memory.scent()) { b.memory.expires=0; b.retry=0; b.smelled.reset(); }
            out.success("Injury marks and their scent cleared");
        });
        cmd.overload().text("demolition").text("status").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            auto &w = *world;
            out.success(std::string(cfg.demolition?"Enabled":"Disabled")+" | unlock Day "+std::to_string(cfg.demolitionDay)+
                (w.tnt?" | TNT allowed":" | tntExplodes off")+(terrainDamage(cfg,w.grief,w.tnt)?" | terrain allowed":" | terrain disabled")+
                " | last "+w.lastTnt+(!cfg.hordeBlockBreaking?std::string(" | horde mining OFF"):miningActive(w.day(),cfg)?" | mining enabled":" | mining from Day "+std::to_string(cfg.blockBreakingDay))+" | "+w.lastBreak);
            std::string report = "Primed " + std::to_string(w.throws) + " | wall charges " +
                std::to_string(w.wallCharges)+" | launch failures "+std::to_string(w.chargeFailures)+" | fire detonations " +
                std::to_string(w.detonations) + " | breaches " + std::to_string(w.state.breaches);
            out.success("After fuse | wall air "+std::to_string(w.clearedWalls)+" | unchanged "+
                std::to_string(w.unchangedWalls)+" | last launch failure "+w.lastChargeFailure);
            unsigned shown = 0;
            for (auto &[id,m] : w.state.members)
                if (m.variant == "demolition" && shown++ < 5)
                    report += " | actor " + std::to_string(id) + " TNT " + std::to_string(m.ammo) +
                              " cooldown " + std::to_string(m.cooldown);
            out.success(report);
        });
        cmd.overload().text("blood").text("status").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            out.success("Marks " + std::to_string(world->stains.size()) + " | injury scents " +
                        std::to_string(world->field.count(Cause::Blood, world->tick))+" | made "+std::to_string(world->marksMade)+
                        " | broadcasts "+std::to_string(world->markBroadcasts)+" | investigated "+std::to_string(world->bloodInvestigations)+
                        " | "+world->lastBlood);
        });
        for (std::string name : {"blood", "sound", "scent"})
            cmd.overload().text("test").text(name).execute([this,name](CommandOrigin const &origin, CommandOutput &out) {
                std::lock_guard lock(gate);
                auto *a = origin.getEntity();
                if (!active() || !a || !a->isPlayer() || !overworld(*a)) return out.error("Overworld player required");
                if (name == "sound")
                {
                    if (screamVolume(cfg)<=0) return out.error("Horde warning muted in ModMenuBE");
                    scream(static_cast<Player &>(*a));
                }
                else
                {
                    auto before=world->marksMade;
                    if (!injury(*a,name=="scent")) return out.error(world->lastBlood);
                    if (name=="blood" && before==world->marksMade) return out.error(world->lastBlood);
                }
                out.success("Requested " + name + " at your location");
            });
        cmd.overload().text("awareness").text("radii").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            auto factor = awarenessScale(world->day(), cfg);
            out.success("Day " + std::to_string(world->day()) + " | step " + std::to_string(cfg.stepRadius * factor) +
                        " | sprint " + std::to_string(cfg.sprintRadius * factor) + " | scent " + std::to_string(cfg.scentRadius * factor));
        });
        cmd.overload().text("animation").text("status").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            out.success((!visualEnabled(startup,0) ? std::string("Vanilla skins (restart after changes)") :
                         startup.disableCustomAnimations && startup.animation==AnimationMode::Vanilla ?
                             std::string("Vanilla motions + Tissou (custom animations disabled)") :
                         startup.animation==AnimationMode::Bundled?std::string("Better Mob Animations (bundled)"):"Startup mode " + std::to_string(startup.animationMode)) +
                        (bundledScream ? " | bundled scream ready" : " | missing scream"));
        });
        for (std::string name : {"skin", "speed"})
            cmd.overload().text(name).text("inspect").execute([this](CommandOrigin const &origin, CommandOutput &out) {
                std::lock_guard lock(gate);
                auto *player = origin.getEntity();
                if (!active() || !player || !overworld(*player)) return out.error("Overworld player required");
                Actor *nearest = nullptr;
                float distance = 16 * 16;
                for (auto const &[id, brain] : world->brains)
                    if (auto *a = player->getLevel().fetchEntity(ActorUniqueID{id}, false); a && zombie(*a) && overworld(*a))
                    {
                        auto d = point(player->getFeetPos()).distance2(point(a->getFeetPos()));
                        if (d < distance) { nearest = a; distance = d; }
                    }
                if (!nearest) return out.error("No tracked zombie within 16 blocks");
                auto id = uid(*nearest);
                out.success("Actor " + std::to_string(id) + " | " + describeSkin(*nearest) +
                    " | movement " + std::to_string(static_cast<Mob &>(*nearest).getSpeed()) +
                    " | applied multiplier " + (world->state.members.contains(id) ?
                    std::to_string(world->state.members.at(id).speed) : std::string("natural")) +
                    " | saved bonus " + std::to_string(world->state.speed.bonusPercent) + "%");
            });
        for (std::string name : {"demolition","tnt","breaking","navigation","stacking","climbing","textures","appearance","emissive",
                                 "daylight","blindness","contact","investigation","targetloss","speed"})
            cmd.overload().text("test").text(name).execute([this,scenario=name](CommandOrigin const &origin, CommandOutput &out) {
                std::lock_guard lock(gate);
                auto name = scenario == "tnt" ? std::string("demolition") : scenario;
                auto *level=origin.getLevel();
                if (!active() || !level) return out.error("Active world required");
                if (!int(level->getDifficulty())) return out.error("Peaceful difficulty");
                auto players=participants(*level,origin.getEntity());
                if (players.empty() || players.front()!=origin.getEntity()) return out.error("Run in Survival or Adventure in the Overworld");
                auto &w=*world;
                if (w.testPending) return out.error("Performance test pending. Use /undead performance cleanup");
                bool tnt=rule(*level,GameRules::GameRulesIndex::DoTntExplode);
                bool grief=rule(*level,GameRules::GameRulesIndex::MobGriefing);
                if (name=="demolition" && !cfg.demolition) return out.error("Demolition disabled in ModMenuBE");
                if (name=="breaking" && !grief) return out.error("mobGriefing disabled");
                if (name=="breaking" && w.state.breaches>=cfg.breachLimit) return out.error("Breach cap reached");
                if (name=="breaking" && !cfg.hordeBlockBreaking)
                {
                    w.lastBreak="Horde Block Breaking disabled";
                    mod.getLogger().info("Breaking test skipped, {}",w.lastBreak);
                    return out.error("Horde Block Breaking is off in ModMenuBE. TNT is separate.");
                }
                if (name=="breaking" && w.day()<cfg.blockBreakingDay)
                    return out.error("Horde mining unlocks on Day "+std::to_string(cfg.blockBreakingDay));
                if (!scenarioAllowed(name,w.day(),true,cfg)) return out.error("Horde climbing disabled");
                unsigned count=name=="demolition" || name=="breaking"?1:10;
                std::unordered_map<Id,unsigned> owners;
                auto live=countMembers(*level,owners);
                if (managedScenario(name) && (live+count>cfg.activeCap || owners[uid(*players.front())]+count>cfg.playerCap ||
                    w.state.members.size()+count>maxHordeMembers)) return out.error("Horde cap. Clear previous tests first");
                if (w.testActors.size()+count>200 || w.brains.size()+count>maxTrackedActors) return out.error("Test capacity. Use /undead performance cleanup");
                w.scenario=name;
                unsigned made=0;
                for (unsigned i=0;i<(count==1?20:40) && made<count;++i)
                    if (spawn(*players.front(),true,true,count==1 && i<12)) ++made;
                w.lastTest=name+" created "+std::to_string(made)+"/"+std::to_string(count);
                if (made<count) return out.error(w.lastTest+" | "+w.demo.rejection+" | /undead performance cleanup");
                auto id=w.demo.actor;
                if (name=="demolition")
                {
                    auto *a=level->fetchEntity(ActorUniqueID{id},false);
                    auto &member=w.state.members.at(id);
                    w.lastTnt="equipped";
                    w.lastTest+=" | minecraft:zombie "+std::to_string(id)+" at "+coords(w.demo.last)+" | role "+member.variant+
                        " | held minecraft:tnt | ammo "+(member.ammo<0?"unlimited":std::to_string(member.ammo))+
                        " | target "+(a?std::to_string(a->mTargetId->rawID):"pending registration")+
                        (tnt?" | TNT enabled":" | tntExplodes OFF, throws blocked")+
                        (terrainDamage(cfg,grief,tnt)?" | terrain allowed":" | terrain disabled");
                }
                out.success(w.lastTest+" | /undead performance cleanup");
            });
        for (std::string name : {"footsteps","sprinting","jumping","mining","gunfire","suppressed","wool","woolplacement",
                                 "woolbreaking","woolocclusion","crouch","crouchjump","light","group"})
            cmd.overload().text("test").text(name).execute([this,name](CommandOrigin const &, CommandOutput &out) {
                std::lock_guard lock(gate);
                if (!active()) return out.error("Inactive");
                auto &w = *world;
                auto count = [&](Cause cause) { return std::to_string(w.field.count(cause, w.tick)); };
                out.success("Live " + name + " signals | steps " + count(Cause::Steps) + " | jump " + count(Cause::Jump) +
                    " | blocks " + count(Cause::Break) + " | shots " + count(Cause::Shot) + " | light " +
                    count(Cause::Light) + " | group " + count(Cause::Group));
            });
        cmd.overload<CountArgs>().text("test").text("performance").required("count").execute(
            [this](CommandOrigin const &, CommandOutput &out, CountArgs const &args) {
                std::lock_guard lock(gate);
                if (!active() || args.count < 1 || args.count > 200 || world->testPending ||
                    world->brains.size() + args.count > cfg.activeCap || world->testActors.size() + args.count > 200)
                    return out.error("Use 1-200 within available active cap and clean up previous tests");
                world->scenario = "performance";
                world->testPending = args.count;
                world->testDeadline = world->tick + 2400;
                out.success("Benchmark queued for up to 120 simulation seconds");
            });
        cmd.overload().text("performance").text("cleanup").execute([this](CommandOrigin const &origin, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !origin.getLevel()) return out.error("World required");
            world->testPending = 0;
            auto subjects = std::move(world->testActors);
            world->testActors.clear();
            for (auto id : subjects)
            {
                auto *a = origin.getLevel()->fetchEntity(ActorUniqueID{id}, false);
                if (!a) { world->testActors.push_back(id); continue; }
                if (zombie(*a) && a->hasTag("ua_benchmark"))
                {
                    world->forget(id);
                    a->remove();
                }
            }
            out.success("Unresolved benchmark IDs " + std::to_string(world->testActors.size()));
        });
        cmd.overload().text("stacking").text("status").execute([this](CommandOrigin const &,CommandOutput &out){
            std::lock_guard lock(gate);
            if (!active()) return out.error("No active session");
            auto &w=*world;
            out.success(std::string(cfg.hordeClimbing?"Horde climbing on":"Climbing off")+" | Day "+std::to_string(cfg.climbStartDay)+
                " | strength "+std::to_string(cfg.climbStrengthPercent)+"% | eligible "+std::to_string(w.stackEligible)+
                " | trying "+std::to_string(w.stackTrying)+" | supported "+std::to_string(w.supports)+" | max rise "+std::to_string(w.height));
            out.success("Lifts "+std::to_string(w.climbs)+" | rejected "+std::to_string(w.stackRejected)+" | last "+w.stackReason);
        });
        cmd.overload().text("performance").text("status").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            if (!world->testActors.empty())
                out.success("Test subjects " + std::to_string(world->testActors.size()) +
                            " | last actor " + std::to_string(world->testActors.back()));
            out.success("Supported climbs " + std::to_string(world->climbs) + " | TACZ shots " +
                        std::to_string(world->shots) + " | shots investigated " +
                        std::to_string(world->shotInvestigations) + " | audible landings " + std::to_string(world->landings));
            out.success("Moved 1+ block closer / arrived | shots "+std::to_string(world->shotApproaches)+"/"+
                std::to_string(world->shotArrivals)+" | blood "+std::to_string(world->bloodApproaches)+"/"+std::to_string(world->bloodArrivals));
            out.success("Host work us " + std::to_string(world->micros) + " | pending " + std::to_string(world->testPending) +
                " | tracked " + std::to_string(world->brains.size()) + (world->throttled ? " | reduced AI budget" : " | normal AI budget"));
        });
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
                " | unavailable " + std::to_string(world->absent.size()) +
                " | arrivals " + std::to_string(world->arrivals) + " | paths accepted/rejected " + std::to_string(world->acceptedPaths) + "/" + std::to_string(world->rejectedPaths) +
                " | next Day " + std::to_string(d.nextNight(cfg))+" | delivery "+world->lastHorde);
        });
        cmd.overload().text("stop").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active()) return out.error("Inactive");
            auto &d=world->state.director;
            if (!d.active && d.sleepUntil<=d.latest) return out.error("No active horde");
            d.stop();
            d.sleepFrom=d.sleepUntil=0;
            world->commandResult="stopped";
            world->dirty = true;
            out.success("Further waves stopped. Spawned zombies remain.");
        });
        cmd.overload().text("test").text("spawning").execute([this](CommandOrigin const &origin,CommandOutput &out){
            std::lock_guard lock(gate);
            auto *level=origin.getLevel();
            if (!active() || !level) return out.error("Need an active world");
            auto players=participants(*level,origin.getEntity());
            auto &w=*world;
            if (!encounter(*level,players,true)) return out.error(w.blocked.empty()?w.ambient.rejection:w.blocked);
            out.success("Ordinary zombie "+std::to_string(w.ambient.actor)+" at "+coords(w.ambient.last));
        });
        cmd.overload().text("spawning").text("status").execute([this](CommandOrigin const &origin, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !origin.getLevel()) return out.error("Inactive");
            auto &w=*world;
            auto players=participants(*origin.getLevel(),origin.getEntity());
            population(*origin.getLevel(),players);
            auto rate=daytimeRate(w.day(),cfg);
            auto &a=w.ambient;
            out.success(std::string(cfg.naturalDaytime?"Enabled":"Disabled")+" | day "+std::to_string(w.day())+
                " | eligible "+std::to_string(players.size())+" | local living "+std::to_string(w.living)+"/"+std::to_string(cfg.daytimePopulationCap)+
                " | credit "+std::to_string(w.population.credit)+" | mean interval s "+(rate>0?std::to_string(60/rate):"off")+
                (cfg.randomizeEncounters?" | next check ":" | next ")+(w.blocked.empty()?std::to_string(w.population.wait(w.tick,rate,cfg.randomizeEncounters))+" ticks":w.blocked));
            out.success(std::string(cfg.independentSpawning?"Independent encounters":"Follow doMobSpawning")+
                (cfg.overworldHostileFilter?" | Overworld filter on":" | Overworld filter off"));
            auto chunks=origin.getLevel()->getChunkTickRange();
            auto surface=effectiveSpawnRange(cfg,false,chunks), underground=effectiveSpawnRange(cfg,true,chunks);
            out.success("Effective ordinary and horde "+std::to_string(surface.low)+"-"+std::to_string(surface.high)+
                " | cave "+std::to_string(underground.high)+" blocks | active cap "+std::to_string(cfg.activeCap));
            out.success("Last distance at spawn | ordinary "+spawnDistance(a)+" | horde "+spawnDistance(w.horde));
            out.success("Simulation "+std::to_string(chunks)+" chunks | all roles after 4 ticks: present "+std::to_string(w.retained)+" | missing "+std::to_string(w.earlyLoss));
            out.success("Day "+std::to_string(w.daytimeCreated)+" | night "+std::to_string(w.nightCreated)+
                " | forced "+std::to_string(w.manualCreated)+" | nearby "+std::to_string(w.nearbyOrdinary.empty()?0:w.nearbyOrdinary.front())+
                " | daylight minimum "+std::to_string(cfg.daytimeLocalMinimum));
            out.success("Created "+std::to_string(a.accepted)+" | rejected "+std::to_string(a.attempts-a.accepted)+
                " | last rejection "+a.rejection+" | last "+(a.accepted?coords(a.last)+" tick "+std::to_string(a.lastTick):"none"));
        });
        for (std::string name : {"awareness","spawning","hordes"})
            cmd.overload().text("progression").text(name).execute([this,name](CommandOrigin const &, CommandOutput &out) {
                std::lock_guard lock(gate);
                if (!active()) return out.error("Inactive");
                auto day = world->day();
                if (name == "awareness")
                    out.success("Day " + std::to_string(day) + " | " + std::to_string(cfg.awarenessStartPercent) +
                        "% to "+std::to_string(cfg.awarenessEndPercent)+"% over " + std::to_string(cfg.awarenessDays) + " days | current " +
                        std::to_string(100 * awarenessScale(day,cfg)) + "% | standing/moving sight "+
                        std::to_string(sightLimit(true,false,false,cfg,day))+"/"+std::to_string(sightLimit(true,false,true,cfg,day))+
                        " | steps "+std::to_string(cfg.stepRadius*awarenessScale(day,cfg)));
                else if (name=="hordes")
                    out.success("Profile Day "+std::to_string(day)+" | random day "+std::to_string(randomHordeChance(day,false,cfg))+
                        "% night "+std::to_string(randomHordeChance(day,true,cfg))+"% | next scheduled Day "+
                        std::to_string(world->state.director.nextNight(cfg))+" | interval "+std::to_string(cfg.interval));
                else
                    out.success("Day " + std::to_string(day) + " | " + std::to_string(cfg.daytimeMinPerMinute) + " to " +
                        std::to_string(cfg.daytimeMaxPerMinute) + " over " + std::to_string(cfg.daytimeProgressDays) +
                        " days | current " + std::to_string(daytimeRate(day,cfg)) + "/min");
            });
        for (std::string name : {"night","random","warning","sleep"})
            cmd.overload().text("test").text("announcement").text(name).execute(
                [this,name](CommandOrigin const &origin, CommandOutput &out) {
                    std::lock_guard lock(gate);
                    auto *a = origin.getEntity();
                    if (!active() || !a || !a->isPlayer()) return out.error("Player required");
                    auto &p = static_cast<Player &>(*a);
                    if (name=="warning" || name=="night") p.sendMessage(sunsetMessage);
                    if (name=="sleep") p.sendMessage(bedDeniedMessage);
                    if (name=="night" || name=="random")
                    {
                        p.sendMessage(arrivalMessage);
                        scream(p);
                    }
                    out.success("Local preview");
                });
        for (std::string name : {"persistence","multiplayer","sleep"})
            cmd.overload().text("test").text(name).execute([this,name](CommandOrigin const &, CommandOutput &out) {
                std::lock_guard lock(gate);
                if (!active()) return out.error("Inactive");
                auto &w = *world;
                if (name == "sleep")
                    out.success(w.state.director.blocksSleep(w.state.director.latest,w.automatic,cfg) ?
                                "Sleep blocked" : "Sleep allowed by Undead Apocalypse");
                else if (name == "multiplayer")
                    out.success("Overworld participants " + std::to_string(w.overworldPlayers));
                else
                {
                    w.save();
                    if (!fs::is_regular_file(w.file)) return out.error("No checkpoint yet");
                    auto disk = World::decode(w.id,readFile(w.file));
                    out.success("Checkpoint loaded | members " + std::to_string(disk.members.size()) +
                        " | pending " + std::to_string(disk.director.remaining));
                }
            });
        cmd.overload().text("spawning").text("rate").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !cfg.naturalDaytime) return out.error("Daytime spawning inactive");
            auto rate=daytimeRate(world->day(),cfg);
            out.success("Target "+std::to_string(rate)+"/min | "+(cfg.randomizeEncounters?
                std::to_string(rate*100./60.)+"% per eligible second":"fixed credit"));
        });
        cmd.overload().text("help").execute([](CommandOrigin const &, CommandOutput &out) {
            out.success("/undead diagnose | awareness inspect | stacking status | test spawning | assets priority/resolve");
            out.success("/undead version | assets status/count/validate/errors | visual inspect | visual spawn <family> <variant> | visual test <case> | sound test");
            out.success("/undead spawning status | progression awareness/spawning/hordes | test announcement night/random/warning/sleep | test persistence/multiplayer/sleep");
            out.success("/randomhorde | /undeadnight | /undead test horde daytime/nighttime");
            out.success("/undead demolition status | /undead test demolition/tnt/breaking/navigation/stacking/climbing/textures/appearance/emissive/daylight/blindness/contact/investigation/targetloss/speed");
            out.success("/undead test footsteps/sprinting/jumping/mining/gunfire/suppressed/wool/woolplacement/woolbreaking/woolocclusion/crouch/crouchjump/light/group");
            out.success("/undead help | status | next | night | start | horde | stop | clear | reload | debug | spawning rate | day <day/reset> | blood status/cleanup | awareness radii | animation status | skin/speed inspect | test blood/scent/sound | test performance <count> | performance status/cleanup");
        });
        cmd.overload().text("reload").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            try
            {
                configTime = {};
                config();
                out.success("Gameplay settings reloaded. Rejoin for presentation changes. Restart if cached.");
            }
            catch (std::exception const &ex) { out.error(std::string("Settings unchanged. ")+ex.what()); }
        });
        cmd.overload().text("debug").execute([this](CommandOrigin const &, CommandOutput &out) {
            std::lock_guard lock(gate);
            cfg.debug = !cfg.debug;
            out.success(cfg.debug ? "Logging enabled" : "Logging disabled");
        });
        cmd.overload().text("next").execute([this](CommandOrigin const &origin, CommandOutput &out) {
            std::lock_guard lock(gate);
            if (!active() || !cfg.hordes) return out.error("Hordes inactive");
            auto &d = world->state.director;
            auto response = "Next Undead Night | Day " + std::to_string(d.nextNight(cfg)) +
                            " | tick " + std::to_string(cfg.nightStart);
            auto *actor = origin.getEntity();
            if (actor && actor->isPlayer())
            {
                static_cast<Player &>(*actor).sendMessage(response);
                out.success("Schedule sent to chat");
            }
            else out.success(response);
        });
        for (std::string name : {"start", "night", "horde"})
        {
        auto launch = [this, single = name == "horde"](CommandOrigin const &origin, CommandOutput &out) {
            std::lock_guard lock(gate);
            auto reject=[&](std::string msg){
                if (world) world->commandResult=msg;
                out.error(msg);
            };
            if (!active() || !cfg.hordes) return reject("Inactive session or hordes disabled. Use /undead diagnose");
            auto *level=origin.getLevel();
            if (!level || int(level->getDifficulty())==0) return reject("Need a non-Peaceful world");
            auto players=participants(*level,origin.getEntity());
            if (players.empty()) return reject("Need an Overworld Survival or Adventure player");
            auto &w=*world;
            auto &d=w.state.director;
            if (d.active && d.successes) return reject("Horde active. Use /undead status or stop");
            if (d.active && !d.manual) return reject("Automatic wave pending. Use /undead status or stop");
            // A saved dev.17 queue with no successful actors can be retried.
            if (d.active) d.stop();
            auto previous=d;
            if (!d.launchManual(single,cfg)) return reject("Scheduled night due. Use /undead night");
            w.turn=0;
            if (!deliver(*level,players,true))
            {
                d=previous;
                w.dirty=true;
                return reject("No horde created. "+w.lastHorde);
            }
            w.state.breaches=0;
            w.commandResult=(single?"Random horde | ":"Undead night | ")+w.lastHorde+" | pending "+std::to_string(d.remaining);
            try { w.save(); }
            catch (std::exception const &ex)
            {
                gameError=ex.what();
                return out.error("Horde started but checkpoint failed. "+gameError);
            }
            out.success(w.commandResult);
        };
        cmd.overload().text(name).execute(launch);
        if (name != "start")
        {
            auto &alias = ll::command::CommandRegistrar::getServerInstance().getOrCreateCommand(
                name == "night" ? "undeadnight" : "randomhorde", "Undead Apocalypse", CommandPermissionLevel::GameDirectors);
            alias.overload().execute(launch);
        }
        if (name == "horde")
            for (std::string window : {"daytime", "nighttime"})
                cmd.overload().text("test").text("horde").text(window).execute(
                    [this,window,launch](CommandOrigin const &origin, CommandOutput &out) {
                        std::lock_guard lock(gate);
                        if (!active()) return out.error("Inactive");
                        bool night = world->state.director.latest % 24000 >= 12000;
                        if (night != (window=="nighttime")) return out.error("Wrong time for the selected test window");
                        launch(origin,out);
                    });
        }
    }

    void tick(Level &level)
    {
        if (level.isClientSide() || failed)
            return;
        if (!world)
            open(level);
        auto &w = *world;
        auto began = std::chrono::steady_clock::now();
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
                if (configError!=ex.what()) mod.getLogger().warn("Keeping prior settings: {}", ex.what());
                configError=ex.what();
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
        // A scripting add-on can discard a successfully created vanilla actor
        // after the native spawn callback. Check once, by ID, without respawning.
        while (!w.receipts.empty() && w.receipts.front().due<=w.tick)
        {
            auto id=w.receipts.front().id;
            w.receipts.pop_front();
            auto *a=level.fetchEntity(ActorUniqueID{id},false);
            if (a && a->isAlive() && !a->mRemoved && zombie(*a)) { ++w.retained; continue; }
            ++w.earlyLoss;
            if (w.earlyLoss==1) mod.getLogger().warn("New zombie absent after four ticks (simulation {} chunks). Check chunk activity, despawn and spawn filters.",level.getChunkTickRange());
            std::erase(w.testActors,id);
            w.forget(id);
        }
        // Work outside spawn callbacks and the region's borrowed entity list.
        while (!w.pendingHostiles.empty())
        {
            auto id=w.pendingHostiles.front();
            w.pendingHostiles.pop_front();
            auto *a=level.fetchEntity(ActorUniqueID{id},false);
            if (a && overworld(*a) && filterHostile(a->getTypeName(),a->hasCategory(ActorCategory::Monster),true,cfg))
                a->remove();
        }
        for (unsigned i = 0; i < 32 && !w.pendingBabies.empty(); ++i)
        {
            auto id = w.pendingBabies.front();
            w.pendingBabies.pop_front();
            auto *a = level.fetchEntity(ActorUniqueID{id}, false);
            if (a && overworld(*a) && removeBaby(*a, cfg))
            {
                w.forget(id);
                a->remove();
            }
        }
        std::vector<Player *> players, observers;
        w.overworldPlayers = 0;
        bool livingPlayer = false;
        level.forEachPlayer([&](Player &p) {
            if (!overworld(p)) return true;
            ++w.overworldPlayers;
            observers.push_back(&p);
            livingPlayer |= p.isAlive() && !p.isSpectator();
            if (p.isAlive() && !p.isSpectator() && !p.isCreative())
                players.push_back(&p);
            return true;
        });
        // Restored chunks and command summons can bypass SpawnedMobEvent.
        if (!observers.empty() && (w.tick == 1 || w.tick % 5 == 0))
        {
            const bool fullScan = w.tick == 1 || w.tick % 40 == 0;
            auto index = fullScan ? w.tick / 40 : w.tick / 5;
            auto &player = *observers[index % observers.size()];
            auto pos = player.getFeetPos();
            Vec3 range = fullScan ? Vec3{64, 32, 64} : Vec3{10, 8, 10};
            auto &region = player.getDimensionBlockSource();
            std::vector<Id> fresh, appearances;
            for (auto actor : region.fetchEntities(nullptr, AABB{pos - range, pos + range}, true, false))
            {
                if (removeBaby(*actor, cfg) && w.pendingBabies.size() < 512)
                    w.pendingBabies.push_back(uid(*actor));
                else if (actor->isAlive() && familyOf(actor->getTypeName())>=0)
                {
                    auto id=uid(*actor);
                    if (fullScan || !zombie(*actor) || !w.brains.contains(id)) appearances.push_back(id);
                    if (!zombie(*actor)) continue;
                    if (!w.brains.contains(id)) fresh.push_back(id);
                    w.track(id);
                }
            }
            for (auto id:appearances)
                if (auto *actor=level.fetchEntity(ActorUniqueID{id},false)) assignSkin(*actor);
            // Changing ECS components can invalidate a borrowed region result.
            for (auto id : fresh)
                if (auto *actor = level.fetchEntity(ActorUniqueID{id}, false); actor && zombie(*actor))
                    daylight(*actor, cfg.daylightBurning);
        }
        if (w.tick % 20 == 0)
        {
            auto departed = [&](auto const &entry) {
                return std::none_of(players.begin(), players.end(), [&](auto *p) { return uid(*p) == entry.first; });
            };
            std::erase_if(w.stepPositions, departed);
            std::erase_if(w.traces, departed);
            if (!observers.empty())
            {
                auto &region = observers.front()->getDimensionBlockSource();
                auto *weather = region.getDimension().mWeather.get();
                auto raining = [&](Point point) {
                    BlockPos pos{int(std::floor(point.x)),int(std::floor(point.y)),int(std::floor(point.z))};
                    return weather && region.hasChunksAt(pos,0,false) && weather->isRainingAt(region,pos);
                };
                w.field.rain(w.tick,raining);
                for (auto &mark : w.stains)
                    if (mark.expires>w.tick && raining(point(mark.position)))
                        mark.expires -= std::min<uint64_t>(40,mark.expires-w.tick);
            }
            w.field.prune(w.tick);
        }
        effects(level);
        unsigned scents = 0;
        for (auto *p : players)
        {
            auto pos = point(p->getFeetPos());
            auto &trace = w.traces[uid(*p)];
            if (trace.injury(p->getHealth(),p->getMaxHealth(),w.tick)) injury(*p);
            if (trace.landed(p->isOnGround()) && !silentMovement(*p))
            {
                noise(*p,pos,Cause::Jump,cfg.sprintRadius,2);
                ++w.landings;
            }
            if ((w.tick + mix(uid(*p))) % 10 == 0)
            {
                auto [it, fresh] = w.stepPositions.try_emplace(uid(*p), pos);
                auto previous = it->second;
                it->second = pos;
                previous.y = pos.y;
                float moved = previous.distance2(pos);
                if (!fresh && p->isOnGround() && moved > .01f && moved < 64 && !silentMovement(*p))
                    noise(*p, pos, Cause::Steps, p->isSprinting() ? cfg.sprintRadius : cfg.stepRadius, 1);
                if (cfg.scent && scents < cfg.scentBudget && p->getHealth() < p->getMaxHealth() &&
                    moved > 4 && moved < 64 && !fresh)
                {
                    float loss = 1.f - float(p->getHealth()) / std::max(1, p->getMaxHealth());
                    w.field.emit({pos, Cause::Scent, uid(*p), cfg.scentRadius * awarenessScale(w.day(), cfg) * (.5f + .5f * loss), 1 + 2 * loss,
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
        bool monsters = int(level.getDifficulty()) != 0;
        bool automatic = monsters && automaticSpawns(rule(level,GameRules::GameRulesIndex::DoMobSpawning),cfg);
        if (automatic && !players.empty() && d.warnAt(time,cfg))
        {
            d.warned=day+1;
            w.dirty=true;
            for (auto *p:players) p->sendMessage(sunsetMessage);
        }
        if (d.active && !d.manual && !automatic)
        {
            d.stop();
            w.dirty = true;
        }
        if (d.update(time, worldKey(w.id), (d.manual ? monsters : automatic) && !players.empty(), cfg))
        {
            if (d.active && d.wave == 1 && d.successes==0) { w.state.breaches = 0; w.nextDelivery=0; }
            w.dirty = true;
            w.save();

        }
        if (d.active && w.tick % 20==0) w.dirty=true;
        w.eligible=unsigned(players.size());
        w.automatic=automatic;
        if (monsters && d.blocksSleep(time,automatic,cfg))
            for (auto *p:players) if (p->isSleeping())
            {
                p->stopSleepInBed(true,true);
                bedNotice(*p);
            }
        if (w.tick%200==0) std::erase_if(w.nextBedNotice,[&](auto const &row){return row.second<=w.tick;});
        w.tnt=rule(level,GameRules::GameRulesIndex::DoTntExplode);
        w.grief=rule(level,GameRules::GameRulesIndex::MobGriefing);
        if (w.tick>=w.population.next) encounter(level,players,false);
        if (w.tick >= w.testDeadline) w.testPending = 0;
        if (monsters && w.testPending && !players.empty() && (!w.throttled || w.tick%5==0) && w.brains.size() < cfg.activeCap &&
            spawn(*players[w.turn++ % players.size()], true, true)) --w.testPending;
        think(level, players);
        demolitionTick(level,players);
        if (!players.empty()) climb(level, w.day());
        auto before=d.successes;
        auto events=w.events;
        if (monsters && d.active) deliver(level,players,false);
        if (d.watchDelivery(before!=d.successes))
        {
            w.dirty = true;
            w.lastHorde="timed out: "+w.lastHorde;
            mod.getLogger().warn("Horde stopped after 2400 ticks. {}",w.lastHorde);
        }
        if (w.tick % 20 == 0 || events!=w.events || (d.successes!=before && !d.remaining))
            w.save();
        w.micros = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - began).count();
        if (!cfg.adaptive || w.micros < cfg.tickBudgetMicros / 2) w.throttled = false;
        else if (w.micros > cfg.tickBudgetMicros) w.throttled = true;
        if (w.tick==100 || w.tick%1200==0) logSession(w);
        if (cfg.debug && w.tick % 200 == 0)
            mod.getLogger().info("World tick {}, wave {}, pending {}, managed {}, tracked {}", time, d.wave,
                                 d.remaining, w.state.members.size(), w.brains.size());
    }

  public:
    void bedNotice(Player &p)
    {
        // Interact and startSleepInBed can both fire for one click.
        auto &until=world->nextBedNotice[uid(p)];
        if (world->tick<until) return;
        until=world->tick+20;
        try { p.sendMessage(bedDeniedMessage); }
        catch (std::exception const &ex) { gameError=ex.what(); }
    }
    bool denySleep(Player &p)
    {
        std::lock_guard lock(gate);
        if (!active() || !cfg.preventSleep || !overworld(p)) return false;
        auto &level=p.getLevel();
        auto time=level.getTime();
        bool denied=time>=0 && int(level.getDifficulty())!=0 &&
            world->state.director.blocksSleep(time,automaticSpawns(rule(level,GameRules::GameRulesIndex::DoMobSpawning),cfg),cfg);
        if (denied) bedNotice(p);
        return denied;
    }
    bool veto(Mob &mob,Player &p)
    {
        std::lock_guard lock(gate);
        if (!active() || !cfg.blindOrdinary || !overworld(mob) || !zombie(mob)) return false;
        auto key=uid(mob);
        if (world->state.members.contains(key)) return false;
        float d=point(mob.getFeetPos()).distance2(point(p.getFeetPos()));
        if (exposed(d,sight(p,true),participant(p),[&]{return mob.canSee(p.getHeadPos(),ShapeType::Collision);})) return false;
        ++world->vetoes;
        auto it=world->brains.find(key);
        if (it!=world->brains.end()) it->second.suppressed=true;
        return true;
    }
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
            startup=cfg;
            try
            {
                skins.load(readFile(mod.getModDir()/"library/registry.json"),cfg.missingLimbs);
                bundledScream=prepareResources(mod.getModDir(),cfg);
                // Leave our empty visual container discoverable for a later
                // menu switch. Its definitions and fallback PNGs follow cfg.
                activateFile(mod.getModDir()/"resource_packs/ua_visuals/manifest.json",true);
                presentationRoot(mod.getModDir());
            }
            catch (std::exception const &ex)
            {
                assetError=ex.what();
                mod.getLogger().error("Resource issue, continuing gameplay: {}",assetError);
                std::error_code ec;
                bundledScream=fs::is_regular_file(mod.getModDir()/"resource_packs/ua_effects/sounds/ua/horde_scream.ogg",ec);
                requestPresentation(false,false);
            }
#ifdef UA_SERVER
            // Dedicated servers register commands before LeviLamina enables mods.
            listen<ServerCommandRegisterEvent>([this](ServerCommandRegisterEvent &) { commands(); registered=true; });
            if (listeners.empty()) return false;
#endif
            mod.getLogger().info("Undead Apocalypse " UA_STR(UA_VERSION));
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
        auto const prior = listeners.size();
        listen<ServerLevelTickEvent>([this](ServerLevelTickEvent &e) {
            try
            {
                tick(e.level());
            }
            catch (std::exception const &ex)
            {
                failed = true;
                gameError=ex.what();
                mod.getLogger().error("Host simulation suspended: {}", ex.what());
            }
        });
        if (listeners.size() == prior)
        {
            disable();
            return false;
        }
        listen<ServerStoppingEvent>([this](auto &) { close(); });
        if (listeners.size() != prior + 2)
        {
            disable();
            return false;
        }
#ifndef UA_SERVER
        listen<ServerCommandRegisterEvent>([this](ServerCommandRegisterEvent &) { commands(); registered=true; });
#endif
        listen<SpawningMobEvent>([this](SpawningMobEvent &e) {
            if (!cfg.enabled || !cfg.overworldHostileFilter || e.blockSource().getLevel().isClientSide()) return;
            auto const &def=e.identifier();
            if (filterHostile(def.mFullName.get(),false,int(e.blockSource().getDimensionId())==0,cfg)) e.cancel();
        });
        listen<SpawnedMobEvent>([this](SpawnedMobEvent &e) {
            if (auto m = e.mob(); m && overworld(*m) && active())
            {
                if (filterHostile(m->getTypeName(),m->hasCategory(ActorCategory::Monster),true,cfg))
                {
                    world->pendingHostiles.push_back(uid(*m));
                    return;
                }
                if (zombie(*m)) ++world->callbacks;
                if (removeBaby(*m, cfg) && world->pendingBabies.size() < 512)
                {
                    world->pendingBabies.push_back(uid(*m));
                    return;
                }
                assignSkin(*m);
                if (!zombie(*m)) return;
                daylight(*m, cfg.daylightBurning);
                world->track(uid(*m));
            }
        });
        listen<MobDieEvent>([this](MobDieEvent &e) {
            if (!e.self().isClientSide() && !e.self().getLevel().isClientSide() && active())
            {
                auto id = uid(e.self());
                if (e.self().isPlayer())
                {
                    if (overworld(e.self()) && world->traces.contains(id) && world->traces.at(id).health>0)
                        injury(e.self());
                    world->traces.erase(id);
                    world->stepPositions.erase(id);
                }
                std::erase(world->testActors,id);
                if (auto brain=world->brains.find(id);brain!=world->brains.end()) stopBreaking(e.self().getLevel(),brain->second);
                world->forget(id);
            }
        });
        listen<ActorHurtEvent>([this](ActorHurtEvent &e) {
            using Hurt = SharedTypes::Legacy::ActorDamageCause;
            auto &a = e.self();
            if (!overworld(a) || !active() || e.isCancelled())
                return;
            if (cfg.demolition && cfg.burningDetonation && a.isOnFire() && zombie(a) &&
                rule(a.getLevel(), GameRules::GameRulesIndex::DoTntExplode))
            {
                auto it = world->state.members.find(uid(a));
                if (it != world->state.members.end() && it->second.variant == "demolition")
                {
                    auto &queue = world->burning;
                    if (std::find(queue.begin(),queue.end(),it->first)==queue.end()) queue.push_back(it->first);
                    e.cancel();
                    return;
                }
            }
            // ActorHurtEvent is pre-damage. Bleed on a confirmed health drop in tick(),
            // including a hit between world entry and the player's first sample.
            if (a.isPlayer() && e.damage() > 0)
            {
                auto &trace = world->traces[uid(a)];
                if (trace.health < 0) trace.health = a.getHealth();
            }
            auto cause = e.source().mCause;
            if (zombie(a) && cause == Hurt::EntityAttack)
            {
                auto *attacker = a.getLevel().fetchEntity(e.source().getDamagingEntityUniqueID(), false);
                if (attacker && attacker->isPlayer() && overworld(*attacker))
                {
                    auto &w = *world;
                    w.track(uid(a));
                    if (auto it = w.brains.find(uid(a)); it != w.brains.end())
                    {
                        it->second.memory = {point(attacker->getFeetPos()), w.tick + cfg.memoryTicks, w.tick, 10,Cause::Retaliation,uid(*attacker)};
                        it->second.lastTarget = uid(*attacker);
                        it->second.seenTargetUntil = w.tick + cfg.memoryTicks;
                        it->second.retry = 0;
                    }
                }
            }
            if (cause == Hurt::EntityAttack)
                noise(a, point(a.getPosition()), Cause::Melee, cfg.combatRadius, 3);
            if (cause == Hurt::Projectile)
                noise(a, point(a.getFeetPos()), Cause::Impact, cfg.impactRadius, 2);
            if (cause == Hurt::BlockExplosion || cause == Hurt::EntityExplosion)
            {
                auto *source = a.getLevel().fetchEntity(e.source().getDamagingEntityUniqueID(),false);
                if (source && !source->isPlayer() && overworld(*source))
                    noise(*source,point(source->getFeetPos()),Cause::Explosion,cfg.explosionRadius,7);
                else noise(a,point(a.getFeetPos()),Cause::Explosion,cfg.explosionRadius,7);
            }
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
            if (!overworld(e.self()) || !active())
                return;
            auto &name = e.placedBlock().getTypeName();
            if (!cfg.woolStealth || !woolSurface(name))
                noise(e.self(), center(e.pos()), Cause::Break, cfg.miningRadius, 2);
            if (!cfg.light) return;
            if (name.ends_with("torch") || name.ends_with("lantern") || name == "minecraft:glowstone")
                world->field.emit({center(e.pos()), Cause::Light, uid(e.self()), cfg.lightRadius * awarenessScale(world->day(), cfg), 1, world->tick,
                                   world->tick + cfg.memoryTicks});
        });
        listen<PlayerInteractBlockEvent>([this](PlayerInteractBlockEvent &e) {
            if (!overworld(e.self()) || !active() || !e.block())
                return;
            auto &name = e.block()->getTypeName();
            if ((name=="minecraft:bed" || (name.starts_with("minecraft:") && name.ends_with("_bed"))) && denySleep(e.self())) e.cancel();
            if (!e.isCancelled() && (name.ends_with("door") || name.ends_with("chest") ||
                name.ends_with("shulker_box") || name=="minecraft:barrel" || name=="minecraft:furnace" ||
                name=="minecraft:hopper" || name.ends_with("fence_gate")))
                noise(e.self(), center(e.blockPos()), Cause::Break, cfg.sprintRadius, 2);
        });
#ifndef UA_SERVER
        try
        {
            if (auto api=modMenuApi())
            {
                auto schema=readFile(mod.getModDir()/"modmenu.json");
                bool ready=settingsMenu.attach(api,mod.getConfigDir()/"config.json",
                    schema.at("config").at("files").at(0).at("sections"));
                mod.getLogger().info("ModMenuBE native slider reset available={}",ready);
            }
        }
        catch (std::exception const &e) { mod.getLogger().warn("Using JSON settings menu: {}",e.what()); }
#endif
        weapons();
        mod.getLogger().info("TACZ events attached={} missing listeners={}",taczEvents,missingEvents);
        return true;
    }
    bool disable()
    {
#ifndef UA_SERVER
        presentation::clear();
        settingsMenu.detach(modMenuApi());
#endif
        for (auto &p : listeners)
            EventBus::getInstance().removeListener(p);
        listeners.clear();
        std::lock_guard lock(gate);
        close();
        return true;
    }
};
// Guard native bed entry as well as the interaction event. Some use-item
// callbacks omit the block pointer. Ordinary random encounters allow sleep.
LL_AUTO_TYPE_INSTANCE_HOOK(UndeadNightSleep,ll::memory::HookPriority::Low,Player,&Player::$startSleepInBed,
                           BedSleepingResult,BlockPos const &pos,bool respawn,float offset)
{
    if (!this->isClientSide() && Host::get().denySleep(*this)) return BedSleepingResult::NotSafe;
    return origin(pos,respawn,offset);
}
// Filter new vanilla player assignments at the Mob entry point. Existing
// targets and paths are invalidated in think() on losing legitimate sight.
LL_AUTO_TYPE_INSTANCE_HOOK(OrdinaryVision,ll::memory::HookPriority::Low,Mob,&Mob::$setTarget,void,Actor *target)
{
    if (target && target->isPlayer() && !this->isClientSide() &&
        Host::get().veto(*this,static_cast<Player &>(*target))) return;
    origin(target);
}
} // namespace undead
LL_REGISTER_MOD(undead::Host, undead::Host::get());
