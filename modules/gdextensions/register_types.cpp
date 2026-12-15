/**************************************************************************/
/*  register_types.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "register_types.h"
#include "modules/modules_enabled.gen.h"

#include "core/engine.h"
#include "core/io/resource_importer.h"

// Common resources begin.
#undef INCBIN_PREFIX
#define INCBIN_PREFIX
#define INCBIN_STYLE INCBIN_STYLE_SNAKE
#define INCBIN_SILENCE_BITCODE_WARNING
#include "misc/incbin.h"

INCBIN(vera_ttf, "resources/vera.ttf");
INCBIN(slate_ttf, "resources/slate.ttf");

#undef INCBIN_PREFIX
#undef INCBIN_STYLE
#undef INCBIN_SILENCE_BITCODE_WARNING
// Common resources end.

#ifdef TOOLS_ENABLED
#include "common/atlas_info_editor_plugin.h"
#include "editor/editor_node.h"
#include "editor/editor_plugin.h"
#endif

#include "common/atlas_info.h"
#include "common/gd_history_plot.h"
#include "common/gd_plotter_draw_node.h"
#include "common/resources_cache.h"
#include "common/resources_config.h"
#include "common/sr_graph.h"

#ifdef GDEXT_CORE_ENABLED
#include "core/area_prober.h"
#include "core/blitter.h"
#include "core/bs_input_event_key.h"
#include "core/byteswap.h"
#ifdef MODULE_MBEDTLS_ENABLED
#include "core/cripter.h"
#endif
#include "core/arrow_shape.h"
#include "core/dist_rand.h"
#include "core/error_reporter.h"
#include "core/godot_error_handler.h"
#include "core/input_helper.h"
#include "core/input_map_editor.h"
#include "core/input_storage.h"
#include "core/phantom.h"
#include "core/procedural_animation.h"
#include "core/procedural_animation_editor_plugin.h"
#include "core/raw_packer.h"
#include "core/resource_importer_json.h"
#include "core/stopwatch.h"
#include "core/tags.h"
#include "core/timer2.h"
#include "core/tween2.h"
#include "core/voronoi.h"
#endif // GDEXT_CORE_ENABLED

#ifdef TOOLS_ENABLED
#include "editor/editor_icon_preview.h"
#include "editor/explodomatica_plugin.h"
#include "editor/power_station_plugin.h"
#include "editor/rest_api_tester.h"
#include "editor/sprite_quick_offset_plugin.h"
#endif

#ifdef GDEXT_ALGFX_ENABLED
#include "algfx/albmp/albmp_bitmap_gfx.h"
#include "algfx/algui/algui_control.h"
#include "algfx/algui/algui_editor.h"
#include "algfx/algui/algui_script.h"
#endif

#ifdef GDEXT_ANTTWEAKBAR_ENABLED
#include "anttweakbar/tweak_bar.h"
#endif
#include "swsurface/gd_bitblit.h"

#include "bulletkit/register.h"

#ifdef GDEXT_QUROBULLET_ENABLED
#include "qurobullet/register.h"
#endif

#include "statemachine/state.h"
#include "statemachine/statemachine.h"

#ifdef GDEXT_MAZEGEN_ENABLED
#include "mazegen/gd_mazegen.h"
#endif

#ifdef GDEXT_GQMAPS_ENABLED
#include "gqmaps/gd_qmaps.h"
#endif

#ifdef GDEXT_BEHAVIORNODE_ENABLED
#include "behaviornode/behaviornode.h"
#include "behaviornode/linkerbnode.h"
#include "behaviornode/probabilitybnode.h"
#include "behaviornode/statusbnode.h"
#include "behaviornode/timebnode.h"
#endif

#ifdef GDEXT_BEHAVIORTREE_ENABLED
#include "behaviortree/bt_action_node.h"
#include "behaviortree/bt_composite_node.h"
#include "behaviortree/bt_custom_parallel_node.h"
#include "behaviortree/bt_decorator_node.h"
#include "behaviortree/bt_root_node.h"
#include "behaviortree/bt_string_names.h"
#endif

#include "debugdraw/debugdraw.h"

#ifdef GDEXT_DRAGONBONES_ENABLED
#include "dragonbones/register_types.h"
#endif

#ifdef GDEXT_PENET_ENABLED
#include "penet/register_types.h"
#endif

#ifdef GDEXT_LIQUIDFUN_ENABLED
#include "liquidfun/register_types.h"
#endif

#ifdef GDEXT_MSALIBS_ENABLED
#include "msalibs/register_types.h"
#endif

#include "landiscovery/lan.h"

#ifdef GDEXT_MULTIPEER_ENABLED
#include "multipeer/gd_multipeer.h"
#endif

#ifdef GDEXT_HTTPSERVER_ENABLED
#include "httpserver/gd_http_server.h"
#endif

#ifdef GDEXT_VNCSERVER_ENABLED
#include "vncserver/vnc_server.h"
#endif

#ifdef GDEXT_GENERATOR_ENABLED
#include "generator/gd_procedural_mesh.h"
#endif

#ifdef GDEXT_VISUAL_ENABLED
#include "visual/autotilemap.h"
#include "visual/bend_deform_2d.h"
#include "visual/bullet_manager.h"
#include "visual/cable_2d.h"
#include "visual/cable_2d_editor_plugin.h"
#include "visual/destructible_sprite.h"
#include "visual/explosion_particles.h"
#include "visual/figure_2d.h"
#include "visual/filo_cable.h"
#include "visual/foliage_2d_animation.h"
#include "visual/grid_rect.h"
#include "visual/line_builder_2d.h"
#include "visual/nixie_font.h"
#include "visual/pixel_spaceships.h"
#include "visual/round_progress.h"
#include "visual/sprite_mesh.h"
#include "visual/texture_panning.h"
#include "visual/thumb_wheel.h"
#include "visual/touch_button.h"
#include "visual/trail_2d.h"
#include "visual/widget_controls.h"
#endif // GDEXT_VISUAL_ENABLED

#include "ropesim/rope_server.h"

#include "vgamepaddesign/vgamepad_design.h"

#include "environment/proc_rocks/proc_rocks.h"
#ifdef TOOLS_ENABLED
#include "editor/proc_rocks_editor_plugin.h"
#endif
#include "environment/spherical_waves/spherical_waves.h"
#include "environment/spider_anim/spider.h"
#include "environment/spider_anim/stage.h"
#include "environment/starfield/starfield_2d.h"
#include "environment/tree_2d/tree_2d.h"
#include "environment/tree_3d/gd_proctree.h"
#include "environment/vegetation_instance/vegetation_instance.h"
#include "environment/water_2d/gd_water_2d.h"
#include "environment/water_splash/gd_water_splash.h"
#include "environment/waterfall/gd_waterfall.h"

#ifdef GDEXT_HYDRO_ENABLED
#include "hydro/register.h"
#endif

#ifdef GDEXT_CONSOLEADDONS_ENABLED
#include "consoleaddons/console_hw.h"
#endif

#ifdef GDEXT_HWINFO_ENABLED
#include "hwinfo/gd_hwinfo.h"
#endif

#ifdef GDEXT_CPUFEATURES_ENABLED
#include "cpufeatures/gd_cpu_features.h"
#endif

#ifdef GDEXT_ISOTOOLS_ENABLED
#include "isotools/iso_kinematic_body.h"
#include "isotools/iso_object.h"
#include "isotools/iso_physics.h"
#include "isotools/iso_rigid_body.h"
#include "isotools/iso_static_body.h"
#include "isotools/iso_world.h"
#endif

#ifdef GDEXT_KEYCHAINS_ENABLED
#include "keychains/keychain.h"
#endif

#ifdef GDEXT_LANDISCOVERY_ENABLED
#include "landiscovery/lan.h"
#endif

#ifdef GDEXT_MEDIA_FLAC_ENABLED
#include "media/flac/audio_stream_flac.h"
#ifdef TOOLS_ENABLED
#include "media/flac/resource_importer_flac.h"
#endif
#endif
#ifdef GDEXT_MEDIA_GIFEXPORTER_ENABLED
#include "media/gifexporter/gifexporter.h"
#endif
#ifdef GDEXT_MEDIA_SMACKVIDEO_ENABLED
#include "media/smackvideo/gd_smackvideo.h"
#endif
#ifdef GDEXT_MEDIA_FFMPEG_ENABLED
#include "media/ffmpeg/gd_videodecoder.h"
#endif
#ifdef GDEXT_MEDIA_BMFIMPORTER_ENABLED
#include "media/bmfimporter/bmf_bitmap_font.h"
#endif

#ifdef GDEXT_GGOXEL_ENABLED
#include "ggoxel/gd_goxel.h"
#endif

#ifdef GDEXT_TILEENGINE_ENABLED
#include "tilengine/gd_tilengine.h"
#endif

#ifdef GDEXT_BREAKPAD_ENABLED
#include "breakpad/gd_breakpad.h"
#endif

#ifdef GDEXT_SYNTHBENCHMARK_ENABLED
#include "synthbenchmark/synth_benchmark.h"
#endif

#ifdef GDEXT_RUNTIMEPROFILER_ENABLED
#include "runtimeprofiler/runtime_profiler.h"
#include "runtimeprofiler/runtime_profiler_overlay.h"
#endif

#ifdef GDEXT_BENCHMARK_ENABLED
#include "benchmark/benchmark.h"
#endif

#include "settings/settings.h"

#ifdef GDEXT_FLASHDB_ENABLED
#include "flashdb/gd_flashdb.h"
#endif
#ifdef GDEXT_OPENSTEER_ENABLED
#include "opensteer/gd_opensteer.h"
#endif
#ifdef GDEXT_OPENSYMBOLS_ENABLED
#include "opensymbols/opensymbols.h"
#endif
#ifdef GDEXT_MATERIAL_SYMBOLS_ENABLED
#include "material_symbols/material_symbols.h"
#ifdef TOOLS_ENABLED
#include "material_symbols/material_symbols_browser.h"
#include "material_symbols/material_symbols_renderer.h"
#endif
#endif
#ifdef GDEXT_SIMPLEAI_ENABLED
#include "simpleai/gd_simple_ai.h"
#endif
#ifdef GDEXT_SLUGFONT_ENABLED
#include "slugfont/gd_slug.h"
#endif
#ifdef GDEXT_SQLITE_ENABLED
#include "sqlite/gd_sqlite.h"
#endif
#ifdef GDEXT_UNQLITE_ENABLED
#include "unqlite/gd_unqlite.h"
#endif

#include "smooth/smooth.h"
#include "smooth/smooth_2d.h"

#ifdef GDEXT_BENET_ENABLED
#include "benet/enet_node.h"
#include "benet/enet_packet_peer.h"
#endif

#include "sfxr/gdsfxr.h"

#ifdef GDEXT_TRACKERGEN_ENABLED
#include "trackergen/audio_stream_tracker.h"
#include "trackergen/trackergen_chords.h"
#include "trackergen/trackergen_instrument.h"
#include "trackergen/trackergen_kit.h"
#include "trackergen/trackergen_pattern.h"
#include "trackergen/trackergen_song.h"
#include "trackergen/trackergen_studio_plugin.h"
#endif

#include "threadpool/thread_pool.h"
#include "threadpool/thread_pool_execute_job.h"
#include "threadpool/thread_pool_job.h"

#include "fastnoise/fast_noise.h"
#include "noise/noise.h"

#include "geomfonts//gd_geomfonts.h"
#include "geomfonts/geom_font_2d.h"

#ifdef GDEXT_FONTENGINE3D_ENABLED
#include "fontengine3d/font_engine_3d.h"
#endif

#ifdef GDEXT_GLITEHTML_ENABLED
#include "glitehtml/gd_lite_html.h"
#endif
#include "symbolfonts/gdsymfonts.h"

#ifdef GDEXT_IAP_ENABLED
#include "iap/gd_iap.h"
#endif

#ifdef GDEXT_QRCODETEXTURE_ENABLED
#include "qrcodetexture/qrcodetexture.h"
#endif

#ifdef GDEXT_CANVASRASTER_ENABLED
#include "canvasraster/canvas_raster.h"
#endif

#ifdef GDEXT_SWRENDER_ENABLED
#include "swrender/gd_softrender.h"
#include "swrender/gd_softrender_display.h"
#endif

#ifdef GDEXT_CCD_ENABLED
#include "ccd/gd_ccd.h"
#endif

#ifdef GDEXT_DETOURNAV_ENABLED
#include "detournav/register.h"
#endif

#ifdef GDEXT_SPINNERS_ENABLED
#include "spinners/gdimspinner.h"
#endif

#ifdef GDEXT_CYBERELEMENTS_ENABLED
#include "cyberelements/cyberelements.h"
#endif

#ifdef GDEXT_POLYVECTOR_ENABLED
#include "polyvector/polyvector.h"
#include "polyvector/resource_importer_swf.h"

static Ref<ResourceLoaderJSONVector> resource_loader_jsonvector;
#endif

#ifdef GDEXT_THORVG_ENABLED
#include "thorvg/image_loader_thor_svg.h"
#include "thorvg/svg_texture.h"
#include <thorvg.h>

static ImageLoaderThorSVG *image_loader_thor_svg = nullptr;
#endif

#ifdef GDEXT_MESHLOD_ENABLED
#include "meshlod/optimize.h"
#endif

#ifdef GDEXT_MESHSLICER_ENABLED
#include "meshslicer/slicer.h"
#endif

#ifdef GDEXT_SCENEMERGE_ENABLED
#include "scenemerge/merge.h"
#endif

#ifdef GDEXT_TEXTUREPACKER_ENABLED
#include "texturepacker/packer_image_resource.h"
#include "texturepacker/texture_layer_merger.h"
#include "texturepacker/texture_merger.h"
#include "texturepacker/texture_packer.h"
#ifdef TOOLS_ENABLED
#include "texturepacker/editor_plugin_packer_image_resource.h"
#endif
#endif

#ifdef GDEXT_SILENTWOLF_ENABLED
#include "silentwolf/silent_wolf.h"
#endif

#ifdef GDEXT_NAKAMA1_ENABLED
#include "nakama1/gd_nakama1.h"
#endif

#ifdef GDEXT_KOMSOFTGW_ENABLED
#include "komsoftgw/gd_komsoftgw.h"
#endif

#ifdef GDEXT_EPICSERVICES_ENABLED
#include "epicservices/epic_active_session.h"
#include "epicservices/epic_continuance_token.h"
#include "epicservices/epic_file_transfer_request.h"
#include "epicservices/epic_lobby_details.h"
#include "epicservices/epic_lobby_modification.h"
#include "epicservices/epic_lobby_search.h"
#include "epicservices/epic_presence_modification.h"
#include "epicservices/epic_session_details.h"
#include "epicservices/epic_session_modification.h"
#include "epicservices/epic_session_search.h"
#include "epicservices/gd_epic_services.h"
#endif

#ifdef GDEXT_DISCORD_ENABLED
#include "discord/gd_discord.h"
#endif

#ifdef GDEXT_PARSEPLATFORM_ENABLED
#include "parseplatform/gd_parse_platform.h"
#endif

#ifdef GDEXT_FLEXBUFFERS_ENABLED
#include "flexbuffers/resource_importer_flexbuffer.h"
#endif

#ifdef GDEXT_SPACEMOUSE_ENABLED
#include "spacemouse/spacemouse.h"
#endif

#ifdef GDEXT_LDRDRAW_ENABLED
#include "ldrdraw/gd_ldr.h"
static Ref<ResourceFormatLoaderLDR> resource_loader_ldr;
#endif

#ifdef GDEXT_LFX_ENABLED
#include "lfx/lfx_godot.h"
#include "lfx/lfx_preset.h"
#include "lfx/lfx_renderer.h"
#include "lfx/lfx_style.h"
static Ref<ResourceFormatLoaderLfxStyle> lfx_style_loader;
static Ref<ResourceFormatLoaderLfxPreset> lfx_preset_loader;
#ifdef TOOLS_ENABLED
#include "lfx/editor/lfx_editor_plugin.h"
static Ref<ResourceFormatSaverLfxStyle> lfx_style_saver;
static Ref<ResourceFormatSaverLfxPreset> lfx_preset_saver;
#endif
#endif

#ifdef TOOLS_ENABLED
static void editor_init_callback() {
	Engine::get_singleton()->add_singleton(Engine::Singleton("GodotErrorHandler", memnew(GodotErrorHandler)));
	EditorNode *editor = EditorNode::get_singleton();
	ERR_FAIL_NULL(editor);

#ifdef GDEXT_HTTPSERVER_ENABLED
	if (GdHttpServer::get_singleton() && GLOBAL_GET("network/http_server/autostart") &&
			!OS::get_singleton()->is_no_window_mode_enabled()) {
		print_verbose("Auto-start http server on default port " + itos(GLOBAL_GET("network/http_server/port")));
		GdHttpServer::get_singleton()->start();
	}
#endif
#ifdef GDEXT_VNCSERVER_ENABLED
	if (VNCServer::get_singleton() && GLOBAL_GET("network/vnc_server/autostart") &&
			!OS::get_singleton()->is_no_window_mode_enabled()) {
		print_verbose("Auto-start VNC server on port " + itos(GLOBAL_GET("network/vnc_server/port")));
		VNCServer::get_singleton()->start();
	}
#endif

#ifdef GDEXT_POLYVECTOR_ENABLED
	if (Engine::get_singleton()->is_editor_hint()) {
		Ref<ResourceImporterSWF> swfdata;
		swfdata.instance();
		ResourceFormatImporter::get_singleton()->add_importer(swfdata);
	}
#endif

#ifdef GDEXT_VISUAL_ENABLED
	editor->add_editor_plugin(memnew(Cable2DEditorPlugin(editor))); /* Cable2D */
	editor->add_editor_plugin(memnew(SpriteMeshEditorPlugin(editor))); /* SpriteMesh */
	editor->add_editor_plugin(memnew(SpriteMeshLightEditorPlugin(editor))); /* SpriteMeshLight */
