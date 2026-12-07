/*************************************************************************/
/*  lfx_editor_plugin.cpp                                                */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

#ifdef TOOLS_ENABLED

#include "lfx_editor_plugin.h"

#include "lfx_dock.h"

void lfx_register_editor_classes() {
	// LfxDock is editor-internal and not registered: ClassDB would instance it while generating the docs,
	// before the editor singletons exist. Its bound methods work without registration.
}

LfxEditorPlugin::LfxEditorPlugin(EditorNode *p_node) {
	dock = memnew(LfxDock);
	dock->set_name("LFX");
	add_control_to_bottom_panel(dock, "LFX");
}

LfxEditorPlugin::~LfxEditorPlugin() {
	if (dock) {
		remove_control_from_bottom_panel(dock);
		memdelete(dock);
	}
}

#endif // TOOLS_ENABLED
