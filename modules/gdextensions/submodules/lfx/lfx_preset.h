/*************************************************************************/
/*  lfx_preset.h                                                         */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

// LfxPreset: one *.lfxpreset file: style + font + text + layout + render overrides + output naming. Properties
// mirror lfx::Preset; "Project Default" choices leave the value to the lfx/* project settings.

#ifndef LFX_PRESET_H
#define LFX_PRESET_H

#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/resource.h"

#include "lfx/preset.h"

class LfxPreset : public Resource {
	GDCLASS(LfxPreset, Resource);

	lfx::Preset preset;

protected:
	static void _bind_methods();
	bool _set(const StringName &p_name, const Variant &p_value);
	bool _get(const StringName &p_name, Variant &r_ret) const;
	void _get_property_list(List<PropertyInfo> *p_list) const;

public:
	const lfx::Preset &get_preset() const { return preset; }
	void set_preset(const lfx::Preset &p_preset);

	// YAML (the file format).
	Error parse_yaml(const String &p_text, PoolStringArray *r_warnings = nullptr);
	String to_yaml() const;
	Error _parse_yaml_bind(const String &p_text) { return parse_yaml(p_text); }

	// The preset's name for {preset} in file names: its file name without extension.
	String get_preset_name() const;

	LfxPreset() {}
};

class ResourceFormatLoaderLfxPreset : public ResourceFormatLoader {
public:
	virtual RES load(const String &p_path, const String &p_original_path = "", Error *r_error = nullptr, bool p_no_subresource_cache = false);
	virtual void get_recognized_extensions(List<String> *p_extensions) const;
	virtual bool handles_type(const String &p_type) const;
	virtual String get_resource_type(const String &p_path) const;
};

class ResourceFormatSaverLfxPreset : public ResourceFormatSaver {
public:
	virtual Error save(const String &p_path, const RES &p_resource, uint32_t p_flags = 0);
	virtual bool recognize(const RES &p_resource) const;
	virtual void get_recognized_extensions(const RES &p_resource, List<String> *p_extensions) const;
};

#endif // LFX_PRESET_H
