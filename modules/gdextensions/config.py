import SCons


def can_build(env, platform):
    return True


def configure(env):
    from SCons.Script import Variables, ListVariable, BoolVariable, Help, Exit

    # all submodules available in the extensions
    modules = [
        # media formats and visual components
        "media",
        "visual",
        # low-level extensions
        "benchmark",
        "breakpad",
        "consoleaddons",
        "cpufeatures",
        "debugdraw",
        "flashdb",
        "hwinfo",
        "runtimeprofiler",
        "settings",
        "smooth",
        "spacemouse",
        "sqlite",
        "synthbenchmark",
        "threadpool",
        "unqlite",
        "yaml",
        # system components
        "fastnoise",
        "flexbuffers",
        "openclwrapper",
        "sfxr",
        "trackergen",
        "vgamepaddesign",
        # animation extensions
        "dragonbones",
        # navigation/ai extensions
        "detournav",
        "behaviornode",
        "behaviortree",
        "statemachine",
        "mazegen",
        "daedalus",
        "simpleai",
        "opensteer",
        "ccd",
        # environment components
        "environment",
        # physics and simulation extensions
        "liquidfun",
        "ropesim",
        "hydro",
        "msalibs",
        # network extensions
        "benet",
        "penet",
        "httpserver",
        "isotools",
        "keychains",
        # middleware extensions
        "nakama1",
        "discord",
        "playfab",
        "silentwolf",
        "komsoftgw",
        "epicservices",
        "qrcodetexture",
        "landiscovery",
        "multipeer",
        "iap",
        # rendering extensions
        "thorvg",
        "algfx",
        "canvasraster",
        "polyvector",
        "vaserenderer",
        "lsystem",
        "ldrdraw",
        "swrender",
        "swsurface",
        # mesh extensions
        "meshlod",
        "meshslicer",
        "scenemerge",
        "texturepacker",
        # components and wrappers
        "cyberelements",
        "flowed",
        "geomfonts",
        "symbolfonts",
        "opensymbols",
        "material_symbols",
        "lfx",
        "slugfont",
        "generator",
        "ggoxel",
        "fontengine3d",
        "gqmaps",
        "spinners",
        "tileengine",
        # ui and gui extensions
        "glitehtml",
        "turbobadger",
        "ofxdatgui",
        "anttweakbar",
        # particles extensions
        "bulletkit",
        "qurobullet",
        "timelinefx",
        "sparkparticles",
    ]
    opts = Variables()
    opts.Add(
        ListVariable(
            "gdext_enable_submodules",
            "Enable gdextensions submodules",
            "all" if env["tools"] else "none",
            modules,
        )
    )
    opts.Add(
        (
            "algui_theme",
            "al_gui themes linked into export templates: 'all' or one id (allegro, allegro12, mac6, mac9, retro95, "
            "retrodesktop, simpleui, atari_tos, cassette, classickit). Editor builds always link all.",
            "all",
        )
    )
    opts.Add(
        (
            "gdext_material_symbols_subset",
            "Path to a Material Symbols subset manifest. Required for non-tools "
            "builds when material_symbols is enabled — without it the module is "
            "disabled at build time. Tools builds ignore this option.",
            "",
        )
    )
    opts.Add(
        BoolVariable(
            "lfx_runtime",
            "Build lfx's runtime classes (LfxStyle, LfxPreset, LfxRenderer) into export templates. "
            "Editor builds always contain lfx (with its editor dock).",
            False,
        )
    )
    opts.Update(env)


def get_doc_path():
    return "doc_classes"


def get_doc_classes():
    return [
        "ErrorReporter",
        "AudioStreamSfxr",
        "FastNoiseLite",
        "Noise",
        "NoiseTexture",
        "KomsoftGw",
        "KomsoftGwNode",
        "AlBitmapGfx",
        "AlBitmapGfxNode",
        "GdAlBitmapGfx",
        "GdAlFont",
        "GdAlRleSprite",
        "AlGuiControl",
        "AlGuiScript",
        "GInAppStore",
        "GInAppProduct",
        "GInAppTransaction",
        "GdInAppStore",
        "GdInAppStoreInstance",
    ]
