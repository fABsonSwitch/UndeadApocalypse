#pragma once
#include "Storage.hpp"
#include "vendor/modmenu/ModMenuApi.h"
#include <deque>
#include <mutex>

namespace undead
{
ModMenuApi const *modMenuApi();

// ModMenuBE chooses a native screen OR the JSON adapter. Reuse the generated
// schema for both, so registering the button cannot hide other settings.
class SettingsMenu
{
    static constexpr char const *id="UndeadApocalypse";
    struct Binding
    {
        SettingsMenu *menu;
        std::string key;
        bool slider;
    };
    std::deque<Binding> bindings; // stable addresses for C callbacks
    fs::path file;
    Json values=defaults(), edits=Json::object();
    bool attached=false;

    void change(std::string const &key,Json value)
    {
        values[key]=value;
        edits[key]=value;
    }
    static int64_t getNumber(void *ctx)
    {
        auto &b=*static_cast<Binding *>(ctx);
        std::lock_guard lock(b.menu->mutex);
        return b.menu->values.at(b.key).get<int64_t>();
    }
    static void setNumber(void *ctx,int64_t v)
    {
        auto &b=*static_cast<Binding *>(ctx);
        auto &m=*b.menu;
        std::lock_guard lock(m.mutex);
        m.change(b.key,v);
        // Dragging past the other end moves that end too, including when
        // an equal pair is selected intentionally.
        auto link=[&](char const *lo,char const *hi) {
            if (b.key==lo && m.values.at(hi)<v) m.change(hi,v);
            if (b.key==hi && m.values.at(lo)>v) m.change(lo,v);
        };
        link("minSpawn","maxSpawn");
        link("ordinaryMinSpawn","ordinaryMaxSpawn");
    }
    static int getFlag(void *ctx)
    {
        auto &b=*static_cast<Binding *>(ctx);
        std::lock_guard lock(b.menu->mutex);
        return b.menu->values.at(b.key).get<bool>();
    }
    static void setFlag(void *ctx,int v)
    {
        auto &b=*static_cast<Binding *>(ctx);
        std::lock_guard lock(b.menu->mutex);
        b.menu->change(b.key,v!=0);
    }
    static void reset(void *ctx)
    {
        auto &m=*static_cast<SettingsMenu *>(ctx);
        std::lock_guard lock(m.mutex);
        auto stock=defaults();
        for (auto &b:m.bindings)
            if (b.slider) m.change(b.key,stock.at(b.key));
        // Cancel a pending one-shot budget preset so it cannot undo Reset.
        m.change("applyPreset",0);
    }
    static void save(void *ctx)
    {
        auto &m=*static_cast<SettingsMenu *>(ctx);
        std::lock_guard lock(m.mutex);
        if (m.edits.empty()) return;
        try
        {
            auto data=migrateSpawnSettings(readFile(m.file));
            data.update(m.edits);
            auto merged=normalizeSettings(data);
            writeFile(m.file,merged);
            m.values=std::move(merged);
            m.edits.clear();
            m.error.clear();
        }
        catch (std::exception const &e) { m.error=e.what(); } // retain the draft for retry
    }
    bool add(ModMenuApi const &api,Json const &opt)
    {
        auto &b=bindings.emplace_back(Binding{this,opt.at("key").get<std::string>(),opt.contains("min")});
        auto label=opt.at("label").get<std::string>(), tip=opt.value("description","");
        if (b.slider)
            return api.addInt(id,b.key.c_str(),label.c_str(),tip.c_str(),opt.at("min").get<int64_t>(),
                              opt.at("max").get<int64_t>(),getNumber,setNumber,&b);
        if (opt.contains("choices"))
        {
            std::string choices;
            for (auto &choice:opt.at("choices"))
                choices+=choice.at("label").get<std::string>()+'\0';
            return api.addEnum(id,b.key.c_str(),label.c_str(),tip.c_str(),choices.c_str(),getNumber,setNumber,&b);
        }
        return api.addBool(id,b.key.c_str(),label.c_str(),tip.c_str(),getFlag,setFlag,&b);
    }
public:
    // Serialize file access against the host's config reload only. No render
    // callback ever takes the simulation lock or touches a world.
    std::mutex mutex;
    std::string error;
    void syncLocked(Json const &data)
    {
        values=data;
        values.update(edits);
    }
    bool attach(ModMenuApi const *api,fs::path path,Json const &sections)
    {
        if (!api || api->version<MODMENU_API_VERSION || api->structSize<sizeof(ModMenuApi) ||
            !api->beginScreen || !api->addCategory || !api->addInt || !api->addBool ||
            !api->addEnum || !api->addButton || !api->setOnSave || !api->unregister) return false;
        file=std::move(path);
        if (!api->beginScreen(id,"fABs Undead Apocalypse")) return false;
        attached=true;
        try
        {
            bool button=false;
            for (auto const &section:sections)
            {
                auto title=section.at("title").get<std::string>();
                if (!api->addCategory(id,title.c_str(),title.c_str())) return detach(api);
                if (title=="General")
                    button=api->addButton(id,"resetSliders","Reset to Defaults",
                        "Restore every slider across all tabs. Keeps toggles and animations. Press Done to save.",reset,this);
                for (auto const &opt:section.at("options"))
                    if (!add(*api,opt)) return detach(api);
            }
            if (!button || bindings.size()!=defaults().size() || !api->setOnSave(id,save,this))
                return detach(api);
            return true;
        }
        catch (...) { detach(api); throw; }
    }
    bool detach(ModMenuApi const *api)
    {
        if (attached && api) api->unregister(id);
        attached=false;
        bindings.clear();
        return false;
    }
};
}
