#pragma once
#include "Storage.hpp"

namespace undead
{
// Disable the entire visual pack, including textures at vanilla paths.
inline bool prepareResources(fs::path root, Config const &cfg)
{
    auto library = root / "library";
    auto folder = root / "resource_packs";
    auto entity = folder / "ua_visuals" / "entity" / "zombie.entity.json";
    auto audio = folder / "ua_audio" / "sounds" / "sound_definitions.json";
    auto park = [](fs::path const &path) {
        if (fs::exists(path))
        {
            auto disabled = path;
            disabled += ".off";
            fs::rename(path, disabled);
        }
    };
    bool visuals = cfg.enabled && !cfg.vanillaSkins && fs::is_regular_file(library / "audio.template");
    auto manifest = folder / "ua_visuals" / "manifest.json";
    if (!visuals) park(manifest);
    for (auto name : {"zombie.texture_set.json", "husk.texture_set.json"})
    {
        auto path = folder / "ua_visuals" / "textures" / "entity" / "zombie" / name;
        auto disabled = path;
        disabled += ".off";
        if (!visuals || !cfg.emissive) park(path);
        else if (!fs::exists(path) && fs::is_regular_file(disabled)) fs::rename(disabled, path);
    }
    for (std::string mob : {"zombie", "husk", "drowned"})
    {
        auto compact = library / (mob + ".compact.template");
        auto target = entity.parent_path() / (mob + ".entity.json");
        if (visuals && cfg.animation == AnimationMode::Automatic && fs::is_regular_file(compact))
        {
            auto client = readFile(compact);
            auto &spec = client.at("minecraft:client_entity").at("description");
            if (spec.at("identifier") != "minecraft:" + mob)
                throw std::runtime_error("Unexpected compact entity");
            bool useEmission = cfg.emissive;
            bool usable = true;
            for (int i = 0; i < 16; ++i)
            {
                auto exists = [&](std::string const &prefix) {
                    auto key = prefix + std::to_string(i);
                    auto &textures = spec.at("textures");
                    return textures.contains(key) && fs::is_regular_file(folder / "ua_visuals" /
                        (textures.at(key).get<std::string>() + ".png"));
                };
                if (!exists("base")) { usable = false; break; }
                useEmission = useEmission && exists("lit");
            }
            if (!usable)
            {
                park(target);
                continue;
            }
            spec["render_controllers"] = Json::array({useEmission ? "controller.render.ua.compact.lit"
                                                                   : "controller.render.ua.compact.base"});
            writeFile(target, client);
        }
        else if (mob != "zombie" || !visuals || cfg.animation == AnimationMode::TextureOnly ||
                 cfg.animation == AnimationMode::Automatic)
            park(target);
    }
    if (visuals && cfg.animation != AnimationMode::Automatic && cfg.animation != AnimationMode::TextureOnly)
    {
        auto path = library / "vanilla.template";
        if (cfg.animation == AnimationMode::Bundled) path = library / "bundled.template";
        if (cfg.animation == AnimationMode::Actions && fs::is_regular_file(library / "actions.template"))
            path = library / "actions.template";
        auto client = readFile(path);
        auto &spec = client.at("minecraft:client_entity").at("description");
        if (spec.at("identifier") != "minecraft:zombie")
            throw std::runtime_error("Unexpected entity template");
        if (!cfg.emissive)
            spec["render_controllers"] = Json::array({"controller.render.ua.base"});
        writeFile(entity, client);
    }
    auto parked = manifest;
    parked += ".off";
    if (visuals && !fs::exists(manifest) && fs::is_regular_file(parked))
        fs::rename(parked,manifest);
    if (!fs::is_regular_file(library / "audio.template"))
        return false;
    if (cfg.enabled && (cfg.tissouAudio || cfg.hordeSound))
    {
        auto sound = readFile(library / "audio.template");
        auto &defs = sound.at("sound_definitions");
        auto volume = [&](const char *event, uint32_t percent) {
            for (auto &row : defs.at(event).at("sounds"))
                row["volume"] = cfg.volumePercent * percent / 10000.f;
        };
        if (cfg.tissouAudio)
        {
            volume("mob.zombie.say", cfg.ambientPercent);
            volume("mob.zombie.hurt", cfg.hurtPercent);
            volume("mob.zombie.death", cfg.deathPercent);
        }
        else
        {
            auto horde = defs.at("ua.horde");
            defs = Json{{"ua.horde",horde}};
        }
        writeFile(audio, sound);
    }
    else
        park(audio);
    return true;
}
} // namespace undead
