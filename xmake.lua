set_xmakever("3.0.0")

includes("lib/commonlibsf")

set_project("PlanetsNotBalls")
set_version("0.2.16")
set_license("GPL-3.0-or-later")
set_arch("x64")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")

add_rules("mode.debug", "mode.releasedbg")

target("PlanetsNotBalls", function()
    add_rules("commonlibsf.plugin", {
        name = "PlanetsNotBalls",
        author = "Planets, not Balls contributors",
        description = "Ship cameras that show the real scale of planets, moons and stations against your ship"
    })

    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    -- SFSE Menu Framework SDK (MIT), vendored in extern/: the optional in-game settings page.
    add_includedirs("extern/SFSE-MCP/include", "extern/CLibUtilsQTR/include")
    add_defines("_SILENCE_CXX23_ALIGNED_STORAGE_DEPRECATION_WARNING")
    set_pcxxheader("src/pch.h")
end)
