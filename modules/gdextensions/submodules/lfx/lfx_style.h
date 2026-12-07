/*************************************************************************/
/*  lfx_style.h                                                          */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

// LfxStyle: one *.lfxstyle file (the *.lfx.yaml format written by lfx-extract; a file can hold several named
// styles). The YAML text is the source of truth; the parsed style set is rebuilt whenever it changes and is
// shared (immutable) with render threads.

#ifndef LFX_STYLE_H
#define LFX_STYLE_H

#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/resource.h"

#include "lfx/style.h"

#include <memory>

class LfxStyle : public Resource {
	GDCLASS(LfxStyle, Resource);

	String yaml_text;
	std::shared_ptr<const lfx::StyleSet> set;
	String error;
	PoolStringArray warnings;

protected:
	static void _bind_methods();

public:
	// Parses `p_text`; on error the previous style set is dropped and get_error() says why.
	Error set_yaml_text(const String &p_text);
	String get_yaml_text() const { return yaml_text; }

	bool is_valid() const { return bool(set); }
	String get_error() const { return error; }
	PoolStringArray get_warnings() const { return warnings; }
	PoolStringArray get_style_names() const;
	bool has_style(const String &p_name) const;
	float get_source_font_size() const;
	Dictionary get_source() const; // the document's source: block (file, font, font_size...) as strings

	std::shared_ptr<const lfx::StyleSet> get_style_set() const { return set; }

	LfxStyle() {}
};

class ResourceFormatLoaderLfxStyle : public ResourceFormatLoader {
public:
	virtual RES load(const String &p_path, const String &p_original_path = "", Error *r_error = nullptr, bool p_no_subresource_cache = false);
	virtual void get_recognized_extensions(List<String> *p_extensions) const;
	virtual bool handles_type(const String &p_type) const;
	virtual String get_resource_type(const String &p_path) const;
};

class ResourceFormatSaverLfxStyle : public ResourceFormatSaver {
public:
	virtual Error save(const String &p_path, const RES &p_resource, uint32_t p_flags = 0);
	virtual bool recognize(const RES &p_resource) const;
	virtual void get_recognized_extensions(const RES &p_resource, List<String> *p_extensions) const;
};

#endif // LFX_STYLE_H
