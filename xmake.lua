add_rules("mode.debug", "mode.release")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

-- jades builds two platform targets from one tree:
--   client: HUD, request sender/cache, plus the local integrated-server bridge
--   server: container request validation/response only (no HUD or client code)
-- 26.60.13 SDKs for both target types are cached on this machine.
option("target_type")
    set_default("client")
    set_showmenu(true)
    set_values("client", "server")
option_end()

add_requires("levilamina 26.60.13", {configs = {target_type = get_config("target_type")}})
add_requires("levibuildscript")
add_requires("nlohmann_json v3.12.0")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

target("jades")
    set_version("0.0.2-alpha")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker", {modVersion = "0.0.2-alpha"})

    add_packages("levilamina", "nlohmann_json")
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")

    add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
    add_defines("WIN32_LEAN_AND_MEAN")
    add_headerfiles("src/**.h")
    add_files("src/**.cpp")
    add_includedirs("src", "include")
    if is_config("target_type", "server") then
        add_defines("JADES_SERVER=1")
        -- The dedicated server target contains no HUD, renderer, or client code.
        remove_files("src/game/**.cpp", "src/render/**.cpp", "src/ui/**.cpp", "src/client/**.cpp", "src/config/**.cpp", "src/api/**.cpp", "src/i18n/**.cpp", "src/jei/**.cpp")
    else
        add_defines("JADES_CLIENT=1")
    end

    if is_plat("windows") then
        add_files("version.rc")
        -- C++/WinRT is used by the Spring Festival date check
        -- (Windows.Globalization.Calendar, ChineseLunar).
        local pf86 = os.getenv("ProgramFiles(x86)")
        if pf86 then
            local sdkDirs = os.dirs(path.join(pf86, "Windows Kits", "10", "Include", "*"))
            table.sort(sdkDirs, function(a, b) return a > b end)
            for _, sdk in ipairs(sdkDirs) do
                local cppwinrt = path.join(sdk, "cppwinrt")
                if os.isdir(cppwinrt) then
                    add_includedirs(cppwinrt)
                    break
                end
            end
        end
        add_syslinks("windowsapp")
        -- LeviLamina is built with /EHa; keep the same exception model.
        set_exceptions("none")
        add_cxflags("/EHa", "/utf-8", "/W4", "/w44265", "/w44289", "/w44296", "/w45263", "/w44738", "/w45204")
        add_cxflags(
            "/EHs",
            "-Wno-microsoft-cast",
            "-Wno-invalid-offsetof",
            "-Wno-c++2b-extensions",
            "-Wno-microsoft-include",
            "-Wno-overloaded-virtual",
            "-Wno-ignored-qualifiers",
            "-Wno-missing-field-initializers",
            "-Wno-potentially-evaluated-expression",
            "-Wno-pragma-system-header-outside-header",
            {tools = {"clang_cl"}}
        )
        set_toolchains("clang-cl")
    end
