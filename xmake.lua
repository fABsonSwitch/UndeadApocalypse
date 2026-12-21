add_rules("mode.release")
local ua_run = os.getenv("GITHUB_RUN_NUMBER") or "local"
local ua_version = "0.1.0-dev." .. ua_run
set_version(ua_version)
add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")
option("target_type")
    set_default("client")
    set_values("client", "server")
option_end()
add_requires("levilamina 26.60.14", {configs = {target_type = get_config("target_type") or "client"}})
add_requires("levibuildscript 0.6.1", "nlohmann_json v3.12.0")
set_runtimes("MD")
target("UndeadApocalypse")
    set_kind("shared")
    set_languages("c++20")
    set_toolchains("clang-cl")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker", {modVersion = ua_version})
    add_packages("levilamina", "nlohmann_json")
    add_linkdirs("build")
    -- LeviLamina's SymbolProvider supplies the delay loader for both the
    -- virtual Bedrock module and ordinary optional DLLs such as TACZ.
    if is_config("target_type", "server") then
        add_defines("UA_SERVER")
    end
    add_links("tacz")
    add_shflags("/DELAYLOAD:tacz.dll", {force=true})
    add_defines("UA_BUILD_NUMBER=" .. ua_run, "NOMINMAX", "UNICODE", "_HAS_CXX23=1")
    add_cxflags("/EHs", "/utf-8", "-Wno-microsoft-cast", "-Wno-invalid-offsetof", "-Wno-c++2b-extensions", "-Wno-microsoft-include", "-Wno-ignored-qualifiers")
    add_includedirs("src", "build/TACZ/include")
    add_files("src/native/*.cpp")
    after_build(function (target)
        os.cp("icon.png", path.join(target:targetdir(), "icon.png"))
    end)
