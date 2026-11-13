--
-- premake5.lua -- generates the Visual Studio solution for opencod1.
--
--   generate.bat            -> vs2022 (default)
--   generate.bat vs2019     -> VS 2019, etc. (any premake vsXXXX action)
--
-- Ports tools/gen_sln.py.  The load-bearing retail settings it encoded are
-- reproduced verbatim below; the inline notes explain the ones that are
-- behavioural rather than cosmetic (the 8 MB no-ASLR stack especially).
--

-- Works from either layout without edits: the working tree (opencod1/src +
-- opencod1/build) or a flat public export (src + build at the repo root).
-- premake runs with the repo root as its cwd (generate.bat cd's there).
local base  = os.isdir("opencod1/src") and "opencod1/" or ""
local SRC   = base.."src"
local BUILD = base.."build"

-- Only these universal/ units are statically linked into each DLL image:
-- com_math.c and q_shared (our tree holds it as q_shared.c + q_parse.c), the
-- set tools/build_game.py establishes from the IDB's function folders, and
-- since 1.4 win_desktop.c (Sys_RestoreDesktop, first in every image).  The
-- exes, by contrast, link the whole of universal/.
local UNIVERSAL = {
    SRC.."/universal/win_desktop.c",
    SRC.."/universal/com_math.c",
    SRC.."/universal/q_shared.c",
    SRC.."/universal/q_parse.c",
    SRC.."/universal/q_shared.h",
}

-- The bg_ units the cgame DLL statically links, built with /D CGAMEDLL (two
-- functions in bg_animation.c differ between the game and cgame images).
local CGAME_BG = {
    SRC.."/game_mp/bg_animation.c", SRC.."/game_mp/bg_misc.c", SRC.."/game_mp/bg_misc_items.c",
    SRC.."/game_mp/bg_pmove.c",     SRC.."/game_mp/bg_slidemove.c",
    SRC.."/game_mp/bg_weapon.c",    SRC.."/game_mp/bg_public.h",
    SRC.."/game_mp/bg_local.h",
    -- retail script/scr_import.c: the 98 import forwarders and Scr_FarHook,
    -- linked after q_shared in both DLLs.
    SRC.."/game_mp/g_scr_import_mp.c",
}

-- The original tree held single-player and multiplayer units side by side
-- (client/ and client_mp/, server/ and server_mp/, botlib/l_*.c and l_*_mp.c,
-- qcommon/msg.c and msg_mp.c ...); everything else is shared by both exes.
local SP_ONLY = {
    SRC.."/client/**", SRC.."/server/**",
    SRC.."/botlib/l_libvar.c", SRC.."/botlib/l_log.c", SRC.."/botlib/l_memory.c",
    SRC.."/botlib/l_precomp.c", SRC.."/botlib/l_script.c",
    SRC.."/qcommon/buildNumber.c", SRC.."/qcommon/msg.c", SRC.."/qcommon/net_chan.c",
    -- the camera path library (cgame's loadCamera / startCamera / getCameraInfo)
    SRC.."/splines/**",
    -- the single player module DLLs
    SRC.."/ui/**", SRC.."/game/**", SRC.."/cgame/**",
}
local MP_ONLY = {
    SRC.."/client_mp/*.c", SRC.."/server_mp/*.c",
    SRC.."/botlib/*_mp.c",
    SRC.."/qcommon/buildNumber_mp.c", SRC.."/qcommon/msg_mp.c", SRC.."/qcommon/net_chan_mp.c",
}

local function moduleGlobs()
    return { SRC.."/**.c", SRC.."/**.cpp", SRC.."/**.h", SRC.."/**.hpp" }
end

-- /DEF: for a DLL, absolute so it resolves regardless of the linker's cwd.
local function defOpt(rel)
    return "/DEF:\""..path.getabsolute(SRC.."/"..rel).."\""
end

workspace "opencod1"
    location (SRC)                       -- opencod1/src/opencod1.sln; each project file
                                         -- in its module's folder (the exes' in win32/)
    configurations { "Release", "Debug" }   -- the first is the solution's default
    platforms { "Win32" }
    architecture "x86"
    startproject "CodMP"

    -- ---- settings common to every project (gen_sln.py's ItemDefinitionGroup)
    language "C++"                       -- container; compileas C forces /TC
    compileas "C"                        -- /TC: every unit is C, incl. the .cpp
    characterset "MBCS"
    staticruntime "On"                   -- /MT  (+ /MTd in Debug, via runtime)
    editandcontinue "Off"                -- Debug's /Zi, never /ZI
    incrementallink "Off"                -- LinkIncremental=false
    buildoptions { "/W1" }               -- WarningLevel=Level1
    defines {
        "WIN32", "_CRT_SECURE_NO_WARNINGS", "_CRT_NONSTDC_NO_DEPRECATE",
        "_WINSOCK_DEPRECATED_NO_WARNINGS",
    }
    includedirs { SRC.."/qcommon" }      -- qcommon on every project's -I
    libdirs { SRC.."/miles" }            -- mss32.lib for the #pragma comment(lib)
    targetdir (BUILD)                    -- exes: the game root, run in place
    objdir (BUILD.."/vs/%{prj.name}/%{cfg.buildcfg}")
    -- a DLL's import library and .exp stay with its objects: the engine loads
    -- the modules with LoadLibrary, nothing links against them
    implibdir (BUILD.."/vs/%{prj.name}/%{cfg.buildcfg}")

    filter "configurations:Debug"
        defines { "_DEBUG" }
        symbols "On"                     -- /Zi, a PDB beside each exe and DLL
        runtime "Debug"
        optimize "Off"
    filter "configurations:Release"
        defines { "NDEBUG" }
        symbols "Off"                    -- no debugging files in build/
        runtime "Release"
        optimize "Speed"                 -- /O2
        inlining "Explicit"              -- /Ob1: keep single-caller statics
        vectorextensions "IA32"          -- /arch:IA32: x87, not SSE
        -- /OPT:REF stated (as /DEBUG would turn it off).  NO identical-COMDAT folding:
        -- retail keeps byte-identical functions at distinct addresses (game's
        -- AddScore, nullsub_2, nullsub_3 and SP_misc_teleporter_dest are four
        -- separate `ret`s; every module has VectorCopy and Vector3Copy apart),
        -- and folding would make distinct function pointers compare equal.
        linkoptions { "/OPT:REF", "/OPT:NOICF" }
    -- Debug: the game modules define some __inline functions in more than one unit (SinCos and
    -- __fsqrt next to com_math.c's); unoptimised, newer compilers emit a full copy of each in every
    -- unit that has one, and the copies are the same code: the link keeps the first
    filter { "configurations:Debug", "kind:SharedLib" }
        linkoptions { "/FORCE:MULTIPLE" }
    filter {}

    -- The units that hold real C++ (classes with members, templates, operator
    -- overloads, try/catch, explicit constructor calls) compile as C++ (/TP),
    -- as tools/vc7/build.py's FILE_FLAGS do for the retail compiler.  The rest
    -- of that /TP list is C-compatible and stays /TC here.  Every name these
    -- units share with the C units keeps C linkage (extern "C" blocks).
    filter { "files:"..SRC.."/EffectsCore/FxMemMgr.cpp or "
                     ..SRC.."/pb/pbcl.cpp or "..SRC.."/pb/pbmd5.cpp or "..SRC.."/pb/pbsv.cpp or "
                     ..SRC.."/stringed/stringed_hooks.cpp or "..SRC.."/stringed/stringed_ingame.cpp or "
                     ..SRC.."/stringed/stringed_interface.cpp or "
                     ..SRC.."/script/scr_animtree.cpp or "
                     ..SRC.."/script/scr_compiler.cpp or "
                     ..SRC.."/script/scr_main.cpp or "
                     ..SRC.."/script/scr_memorytree.cpp or "
                     ..SRC.."/script/scr_opcode.cpp or "
                     ..SRC.."/script/scr_parser.cpp or "
                     ..SRC.."/script/scr_parsetree.cpp or "
                     ..SRC.."/script/scr_stringlist.cpp or "
                     ..SRC.."/script/scr_tempmemory.cpp or "
                     ..SRC.."/script/scr_variable.cpp or "
                     ..SRC.."/xanim/dobj.cpp or "
                     ..SRC.."/xanim/xanim.cpp or "
                     ..SRC.."/xanim/xmodel.cpp or "
                     ..SRC.."/script/scr_vm.cpp or "
                     ..SRC.."/EffectsCore/FxArchive.cpp or "..SRC.."/EffectsCore/FxPrimitives.cpp or "
                     ..SRC.."/EffectsCore/FxScheduler.cpp or "..SRC.."/EffectsCore/FxSystem.cpp or "
                     ..SRC.."/EffectsCore/FxTemplate.cpp or "..SRC.."/EffectsCore/FxUtil.cpp or "
                     ..SRC.."/EffectsCore/Fxexport.cpp or "..SRC.."/EffectsCore/GenericParser2.cpp or "
                     ..SRC.."/splines/*.cpp" }
        compileas "C++"
    filter {}

-- Load-bearing exe link flags.  Retail CoDMP.exe links /STACK:0x800000 and
-- predates ASLR and DEP (DllCharacteristics 0).  Not cosmetic: an 8 MB stack
-- cannot fit under the 0x00400000 image, so Windows places it ~0x021xxxxx, and
-- bit 25 of that address happens to be CONTENTS_BODY, which is the accident the
-- retail teammate-name crosshair trace passes on.  A 1 MB ASLR'd stack breaks
-- it.  See tools/gen_sln.py for the full trace.
local function exeLinkFlags()
    linkoptions { "/STACK:8388608", "/DYNAMICBASE:NO", "/NXCOMPAT:NO" }
end

-- Retail module image settings.  Each retail DLL is linked at its own fixed
-- preferred base (game 0x20000000, cgame 0x30000000, ui 0x40000000) with
-- DllCharacteristics 0 (no ASLR, no NX).  Like the exe, the DLLs were built
-- with /GS (VC7 cookie XOR return address; e.g. game 0x200451DE is the check),
-- so the /GS default stays on.
local function dllImageFlags(base)
    linkoptions { "/BASE:"..base, "/DYNAMICBASE:NO", "/NXCOMPAT:NO" }
end

local WIN_LIBS = { "kernel32","user32","gdi32","advapi32","winmm",
                   "wsock32","ole32","shell32" }
local DLL_LIBS = { "kernel32","user32","gdi32" }

-- ============================ CodMP (client) ============================
project "CodMP"
    location (SRC.."/win32")
    kind "WindowedApp"                   -- /subsystem:windows, WinMainCRTStartup
    targetname "CodMP"
    files (moduleGlobs())
    removefiles {
        SRC.."/game_mp/**", SRC.."/cgame_mp/**", SRC.."/ui_mp/**",
        SRC.."/Debug/**", SRC.."/Release/**",
        SRC.."/libwww/**",                   -- its own static library below
    }
    removefiles (SP_ONLY)
    files { SRC.."/win32/cod.rc" }       -- app icon (cod.rc -> cod.ico)
    links (WIN_LIBS)
    links { "libwww" }                   -- qcommon/dl_main.c (HTTP/FTP downloads)
    exeLinkFlags()

-- ============================ CodSP (single player) ====================
-- Retail CoDSP.exe was linked with the same VC7 toolchain and settings as
-- CoDMP.exe; it shares every unit except the SP/MP pairs above.  Its own
-- client/ and server/ headers are what the shared units find; SINGLEPLAYER
-- selects the SP layouts of shared types (msg_t, netchan_t, ...).
project "CodSP"
    location (SRC.."/win32")
    kind "WindowedApp"
    targetname "CodSP"
    defines { "SINGLEPLAYER" }
    includedirs { SRC.."/client", SRC.."/server" }
    files (moduleGlobs())
    removefiles {
        SRC.."/game_mp/**", SRC.."/cgame_mp/**", SRC.."/ui_mp/**",
        SRC.."/Debug/**", SRC.."/Release/**",
        -- the exe's splines/ units replace the MP placeholders
        SRC.."/universal/splines/**",
        -- the single player module DLLs (game/g_public.h is included by path)
        SRC.."/ui/**", SRC.."/game/**", SRC.."/cgame/**",
        -- no CD key hash; win32/win_net.c compiles to nothing (retail CoDSP.exe imports no WSOCK32)
        SRC.."/stringed/stringed_unassigned.cpp",
        SRC.."/libwww/**",                   -- HTTP downloads (MP since 1.5)
        SRC.."/pb/**",                       -- PunkBuster (MP since 1.2)
        SRC.."/qcommon/dl_main.c",           -- MP downloads
        SRC.."/universal/win_desktop.c",     -- MP since 1.4
    }
    removefiles (MP_ONLY)
    files { SRC.."/win32/cod.rc" }
    links { "kernel32","user32","gdi32","advapi32","winmm","ole32","shell32" }
    exeLinkFlags()

-- ============================ game_mp_x86.dll ==========================
project "game_mp"
    location (SRC.."/game_mp")
    kind "SharedLib"
    defines { "GAMEDLL" }
    targetname "game_mp_x86"
    targetprefix ""
    targetdir (BUILD.."/main")           -- fs_game=main loads the DLLs from here
    files { SRC.."/game_mp/**.c", SRC.."/game_mp/**.h" }
    files (UNIVERSAL)
    linkoptions { defOpt("game_mp/game_mp.def") }
    dllImageFlags("0x20000000")
    links (DLL_LIBS)

-- ========================== cgame_mp_x86.dll ==========================
project "cgame_mp"
    location (SRC.."/cgame_mp")
    kind "SharedLib"
    targetname "cgame_mp_x86"
    targetprefix ""
    targetdir (BUILD.."/main")
    defines { "CGAMEDLL" }
    includedirs { SRC.."/cgame_mp", SRC.."/game_mp" }
    files { SRC.."/cgame_mp/**.c", SRC.."/cgame_mp/**.h" }
    files (UNIVERSAL)
    files (CGAME_BG)
    -- ui_mp/ is NOT taken whole (a second vmMain/dllEntry would break the link);
    -- cgame links ui_shared only, exactly what the manifest puts in its image.
    files { SRC.."/ui_mp/ui_shared_mp.c", SRC.."/ui_mp/ui_shared.h" }
    linkoptions { defOpt("cgame_mp/cgame_mp.def") }
    dllImageFlags("0x30000000")
    links (DLL_LIBS)

-- =========================== ui_mp_x86.dll ============================
project "ui_mp"
    location (SRC.."/ui_mp")
    kind "SharedLib"
    targetname "ui_mp_x86"
    targetprefix ""
    targetdir (BUILD.."/main")
    defines { "UIDLL" }
    includedirs { SRC.."/ui_mp" }
    files { SRC.."/ui_mp/**.c", SRC.."/ui_mp/**.h" }
    files (UNIVERSAL)
    linkoptions { defOpt("ui_mp/ui_mp.def") }
    dllImageFlags("0x40000000")
    links (DLL_LIBS)

-- ============================ uix86.dll (single player) ===============
-- The SP ui: SINGLEPLAYER layouts, the SP menus and syscalls.  Unlike ui_mp
-- it was built with the default inlining (/Ob2).
project "ui"
    location (SRC.."/ui")
    kind "SharedLib"
    targetname "uix86"
    targetprefix ""
    targetdir (BUILD)                    -- the game root, next to CodSP.exe
    defines { "UIDLL", "SINGLEPLAYER" }
    includedirs { SRC.."/ui" }
    files { SRC.."/ui/**.c", SRC.."/ui/**.h" }
    files (UNIVERSAL)
    removefiles { SRC.."/universal/win_desktop.c" }   -- MP since 1.4
    linkoptions { defOpt("ui/ui.def") }
    dllImageFlags("0x40000000")
    links (DLL_LIBS)
    filter "configurations:Release"
        inlining "Auto"
    filter {}

-- ============================ cgamex86.dll (single player) ============
-- The SP cgame: the MP cgame adapted to the SP layouts, with the SP bg units
-- from game/ and the SP ui_shared (built /Ob1 here, as in the MP cgame).
local CGAME_SP_BG = {
    SRC.."/game/bg_actor.c", SRC.."/game/bg_misc.c", SRC.."/game/bg_misc_items.c",
    SRC.."/game/bg_pmove.c", SRC.."/game/bg_slidemove.c", SRC.."/game/bg_weapon.c",
    SRC.."/game/bg_public.h", SRC.."/game/bg_local.h",
}
project "cgame"
    location (SRC.."/cgame")
    kind "SharedLib"
    targetname "cgamex86"
    targetprefix ""
    targetdir (BUILD)                    -- the game root, next to CodSP.exe
    defines { "CGAMEDLL", "SINGLEPLAYER" }
    includedirs { SRC.."/cgame", SRC.."/game" }
    files { SRC.."/cgame/**.c", SRC.."/cgame/**.h" }
    files (UNIVERSAL)
    removefiles { SRC.."/universal/win_desktop.c" }   -- MP since 1.4
    files (CGAME_SP_BG)
    files { SRC.."/ui/ui_shared.c", SRC.."/ui/ui_shared.h" }
    linkoptions { defOpt("cgame/cgame.def") }
    dllImageFlags("0x30000000")
    links (DLL_LIBS)
    filter "configurations:Release"
        inlining "Auto"
    filter { "configurations:Release", "files:"..SRC.."/ui/ui_shared.c" }
        inlining "Explicit"
    filter {}

-- ============================ gamex86.dll (single player) =============
-- The SP game, compiled entirely as C++ (retail's Rich header lists only
-- LTCG C++ objects) and without exception handling; the bg_ units it shares
-- with the SP cgame stay valid C.
project "game"
    location (SRC.."/game")
    kind "SharedLib"
    targetname "gamex86"
    targetprefix ""
    targetdir (BUILD)                    -- the game root, next to CodSP.exe
    defines { "GAMEDLL", "SINGLEPLAYER" }
    includedirs { SRC.."/game" }
    compileas "C++"
    files { SRC.."/game/**.c", SRC.."/game/**.cpp", SRC.."/game/**.h" }
    files (UNIVERSAL)
    removefiles { SRC.."/universal/win_desktop.c" }   -- MP since 1.4
    linkoptions { defOpt("game/game.def") }
    dllImageFlags("0x20000000")
    links (DLL_LIBS)
    filter "configurations:Release"
        inlining "Auto"
    filter {}
-- ============================ libwww (static) ===========================
-- W3C libwww 5.4.0 (src/libwww, W3C licence: src/libwww/COPYRIGHT.html), the
-- HTTP/FTP library behind CodMP's downloads (qcommon/dl_main.c).  Retail links
-- it as a static library of plain C objects: no whole-program optimisation,
-- so its code stays outside LTCG.  It is the distribution's Win32 build:
-- _WINDOWS with asynchronous sockets (WSAAsyncSelect), no DLL exports.
project "libwww"
    location (SRC.."/libwww")
    kind "StaticLib"
    targetname "libwww"
    targetdir (BUILD.."/vs/lib")
    defines { "_WINDOWS", "WWW_WIN_ASYNC" }
    includedirs { SRC.."/libwww/modules/md5" }   -- HTDigest.h's md5.h
    files {
        SRC.."/libwww/Library/src/*.c", SRC.."/libwww/Library/src/*.h",
        SRC.."/libwww/Library/src/windows/config.h",
        SRC.."/libwww/modules/md5/md5.c", SRC.."/libwww/modules/md5/md5.h",
    }
    -- HTInet.c uses the old CRT's timezone and daylight globals; newer CRTs only have _timezone and
    -- _daylight (the retail-compiler build reads no per-file settings)
    filter ("files:"..SRC.."/libwww/Library/src/HTInet.c")
        defines { "timezone=_timezone", "daylight=_daylight" }
    filter {}

-- Visual Studio opens a solution in the first configuration its .sln lists, and premake
-- writes them in alphabetical order: Release first.
require("vstudio")
premake.override(premake.vstudio.sln2005, "configurationPlatforms", function(base, wks)
    local text = premake.capture(function() base(wks) end)
    premake.eol("\r\n")                  -- the capture leaves premake's line ending reset
    local section
    for line in (text .. "\n"):gmatch("(.-)\r?\n") do
        if line:find("GlobalSection%(SolutionConfigurationPlatforms%)") then
            section = {}
            premake.outln(line)
        elseif section and line:find("EndGlobalSection") then
            table.sort(section, function(a, b)
                local ra, rb = a:find("Release|", 1, true) ~= nil, b:find("Release|", 1, true) ~= nil
                if ra ~= rb then return ra end
                return a < b
            end)
            for _, s in ipairs(section) do premake.outln(s) end
            section = nil
            premake.outln(line)
        elseif section then
            table.insert(section, line)
        elseif line ~= "" then
            premake.outln(line)
        end
    end
end)
