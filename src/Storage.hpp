#pragma once
#include "Director.hpp"
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
namespace undead
{
using Json = nlohmann::json;
namespace fs = std::filesystem;

inline Json readFile(const fs::path &path)
{
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("Cannot read " + path.string());
    return Json::parse(file);
}
inline void writeFile(fs::path path, const Json &value)
{
    fs::create_directories(path.parent_path());
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(tmp, std::ios::trunc);
    out << value.dump(2) << '\n';
    out.close();
    fs::rename(tmp, path);
}
inline Config parseConfig(const Json &j)
{
    if (!j.is_object())
        throw std::invalid_argument("Expected configuration object");
    Config c;
#define FLAG(group, name, value)                                                                                       \
    if (j.contains(#name))                                                                                             \
        j.at(#name).get_to(c.name);
#define NUMBER(group, name, value, low, high)                                                                          \
    if (j.contains(#name))                                                                                             \
    {                                                                                                                  \
        auto &a = j.at(#name);                                                                                         \
        if (!a.is_number_integer() || a < low || a > high)                                                             \
            throw std::invalid_argument(#name);                                                                        \
        a.get_to(c.name);                                                                                              \
    }
#include "Settings.def"
#undef FLAG
#undef NUMBER
    if (c.minSpawn > c.maxSpawn)
        throw std::invalid_argument("minSpawn exceeds maxSpawn");
    // Keep the selected mode for when the override is switched off. A
    // texture-only profile must not gain an entity renderer as a side effect.
    c.animation = static_cast<AnimationMode>(c.animationMode);
    if (c.disableCustomAnimations && c.animation != AnimationMode::TextureOnly)
        c.animation = AnimationMode::Vanilla;
    c.emissive = c.emissiveEyes;
    return c;
}
inline Json defaults()
{
    Json j;
#define FLAG(group, name, value) j[#name] = value;
#define NUMBER(group, name, value, low, high) j[#name] = value;
#include "Settings.def"
#undef FLAG
#undef NUMBER
    return j;
}

// The new cave field marks migrated profiles. Keep custom distances and caps.
inline Json migrateSpawnSettings(Json settings)
{
    if (!settings.is_object()) throw std::invalid_argument("Expected configuration object");
    if (settings.contains("caveSpawnDistance")) return settings;
    Config stock;
    if ((!settings.contains("minSpawn") || settings.at("minSpawn")==18) &&
        (!settings.contains("maxSpawn") || settings.at("maxSpawn")==36))
    {
        settings["minSpawn"]=stock.minSpawn;
        settings["maxSpawn"]=stock.maxSpawn;
    }
    else
    {
        if (!settings.contains("minSpawn")) settings["minSpawn"]=18;
        if (!settings.contains("maxSpawn")) settings["maxSpawn"]=36;
        for (auto key : {"minSpawn","maxSpawn"})
            if (settings.at(key).is_number_integer() && settings.at(key)>=6 && settings.at(key)<10) settings[key]=10;
    }
    if (settings.contains("activeCap") && settings.at("activeCap")==100) settings["activeCap"]=stock.activeCap;
    settings["caveSpawnDistance"]=stock.caveSpawnDistance;
    return settings;
}

// One-shot selection writes ordinary editable fields back to ModMenuBE.
inline Json normalizeSettings(Json const &settings)
{
    auto merged = defaults();
    merged.update(migrateSpawnSettings(settings));
    auto preset = parseConfig(merged).applyPreset;
    if (preset)
    {
        struct Limits { unsigned ai, paths, delay, spawns, cap; };
        constexpr Limits presets[] = {{6,1,40,1,64}, {12,3,30,2,100}, {24,6,15,3,125}, {32,6,20,4,250}};
        auto values = presets[preset - 1];
        merged.update(Json{{"aiBudget",values.ai},{"pathBudget",values.paths},{"pathDelay",values.delay},
                           {"spawnPerTick",values.spawns},{"activeCap",values.cap},{"applyPreset",0}});
    }
    return merged;
}

struct Member
{
    int64_t owner = 0;
    float speed = 1;
    uint64_t day = 0;
    std::string variant;
    // -2 migrates old members on first load, -1 is the Java unlimited option.
    int ammo = -2;
    unsigned cooldown = 5;
    // Only a last observed location survives saving, never an actor pointer or
    // a pending sound/scent whose field is cleared at world shutdown.
    std::array<float,3> goal{};
    unsigned recall = 0;
    int64_t lastTarget = -1;
    bool benchmark = false;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Member, owner, speed, day, variant, ammo, cooldown, goal, recall, lastTarget, benchmark)
};
struct World
{
    Director director;
    SpeedScale speed;
    uint32_t breaches = 0;
    std::map<int64_t, Member> members;
    Json encode(std::string const &id) const
    {
        auto &d = director;
        Json j = {{"schema", 1},          {"world", id},
                  {"breaches", breaches}, {"active", d.active},
                  {"start", d.start},     {"end", d.end},
                  {"next", d.next},       {"latest", d.latest},
                  {"wave", d.wave},       {"remaining", d.remaining},
                  {"size", d.size},       {"members", members}};
        j["random"] = d.random;
        j["manual"] = d.manual;
        j["window"] = d.lastWindow;
        j["warned"] = d.warned;
        j["sleepFrom"]=d.sleepFrom;
        j["sleepUntil"]=d.sleepUntil;
        j["successes"] = d.successes;
        j["attempts"] = d.attempts;
        j["stalled"] = d.stalled;
        j["wait"] = d.wait;
        j["speed"] = {{"day",speed.checkedDay},{"partial",speed.partialDays},
                      {"bonus",speed.bonusPercent},{"seen",speed.playerSeen}};
        if (d.history.lastStartedDay)
            j["last"] = *d.history.lastStartedDay;
        return j;
    }
    static World decode(std::string const &id, const Json &j)
    {
        if (j.at("schema") != 1 || j.at("world") != id)
            throw std::invalid_argument("World file mismatch");
        World w;
        if (j.contains("speed"))
        {
            auto &s = j.at("speed");
            s.at("day").get_to(w.speed.checkedDay);
            s.at("partial").get_to(w.speed.partialDays);
            s.at("bonus").get_to(w.speed.bonusPercent);
            s.at("seen").get_to(w.speed.playerSeen);
            if (w.speed.partialDays >= 80000 || w.speed.bonusPercent > 500)
                throw std::invalid_argument("Invalid speed checkpoint");
        }
        auto &d = w.director;
        w.breaches = j.value("breaches", 0u);
        if (j.contains("last"))
            d.history.lastStartedDay = j.at("last").get<uint64_t>();
        d.random = j.value("random", false);
        d.manual = j.value("manual", false);
        d.lastWindow = j.value("window", uint64_t{});
        d.warned = j.value("warned", uint64_t{});
        d.successes = j.value("successes", 0u);
        d.attempts = j.value("attempts", 0u);
        d.stalled = j.value("stalled", 0u);
        j.at("active").get_to(d.active);
        j.at("start").get_to(d.start);
        j.at("end").get_to(d.end);
        j.at("next").get_to(d.next);
        j.at("latest").get_to(d.latest);
        d.sleepFrom=j.value("sleepFrom",uint64_t{});
        d.sleepUntil=j.value("sleepUntil",uint64_t{});
        if (!j.contains("sleepUntil") && !d.random && d.successes && d.start%24000>=12000)
        {
            d.sleepFrom=d.start;
            d.sleepUntil=d.start/24000*24000+24000;
        }
        if (d.sleepUntil<d.sleepFrom || d.sleepUntil-d.sleepFrom>24000) d.sleepFrom=d.sleepUntil=0;
        d.wait = j.value("wait", uint32_t(std::min<uint64_t>(12000,d.next>d.latest ? d.next-d.latest : 0)));
        if (d.wait>12000 || d.stalled>=2400) throw std::invalid_argument("Invalid wave timer");
        j.at("wave").get_to(d.wave);
        j.at("remaining").get_to(d.remaining);
        j.at("size").get_to(d.size);
        j.at("members").get_to(w.members);
        for (auto &[key, member] : w.members)
        {
            if (member.ammo < -2 || member.ammo > 64 || member.cooldown > 2400)
                throw std::invalid_argument("Invalid demolition state");
            if (member.recall>2400 || std::abs(member.goal[0])>30000000 ||
                std::abs(member.goal[2])>30000000 || std::abs(member.goal[1])>4096)
                member.recall=0;
        }
        if (d.size > 500 || d.remaining > d.size || d.wave > 30 || w.members.size() > maxHordeMembers ||
            (d.active &&
             (d.end <= d.start || (!d.manual && !d.random && (!d.history.lastStartedDay || *d.history.lastStartedDay < d.start / 24000)))))
            throw std::invalid_argument("Damaged wave checkpoint");
        return w;
    }
};
inline uint64_t worldKey(std::string const &id)
{
    uint64_t key = 14695981039346656037ull;
    for (unsigned char b : id)
        key = (key ^ b) * 1099511628211ull;
    return key;
}
} // namespace undead
