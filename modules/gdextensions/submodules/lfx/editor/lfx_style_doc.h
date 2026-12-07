/*************************************************************************/
/*  lfx_style_doc.h                                                      */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

// Edits of a *.lfxstyle document's text through yaml-cpp: rename / duplicate / delete one style of the
// `styles:` map. Key order, flow styles, unknown keys and embedded patterns survive; comments other than the
// leading header block do not (yaml-cpp drops them).

#ifndef LFX_STYLE_DOC_H
#define LFX_STYLE_DOC_H

#ifdef TOOLS_ENABLED

#include "core/ustring.h"

namespace lfx_style_doc {

// Each returns false (with r_error) and leaves r_text alone on failure.
bool rename_style(String &r_text, const String &p_old, const String &p_new, String &r_error);
bool duplicate_style(String &r_text, const String &p_name, const String &p_new, String &r_error);
bool delete_style(String &r_text, const String &p_name, String &r_error);
// A style name not used yet in the document: <base>, <base>_2, ...
String unique_style_name(const String &p_text, const String &p_base);

} // namespace lfx_style_doc

#endif // TOOLS_ENABLED

#endif // LFX_STYLE_DOC_H
