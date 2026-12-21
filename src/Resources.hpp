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
        std::vector<int> natural, intact;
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
                if (row.at("unique").get<bool>())
                {
                    pool.natural.push_back(id);
                    if (!missing) pool.intact.push_back(id);
                }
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
    int choose(int f,uint64_t id,bool needsHands=false) const
    {
        auto const &options=needsHands?pools[f].intact:pools[f].natural;
        return options.empty()?0:options[appearanceIndex(id ^ mix(f+1),uint32_t(options.size()))];
    }
};

// Only consider actual client definitions. Names can be arbitrary (for
// example an animation pack need not call its zombie file zombie.entity.json).
inline int clientFamily(std::string_view path,std::string_view data)
{
    if (!(path.starts_with("entity/") || path.starts_with("entity\\")) || !path.ends_with(".json") ||
        data.size()>1024*1024 || data.find("minecraft:client_entity")==std::string_view::npos) return -1;
    auto start=data.find("\"identifier\"");
    if (start==std::string_view::npos) return -1;
    start=data.find(':',start+12);
    if (start==std::string_view::npos || (start=data.find('"',start+1))==std::string_view::npos) return -1;
    auto end=data.find('"',++start);
    auto id=data.substr(start,end-start);
    if (!id.starts_with("minecraft:")) return -1;
    if (id=="minecraft:zombie_villager") return 4;
    return familyOf(id);
}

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
// Import motion into the existing walking rig. Never replace UA geometry, texture
// aliases, render controllers or mask selection with another pack's renderer.
inline bool adoptMotion(Json &target,Json const &source,bool external=false)
{
    if (!source.is_object() || source.value("identifier","")!=target.at("identifier").get<std::string>() ||
        !source.contains("scripts") || !source.contains("animations") ||
        !source.at("animations").is_object() || !source.at("scripts").is_object() ||
        !source.at("scripts").contains("animate")) return false;
    if (!source.contains("geometry") || !source.at("geometry").is_object()) return false;
    auto rig=source.at("geometry").value("default","");
    if (rig.starts_with("geometry.ua_tzp.") || rig.starts_with("geometry.ua_bma.")) return false;
    if (!external && rig!="geometry.zombie.v1.8" && rig!="geometry.zombie.husk.v1.8" &&
        rig!="geometry.zombie.drowned.v1.16" && rig!="geometry.zombie.villager_v2") return false;
    auto scripts=source.at("scripts");
    if (!scripts["animate"].is_array() || scripts["animate"].empty() || source.at("animations").empty()) return false;
    // Some external packs use a custom geometry identifier while targeting
    // vanilla bones. Keep our own geometry and both passes in that case.
    if (external && !rig.starts_with("geometry.")) return false;
    for (auto key:{"initialize","pre_animation"})
    {
        if (!scripts.contains(key)) scripts[key]=Json::array();
        if (!scripts.at(key).is_array()) return false;
        for (auto const &s:target["scripts"][key])
            if (s.is_string() && s.get<std::string>().find("v.ua_")!=std::string::npos)
                scripts[key].push_back(s);
    }
    scripts["scale"]=target["scripts"]["scale"];
    scripts["pre_animation"].push_back("v.use_dedicated_baby_armor = false;");
    target["scripts"]=std::move(scripts);
    target["animations"].update(source.at("animations"));
    for (auto key:{"sound_effects","particle_effects","animation_controllers"})
        if (source.contains(key)) target[key]=source.at(key);
    return true;
}
inline bool prepareResources(fs::path const &root, Config const &cfg,
                             std::array<Json,4> const *motions=nullptr)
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
        bool baked=cfg.animation==AnimationMode::Bundled;
        if (f==3)
        {
            auto legacy=visuals/"entity/zombie_villager.entity.json";
            activateFile(legacy,show && !plain);
            if (show && !plain)
            {
                auto copy=readFile(library/(baked?"legacy.bma.template":"legacy.template"));
                if (!fs::exists(legacy) || readFile(legacy)!=copy) writeFile(legacy,copy);
            }
        }
        if (f<3) activateFile(visuals/"textures/entity/zombie"/(name+".png"),show);
        if (!show || plain)
        {
            activateFile(target,false);
            continue;
        }
        auto input=library/(name+(baked?".bma.template":".template"));
        auto enhanced=library/(name+".actions.template");
        if (cfg.animation==AnimationMode::Actions && fs::is_regular_file(enhanced)) input=enhanced;
        auto client=readFile(input);
        auto &desc=client.at("minecraft:client_entity").at("description");
        if (desc.at("identifier")!="minecraft:"+name+(f==3?"_v2":""))
            throw std::runtime_error("Unexpected visual client");
        if (motions && cfg.animation==AnimationMode::Automatic && !(*motions)[f].is_null())
            adoptMotion(desc,(*motions)[f],true);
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
        activateFile(target,true);
        if (!fs::exists(target) || readFile(target)!=client) writeFile(target,client);
    }
    activateFile(visuals/"manifest.json",enabled);
    activateFile(folder/"ua_audio/sounds.json",enabled && cfg.tissouAudio);
    auto sound=readFile(library/"audio.template");
    auto &defs=sound.at("sound_definitions");
    bool scream=defs.contains("ua.horde") || fs::is_regular_file(folder/"ua_effects/sounds/ua/horde_scream.ogg");
    if (!cfg.enabled || ((!cfg.tissouAudio || !enabled) && !(defs.contains("ua.horde") && cfg.hordeSound))) activateFile(audio,false);
    else
    {
        if (!cfg.tissouAudio || !enabled) defs=Json{{"ua.horde",defs.at("ua.horde")}};
        else for (auto &[event,def]:defs.items())
        {
            if (event=="ua.horde") continue;
            unsigned percent=event.ends_with(".hurt")?cfg.hurtPercent:event.ends_with(".death")?cfg.deathPercent:
                             (event.ends_with(".say") || event.ends_with(".ambient"))?cfg.ambientPercent:100;
            for (auto &row:def.at("sounds")) row["volume"]=cfg.volumePercent*percent/10000.f;
        }
        activateFile(audio,true);
        if (!fs::exists(audio) || readFile(audio)!=sound) writeFile(audio,sound);
    }
    return scream;
}
} // namespace undead
