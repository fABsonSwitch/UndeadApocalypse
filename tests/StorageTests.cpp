#include "Resources.hpp"
#include "Presentation.hpp"
#include "Menu.hpp"
#include "MotionRig.hpp"
#include "Awareness.hpp"
#include <iostream>
#include <chrono>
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
// Exercise the actual callbacks and the packaged schema without a game process.
struct MenuProbe
{
    struct Numeric { ModMenuGetIntFn get; ModMenuSetIntFn set; void *ctx; int64_t lo,hi; };
    struct Flag { ModMenuGetBoolFn get; ModMenuSetBoolFn set; void *ctx; };
    inline static std::map<std::string,Numeric> numbers,choices;
    inline static std::map<std::string,Flag> flags;
    inline static ModMenuActionFn click=nullptr,save=nullptr;
    inline static void *clickData=nullptr,*saveData=nullptr;
    static ModMenuApi api()
    {
        ModMenuApi a{};
        using Str=char const *;
        a.version=MODMENU_API_VERSION;
        a.structSize=sizeof(a);
        a.beginScreen=[](Str id,Str){return int(std::string_view(id)=="fABsUndeadApocalypse");};
        a.addCategory=[](Str,Str,Str){return 1;};
        a.addButton=[](Str,Str,Str label,Str,ModMenuActionFn f,void *p){
            click=f; clickData=p; return int(std::string_view(label)=="Reset to Defaults");
        };
        a.setOnSave=[](Str,ModMenuActionFn f,void *p){ save=f; saveData=p; return 1; };
        a.addInt=[](Str,Str id,Str,Str,int64_t lo,int64_t hi,ModMenuGetIntFn get,ModMenuSetIntFn set,void *p){
            numbers[id]={get,set,p,lo,hi}; return 1;
        };
        a.addEnum=[](Str,Str id,Str,Str,Str,ModMenuGetIntFn get,ModMenuSetIntFn set,void *p){
            choices[id]={get,set,p,0,4}; return 1;
        };
        a.addBool=[](Str,Str id,Str,Str,ModMenuGetBoolFn get,ModMenuSetBoolFn set,void *p){
            flags[id]={get,set,p}; return 1;
        };
        a.unregister=[](Str){return 1;};
        return a;
    }
};
int menuRoundTrip(fs::path root,fs::path source)
{
    using M=MenuProbe;
    auto api=M::api();
    auto file=root/"menu-test.json";
    auto stock=defaults();
    auto data=readFile(source/"default-config.json");
    CHECK(data==stock);
    auto schema=readFile(source/"modmenu.json");
    auto &sections=schema.at("config").at("files").at(0).at("sections");
    writeFile(file,data);
    SettingsMenu menu;
    menu.syncLocked(data);
    CHECK(!menu.attach(nullptr,file,sections));
    CHECK(menu.attach(&api,file,sections));
    CHECK(M::click && M::save && M::choices.size()==2);
    CHECK(M::flags.size()+M::numbers.size()+M::choices.size()==stock.size());
    auto motionOverride=M::flags.at("disableCustomAnimations");
    CHECK(!motionOverride.get(motionOverride.ctx));
    motionOverride.set(motionOverride.ctx,1);
    M::save(M::saveData);
    auto overridden=parseConfig(readFile(file));
    CHECK(overridden.animationMode==1 && overridden.animation==AnimationMode::Vanilla);
    CHECK(overridden.tissouTextures && overridden.tissouAudio && overridden.emissive && overridden.missingLimbs);
    motionOverride.set(motionOverride.ctx,0);
    M::save(M::saveData);
    CHECK(readFile(file)==stock && parseConfig(readFile(file)).animation==AnimationMode::Bundled);
    auto min=M::numbers.at("minSpawn"), max=M::numbers.at("maxSpawn");
    min.set(min.ctx,200);
    CHECK(max.get(max.ctx)==200);
    max.set(max.ctx,10);
    CHECK(min.get(min.ctx)==10);
    M::save(M::saveData);
    auto first=parseConfig(readFile(file));
    CHECK(first.minSpawn==10 && first.maxSpawn==10);
    for (auto &[key,v]:M::numbers) v.set(v.ctx,stock.at(key)==v.lo?v.hi:v.lo);
    auto flag=M::flags.at("hordeBlockBreaking");
    auto animation=M::choices.at("animationMode"), preset=M::choices.at("applyPreset");
    flag.set(flag.ctx,0);
    animation.set(animation.ctx,2);
    preset.set(preset.ctx,4);
    data=readFile(file);
    data["debug"]=true;
    data["customMetadata"]="keep";
    writeFile(file,data);
    M::click(M::clickData);
    for (auto &[key,v]:M::numbers) CHECK(v.get(v.ctx)==stock.at(key));
    CHECK(!flag.get(flag.ctx) && animation.get(animation.ctx)==2 && preset.get(preset.ctx)==0);
    M::save(M::saveData);
    stock.update(Json{{"animationMode",2},{"hordeBlockBreaking",false},{"debug",true},{"customMetadata","keep"}});
    CHECK(readFile(file)==stock && menu.error.empty());
    menu.detach(&api);
    std::cout<<M::numbers.size()<<" sliders reset, switches and animation mode preserved\n";
    return 0;
}
int main(int argc, char **argv)
{
    {
        auto defaultsConfig=parseConfig(defaults());
        CHECK(defaultsConfig.animation==AnimationMode::Bundled);
        auto disabled=defaults();
        disabled["hordeBlockBreaking"]=false;
        CHECK(!parseConfig(normalizeSettings(disabled)).hordeBlockBreaking);
    }
    {
        auto api=presentation::api(UA_PRESENTATION_VERSION);
        CHECK(api && api->size==sizeof(UaApiV1) && !presentation::api(0) && !presentation::api(2));
        UaPresentationV1 out{};
        auto query=[&](std::string_view id) {return api->query(id.data(),uint32_t(id.size()),&out,sizeof(out));};
        CHECK(!query("zombie"));
        auto c=parseConfig(defaults());
        presentation::publish(c,0,0,3);
        CHECK(query("minecraft:zombie") && out.motion==UA_MOTION_BUNDLED && out.skinBase==220000);
        CHECK((out.flags & (UA_ENTITY|UA_SKINS|UA_VOICES))==(UA_ENTITY|UA_SKINS|UA_VOICES));
        CHECK(!query("custom:zombie") && !query("creeper") && !query("") && !api->query(nullptr,6,&out,sizeof(out)));
        CHECK(!api->query("zombie",6,nullptr,sizeof(out)) && !api->query("zombie",6,&out,sizeof(out)-1));
        c=parseConfig(Json{{"disableCustomAnimations",true}});
        presentation::publish(c,15,3,3);
        for(auto name:{"minecraft:zombie","husk","drowned","zombie_villager","minecraft:zombie_villager_v2"}) {
            CHECK(query(name) && out.motion==UA_MOTION_VANILLA && (out.flags&UA_CUSTOM_ANIMATIONS_DISABLED));
            CHECK(out.flags&UA_SKINS);
        }
        CHECK(out.family==3 && !out.skinBase);
        c.animation=AnimationMode::Automatic;
        c.disableCustomAnimations=false;
        presentation::publish(c,4,0,1);
        CHECK(query("drowned") && out.motion==UA_MOTION_EXTERNAL && !(out.flags&UA_VOICES));
        CHECK(query("husk") && out.motion==UA_MOTION_VANILLA);
        c.animation=AnimationMode::Actions;
        presentation::publish(c,0,3,1);
        CHECK(query("husk") && out.motion==UA_MOTION_ACTIONS);
        CHECK(query("drowned") && out.motion==UA_MOTION_VANILLA);
        c.animation=AnimationMode::TextureOnly;
        presentation::publish(c,0,0,1);
        CHECK(query("husk") && out.motion==UA_MOTION_NONE && out.flags==UA_SKINS);
        presentation::publish(c,0,0,0);
        CHECK(query("zombie") && !out.flags);
        presentation::clear();
        CHECK(!query("zombie"));
        std::cout<<"Presentation API version, families, overrides, masks and cleanup passed\n";
    }
    if (argc==3)
    {
        // The files are mod checkpoints. Only decode snapshots in memory.
        auto config=readFile(fs::path(argv[1]));
        auto cfg=parseConfig(normalizeSettings(config));
        CHECK(normalizeSettings(normalizeSettings(config))==normalizeSettings(config));
        unsigned files=0,failedQueues=0;
        for (auto &file:fs::directory_iterator(fs::path(argv[2])))
        {
            if (!file.is_regular_file() || file.path().extension()!=".json") continue;
            Json data=readFile(file.path());
            auto key=data.at("world").get<std::string>();
            auto state=World::decode(key,data);
            auto copy=World::decode(key,state.encode(key));
            CHECK(copy.encode(key)==state.encode(key));
            if (copy.director.active && copy.director.manual && !copy.director.successes)
            {
                ++failedQueues;
                copy.director.stop();
                CHECK(copy.director.launchManual(false,cfg));
                CHECK(copy.director.spawned(cfg));
                CHECK(copy.director.successes==1 && copy.director.announced());
                CHECK(copy.speed.bonusPercent==state.speed.bonusPercent);
            }
            ++files;
        }
        std::cout<<files<<" mod checkpoints round-tripped, "<<failedQueues<<" zero-delivery queues simulated\n";
        return files?0:1;
    }
    if (argc == 2)
    {
        // Work on a copy, including when passed a real installed library.
        auto root=fs::current_path()/"ua-tests"/"round-trip";
        auto src=fs::path(argv[1]);
        CHECK(menuRoundTrip(root,src.parent_path())==0);
        auto active=clientPath(root,0);
        for (auto &entry:fs::directory_iterator(src))
            if (entry.path().extension()==".template") writeFile(root/"library"/entry.path().filename(),readFile(entry.path()));
        auto manifest=root/"resource_packs/ua_visuals/manifest.json";
        writeFile(manifest,Json::object());
        auto events=root/"resource_packs/ua_audio/sounds.json";
        auto originalEvents=readFile(src.parent_path()/"resource_packs/ua_audio/sounds.json");
        writeFile(events,originalEvents);
        auto registry=readFile(src/"registry.json");
        auto target=readFile(src/"zombie.template").at("minecraft:client_entity").at("description");
        auto other=target;
        for (int f=0;f<4;++f)
        {
            auto bytes=readFile(src/(std::string(families[f])+".template")).dump();
            CHECK(clientFamily("entity/other.json",bytes)==f);
            CHECK(clientFamily("animations/zombie.json",bytes)==-1);
            CHECK(clientFamily("entity/player.json",R"({"minecraft:client_entity":{"description":{"identifier":"minecraft:player"}}})")==-1);
        }
        CHECK(clientFamily("entity/test.json",R"({"minecraft:client_entity":{"description":{"identifier":"mod:zombie"}}})")==-1);
        CHECK(clientFamily("entity/test.json",R"({"minecraft:client_entity":{"description":{"identifier":"minecraft:zombie_villager"}}})")==4);
        auto fallback=root/"resource_packs/ua_visuals/textures/entity/zombie/zombie.png";
        fs::create_directories(fallback.parent_path());
        writeFile(fallback,Json::object());
        other["geometry"]["default"]="geometry.unknown";
        CHECK(!adoptMotion(target,other));
        auto meshRoot=src.parent_path()/"resource_packs/ua_visuals/models/entity";
        auto mesh=readFile(meshRoot/"ua_zombie.geo.json");
        auto stock=findMotionBones(mesh,"geometry.ua_tzp.zombie.default");
        CHECK(stock && !findMotionBones(mesh,"geometry.nonexistent"));
        auto fixture=readFile(meshRoot/"ua_bridge_zombie.geo.json");
        auto joints=findMotionBones(fixture,"geometry.ua_tzp.bridge.zombie.default");
        CHECK(joints);
        auto bridged=motionGeometry(mesh,*joints,"zombie");
        auto skinBones=findMotionBones(bridged,"geometry.ua_tzp.zombie.default");
        auto litBones=findMotionBones(bridged,"geometry.ua_tzp.zombie.glow");
        CHECK(skinBones && litBones && skinBones->size()==litBones->size());
        auto badJoints=*joints;
        badJoints[0]["parent"]=badJoints[0]["name"];
        CHECK(motionGeometry(mesh,badJoints,"zombie").is_null());
        CHECK(motionGeometry(mesh,Json::array(),"zombie").is_null());
        auto smoothTarget=target;
        other["geometry"]["default"]="geometry.external.zombie";
        other["animations"]["walk"]="animation.external.walk";
        other["scripts"]["animate"]=Json::array({"walk"});
        other["scripts"]["initialize"]=Json::array();
        other["scripts"]["pre_animation"]=Json::array();
        CHECK(adoptMotion(smoothTarget,other,true));
        CHECK(smoothTarget["animations"]["walk"]=="animation.external.walk" &&
              smoothTarget["textures"]==target["textures"] && smoothTarget["geometry"]==target["geometry"] &&
              smoothTarget["render_controllers"]==target["render_controllers"]);
        auto mismatch=other;
        mismatch["identifier"]="minecraft:player";
        CHECK(!adoptMotion(smoothTarget,mismatch,true));
        other["geometry"]["default"]="geometry.zombie.v1.8";
        other["scripts"]["initialize"]=Json::array({"v.motion = 1;"});
        other["scripts"]["pre_animation"]=Json::array();
        other["animations"]["walk"]="animation.custom.walk";
        CHECK(adoptMotion(target,other));
        CHECK(target["animations"]["walk"]=="animation.custom.walk" && target["scripts"]["initialize"].size()==3);
        CHECK(target["geometry"]["default"]=="geometry.ua_tzp.zombie.default");
        Skins skins;
        skins.load(registry,true);
        validateAssets(src.parent_path());
        CHECK(skins.pools[0].count==1634 && skins.pools[0].natural.size()==1591);
        CHECK(skins.pools[1].count==101 && skins.pools[2].count==51 && skins.pools[3].count==1);
        CHECK(skins.pools[0].tests["armless"].size()==8 && skins.pools[2].tests["body"].empty());
        CHECK(!skins.valid(0,0) && !skins.valid(0,1635) && !skins.valid(-1,1) && !skins.valid(1,444));
        auto invalid=registry;
        invalid["drowned"][1]["id"]=7;
        CHECK(rejects([&]{skins.load(invalid,true);}));
        CHECK(skins.pools[2].count==51);
        Skins noArms;
        noArms.load(registry,false);
        CHECK(!noArms.valid(0,444) && skins.valid(0,444));
        std::vector<bool> seen(1635,false);
        for (unsigned i=0;i<100000;++i)
        {
            auto v=skins.choose(0,i);
            CHECK(skins.valid(0,v) && v==skins.choose(0,i));
            CHECK(noArms.valid(0,noArms.choose(0,i)));
            CHECK(noArms.valid(0,skins.choose(0,i,true)));
            seen[v]=true;
            CHECK(skins.valid(2,skins.choose(2,i)));
        }
        CHECK(std::count(seen.begin(),seen.end(),true)==1591);
        for (auto count:{1,10,24,100,250,500})
        {
            uint64_t sum=0,old=0;
            auto start=std::chrono::steady_clock::now();
            for (int round=0;round<2000;++round)
                for (int i=0;i<count;++i) old+=appearanceSlot(round*count+i);
            auto mid=std::chrono::steady_clock::now();
            for (int round=0;round<2000;++round)
                for (int i=0;i<count;++i) sum+=skins.choose(0,round*count+i);
            auto end=std::chrono::steady_clock::now();
            std::cout<<count<<" agents, 2000 batches before/after us "
                     <<std::chrono::duration_cast<std::chrono::microseconds>(mid-start).count()<<"/"
                     <<std::chrono::duration_cast<std::chrono::microseconds>(end-mid).count()<<" checksum "<<old+sum<<"\n";
        }
        for (int mode:{0,1,2,3,4}) {
            Json custom={{"animationMode",mode},{"disableCustomAnimations",true}};
            auto c=parseConfig(normalizeSettings(custom));
            CHECK(c.animationMode==unsigned(mode));
            CHECK(c.animation==(mode==4?AnimationMode::TextureOnly:AnimationMode::Vanilla));
            std::array<Json,4> external{};
            external[0]=other;
            prepareResources(root,c,&external);
            for(int f=0;f<4;++f) {
                if(mode==4) { CHECK(!fs::exists(clientPath(root,f))); continue; }
                CHECK(readFile(clientPath(root,f))==readFile(src/(std::string(families[f])+".template")));
            }
            CHECK(readFile(events)==originalEvents);
            custom["disableCustomAnimations"]=false;
            CHECK(parseConfig(custom).animation==static_cast<AnimationMode>(mode));
        }
        for (int mode:{0,1,2,3,4,0})
        {
            auto c=parseConfig(Json{{"animationMode",mode}});
            prepareResources(root,c);
            for (int f=0;f<4;++f) CHECK(fs::is_regular_file(clientPath(root,f))==(mode!=4));
            if (mode==4) continue;
            auto spec=readFile(active)["minecraft:client_entity"]["description"];
            CHECK(spec["textures"].size()>=3269 && spec["render_controllers"].size()==52);
            if (mode==1)
            {
                for (int f=0;f<4;++f)
                {
                    auto desc=readFile(clientPath(root,f)).at("minecraft:client_entity").at("description");
                    CHECK(desc["geometry"]["default"]=="geometry.ua_bma."+std::string(families[f])+".default");
                    CHECK(desc["animations"]["head_controller"]=="controller.animation.ua_bma.zombie.head");
                }
                CHECK(readFile(active.parent_path()/"zombie_villager.entity.json")==readFile(src/"legacy.bma.template"));
            }
            else CHECK(readFile(active.parent_path()/"zombie_villager.entity.json")==readFile(src/"legacy.template"));
            if (mode==3 && fs::exists(src/"zombie.actions.template"))
                CHECK(spec["geometry"]["default"]=="geometry.ua_tzp.bridge.zombie.default");
        }
        auto c=parseConfig(Json{{"emissiveEyes",false},{"missingLimbs",false},{"huskTextures",false}});
        prepareResources(root,c);
        CHECK(!fs::exists(clientPath(root,1)) && fs::exists(clientPath(root,2)));
        auto spec=readFile(active)["minecraft:client_entity"]["description"];
        CHECK(spec["render_controllers"].size()==26 && spec["scripts"]["initialize"].back()=="v.ua_limbs = 0;");
        auto voices=root/"resource_packs/ua_audio/sounds/sound_definitions.json";
        CHECK(fs::exists(voices) && fs::exists(events));
        c.tissouAudio=false;
        prepareResources(root,c);
        CHECK(!fs::exists(voices) && !fs::exists(events) && fs::exists(clientPath(root,3)));
        c.tissouAudio=true;
        prepareResources(root,c);
        CHECK(fs::exists(voices) && readFile(events)==originalEvents);
        c.vanillaSkins=true;
        prepareResources(root,c);
        CHECK(!fs::exists(active) && !fs::exists(manifest) && !fs::exists(fallback) && !fs::exists(voices));
        for (int f=0;f<4;++f) CHECK(!fs::exists(clientPath(root,f)));
        CHECK(screamVolume(c)>0);
        CHECK(!fs::exists(active.parent_path()/"zombie_villager.entity.json") && !fs::exists(events));
        prepareResources(root,Config{});
        CHECK(fs::exists(active) && fs::exists(manifest) && fs::exists(fallback) && fs::exists(voices));
        for (int f=0;f<4;++f) CHECK(fs::exists(clientPath(root,f)));
        CHECK(readFile(active)==readFile(src/"zombie.bma.template"));
        CHECK(readFile(events)==originalEvents);
        CHECK(readFile(clientPath(root,3))==readFile(src/"zombie_villager.bma.template"));
        CHECK(readFile(active.parent_path()/"zombie_villager.entity.json")==readFile(src/"legacy.bma.template"));
        auto sounds=readFile(root/"resource_packs/ua_audio/sounds/sound_definitions.json");
        CHECK(sounds.at("sound_definitions").at("mob.zombie.say").at("sounds").size()==195);
        std::cout<<"Resource round trip passed\n";
        return 0;
    }
    auto file = fs::current_path() / "ua-tests" / "checkpoint.json";
    auto migrated=normalizeSettings(Json{{"minSpawn",18},{"maxSpawn",36},{"activeCap",100},{"playerCap",100},{"debug",true}});
    CHECK(migrated["debug"] && migrated["minSpawn"]==70 && migrated["maxSpawn"]==75 &&
          migrated["caveSpawnDistance"]==50 && migrated["activeCap"]==80 && migrated["playerCap"]==100);
    migrated.update(Json{{"minSpawn",18},{"maxSpawn",36},{"activeCap",100}});
    CHECK(normalizeSettings(migrated)==migrated);
    auto customized=normalizeSettings(Json{{"minSpawn",6},{"maxSpawn",64},{"activeCap",17},{"playerCap",11}});
    CHECK(customized["minSpawn"]==10 && customized["maxSpawn"]==64 &&
          customized["activeCap"]==17 && customized["playerCap"]==11);
    for (auto [name,lo,hi]:{std::tuple{"minSpawn",10,256},{"maxSpawn",10,256},{"caveSpawnDistance",10,100},
                             {"activeCap",1,2048}})
    {
        Json limits={{"minSpawn",10},{"maxSpawn",256}};
        for (auto n:{lo,hi}) { limits[name]=n; parseConfig(limits); }
        for (auto n:{lo-1,hi+1}) { limits[name]=n; CHECK(rejects([&] { parseConfig(limits); })); }
    }
    {
        World large;
        for (unsigned i=0;i<2048;++i) large.members[i+1]={1,1.f,0,"horde"};
        CHECK(World::decode("large",large.encode("large")).members.size()==2048);
        large.members[2049]={1,1.f,0,"horde"};
        CHECK(rejects([&] { World::decode("large",large.encode("large")); }));
    }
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
    {
        World night;
        auto single=c;
        single.waveMinimum=single.waveSize=single.waves=1;
        CHECK(night.director.update(253000,1,true,single));
        CHECK(night.director.spawned(single) && !night.director.active);
        auto saved=night.encode("dusk");
        for (int format=0;format<2;++format)
        {
            auto d=World::decode("dusk",saved).director;
            CHECK(d.blocksSleep(263999,true,c) && !d.blocksSleep(264000,true,c));
            saved.erase("sleepFrom");
            saved.erase("sleepUntil");
        }
    }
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
    auto root=file.parent_path()/"resources";
    auto library=root/"library";
    auto audio=root/"resource_packs/ua_audio/sounds/sound_definitions.json";
    Json sound;
    for (auto key:{"mob.zombie.say","mob.zombie.hurt","mob.zombie.death"})
        sound["sound_definitions"][key]["sounds"]=Json::array({Json{{"volume",1}}});
    sound["sound_definitions"]["ua.horde"]=Json::object();
    writeFile(library/"audio.template",sound);
    auto manifest=root/"resource_packs/ua_visuals/manifest.json";
    writeFile(manifest,Json::object());
    CHECK(!c.vanillaSkins && c.tissouTextures && c.missingLimbs && c.emissive);
    CHECK(familyOf("minecraft:zombie_villager_v2")==3 && familyOf("other:zombie")==-1);
    c.vanillaSkins=true;
    CHECK(prepareResources(root,c) && !fs::exists(manifest));
    c.tissouAudio=false;
    CHECK(prepareResources(root,c));
    CHECK(readFile(audio)["sound_definitions"].size()==1 && readFile(audio)["sound_definitions"].contains("ua.horde"));
    c.tissouAudio=true;
    CHECK(prepareResources(root,c) && readFile(audio)["sound_definitions"].size()==1);
    c.vanillaSkins=false;
    c.animation=AnimationMode::TextureOnly;
    c.volumePercent=50;
    c.ambientPercent=50;
    CHECK(prepareResources(root,c) && readFile(audio)["sound_definitions"]["mob.zombie.say"]["sounds"][0]["volume"]==.25);
    c.enabled=false;
    CHECK(prepareResources(root,c) && !fs::exists(audio));
    writeFile(library/"files.json",Json{{"missing",50}});
    CHECK(rejects([&]{validateAssets(root);}));
    fs::remove(file);
}
