/*************************************************************************/
/*  lfx_style_doc.cpp                                                    */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

#ifdef TOOLS_ENABLED

#include "lfx_style_doc.h"

#include "../lfx_godot.h"
#include "yaml-cpp/yaml.h"

#include <functional>

using namespace lfx_godot;

namespace lfx_style_doc {

namespace {

// The leading comment block (lfx-extract's header), kept across a re-emit.
std::string header_of(const std::string &text) {
	std::string h;
	size_t i = 0;
	while (i < text.size()) {
		size_t e = text.find('\n', i);
		if (e == std::string::npos) {
			e = text.size();
		}
		const std::string line = text.substr(i, e - i);
		if (line.empty() || line[0] != '#') {
			break;
		}
		h += line + "\n";
		i = e + 1;
	}
	return h;
}

// Runs `edit` on the document's styles map (a fresh map is built so key order is kept), then re-emits.
bool edit_styles(String &r_text, String &r_error, const std::function<bool(const YAML::Node &, YAML::Node &, std::string &)> &edit) {
	const std::string text = to_std(r_text);
	try {
		YAML::Node root = YAML::Load(text);
		if (!root || !root.IsMap() || !root["styles"] || !root["styles"].IsMap()) {
			r_error = "not an lfx style document (no styles map)";
			return false;
		}
		const YAML::Node styles = root["styles"];
		YAML::Node out(YAML::NodeType::Map);
		std::string err;
		if (!edit(styles, out, err)) {
			r_error = from_std(err);
			return false;
		}
		root["styles"] = out;
		YAML::Emitter e;
		e.SetIndent(2);
		e << root;
		if (!e.good()) {
			r_error = from_std(e.GetLastError());
			return false;
		}
		r_text = from_std(header_of(text) + e.c_str() + "\n");
		return true;
	} catch (const std::exception &ex) {
		r_error = String("YAML: ") + ex.what();
		return false;
	}
}

bool has_key(const YAML::Node &map, const std::string &k) {
	for (auto it = map.begin(); it != map.end(); ++it) {
		if (it->first.as<std::string>() == k) {
			return true;
		}
	}
	return false;
}

} // namespace

bool rename_style(String &r_text, const String &p_old, const String &p_new, String &r_error) {
	const std::string o = to_std(p_old), n = to_std(p_new.strip_edges());
	if (n.empty()) {
		r_error = "empty name";
		return false;
	}
	if (n == "overrides") {
		r_error = "'overrides' is reserved";
		return false;
	}
	return edit_styles(r_text, r_error, [&](const YAML::Node &in, YAML::Node &out, std::string &err) {
		if (!has_key(in, o)) {
			err = "no style '" + o + "'";
			return false;
		}
		if (o != n && has_key(in, n)) {
			err = "a style '" + n + "' already exists";
			return false;
		}
		for (auto it = in.begin(); it != in.end(); ++it) {
			const std::string k = it->first.as<std::string>();
			out[k == o ? n : k] = it->second;
		}
		return true;
	});
}

bool duplicate_style(String &r_text, const String &p_name, const String &p_new, String &r_error) {
	const std::string o = to_std(p_name), n = to_std(p_new);
	return edit_styles(r_text, r_error, [&](const YAML::Node &in, YAML::Node &out, std::string &err) {
		if (!has_key(in, o)) {
			err = "no style '" + o + "'";
			return false;
		}
		if (has_key(in, n)) {
			err = "a style '" + n + "' already exists";
			return false;
		}
		for (auto it = in.begin(); it != in.end(); ++it) {
			const std::string k = it->first.as<std::string>();
			out[k] = it->second;
			if (k == o) {
				out[n] = YAML::Clone(it->second);
			}
		}
		return true;
	});
}

bool delete_style(String &r_text, const String &p_name, String &r_error) {
	const std::string o = to_std(p_name);
	return edit_styles(r_text, r_error, [&](const YAML::Node &in, YAML::Node &out, std::string &err) {
		int real = 0;
		for (auto it = in.begin(); it != in.end(); ++it) {
			if (it->first.as<std::string>() != "overrides") {
				++real;
			}
		}
		if (!has_key(in, o)) {
			err = "no style '" + o + "'";
			return false;
		}
		if (real <= 1 && o != "overrides") {
			err = "a style file needs at least one style: delete the file instead";
			return false;
		}
		for (auto it = in.begin(); it != in.end(); ++it) {
			const std::string k = it->first.as<std::string>();
			if (k != o) {
				out[k] = it->second;
			}
		}
		return true;
	});
}

String unique_style_name(const String &p_text, const String &p_base) {
	try {
		const YAML::Node root = YAML::Load(to_std(p_text));
		const YAML::Node styles = root["styles"];
		if (!styles || !styles.IsMap()) {
			return p_base;
		}
		String name = p_base;
		for (int i = 2; has_key(styles, to_std(name)); ++i) {
			name = p_base + "_" + itos(i);
		}
		return name;
	} catch (const std::exception &) {
		return p_base;
	}
}

} // namespace lfx_style_doc

#endif // TOOLS_ENABLED