#endif

	editor->add_editor_plugin(memnew(ProceduralAnimationEditorPlugin(editor))); /* ProceduralAnimation */

#ifdef GDEXT_SFXR_ENABLED
	editor->add_editor_plugin(memnew(SfxrEditorPlugin(editor)));
#endif
#ifdef GDEXT_TRACKERGEN_ENABLED
	editor->add_editor_plugin(memnew(TrackerStudioEditorPlugin(editor)));
#endif
#ifdef GDEXT_ENVIRONMENT_PROC_ROCKS_ENABLED
	editor->add_editor_plugin(memnew(ProcRockEditorPlugin(editor)));
#endif
	ClassDB::register_class<RestApiTesterDock>();
	editor->add_editor_plugin(memnew(RestApiTesterPlugin(editor)));
#ifdef GDEXT_MATERIAL_SYMBOLS_ENABLED
	editor->add_editor_plugin(memnew(MaterialSymbolsBrowserPlugin(editor)));
#endif
#ifdef GDEXT_LFX_ENABLED
	editor->add_editor_plugin(memnew(LfxEditorPlugin(editor)));
#endif
#ifdef GDEXT_MESHLOD_ENABLED
	editor->add_editor_plugin(memnew(MeshOptimizePlugin(editor)));
#endif
#ifdef GDEXT_SCENEMERGE_ENABLED
	editor->add_editor_plugin(memnew(SceneMergePlugin(editor)));
