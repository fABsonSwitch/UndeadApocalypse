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
        auto textures = fs::path(argv[1]).parent_path() / "resource_packs/ua_visuals/textures/ua/compact";
        auto dest = scratch / "resource_packs/ua_visuals/textures/ua/compact";
        fs::create_directories(dest);
        fs::copy(textures, dest, fs::copy_options::overwrite_existing);
        auto active = scratch / "resource_packs/ua_visuals/entity/zombie.entity.json";
        for (int mode : {1, 2, 0, 4, 0})
        {
            CHECK(prepareResources(scratch, parseConfig(Json{{"vanillaSkins",false},{"animationMode", mode}})));
            CHECK(fs::is_regular_file(active) == (mode != 4));
            CHECK(fs::is_regular_file(active.parent_path() / "husk.entity.json") == (mode == 0));
            CHECK(fs::is_regular_file(active.parent_path() / "drowned.entity.json") == (mode == 0));
            if (mode != 4)
            {
                auto description = readFile(active).at("minecraft:client_entity").at("description");
                CHECK(description.at("render_controllers").size() == 1);
                CHECK(description.at("textures").size() == (mode == 0 ? 33 : 3266));
                CHECK(description.at("animations").size() == (mode == 1 ? 9 : 4));
            }
        }
        auto getPass = [&]() {
            return readFile(active)["minecraft:client_entity"]["description"]["render_controllers"][0].get<std::string>();
        };
        CHECK(getPass() == "controller.render.ua.compact.lit");
        CHECK(prepareResources(scratch, parseConfig(Json{{"vanillaSkins",false},{"emissiveEyes",false}})));
        CHECK(getPass() == "controller.render.ua.compact.base");
        fs::remove(dest / "zombie_lit5.png");
        CHECK(prepareResources(scratch, parseConfig(Json{{"vanillaSkins",false}})) && getPass() == "controller.render.ua.compact.base");
        fs::remove(dest / "zombie_base5.png");
        CHECK(prepareResources(scratch, parseConfig(Json{{"vanillaSkins",false}})) && !fs::exists(active));
        auto sounds = readFile(scratch / "resource_packs/ua_audio/sounds/sound_definitions.json");
        CHECK(sounds.at("sound_definitions").at("mob.zombie.say").at("sounds").size() == 195);
        std::cout << "Private template round trip passed\n";
        return 0;
    }
    auto file = fs::current_path() / "ua-tests" / "checkpoint.json";
    auto upgraded = normalizeSettings(Json{{"waveSize",6},{"dynamicSpeedScaling",true}});
    CHECK(upgraded.at("waveSize")==6 && upgraded.at("demolitionAmmo")==5);
    auto preset = normalizeSettings(Json{{"applyPreset",4}});
    CHECK(preset.at("applyPreset")==0 && preset.at("activeCap")==250);
    preset["aiBudget"]=15;
    CHECK(normalizeSettings(preset).at("aiBudget")==15);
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
    w.members[12] = {8, 1.3f, 30, "demolition", 0, 99};
    w.breaches = 2;
    w.speed = {21, 4, 5, true};
    writeFile(file, w.encode("a"));
    auto restored = World::decode("a", readFile(file));
    CHECK(restored.members.begin()->first == -987654321012345LL);
    CHECK(restored.members.begin()->second.owner == 234567891234567LL);
    CHECK(restored.breaches == 2);
    CHECK(restored.members.at(12).ammo == 0 && restored.members.at(12).cooldown == 99);
    auto oldMember = Json{{"owner",1},{"speed",1.f},{"day",3},{"variant","demolition"}}.get<Member>();
    CHECK(oldMember.ammo == -2 && oldMember.cooldown == 5);
    CHECK(restored.speed.checkedDay == 21 && restored.speed.partialDays == 4 &&
          restored.speed.bonusPercent == 5 && restored.speed.playerSeen);
    auto second = World::decode("a",w.encode("a"));
    second.members.clear();
    CHECK(!w.members.empty());
    CHECK(w.director.announced() && restored.director.announced());
    while (second.director.remaining) CHECK(!second.director.spawned(c));
    auto paused = World::decode("a",second.encode("a"));
    CHECK(paused.director.wait==c.waveDelay && !paused.director.remaining);
    CHECK(!paused.director.update(253000,1,true,c));
    CHECK(paused.director.wait==c.waveDelay-1);
    paused.director.history.lastStartedDay=20;
    CHECK(World::decode("a",paused.encode("a")).director.nextNight(c)==30);
    World command;
    command.director.latest=240000;
    CHECK(command.director.launchManual(false,c));
    auto &subject=command.members[42];
    subject.owner=123;
    subject.benchmark=true;
    subject.recall=160;
    subject.goal={.5f,70.f,2.5f};
    subject.lastTarget=456;
    auto resume=World::decode("manual",command.encode("manual"));
    CHECK(resume.director.manual && resume.director.active && resume.director.nextNight(c)==10);
    CHECK(resume.members.at(42).recall==160 && resume.members.at(42).goal==subject.goal &&
          resume.members.at(42).lastTarget==456 && resume.members.at(42).benchmark);
    CHECK(!oldMember.recall && !oldMember.benchmark);
    Config windows;
    windows.daytimeChancePercent=windows.nighttimeChancePercent=100;
    for (int day : {0,1,9,10,11,20})
        for (int phase=0;phase<24000;phase+=31)
            for (bool single : {true,false})
            {
                World simulation;
                auto &d=simulation.director;
                d.latest=day*24000ull+phase;
                auto scheduled=d.nextNight(windows);
                bool due=scheduled==uint64_t(day) && phase>=13000;
                if (!d.launchManual(single,windows))
                {
                    CHECK(single && due);
                    continue;
                }
                auto saved=World::decode("s",simulation.encode("s"));
                auto &r=saved.director;
                CHECK(r.active && r.manual && r.random==single);
                CHECK(due || r.nextNight(windows)==scheduled);
                r.stop();
                CHECK(!r.update(d.latest,0,true,windows) && !r.active);
            }
    auto legacy = readFile(file);
    legacy.erase("manual");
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
    sound["sound_definitions"]["ua.horde"] = Json::object();
    writeFile(library / "audio.template", sound);
    auto manifest = root / "resource_packs/ua_visuals/manifest.json";
    writeFile(manifest, Json::object());
    CHECK(c.vanillaSkins && prepareResources(root, c) && !fs::exists(manifest));
    CHECK(fs::exists(manifest.string()+".off"));
    c.tissouAudio = false;
    CHECK(prepareResources(root,c));
    CHECK(readFile(audio)["sound_definitions"].size()==1 && readFile(audio)["sound_definitions"].contains("ua.horde"));
    c.tissouAudio = true;
    for (auto mode : {"vanilla", "bundled"})
    {
        Json j;
        auto &skin = j["minecraft:client_entity"]["description"];
        skin["identifier"] = "minecraft:zombie";
        skin["mode"] = mode;
        writeFile(library / (std::string(mode) + ".template"), j);
    }
    CHECK(prepareResources(root, c) && !fs::exists(entity) && fs::exists(audio));
    c = parseConfig(Json{{"vanillaSkins",false},{"animationMode", 1}, {"emissiveEyes", false}, {"ambientPercent", 50}, {"volumePercent", 50}});
    CHECK(prepareResources(root, c) && fs::exists(manifest));
    CHECK(readFile(entity)["minecraft:client_entity"]["description"]["mode"] == "bundled");
    CHECK(readFile(entity)["minecraft:client_entity"]["description"]["render_controllers"].size() == 1);
    CHECK(readFile(audio)["sound_definitions"]["mob.zombie.say"]["sounds"][0]["volume"] == .25);
    c = parseConfig(Json{{"vanillaSkins",false},{"animationMode", 2}});
    CHECK(prepareResources(root, c) && readFile(entity)["minecraft:client_entity"]["description"]["mode"] == "vanilla");
    CHECK(prepareResources(root, Config{}) && !fs::exists(entity));
    CHECK(prepareResources(root, Config{}) && !fs::exists(entity));
    CHECK(!fs::exists(manifest));
    c.enabled = false;
    CHECK(prepareResources(root, c) && !fs::exists(entity) && !fs::exists(audio));
    fs::remove(file);
}
