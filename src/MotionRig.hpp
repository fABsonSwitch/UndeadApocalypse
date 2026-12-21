#pragma once
#include "Storage.hpp"
#include <algorithm>

namespace undead
{
// Match humanoid parts independently of case and common naming conventions.
// Leave the actual bone names intact because the animations reference them.
inline std::string partName(std::string name)
{
    std::erase_if(name,[](char ch){return ch=='_' || ch=='-' || ch==' ' || ch=='.';});
    for (auto &ch:name) if (ch>='A' && ch<='Z') ch=char(ch+32);
    if (name=="torso" || name=="chest") return "body";
    if (name=="headwear") return "hat";
    for (std::string part:{"arm","leg","item"})
    {
        if (name==part+"left" || name==part+"l" || name=="l"+part) return "left"+part;
        if (name==part+"right" || name==part+"r" || name=="r"+part) return "right"+part;
    }
    return name;
}

// Support legacy geometry keys and current geometry arrays. Only read the
// skeleton referenced by this pack's own selected zombie client description.
inline Json const *findMotionBones(Json const &doc,std::string const &rig)
{
    if (rig.empty() || !doc.is_object()) return nullptr;
    if (doc.contains(rig) && doc.at(rig).contains("bones")) return &doc.at(rig).at("bones");
    auto rows=doc.find("minecraft:geometry");
    if (rows!=doc.end() && rows->is_array())
        for (auto const &row:*rows)
            if (row.contains("bones") && row.contains("description") &&
                row.at("description").is_object() && row.at("description").value("identifier","")==rig)
                return &row.at("bones");
    return nullptr;
}

// Graft the known 64x64 skin cubes onto the provider's motion skeleton.
// The same parent chain drives the base skin and the eye layer. Provider
// cubes, textures and render controllers are never added to either pass.
inline Json motionGeometry(Json const &original,Json const &bones,std::string const &family)
{
    if (!bones.is_array() || bones.empty() || bones.size()>256) return {};
    Json skeleton=Json::array();
    std::map<std::string,size_t> parts;
    std::map<std::string,std::string> parents;
    for (auto const &bone:bones)
    {
        if (!bone.is_object()) return {};
        auto name=bone.value("name","");
        if (name.empty() || !parents.emplace(name,bone.value("parent","")).second) return {};
        auto key=partName(name);
        if (!parts.contains(key) || name=="body" || name=="Body")
            parts[key]=skeleton.size();
        Json joint={{"name",name}};
        for (auto field:{"parent","pivot","rotation","locators","binding"})
            if (bone.contains(field)) joint[field]=bone.at(field);
        skeleton.push_back(std::move(joint));
    }
    for (auto const &[name,parent]:parents)
    {
        auto cur=parent;
        for (size_t hops=0;!cur.empty();++hops)
        {
            if (hops>=parents.size() || !parents.contains(cur)) return {};
            cur=parents.at(cur);
        }
    }
    for (auto part:{"body","head","leftarm","rightarm","leftleg","rightleg"})
        if (!parts.contains(part)) return {};
    Json models=Json::array();
    for (auto pass:{"default","glow"})
    {
        auto id="geometry.ua_tzp."+family+"."+pass;
        auto const &mesh=original.at(id);
        Json out=skeleton;
        for (auto const &part:mesh.at("bones"))
        {
            auto name=part.at("name").get<std::string>();
            auto key=partName(name);
            if (key=="waist") continue;
            if (!parts.contains(key))
            {
                if (key!="hat" && key!="leftitem" && key!="rightitem") return {};
                auto parent=partName(part.at("parent").get<std::string>());
                if (!parts.contains(parent)) return {};
                Json child={{"name",name},{"parent",skeleton.at(parts.at(parent)).at("name")},{"pivot",part.at("pivot")}};
                if (part.contains("cubes")) child["cubes"]=part.at("cubes");
                out.push_back(std::move(child));
                continue;
            }
            auto &joint=out.at(parts.at(key));
            if (part.contains("cubes")) joint["cubes"]=part.at("cubes");
            if (part.contains("mirror")) joint["mirror"]=part.at("mirror");
        }
        Json description={{"identifier",id},{"texture_width",64},{"texture_height",64},
            {"visible_bounds_width",mesh.at("visible_bounds_width")},{"visible_bounds_height",mesh.at("visible_bounds_height")},
            {"visible_bounds_offset",mesh.at("visible_bounds_offset")}};
        models.push_back(Json{{"description",std::move(description)},{"bones",std::move(out)}});
    }
    return Json{{"format_version","1.12.0"},{"minecraft:geometry",std::move(models)}};
}
}
