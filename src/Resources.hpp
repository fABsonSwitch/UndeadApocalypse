#pragma once
#include "Storage.hpp"
#include <algorithm>

namespace undead
{
inline constexpr std::array<const char *,4> families{"zombie","husk","drowned","zombie_villager"};
inline int familyOf(std::string_view name)
{
    if (name.starts_with("minecraft:")) name.remove_prefix(10);
    else if (name.find(':') != std::string_view::npos) return -1;
    if (name=="zombie_villager_v2") return 3;
    for (int i=0;i<4;++i) if (name==families[i]) return i;
    return -1;
}
inline int marker(int family) { return 220000+10000*family; }
inline bool visualEnabled(Config const &c, int f)
{
    return f>=0 && f<4 && c.enabled && c.tissouTextures && !c.vanillaSkins &&
        (f!=1 || c.huskTextures) && (f!=2 || c.drownedTextures) && (f!=3 || c.zombieVillagerTextures);
}
struct Skins
{
    struct Pool
    {
        int count=0;
        std::vector<int> natural;
        std::map<std::string,std::vector<int>> tests;
        std::vector<bool> allowed{false};
    };
    std::array<Pool,4> pools;
    void load(Json const &registry,bool limbs)
    {
        std::array<Pool,4> next;
        for (int f=0;f<4;++f)
        {
            auto &pool=next[f];
            for (auto const &row:registry.at(families[f]))
            {
                int id=row.at("id");
                if (id!=++pool.count || id>=10000 || row.at("source").get<std::string>().empty())
                    throw std::runtime_error("Invalid appearance registry");
                auto flags=row.at("flags").get<std::vector<std::string>>();
                bool missing=std::any_of(flags.begin(),flags.end(),[](auto const &s) {
                    return s=="armless" || s=="left" || s=="right";
                });
                pool.allowed.push_back(limbs || !missing);
                if (!pool.allowed.back()) continue;
                if (row.at("unique").get<bool>()) pool.natural.push_back(id);
                for (auto &flag:flags) pool.tests[flag].push_back(id);
            }
            if (pool.natural.empty()) throw std::runtime_error("Empty appearance registry");
        }
        pools=std::move(next);
    }
    bool valid(int f,int id) const
    {
        return f>=0 && f<4 && id>0 && id<=pools[f].count && pools[f].allowed[id];
    }
    int choose(int f,uint64_t id) const
    {
        auto const &options=pools[f].natural;
        return options.empty()?0:options[appearanceIndex(id ^ mix(f+1),uint32_t(options.size()))];
    }
};

inline fs::path clientPath(fs::path const &root,int f)
{
    return root/"resource_packs/ua_visuals/entity"/(std::string(families[f])+(f==3?"_v2":"")+".entity.json");
}
inline void activateFile(fs::path const &path,bool enabled)
{
    auto off=path;
    off+=".off";
    if (enabled && !fs::exists(path) && fs::is_regular_file(off)) fs::rename(off,path);
    if (!enabled && fs::is_regular_file(path)) fs::rename(path,off);
}
inline void validateAssets(fs::path const &root)
{
    auto list=readFile(root/"library/files.json");
    if (!list.is_object() || list.empty()) throw std::runtime_error("Missing file list");
    for (auto const &[path,size]:list.items())
    {
        auto file=root/path;
        if (!fs::is_regular_file(file) || fs::file_size(file)!=size.get<uintmax_t>())
            throw std::runtime_error("Missing or wrong size: "+path);
    }
}
inline bool prepareResources(fs::path const &root, Config const &cfg)
{
    auto library=root/"library";
    auto folder=root/"resource_packs";
    auto visuals=folder/"ua_visuals";
    auto audio=folder/"ua_audio/sounds/sound_definitions.json";
    bool enabled=visualEnabled(cfg,0);
    bool plain=cfg.animation==AnimationMode::TextureOnly;
    for (int f=0;f<4;++f)
    {
        auto target=clientPath(root,f);
        std::string name=families[f];
        bool show=visualEnabled(cfg,f);
        if (f==3) activateFile(visuals/"entity/zombie_villager.entity.json",show && !plain);
        if (f<3) activateFile(visuals/"textures/entity/zombie"/(name+".png"),plain && show);
        if (!show || plain)
        {
            activateFile(target,false);
            continue;
        }
        auto input=library/(name+".template");
        auto enhanced=library/(name+".actions.template");
        if (cfg.animation==AnimationMode::Actions && fs::is_regular_file(enhanced)) input=enhanced;
        auto client=readFile(input);
        auto &desc=client.at("minecraft:client_entity").at("description");
        if (desc.at("identifier")!="minecraft:"+name+(f==3?"_v2":""))
            throw std::runtime_error("Unexpected visual client");
        if (!cfg.emissive)
        {
            auto &passes=desc.at("render_controllers");
            auto it=std::remove_if(passes.begin(),passes.end(),[](Json const &pass) {
                return pass.is_object() && pass.begin().key().find(".lit_")!=std::string::npos;
            });
            passes.erase(it,passes.end());
        }
        if (!cfg.missingLimbs)
            for (auto &line:desc.at("scripts").at("initialize"))
                if (line=="v.ua_limbs = 1;") line="v.ua_limbs = 0;";
        writeFile(target,client);
    }
    activateFile(visuals/"manifest.json",enabled);
    auto sound=readFile(library/"audio.template");
    auto &defs=sound.at("sound_definitions");
    bool scream=defs.contains("ua.horde");
    if (!cfg.enabled || (!cfg.tissouAudio && !(scream && cfg.hordeSound))) activateFile(audio,false);
    else
    {
        if (!cfg.tissouAudio) defs=Json{{"ua.horde",defs.at("ua.horde")}};
        else for (auto &[event,def]:defs.items())
        {
            if (event=="ua.horde") continue;
            unsigned percent=event.ends_with(".hurt")?cfg.hurtPercent:event.ends_with(".death")?cfg.deathPercent:
                             (event.ends_with(".say") || event.ends_with(".ambient"))?cfg.ambientPercent:100;
            for (auto &row:def.at("sounds")) row["volume"]=cfg.volumePercent*percent/10000.f;
        }
        writeFile(audio,sound);
    }
    return scream;
}
} // namespace undead