#endif
#ifdef GDEXT_TEXTUREPACKER_ENABLED
	editor->add_editor_plugin(memnew(EditorPluginPackerImageResource(editor)));
#endif
	editor->add_editor_plugin(memnew(ExplodomaticaEditorPlugin(editor)));
	editor->add_editor_plugin(memnew(PowerStationEditorPlugin(editor)));
	editor->add_editor_plugin(memnew(EditorIconPreview(editor)));
	editor->add_editor_plugin(memnew(SpriteQuickOffsetPlugin(editor)));
#ifdef GDEXT_ALGFX_ENABLED
	editor->add_editor_plugin(memnew(AlGuiEditorPlugin(editor)));
#endif
	editor->add_editor_plugin(memnew(AtlasInfoEditorPlugin(editor)));
}
#endif // TOOLS_ENABLED

#ifdef GDEXT_THREADPOOL_ENABLED
static ThreadPool *thread_pool = nullptr;
#endif

void register_gdextensions_types() {
#ifdef TOOLS_ENABLED
	EditorNode::add_init_callback(editor_init_callback);
#endif

	Engine::get_singleton()->add_singleton(Engine::Singleton("ResCache", memnew(ResCache)));
	Engine::get_singleton()->add_singleton(Engine::Singleton("Resources", memnew(Resources)));
	ClassDB::register_class<SRGraph>();
	ClassDB::register_class<GdHistoryPlot>();
	ClassDB::register_class<GdPlotterDraw>();
	ClassDB::register_class<AtlasInfo>();
	ClassDB::register_class<AtlasInfoTexture>();
#ifdef GDEXT_BULLETKIT_ENABLED
	register_bulletkit();
#endif
#ifdef GDEXT_QUROBULLET_ENABLED
	register_qurobullet();
#endif
#ifdef GDEXT_ALGFX_ENABLED
	ClassDB::register_class<GdAlFont>();
	ClassDB::register_class<GdAlRleSprite>();
	ClassDB::register_class<GdAlBitmapGfx>();
	ClassDB::register_class<AlBitmapGfxNode>();
	ClassDB::register_class<AlBitmapGfx>();
	Engine::get_singleton()->add_singleton(Engine::Singleton("AlBitmapGfx", memnew(AlBitmapGfx)));
	ClassDB::register_class<AlGuiScript>();
	ClassDB::register_class<AlGuiControl>();
#ifdef TOOLS_ENABLED
	if (Engine::get_singleton()->is_editor_hint()) {
		Ref<ResourceImporterAlGuiScript> algui_import;
		algui_import.instance();
		ResourceFormatImporter::get_singleton()->add_importer(algui_import);
	}
#endif
#endif
#ifdef GDEXT_ANTTWEAKBAR_ENABLED
	ClassDB::register_class<TweakBar>();
#endif
#ifdef GDEXT_BLITTER_ENABLED
	ClassDB::register_virtual_class<BlitSurface>();
	Engine::get_singleton()->add_singleton(Engine::Singleton("BitBlit", memnew(BitBlit)));
#endif
#ifdef GDEXT_BEHAVIORNODE_ENABLED
	ClassDB::register_class<BehaviorNode>();
	ClassDB::register_class<TimerBNode>();
	ClassDB::register_class<ProbabilityBNode>();
	ClassDB::register_class<LinkerBNode>();
	ClassDB::register_class<StatusBNode>();
#endif
#ifdef GDEXT_BEHAVIORTREE_ENABLED
	BTStringNames::create();
	ClassDB::register_class<BTRootNode>();
	ClassDB::register_class<BTActionNode>();
	ClassDB::register_class<BTDecoratorNode>();
	ClassDB::register_class<BTSequenceNode>();
	ClassDB::register_class<BTSelectorNode>();
	ClassDB::register_class<BTParallelNode>();
	ClassDB::register_class<BTCustomParallelNode>();
#endif
#ifdef GDEXT_CORE_ENABLED
	ClassDB::register_class<Arrow2D>();
	ClassDB::register_class<AreaProber>();
	ClassDB::register_class<BSInputEventKey>();
	ClassDB::register_class<Byteswap>();
#ifdef MODULE_MBEDTLS_ENABLED
	ClassDB::register_class<Cripter>();
#endif
#ifdef TOOLS_ENABLED
	ClassDB::register_class<ErrorReporter>();
#endif
#ifndef ADVANCED_GUI_DISABLED
	ClassDB::register_class<InputMapEditor>();
#endif
	ClassDB::register_class<InputHelper>();
	ClassDB::register_class<InputStorage>();
	ClassDB::register_class<InputStorageNode>();
	ClassDB::register_class<IntNormal>();
	ClassDB::register_class<JSONData>();
#ifdef TOOLS_ENABLED
	Ref<ResourceImporterJSON> json_data = memnew(ResourceImporterJSON);
	ResourceFormatImporter::get_singleton()->add_importer(json_data);
#endif
	ClassDB::register_class<Phantom>();
	ClassDB::register_class<ProceduralAnimation>();
	ClassDB::register_virtual_class<RawPacker>();
	ClassDB::register_class<RealNormal>();
	ClassDB::register_class<Timer2>();
	ClassDB::register_class<TimerObject>();
	ClassDB::register_class<Tween2>();
	ClassDB::register_class<TweenAction>();
	ClassDB::register_class<Voronoi>();
	ClassDB::register_class<VoronoiDiagram>();
	ClassDB::register_class<VoronoiSite>();
	ClassDB::register_class<VoronoiEdge>();
#endif // GDEXT_CORE_ENABLED
#ifdef GDEXT_VISUAL_ENABLED
	ClassDB::register_class<LineBuilder2D>();
	ClassDB::register_class<RoundProgress>();
	ClassDB::register_class<GridRect>();
	ClassDB::register_class<TrailPoint2D>();
	ClassDB::register_class<TrailLine2D>();
#endif // GDEXT_VISUAL_ENABLED
#ifdef GDEXT_THREADPOOL_ENABLED
	ClassDB::register_class<ThreadPoolJob>();
	ClassDB::register_class<ThreadPoolExecuteJob>();

	thread_pool = memnew(ThreadPool);
	ClassDB::register_class<ThreadPool>();
	Engine::get_singleton()->add_singleton(Engine::Singleton("ThreadPool", ThreadPool::get_singleton()));
#endif
#ifdef GDEXT_STATEMACHINE_ENABLED
	ClassDB::register_class<StateMachine>();
	ClassDB::register_class<State>();
#endif
#ifdef GDEXT_MAZEGEN_ENABLED
	ClassDB::register_class<GdMazeGenerator>();
#endif
#ifdef GDEXT_GQMAPS_ENABLED
	ClassDB::register_class<GdQMaps>();
#endif
#ifdef GDEXT_LANADVERTISER_ENABLED
	ClassDB::register_class<LanAdvertiser>();
	ClassDB::register_class<LanListener>();
	ClassDB::register_class<LanPlayer>();
#endif
#ifdef GDEXT_MULTIPEER_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("GdMultiPeer", memnew(GdMultiPeer)));
#endif
#ifdef GDEXT_HTTPSERVER_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("GdHttpServer", memnew(GdHttpServer)));
#endif
#ifdef GDEXT_VNCSERVER_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("VNCServer", memnew(VNCServer)));
#endif
#ifdef GDEXT_CORE_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("Timer2", memnew(Timer2)));
	Engine::get_singleton()->add_singleton(Engine::Singleton("Tween2", memnew(Tween2)));
	Engine::get_singleton()->add_singleton(Engine::Singleton("InputStorage", memnew(InputStorage)));
	Engine::get_singleton()->add_singleton(Engine::Singleton("InputHelper", memnew(InputHelper)));
	Engine::get_singleton()->add_singleton(Engine::Singleton("Tags", memnew(Tags)));
	Engine::get_singleton()->add_singleton(Engine::Singleton("Blitter", memnew(Blitter)));
#endif // GDEXT_CORE_ENABLED
#ifdef GDEXT_SETTINGS_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("Settings", memnew(Settings)));
#endif
#ifdef GDEXT_CONSOLEADDONS_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("ConsoleHw", memnew(ConsoleHw)));
#endif
#ifdef GDEXT_FLASHDB_ENABLED
	ClassDB::register_class<FlashKVDB>();
	ClassDB::register_class<FlashTSDB>();
#endif
#ifdef GDEXT_OPENSTEER_ENABLED
	ClassDB::register_class<GdOpenSteerVehicle>();
	ClassDB::register_class<GdOpenSteerWorld>();
	ClassDB::register_class<GdOpenSteerPathway>();
#endif
#ifdef GDEXT_SIMPLEAI_ENABLED
	ClassDB::register_class<SimpleAICharacter>();
	ClassDB::register_class<SimpleAIBehaviorTree>();
	ClassDB::register_class<SimpleAITreeNode>();
	ClassDB::register_class<SimpleAITask>();
	ClassDB::register_class<SimpleAICondition>();
	ClassDB::register_class<SimpleAIAggroMgr>();
	ClassDB::register_class<SimpleAIZone>();
	ClassDB::register_class<SimpleAIGroupMgr>();
	ClassDB::register_class<SimpleAIFilter>();
	ClassDB::register_class<SimpleAISteering>();
#endif
#ifdef GDEXT_SLUGFONT_ENABLED
	ClassDB::register_class<SlugFont>();
	ClassDB::register_class<SlugMaterial>();
	ClassDB::register_class<SlugLabel>();
#endif
#ifdef GDEXT_SQLITE_ENABLED
	ClassDB::register_class<SQLite>();
#endif
#ifdef GDEXT_UNQLITE_ENABLED
	ClassDB::register_class<UNQLite>();
#endif
#ifdef GDEXT_DEBUGDRAW_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("DebugDraw", memnew(DebugDraw)));
#endif
#ifdef GDEXT_DRAGONBONES_ENABLED
	register_dragonbones_types();
#endif
#ifdef GDEXT_PENET_ENABLED
	register_penet_types();
#endif
#ifdef GDEXT_LIQUIDFUN_ENABLED
	register_liquidfun_types();
#endif
#ifdef GDEXT_MSALIBS_ENABLED
	register_msalibs_types();
#endif
#ifdef GDEXT_IAP_ENABLED
	register_iap_platform();
#endif // GDEXT_IAP_ENABLED
#ifdef GDEXT_SFXR_ENABLED
	ClassDB::register_class<AudioStreamSfxr>();
	ClassDB::register_class<AudioStreamPlaybackSfxr>();
#ifdef TOOLS_ENABLED
	Ref<ResourceImporterSfxr> sfx_data = memnew(ResourceImporterSfxr);
	ResourceFormatImporter::get_singleton()->add_importer(sfx_data);
#endif
#endif // GDEXT_SFXR_ENABLED

#ifdef GDEXT_TRACKERGEN_ENABLED
	ClassDB::register_class<TrackerInstrument>();
	ClassDB::register_class<TrackerKit>();
	ClassDB::register_class<ChordProgression>();
	ClassDB::register_class<TrackerPattern>();
	ClassDB::register_class<TrackerSong>();
	ClassDB::register_class<AudioStreamTracker>();
	ClassDB::register_class<AudioStreamPlaybackTracker>();
#endif // GDEXT_TRACKERGEN_ENABLED

#ifdef GDEXT_GEOMFONTS_ENABLED
	ClassDB::register_class<GdGeomFonts>();
	ClassDB::register_class<GeomFont2D>();
#endif

#ifdef GDEXT_FONTENGINE3D_ENABLED
	ClassDB::register_class<FontEngine3D>();
	ClassDB::register_class<Font3DLabel>();
#endif

#ifdef GDEXT_GLITEHTML_ENABLED
	ClassDB::register_class<GodotLiteHTML>();
#endif

#ifdef GDEXT_SYMBOLFONTS_ENABLED
	ClassDB::register_class<GdSymbolFonts>();
#endif

#ifdef GDEXT_GENERATOR_ENABLED
	ClassDB::register_class<ProceduralMesh>();
#endif

#ifdef GDEXT_FASTNOISE_ENABLED
	ClassDB::register_class<FastNoise>();
#endif

#ifdef GDEXT_NOISE_ENABLED
	ClassDB::register_class<NoiseTexture>;
	ClassDB::register_virtual_class<Noise>;
	ClassDB::register_class<FastNoiseLite>;
#endif

#ifdef GDEXT_HYDRO_ENABLED
	register_hydro();
#endif

#ifdef GDEXT_VISUAL_ENABLED
	ClassDB::register_class<Autotilemap>();
	ClassDB::register_class<BulletManagerBulletType>();
	ClassDB::register_class<BulletManager>();
	ClassDB::register_class<Cable2D>();
	ClassDB::register_class<DestructibleSprite>();
	ClassDB::register_class<ElasticSimulation>();
	ClassDB::register_class<ElasticSprite>();
	ClassDB::register_class<ElasticMeshInstance2D>();
	ClassDB::register_class<FakeExplosionParticles2D>();
	ClassDB::register_class<Figure2D>();
	ClassDB::register_class<FoliageMesh2D>();
	ClassDB::register_class<FoliagePath2D>();
	ClassDB::register_class<FoliageAnimation2D>();
	ClassDB::register_class<NixieFont>();
	ClassDB::register_class<PixelSpaceshipsOptions>();
	ClassDB::register_class<PixelSpaceshipsMask>();
	ClassDB::register_class<PixelSpaceships>();
	ClassDB::register_class<SimulationController2D>();
	ClassDB::register_class<SimulationControllerInstance2D>();
	ClassDB::register_class<SphericalWaves>();
	ClassDB::register_class<SpriteMesh>();
	ClassDB::register_class<SpriteMeshLight>();
	ClassDB::register_class<TouchButton>();
	ClassDB::register_class<TexturePanning>();
	ClassDB::register_class<ThumbWheelH>();
	ClassDB::register_class<ThumbWheelV>();
	ClassDB::register_class<filo::ConvexHull2D>();
	ClassDB::register_virtual_class<filo::CableBody>();
	ClassDB::register_class<filo::CablePoint>();
	ClassDB::register_class<filo::CableDisc>();
	ClassDB::register_class<filo::CableShape>();
	ClassDB::register_class<filo::Cable>();
	ClassDB::register_class<filo::CableSolver>();
	ClassDB::register_class<filo::CableSection>();
#ifdef TOOLS_ENABLED
	ClassDB::register_class<ControlWidget>();
#endif
#endif // GDEXT_VISUAL_ENABLED
#ifdef GDEXT_ROPESIM_ENABLED
	ClassDB::register_class<RopeServer>();
#endif
#ifdef GDEXT_SPINNERS_ENABLED
	ClassDB::register_class<Spinner>();
#endif
#ifdef GDEXT_CYBERELEMENTS_ENABLED
	ClassDB::register_class<CyberElement>();
#endif
#ifdef GDEXT_VGAMEPADDESIGN_ENABLED
	ClassDB::register_class<VGamePadDesign>();
	ClassDB::register_class<VGamePadAutoHide>();
#endif // GDEXT_VGAMEPADDESIGN_ENABLED

#ifdef GDEXT_ISOTOOLS_ENABLED
	ClassDB::register_class<IsoWorld>();
	ClassDB::register_class<IsoObject>();
	ClassDB::register_class<IsoRigidBody>();
	ClassDB::register_class<IsoKinematicBody>();
	ClassDB::register_class<IsoStaticBody>();
	ClassDB::register_class<IsoPhysics>();
#endif // GDEXT_ISOTOOLS_ENABLED

#ifdef GDEXT_HWINFO_ENABLED
	ClassDB::register_class<HWInfo>();
#endif // GDEXT_HWINFO_ENABLED

#ifdef GDEXT_CPUFEATURES_ENABLED
	ClassDB::register_class<CpuFeatures>();
#endif // GDEXT_CPUFEATURES_ENABLED

#ifdef GDEXT_KEYCHAINS_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("Keychain", memnew(Keychain)));
#endif // GDEXT_KEYCHAINS_ENABLED

#ifdef GDEXT_LANDISCOVERY_ENABLED
	ClassDB::register_class<LanAdvertiser>();
	ClassDB::register_class<LanListener>();
	ClassDB::register_class<LanPlayer>();
#endif // GDEXT_LANDISCOVERY_ENABLED

#ifdef GDEXT_ENVIRONMENT_WATERFALL_ENABLED
	ClassDB::register_class<GdWaterfall>();
#endif
#ifdef GDEXT_ENVIRONMENT_TREE_2D_ENABLED
	ClassDB::register_class<Tree2D>();
#endif
#ifdef GDEXT_ENVIRONMENT_WATER_SPLASH_ENABLED
	ClassDB::register_class<GdWaterSplash>();
	ClassDB::register_virtual_class<GdWaterSplashColumn>();
#endif
#ifdef GDEXT_ENVIRONMENT_WATER_2D_ENABLED
	ClassDB::register_class<Water2D>();
#endif
#ifndef _3D_DISABLED
#ifdef GDEXT_ENVIRONMENT_VEGETATION_INSTANCE_ENABLED
	ClassDB::register_class<VegetationInstance>();
#endif
#endif
#ifdef GDEXT_ENVIRONMENT_SPIDER_ANIM_ENABLED
	ClassDB::register_class<Spider>();
	ClassDB::register_class<SpiderStage>();
	ClassDB::register_class<SpiderStageInstance>();
#endif
#ifdef GDEXT_ENVIRONMENT_STARFIELD_ENABLED
	ClassDB::register_class<Starfield2D>();
#endif
#ifdef GDEXT_ENVIRONMENT_PROC_ROCKS_ENABLED
	ClassDB::register_class<ProcRockMesh>();
#ifdef TOOLS_ENABLED
	ClassDB::register_class<ProcRockDialog>();
#endif
#endif
#ifdef GDEXT_ENVIRONMENT_TREE_3D_ENABLED
	ClassDB::register_class<ProceduralTree3D>();
#endif

#ifdef TOOLS_ENABLED
#ifdef GDEXT_MEDIA_FLAC_ENABLED
	if (Engine::get_singleton()->is_editor_hint()) {
		Ref<ResourceImporterFLAC> flac_import;
		flac_import.instance();
		ResourceFormatImporter::get_singleton()->add_importer(flac_import);
	}
#endif
#ifdef GDEXT_MEDIA_GIFEXPORTER_ENABLED
	ClassDB::register_class<GifExporter>();
#endif
#endif // TOOLS_ENABLED

#ifdef GDEXT_MEDIA_FLAC_ENABLED
	ClassDB::register_class<AudioStreamFLAC>();
#endif
#ifdef GDEXT_MEDIA_SMACKVIDEO_ENABLED
	gdsmackvideo_init();
#endif
#ifdef GDEXT_MEDIA_FFMPEG_ENABLED
	gdffmpeg_init();
#endif
#ifdef TOOLS_ENABLED
#ifdef GDEXT_MEDIA_BMFIMPORTER_ENABLED
	Ref<BmfFontImporter> bmf_font = memnew(BmfFontImporter);
	ResourceFormatImporter::get_singleton()->add_importer(bmf_font);
#endif
#endif

#ifdef GDEXT_BREAKPAD_ENABLED
	ClassDB::register_class<GdBreakpad>();
#endif

#ifdef GDEXT_SYNTHBENCHMARK_ENABLED
	ClassDB::register_class<SynthBenchmark>();
#endif

#ifdef GDEXT_RUNTIMEPROFILER_ENABLED
	ClassDB::register_class<RuntimeProfiler>();
	ClassDB::register_class<RuntimeProfilerOverlay>();
	Engine::get_singleton()->add_singleton(Engine::Singleton("RuntimeProfilerOverlay", memnew(RuntimeProfilerOverlay)));
#endif

#ifdef GDEXT_BENCHMARK_ENABLED
	ClassDB::register_class<Benchmark>();
#endif

#ifdef GDEXT_BENET_ENABLED
#ifdef MODULE_ENET_ENABLED
	ClassDB::register_class<ENetPacketPeer>();
	ClassDB::register_class<ENetNode>();
#endif
#endif // GDEXT_BENET_ENABLED

#ifdef GDEXT_FLEXBUFFERS_ENABLED
	ClassDB::register_class<FlexbuffersData>();
	Ref<ResourceImporterFlexbuffers> flexbuffers_data;
	flexbuffers_data.instance();
	ResourceFormatImporter::get_singleton()->add_importer(flexbuffers_data);
#endif

#ifdef GDEXT_SILENTWOLF_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("SilentWolf", memnew(SilentWolf)));
	ClassDB::register_class<SilentWolfInstance>();
	ClassDB::register_virtual_class<SW_Auth>();
	ClassDB::register_virtual_class<SW_Scores>();
	ClassDB::register_virtual_class<SW_Player>();
	ClassDB::register_virtual_class<SW_Multiplayer>();
#endif

#ifdef GDEXT_NAKAMA1_ENABLED
	ClassDB::register_virtual_class<NkCollatedMessage>();
	ClassDB::register_virtual_class<NkUncollatedMessage>();
	ClassDB::register_class<GdNakama1Node>();
	memnew(GdNakama1); // internal singleton — not exposed to GDScript
#endif

#ifdef GDEXT_KOMSOFTGW_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("KomsoftGw", memnew(KomsoftGw)));
	ClassDB::register_class<KomsoftGw>();
	ClassDB::register_class<KomsoftGwNode>();
	ClassDB::register_class<KomsoftGwTunnel>();
#endif

#ifdef GDEXT_EPICSERVICES_ENABLED
	ClassDB::register_class<EpicServices>();
	ClassDB::register_class<EpicContinuanceToken>();
	ClassDB::register_class<EpicLobbyDetails>();
	ClassDB::register_class<EpicLobbyModification>();
	ClassDB::register_class<EpicLobbySearch>();
	ClassDB::register_class<EpicSessionDetails>();
	ClassDB::register_class<EpicSessionModification>();
	ClassDB::register_class<EpicSessionSearch>();
	ClassDB::register_class<EpicActiveSession>();
	ClassDB::register_class<EpicPresenceModification>();
	ClassDB::register_class<EpicPlayerDataStorageFileTransferRequest>();
	ClassDB::register_class<EpicTitleStorageFileTransferRequest>();
	Engine::get_singleton()->add_singleton(Engine::Singleton("EpicServices", memnew(EpicServices)));
#endif

#ifdef GDEXT_DISCORD_ENABLED
	ClassDB::register_class<GdDiscordClient>();
	Engine::get_singleton()->add_singleton(Engine::Singleton("Discord", memnew(GdDiscordClient)));
#endif

#ifdef GDEXT_PARSEPLATFORM_ENABLED
	print_line(vformat("ParsePlatform Godot module: %d.%d.%d", GODOTPARSE_MAJOR, GODOTPARSE_MINOR, GODOTPARSE_PATCH));

	Engine::get_singleton()->add_singleton(Engine::Singleton("GdParseBackend", memnew(GdParseBackend)));
	ClassDB::register_virtual_class<GdParseError>();
	ClassDB::register_virtual_class<GdParseQuery>();
	ClassDB::register_virtual_class<GdParseObject>();
#endif

#ifdef GDEXT_SMOOTH_ENABLED
	ClassDB::register_class<Smooth>();
	ClassDB::register_class<Smooth2D>();
#endif // GDEXT_SMOOTH_ENABLED

#ifdef GDEXT_QRCODETEXTURE_ENABLED
	ClassDB::register_class<QRCodeTexture>();
#endif // GDEXT_QRCODETEXTURE_ENABLED

#ifdef GDEXT_CANVASRASTER_ENABLED
	ClassDB::register_class<CanvasIty>();
	ClassDB::register_class<CanvasIty2D>();
#endif // GDEXT_CANVASRASTER_ENABLED

#ifdef GDEXT_SWRENDER_ENABLED
	ClassDB::register_class<SoftRender>();
	ClassDB::register_class<SoftRenderDisplay>();
#endif // GDEXT_SWRENDER_ENABLED

#ifdef GDEXT_CCD_ENABLED
	ClassDB::register_class<CCDBox>();
	ClassDB::register_class<CCDSphere>();
	ClassDB::register_class<CCDCylinder>();
#endif // GDEXT_CCD_ENABLED

#ifdef GDEXT_DETOURNAV_ENABLED
	register_detournav();
#endif

#ifdef GDEXT_POLYVECTOR_ENABLED
	ClassDB::register_class<PolyVector>();
	ClassDB::register_class<JSONVector>();

	resource_loader_jsonvector.instance();
	ResourceLoader::add_resource_format_loader(resource_loader_jsonvector);
#endif

#ifdef GDEXT_THORVG_ENABLED
	// ThorVG is initialised unconditionally — both editor and shipped games
	// can use SVGTexture / ImageLoaderThorSVG / OpenSymbols at runtime.
	{
		tvg::CanvasEngine tvgEngine = tvg::CanvasEngine::Sw;
		if (tvg::Initializer::init(tvgEngine, 1) != tvg::Result::Success) {
			return;
		}
		image_loader_thor_svg = memnew(ImageLoaderThorSVG);
		ImageLoader::add_image_format_loader(image_loader_thor_svg);
	}
	ClassDB::register_class<SVGTexture>();
#endif

#ifdef GDEXT_OPENSYMBOLS_ENABLED
	ClassDB::register_class<OpenSymbols>();
#endif

#ifdef GDEXT_MATERIAL_SYMBOLS_ENABLED
	ClassDB::register_class<MaterialSymbols>();
#ifdef TOOLS_ENABLED
	ClassDB::register_class<MaterialSymbolsBrowser>();
	// EditorPlugin registration happens in editor_init_callback() below.
#endif
#endif

#ifdef GDEXT_MESHLOD_ENABLED
	ClassDB::register_class<MeshOptimize>();
#endif

#ifdef GDEXT_LFX_ENABLED
	lfx_godot::register_project_settings();
	ClassDB::register_class<LfxStyle>();
	ClassDB::register_class<LfxPreset>();
	ClassDB::register_class<LfxRenderer>();
	lfx_style_loader.instance();
	ResourceLoader::add_resource_format_loader(lfx_style_loader);
	lfx_preset_loader.instance();
	ResourceLoader::add_resource_format_loader(lfx_preset_loader);
#ifdef TOOLS_ENABLED
	lfx_style_saver.instance();
	ResourceSaver::add_resource_format_saver(lfx_style_saver);
	lfx_preset_saver.instance();
	ResourceSaver::add_resource_format_saver(lfx_preset_saver);
	lfx_register_editor_classes(); // dock classes; the plugin is added in editor_init_callback()
#endif
#endif

#ifdef GDEXT_MESHSLICER_ENABLED
	ClassDB::register_class<Slicer>();
	ClassDB::register_class<SlicedMesh>();
#endif

#ifdef GDEXT_SCENEMERGE_ENABLED
#ifdef TOOLS_ENABLED
	ClassDB::register_class<SceneMerge>();
#endif
#endif

#ifdef GDEXT_TEXTUREPACKER_ENABLED
	ClassDB::register_class<TexturePacker>();
	ClassDB::register_class<TextureMerger>();
	ClassDB::register_class<PackerImageResource>();
	ClassDB::register_class<TextureLayerMerger>();
#endif

#ifdef GDEXT_SPACEMOUSE_ENABLED
	Engine::get_singleton()->add_singleton(Engine::Singleton("SpaceMouse", memnew(SpaceMouse)));
#endif

#ifdef GDEXT_GGOXEL_ENABLED
	ClassDB::register_class<GoxelVolume>();
	ClassDB::register_class<GoxelMeshBuilder>();
	ClassDB::register_class<VoxelMeshInstance>();
	ClassDB::register_class<GoxelPathTracer>();
	ClassDB::register_class<GoxelFileIO>();
	ClassDB::register_class<GoxelFilters>();
#endif

#ifdef GDEXT_TILEENGINE_ENABLED
	ClassDB::register_class<TLNPalette>();
	ClassDB::register_class<TLNBitmap>();
	ClassDB::register_class<TLNTileset>();
	ClassDB::register_class<TLNTilemap>();
	ClassDB::register_class<TLNSpriteset>();
	ClassDB::register_class<TLNSequence>();
	ClassDB::register_class<TLNSequencePack>();
	ClassDB::register_class<TLNObjectList>();
	ClassDB::register_class<TLNEngine>();
#endif

#ifdef GDEXT_LDRDRAW_ENABLED
	ClassDB::register_class<GdLdrModel>();
	ClassDB::register_class<LdrView3D>();
	ClassDB::register_class<LdrView2D>();

	resource_loader_ldr.instance();
	ResourceLoader::add_resource_format_loader(resource_loader_ldr);

#ifdef TOOLS_ENABLED
	if (Engine::get_singleton()->is_editor_hint()) {
		Ref<ResourceImporterLDR> ldr_import;
		ldr_import.instance();
		ResourceFormatImporter::get_singleton()->add_importer(ldr_import);
	}
#endif
#endif

#ifdef TOOLS_ENABLED
	ClassDB::register_class<ExplodomaticaGenerator>();
	ClassDB::register_class<PowerStationGenerator>();
	ClassDB::register_class<EditorIconPreviewDialog>();
#endif
}

