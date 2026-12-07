/*************************************************************************/
/*  lfx_editor_plugin.h                                                  */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

#ifndef LFX_EDITOR_PLUGIN_H
#define LFX_EDITOR_PLUGIN_H

#ifdef TOOLS_ENABLED

#include "editor/editor_plugin.h"

class LfxDock;

class LfxEditorPlugin : public EditorPlugin {
	GDCLASS(LfxEditorPlugin, EditorPlugin);

	LfxDock *dock = nullptr;

public:
	virtual String get_name() const { return "lfx"; }
	LfxEditorPlugin(EditorNode *p_node);
	~LfxEditorPlugin();
};

void lfx_register_editor_classes();

#endif // TOOLS_ENABLED

#endif // LFX_EDITOR_PLUGIN_H
