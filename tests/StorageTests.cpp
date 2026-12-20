#include "Resources.hpp"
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
template <class F> bool rejects(F f)
{
    try
    {
        f();
        return false;
    }
    catch (const std::exception &)
    {
        return true;
    }
}
int main(int argc, char **argv)
{
    // Optional second pass over copies of the private package templates.
    if (argc == 2)
    {
        auto scratch = fs::current_path() / "ua-tests" / "personal";
        for (auto name : {"audio.template", "bundled.template", "vanilla.template", "zombie.compact.template", "husk.compact.template", "drowned.compact.template"})
            writeFile(scratch / "library" / name, readFile(fs::path(argv[1]) / name));
        auto active = scratch / "resource_packs/ua_visuals/entity/zombie.entity.json";
        for (int mode : {1, 2, 0, 4, 0})
        {
            CHECK(prepareResources(scratch, parseConfig(Json{{"animationMode", mode}})));
            CHECK(fs::is_regular_file(active) == (mode != 4));
            CHECK(fs::is_regular_file(active.parent_path() / "husk.entity.json") == (mode == 0));
            CHECK(fs::is_regular_file(active.parent_path() / "drowned.entity.json") == (mode == 0));
            if (mode != 4)
            {
                auto description = readFile(active).at("minecraft:client_entity").at("description");
                CHECK(description.at("textures").size() == (mode == 0 ? 33 : 3266));
                CHECK(description.at("animations").size() == (mode == 1 ? 9 : 4));
            }
        }
        auto sounds = readFile(scratch / "resource_packs/ua_audio/sounds/sound_definitions.json");
        CHECK(sounds.at("sound_definitions").at("mob.zombie.say").at("sounds").size() == 195);
        std::cout << "Private template round trip passed\n";
        return 0;
    }
    auto file = fs::current_path() / "ua-tests" / "checkpoint.json";
    auto c = parseConfig(defaults());
    CHECK(c.hordes && c.waveSize == 24 && c.interval == 10);
    CHECK(rejects([] { parseConfig(Json{{"interval", 0}}); }));
    CHECK(rejects([] { parseConfig(Json{{"waveSize", -1}}); }));
    CHECK(rejects([] { parseConfig(Json{{"waveSize", 1.5}}); }));
    CHECK(rejects([] { parseConfig(Json{{"sound", "false"}}); }));
    CHECK(rejects([] { parseConfig(Json{{"minSpawn", 50}, {"maxSpawn", 10}}); }));
    World w;
    CHECK(!World::decode("a", w.encode("a")).director.active);
    c.waveMinimum = c.waveSize = 50;
    CHECK(w.director.update(253000, 1, true, c));
    writeFile(file, w.encode("a"));
    for (int i = 0; i < 17; ++i)
        w.director.spawned(c);
    w.members[-987654321012345LL] = {234567891234567LL, 1.05f, 10, "horde"};
    w.breaches = 2;
    w.speed = {21, 4, 5, true};
    writeFile(file, w.encode("a"));
    auto restored = World::decode("a", readFile(file));
    CHECK(restored.members.begin()->first == -987654321012345LL);
    CHECK(restored.members.begin()->second.owner == 234567891234567LL);
    CHECK(restored.breaches == 2);
    CHECK(restored.speed.checkedDay == 21 && restored.speed.partialDays == 4 &&
          restored.speed.bonusPercent == 5 && restored.speed.playerSeen);
    auto legacy = readFile(file);
    legacy.erase("speed");
    CHECK(World::decode("a",legacy).speed.checkedDay == 0);
    CHECK(!restored.director.update(253001, 1, true, c));
    CHECK(restored.director.remaining == 33);
    CHECK(rejects([&] { World::decode("b", readFile(file)); }));
    auto invalid = readFile(file);
    invalid["remaining"] = 999;
    CHECK(rejects([&] { World::decode("a", invalid); }));
    CHECK(worldKey("a") != worldKey("b"));
    auto root = file.parent_path() / "resources";
    auto library = root / "library";
    auto entity = root / "resource_packs/ua_visuals/entity/zombie.entity.json";
    auto audio = root / "resource_packs/ua_audio/sounds/sound_definitions.json";
    Json sound;
    for (auto key : {"mob.zombie.say", "mob.zombie.hurt", "mob.zombie.death"})
        sound["sound_definitions"][key]["sounds"] = Json::array({Json{{"volume", 1}}});
    writeFile(library / "audio.template", sound);
    for (auto mode : {"vanilla", "bundled"})
    {
        Json j;
        auto &skin = j["minecraft:client_entity"]["description"];
        skin["identifier"] = "minecraft:zombie";
        skin["mode"] = mode;
        writeFile(library / (std::string(mode) + ".template"), j);
    }
    CHECK(prepareResources(root, c) && !fs::exists(entity) && fs::exists(audio));
    c = parseConfig(Json{{"animationMode", 1}, {"emissiveEyes", false}, {"ambientPercent", 50}, {"volumePercent", 50}});
    CHECK(prepareResources(root, c));
    CHECK(readFile(entity)["minecraft:client_entity"]["description"]["mode"] == "bundled");
    CHECK(readFile(entity)["minecraft:client_entity"]["description"]["render_controllers"].size() == 1);
    CHECK(readFile(audio)["sound_definitions"]["mob.zombie.say"]["sounds"][0]["volume"] == .25);
    c = parseConfig(Json{{"animationMode", 2}});
    CHECK(prepareResources(root, c) && readFile(entity)["minecraft:client_entity"]["description"]["mode"] == "vanilla");
    CHECK(prepareResources(root, Config{}) && !fs::exists(entity));
    CHECK(prepareResources(root, Config{}) && !fs::exists(entity));
    c.enabled = false;
    CHECK(prepareResources(root, c) && !fs::exists(entity) && !fs::exists(audio));
    fs::remove(file);
}