#define RemoveSingleton(S)                  \
	if (S *instance = S::get_singleton()) { \
		memdelete(instance);                \
	}

void unregister_gdextensions_types() {
	RemoveSingleton(ResCache);
	RemoveSingleton(Resources);
#ifdef GDEXT_THREADPOOL_ENABLED
	if (thread_pool) {
		memdelete(thread_pool);
	}
#endif
#ifdef GDEXT_BEHAVIORTREE_ENABLED
	BTStringNames::free();
#endif
#ifdef GDEXT_QUROBULLET_ENABLED
	unregister_qurobullet();
#endif
#ifdef GDEXT_ALGFX_ENABLED
	RemoveSingleton(AlBitmapGfx);
#endif
#ifdef GDEXT_BLITTER_ENABLED
	RemoveSingleton(BitBlit);
#endif
#ifdef GDEXT_CORE_ENABLED
	RemoveSingleton(Timer2);
	RemoveSingleton(Tween2);
	RemoveSingleton(InputStorage);
	RemoveSingleton(Tags);
	RemoveSingleton(Blitter);
#ifdef TOOLS_ENABLED
	RemoveSingleton(GodotErrorHandler);
#endif
#endif // GDEXT_CORE_ENABLED
#ifdef GDEXT_DEBUGDRAW_ENABLED
	RemoveSingleton(DebugDraw);
#endif
#ifdef GDEXT_DRAGONBONES_ENABLED
	unregister_dragonbones_types();
#endif
#ifdef GDEXT_PENET_ENABLED
	unregister_penet_types();
#endif
#ifdef GDEXT_LIQUIDFUN_ENABLED
	unregister_liquidfun_types();
#endif
#ifdef GDEXT_MSALIBS_ENABLED
	unregister_msalibs_types();
#endif
#ifdef GDEXT_RUNTIMEPROFILER_ENABLED
	RemoveSingleton(RuntimeProfilerOverlay);
#endif
#ifdef GDEXT_POLYVECTOR_ENABLED
	ResourceLoader::remove_resource_format_loader(resource_loader_jsonvector);
	resource_loader_jsonvector.unref();
#endif
#ifdef GDEXT_THORVG_ENABLED
	if (image_loader_thor_svg) {
		ImageLoader::remove_image_format_loader(image_loader_thor_svg);
		memdelete(image_loader_thor_svg);
		image_loader_thor_svg = nullptr;
		tvg::Initializer::term(tvg::CanvasEngine::Sw);
	}
#endif
#ifdef GDEXT_MATERIAL_SYMBOLS_ENABLED
	MaterialSymbolsRenderer::shutdown();
#endif
#ifdef GDEXT_SETTINGS_ENABLED
	RemoveSingleton(Settings);
#endif
#ifdef GDEXT_CONSOLEADDONS_ENABLED
	RemoveSingleton(ConsoleHw);
#endif
#ifdef GDEXT_NAKAMA1_ENABLED
	if (GdNakama1::get_singleton()) {
		memdelete(GdNakama1::get_singleton());
	}
#endif
#ifdef GDEXT_KOMSOFTGW_ENABLED
	RemoveSingleton(KomsoftGw);
#endif
#ifdef GDEXT_DISCORD_ENABLED
	RemoveSingleton(GdDiscordClient);
#endif
#ifdef GDEXT_PARSEPLATFORM_ENABLED
	RemoveSingleton(GdParseBackend);
#endif
#ifdef GDEXT_SILENTWOLF_ENABLED
	RemoveSingleton(SilentWolf);
#endif
#ifdef GDEXT_EPICSERVICES_ENABLED
	RemoveSingleton(EpicServices);
#endif
#ifdef GDEXT_MULTIPEER_ENABLED
	RemoveSingleton(GdMultiPeer);
#endif
#ifdef GDEXT_HTTPSERVER_ENABLED
	RemoveSingleton(GdHttpServer);
#endif
#ifdef GDEXT_VNCSERVER_ENABLED
	RemoveSingleton(VNCServer);
#endif
#ifdef GDEXT_SPACEMOUSE_ENABLED
	RemoveSingleton(SpaceMouse);
#endif
#ifdef GDEXT_KEYCHAINS_ENABLED
	RemoveSingleton(Keychain);
#endif
#ifdef GDEXT_MEDIA_SMACKVIDEO_ENABLED
	gdsmackvideo_terminate();
#endif
#ifdef GDEXT_MEDIA_FFMPEG_ENABLED
	gdffmpeg_terminate();
#endif
#ifdef GDEXT_MEDIA_FFMPEG_ENABLED
	gdffmpeg_init();
#endif
#ifdef GDEXT_IAP_ENABLED
	GdInAppStore::release_store();
#endif // GDEXT_IAP_ENABLED
#ifdef GDEXT_LDRDRAW_ENABLED
	ResourceLoader::remove_resource_format_loader(resource_loader_ldr);
	resource_loader_ldr.unref();
#endif
#ifdef GDEXT_LFX_ENABLED
	ResourceLoader::remove_resource_format_loader(lfx_style_loader);
	lfx_style_loader.unref();
	ResourceLoader::remove_resource_format_loader(lfx_preset_loader);
	lfx_preset_loader.unref();
#ifdef TOOLS_ENABLED
	ResourceSaver::remove_resource_format_saver(lfx_style_saver);
	lfx_style_saver.unref();
	ResourceSaver::remove_resource_format_saver(lfx_preset_saver);
	lfx_preset_saver.unref();
#endif
#endif
}
