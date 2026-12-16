/**************************************************************************/
/*  gd_komsoftgw.cpp                                                      */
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

#include "gd_komsoftgw.h"

#include "common/gd_core.h"
#include "core/io/json.h"
#include "core/math/random_pcg.h"
#include "core/os/os.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

// ── local JSON helpers (mirroring the shared silentwolf helpers) ────────────

static String kgw_string_from_utf8(const PoolByteArray &p_data) {
	String s;
	if (p_data.size() > 0) {
		PoolByteArray::Read r = p_data.read();
		s.parse_utf8((const char *)r.ptr(), p_data.size());
	}
	return s;
}

static bool kgw_parse_object(const PoolByteArray &p_body, Dictionary &r_out) {
	Variant data;
	String error_string;
	int error_line = 0;
	if (JSON::parse(kgw_string_from_utf8(p_body), data, error_string, error_line) != OK || data.get_type() != Variant::DICTIONARY) {
		return false;
	}
	r_out = data;
	return true;
}

static Dictionary kgw_parse_json(const String &p_json) {
	Variant data;
	String error_string;
	int error_line = 0;
	if (JSON::parse(p_json, data, error_string, error_line) != OK) {
		return Dictionary();
	}
	if (data.get_type() == Variant::DICTIONARY) {
		return data;
	}
	return Dictionary();
}

// A 2xx body must be a JSON object: a truncated / corrupted response is a failure,
// not an empty result (an empty board list and a broken response must differ).
static const char *KGW_BAD_BODY = "invalid response from the gateway (not a JSON object)";

// ── pure request-shaping helpers (file-local and side-effect-free so the doctest
//    section at the bottom can exercise them without any networking) ──────────

// Join a base URL and an absolute path, tolerating a trailing slash on the base.
static String kgw_join_url(const String &p_base, const String &p_path) {
	String base = p_base;
	if (base.ends_with("/")) {
		base = base.substr(0, base.length() - 1);
	}
	return base + p_path;
}

// Build the header set every request needs. The gateway rejects any /v1 request
// missing User-Agent + X-Client-Version; the api key authenticates the user.
Vector<String> KomsoftGw::_make_headers(bool p_json) const {
	Vector<String> h;
	h.push_back("User-Agent: " + service + ";Godot (" + client_version + ")");
	h.push_back("X-Client-Version: " + client_version);
	h.push_back("X-Device-Id: " + device_id);
	if (!api_key.empty()) {
		h.push_back("x-api-key: " + api_key);
	}
	if (p_json) {
		h.push_back("Content-Type: application/json");
	}
	return h;
}

// A response is usable only on a transport success with a 2xx status.
static bool kgw_is_ok(int p_result, int p_code) {
	return p_result == BasicHTTPRequest::RESULT_SUCCESS && p_code >= 200 && p_code < 300;
}

// ===========================================================================
// KomsoftGw — singleton holding config, the action queue, and all API calls
// ===========================================================================

KomsoftGw *KomsoftGw::singleton = nullptr;
KomsoftGw *KomsoftGw::get_singleton() { return singleton; }

KomsoftGw::KomsoftGw() {
	if (singleton != nullptr) {
		WARN_PRINT("KomsoftGw singleton is already initialized; overwriting the previous instance.");
	}
	singleton = this;
}
KomsoftGw::~KomsoftGw() {
	if (singleton == this) {
		singleton = nullptr;
	}
}

// ── configuration ─────────────────────────────────────────────────────────

void KomsoftGw::configure(const String &p_base_url, const String &p_service, const String &p_api_key, const String &p_user_id) {
	base_url = p_base_url;
	if (base_url.ends_with("/")) {
		base_url = base_url.substr(0, base_url.length() - 1);
	}
	service = p_service;
	api_key = p_api_key;
	user_id = p_user_id;
}

void KomsoftGw::reset() {
	base_url = String();
	service = String();
	api_key = String();
	user_id = String();
	use_ssl = true;
	timeout_seconds = 15.0;
	queue.clear();
	active.clear();
	finishing.clear();
	delivered.clear();
	_reset_maintenance();
}

void KomsoftGw::set_use_ssl(bool p_v) { use_ssl = p_v; }
bool KomsoftGw::get_use_ssl() const { return use_ssl; }
void KomsoftGw::set_timeout(double p_seconds) { timeout_seconds = p_seconds; }
double KomsoftGw::get_timeout() const { return timeout_seconds; }
void KomsoftGw::set_client_version(const String &p_v) { client_version = p_v; }
String KomsoftGw::get_client_version() const { return client_version; }
void KomsoftGw::set_device_id(const String &p_v) { device_id = p_v; }
String KomsoftGw::get_device_id() const { return device_id; }
String KomsoftGw::get_base_url() const { return base_url; }
String KomsoftGw::get_service() const { return service; }
String KomsoftGw::get_api_key() const { return api_key; }
String KomsoftGw::get_user_id() const { return user_id; }

// ── identity ──────────────────────────────────────────────────────────────────

String KomsoftGw::make_user_id(const String &p_display_name) {
	static const char *alnum = "abcdefghijklmnopqrstuvwxyz0123456789";
	// one generator, seeded once: reseeding from the clock per call gave two
	// ids made in the same microsecond the same characters
	static RandomPCG rng;
	static bool seeded = false;
	if (!seeded) {
		rng.randomize();
		rng.seed(rng.rand() ^ (OS::get_singleton() ? OS::get_singleton()->get_ticks_usec() ^ (uint64_t)OS::get_singleton()->get_unix_time() * 2654435761u : 0));
		seeded = true;
	}
	String id;
	for (int i = 0; i < 9; i++) {
		id += String::chr(alnum[rng.rand() % 36]);
	}
	String name = p_display_name.strip_edges().replace("<", "").replace(">", "");
	if (name.empty()) {
		name = "Player";
	}
	return id + " <" + name + ">";
}

// The gateway's rule (discord.rs parse_user_id): 9 ASCII alphanumerics, one
// space, then a non-empty name in < >.
bool KomsoftGw::is_valid_user_id(const String &p_user_id) {
	const int space = p_user_id.find(" ");
	if (space != 9) {
		return false;
	}
	for (int i = 0; i < 9; i++) {
		const CharType c = p_user_id[i];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) {
			return false;
		}
	}
	const String name = p_user_id.substr(10, p_user_id.length() - 10);
	return name.length() > 2 && name.begins_with("<") && name.ends_with(">");
}

void KomsoftGw::request_api_key() {
	ERR_FAIL_COND_MSG(!is_valid_user_id(user_id), "KomsoftGw: request_api_key needs a valid user id (make_user_id()): '" + user_id + "'.");
	Dictionary payload;
	payload["user_id"] = user_id;
	payload["service"] = service;
	_enqueue("_on_api_key_completed", HTTPClient::METHOD_POST, kgw_join_url(base_url, "/v1/request-api-key"), true, JSON::print(payload));
}

void KomsoftGw::request_device_token(const String &p_access_code, const String &p_device_name, const String &p_device_type, const Dictionary &p_metadata) {
	ERR_FAIL_COND_MSG(api_key.empty(), "KomsoftGw: request_device_token needs the user's API key (request_api_key()).");
	Dictionary payload;
	payload["user_id"] = user_id;
	payload["service"] = service;
	payload["access_code"] = p_access_code;
	payload["device_id"] = device_id;
	if (!p_device_name.empty()) {
		payload["device_name"] = p_device_name;
	}
	if (!p_device_type.empty()) {
		payload["device_type"] = p_device_type;
	}
	if (p_metadata.size() > 0) {
		payload["metadata"] = p_metadata;
	}
	_enqueue("_on_device_token_completed", HTTPClient::METHOD_POST, kgw_join_url(base_url, "/v1/p2p/device-token"), true, JSON::print(payload));
}

// ── tunnel support ────────────────────────────────────────────────────────────

String KomsoftGw::tunnel_url(const String &p_device_token) const {
	String base = base_url;
	if (base.begins_with("https://")) {
		base = "wss://" + base.substr(8, base.length() - 8);
	} else if (base.begins_with("http://")) {
		base = "ws://" + base.substr(7, base.length() - 7);
	} else if (!base.begins_with("ws://") && !base.begins_with("wss://")) {
		base = (use_ssl ? "wss://" : "ws://") + base;
	}
	return kgw_join_url(base, "/v1/tunnel/ws?token=" + p_device_token.http_escape() + "&service=" + service.http_escape());
}

Vector<String> KomsoftGw::tunnel_headers() const {
	Vector<String> h;
	h.push_back("User-Agent: " + service + ";Godot (" + client_version + ")");
	h.push_back("X-Client-Version: " + client_version);
	h.push_back("X-Device-Id: " + device_id);
	return h;
}

void KomsoftGw::_register_tunnel(KomsoftGwTunnel *p_tunnel) {
	const ObjectID id = p_tunnel->get_instance_id();
	if (tunnels.find(id) < 0) {
		tunnels.push_back(id);
	}
}

void KomsoftGw::_unregister_tunnel(KomsoftGwTunnel *p_tunnel) {
	tunnels.erase(p_tunnel->get_instance_id());
}

int KomsoftGw::tunnel_count() const {
	return tunnels.size();
}

// ── queue + pump ────────────────────────────────────────────────────────────

void KomsoftGw::_enqueue(const String &p_callback, int p_method, const String &p_url, bool p_json, const String &p_body) {
	PendingAction a;
	a.callback = p_callback;
	a.method = p_method;
	a.url = p_url;
	a.headers = _make_headers(p_json);
	a.body = p_body;
	queue.push_back(a);
}

void KomsoftGw::pump() {
	// 0. Deploy protocol: probe /health while the gateway is away, resume held calls.
	_maintenance_pump();
	// 1. Issue everything queued since the last pump (not while it drains / is away).
	if (queue.size() > 0 && !_maintenance_blocks_issue()) {
		Vector<PendingAction> pending = queue;
		queue.clear();
		for (int i = 0; i < pending.size(); i++) {
			const PendingAction &a = pending[i];
			Ref<BasicHTTPRequest> req = newref(BasicHTTPRequest);
			req->set_timeout(timeout_seconds);
			// Through the dispatcher: a MAINTENANCE rejection is held, not delivered.
			req->connect("request_completed", this, "_on_request_finished", varray(_action_to_dict(a)));
			req->connect("request_completed", this, "_on_request_delivered", varray(req->get_instance_id()));
			req->request(a.url, a.headers, use_ssl, (HTTPClient::Method)a.method, a.body);
			active.push_back(req);
		}
	}
	// 2. Advance in-flight requests; the completion signal fires inside poll().
	for (int i = active.size() - 1; i >= 0; i--) {
		Ref<BasicHTTPRequest> req = active[i];
		if (req.is_null()) {
			active.remove(i);
		} else if (req->poll()) {
			Finishing f;
			f.req = req;
			finishing.push_back(f);
			active.remove(i);
		}
	}
	// 2b. Release the finished ones once their (deferred) result was delivered.
	for (int i = finishing.size() - 1; i >= 0; i--) {
		const ObjectID id = finishing[i].req->get_instance_id();
		const int d = delivered.find(id);
		if (d >= 0 || ++finishing.write[i].pumps > 600) {
			if (d >= 0) {
				delivered.remove(d);
			}
			finishing.remove(i);
		}
	}
	// 3. Poll the open tunnels. A copy: a tunnel closes (unregisters) or is freed
	// from a signal handler while we poll.
	const Vector<ObjectID> ids = tunnels;
	for (int i = 0; i < ids.size(); i++) {
		KomsoftGwTunnel *t = Object::cast_to<KomsoftGwTunnel>(ObjectDB::get_instance(ids[i]));
		if (!t) {
			tunnels.erase(ids[i]);
			continue;
		}
		Ref<KomsoftGwTunnel> keep(t); // a handler may drop the app's last reference
		t->poll();
	}
}

Array KomsoftGw::_queued_actions() const {
	Array out;
	for (int i = 0; i < queue.size(); i++) {
		Dictionary d;
		d["url"] = queue[i].url;
		d["method"] = queue[i].method;
		d["body"] = queue[i].body;
		d["callback"] = queue[i].callback;
		Array h;
		for (int j = 0; j < queue[i].headers.size(); j++) {
			h.push_back(queue[i].headers[j]);
		}
		d["headers"] = h;
		out.push_back(d);
	}
	return out;
}

int KomsoftGw::pending_count() const {
	return queue.size() + active.size() + finishing.size() + held.size();
}

void KomsoftGw::_on_request_delivered(int, int, PoolStringArray, PoolByteArray, ObjectID p_req) {
	delivered.push_back(p_req); // released by the next pump, not here (we're inside its signal)
}

void KomsoftGw::_fail(const String &p_endpoint, int p_result, int p_code, const PoolByteArray &p_body) {
	String msg;
	if (p_body.size() > 0) {
		Dictionary d = kgw_parse_json(kgw_string_from_utf8(p_body));
		if (d.has("error")) {
			msg = d["error"];
		}
	}
	if (msg.empty()) {
		msg = "request failed (result " + itos(p_result) + ", http " + itos(p_code) + ")";
	}
	emit_signal("request_failed", p_endpoint, p_code, msg);
}

// ── API: list / token / submit ──────────────────────────────────────────────

void KomsoftGw::list_leaderboards() {
	_enqueue("_on_list_completed", HTTPClient::METHOD_GET,
			kgw_join_url(base_url, "/v1/leaderboards?service=" + service.http_escape() + "&userId=" + user_id.http_escape()),
			false, "");
}

void KomsoftGw::request_submit_token(const String &p_board_key) {
	_enqueue("_on_token_completed", HTTPClient::METHOD_GET,
			kgw_join_url(base_url, "/v1/leaderboards/" + p_board_key.http_escape() + "/token?service=" + service.http_escape() + "&userId=" + user_id.http_escape()),
			false, "");
}

void KomsoftGw::submit_score(const String &p_board_key, int64_t p_score, const Dictionary &p_metadata, const Dictionary &p_context, const String &p_token) {
	Dictionary payload;
	payload["service"] = service;
	payload["userId"] = user_id;
	payload["score"] = p_score;
	if (p_metadata.size() > 0) {
		payload["metadata"] = p_metadata;
	}
	if (p_context.size() > 0) {
		payload["context"] = p_context;
	}
	if (!p_token.empty()) {
		payload["token"] = p_token;
	}
	_enqueue("_on_submit_completed", HTTPClient::METHOD_POST,
			kgw_join_url(base_url, "/v1/leaderboards/" + p_board_key.http_escape() + "/submit"),
			true, JSON::print(payload));
}

// ── API: reads ───────────────────────────────────────────────────────────────

void KomsoftGw::get_rank(const String &p_board_key, int p_around) {
	_enqueue("_on_rank_completed", HTTPClient::METHOD_GET,
			kgw_join_url(base_url, "/v1/leaderboards/" + p_board_key.http_escape() + "/rank?service=" + service.http_escape() + "&userId=" + user_id.http_escape() + "&around=" + itos(p_around)),
			false, "");
}

void KomsoftGw::get_top(const String &p_board_key, const String &p_period_key, int p_limit, const String &p_cursor) {
	String url = kgw_join_url(base_url, "/v1/leaderboards/" + p_board_key.http_escape() + "/top?service=" + service.http_escape() + "&userId=" + user_id.http_escape() + "&limit=" + itos(p_limit));
	if (!p_period_key.empty()) {
		url += "&periodKey=" + p_period_key.http_escape();
	}
	if (!p_cursor.empty()) {
		url += "&cursor=" + p_cursor.http_escape();
	}
	_enqueue("_on_top_completed", HTTPClient::METHOD_GET, url, false, "");
}

void KomsoftGw::get_distribution(const String &p_board_key) {
	_enqueue("_on_distribution_completed", HTTPClient::METHOD_GET,
			kgw_join_url(base_url, "/v1/leaderboards/" + p_board_key.http_escape() + "/distribution?service=" + service.http_escape() + "&userId=" + user_id.http_escape()),
			false, "");
}

void KomsoftGw::get_friends(const String &p_board_key, const Array &p_friend_ids) {
	Dictionary payload;
	payload["service"] = service;
	payload["userId"] = user_id;
	payload["friendIds"] = p_friend_ids;
	_enqueue("_on_friends_completed", HTTPClient::METHOD_POST,
			kgw_join_url(base_url, "/v1/leaderboards/" + p_board_key.http_escape() + "/friends"),
			true, JSON::print(payload));
}

// ── completion callbacks ─────────────────────────────────────────────────────

void KomsoftGw::_on_list_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("list", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "list", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("leaderboards_received", d.get("leaderboards", Array()));
}

void KomsoftGw::_on_token_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("token", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "token", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("submit_token_received", d.get("token", ""), d.get("expiresIn", 0));
}

void KomsoftGw::_on_submit_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("submit", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "submit", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("score_submitted", d);
}

void KomsoftGw::_on_rank_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("rank", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "rank", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("rank_received", d);
}

void KomsoftGw::_on_top_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("top", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "top", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("top_received", d.get("entries", Array()), d.get("nextCursor", ""));
}

void KomsoftGw::_on_distribution_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("distribution", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "distribution", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("distribution_received", d);
}

void KomsoftGw::_on_friends_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("friends", p_result, p_code, p_body);
		return;
	}
	Dictionary d;
	if (!kgw_parse_object(p_body, d)) {
		emit_signal("request_failed", "friends", p_code, KGW_BAD_BODY);
		return;
	}
	emit_signal("friends_received", d.get("entries", Array()));
}

void KomsoftGw::_on_api_key_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("api_key", p_result, p_code, p_body);
		return;
	}
	Dictionary d = kgw_parse_json(kgw_string_from_utf8(p_body));
	const String key = d.get("api_key", "");
	if (key.empty()) {
		emit_signal("request_failed", "api_key", p_code, "no api_key in the response");
		return;
	}
	api_key = key;
	emit_signal("api_key_received", key);
}

void KomsoftGw::_on_device_token_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	if (!kgw_is_ok(p_result, p_code)) {
		_fail("device_token", p_result, p_code, p_body);
		return;
	}
	Dictionary d = kgw_parse_json(kgw_string_from_utf8(p_body));
	const String token = d.get("device_token", "");
	if (token.empty()) {
		emit_signal("request_failed", "device_token", p_code, "no device_token in the response");
		return;
	}
	emit_signal("device_token_received", token, d);
}

// ── bindings ─────────────────────────────────────────────────────────────────

void KomsoftGw::_bind_methods() {
	_bind_store_methods();
	_bind_maintenance_methods();
	ClassDB::bind_method(D_METHOD("configure", "base_url", "service", "api_key", "user_id"), &KomsoftGw::configure);
	ClassDB::bind_method(D_METHOD("reset"), &KomsoftGw::reset);
	ClassDB::bind_method(D_METHOD("set_use_ssl", "enabled"), &KomsoftGw::set_use_ssl);
	ClassDB::bind_method(D_METHOD("get_use_ssl"), &KomsoftGw::get_use_ssl);
	ClassDB::bind_method(D_METHOD("set_timeout", "seconds"), &KomsoftGw::set_timeout);
	ClassDB::bind_method(D_METHOD("get_timeout"), &KomsoftGw::get_timeout);
	ClassDB::bind_method(D_METHOD("set_client_version", "version"), &KomsoftGw::set_client_version);
	ClassDB::bind_method(D_METHOD("get_client_version"), &KomsoftGw::get_client_version);
	ClassDB::bind_method(D_METHOD("set_device_id", "id"), &KomsoftGw::set_device_id);
	ClassDB::bind_method(D_METHOD("get_device_id"), &KomsoftGw::get_device_id);
	ClassDB::bind_method(D_METHOD("get_base_url"), &KomsoftGw::get_base_url);
	ClassDB::bind_method(D_METHOD("get_service"), &KomsoftGw::get_service);
	ClassDB::bind_method(D_METHOD("get_api_key"), &KomsoftGw::get_api_key);
	ClassDB::bind_method(D_METHOD("get_user_id"), &KomsoftGw::get_user_id);

	ClassDB::bind_method(D_METHOD("make_user_id", "display_name"), &KomsoftGw::_make_user_id);
	ClassDB::bind_method(D_METHOD("is_valid_user_id", "user_id"), &KomsoftGw::_is_valid_user_id);
	ClassDB::bind_method(D_METHOD("request_api_key"), &KomsoftGw::request_api_key);
	ClassDB::bind_method(D_METHOD("request_device_token", "access_code", "device_name", "device_type", "metadata"),
			&KomsoftGw::request_device_token, DEFVAL(""), DEFVAL(""), DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("tunnel_url", "device_token"), &KomsoftGw::tunnel_url);
	ClassDB::bind_method(D_METHOD("tunnel_count"), &KomsoftGw::tunnel_count);

	ClassDB::bind_method(D_METHOD("list_leaderboards"), &KomsoftGw::list_leaderboards);
	ClassDB::bind_method(D_METHOD("request_submit_token", "board_key"), &KomsoftGw::request_submit_token);
	ClassDB::bind_method(D_METHOD("submit_score", "board_key", "score", "metadata", "context", "token"),
			&KomsoftGw::submit_score, DEFVAL(Dictionary()), DEFVAL(Dictionary()), DEFVAL(""));
	ClassDB::bind_method(D_METHOD("get_rank", "board_key", "around"), &KomsoftGw::get_rank, DEFVAL(0));
	ClassDB::bind_method(D_METHOD("get_top", "board_key", "period_key", "limit", "cursor"),
			&KomsoftGw::get_top, DEFVAL(""), DEFVAL(50), DEFVAL(""));
	ClassDB::bind_method(D_METHOD("get_distribution", "board_key"), &KomsoftGw::get_distribution);
	ClassDB::bind_method(D_METHOD("get_friends", "board_key", "friend_ids"),
			&KomsoftGw::get_friends, DEFVAL(Array()));

	ClassDB::bind_method(D_METHOD("pump"), &KomsoftGw::pump);
	ClassDB::bind_method(D_METHOD("pending_count"), &KomsoftGw::pending_count);

	// Internal completion callbacks (bound so connect() can target them).
	ClassDB::bind_method(D_METHOD("_on_list_completed"), &KomsoftGw::_on_list_completed);
	ClassDB::bind_method(D_METHOD("_on_token_completed"), &KomsoftGw::_on_token_completed);
	ClassDB::bind_method(D_METHOD("_on_submit_completed"), &KomsoftGw::_on_submit_completed);
	ClassDB::bind_method(D_METHOD("_on_rank_completed"), &KomsoftGw::_on_rank_completed);
	ClassDB::bind_method(D_METHOD("_on_top_completed"), &KomsoftGw::_on_top_completed);
	ClassDB::bind_method(D_METHOD("_on_distribution_completed"), &KomsoftGw::_on_distribution_completed);
	ClassDB::bind_method(D_METHOD("_on_friends_completed"), &KomsoftGw::_on_friends_completed);
	ClassDB::bind_method(D_METHOD("_on_api_key_completed"), &KomsoftGw::_on_api_key_completed);
	ClassDB::bind_method(D_METHOD("_on_request_delivered"), &KomsoftGw::_on_request_delivered);
	ClassDB::bind_method(D_METHOD("_on_device_token_completed"), &KomsoftGw::_on_device_token_completed);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_ssl"), "set_use_ssl", "get_use_ssl");
	ADD_PROPERTY(PropertyInfo(Variant::REAL, "timeout"), "set_timeout", "get_timeout");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "client_version"), "set_client_version", "get_client_version");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "device_id"), "set_device_id", "get_device_id");

	ADD_SIGNAL(MethodInfo("leaderboards_received", PropertyInfo(Variant::ARRAY, "leaderboards")));
	ADD_SIGNAL(MethodInfo("submit_token_received",
			PropertyInfo(Variant::STRING, "token"), PropertyInfo(Variant::INT, "expires_in")));
	ADD_SIGNAL(MethodInfo("score_submitted", PropertyInfo(Variant::DICTIONARY, "result")));
	ADD_SIGNAL(MethodInfo("rank_received", PropertyInfo(Variant::DICTIONARY, "result")));
	ADD_SIGNAL(MethodInfo("top_received",
			PropertyInfo(Variant::ARRAY, "entries"), PropertyInfo(Variant::STRING, "next_cursor")));
	ADD_SIGNAL(MethodInfo("distribution_received", PropertyInfo(Variant::DICTIONARY, "result")));
	ADD_SIGNAL(MethodInfo("friends_received", PropertyInfo(Variant::ARRAY, "entries")));
	ADD_SIGNAL(MethodInfo("api_key_received", PropertyInfo(Variant::STRING, "api_key")));
	ADD_SIGNAL(MethodInfo("device_token_received",
			PropertyInfo(Variant::STRING, "token"), PropertyInfo(Variant::DICTIONARY, "info")));
	ADD_SIGNAL(MethodInfo("request_failed",
			PropertyInfo(Variant::STRING, "endpoint"), PropertyInfo(Variant::INT, "code"),
			PropertyInfo(Variant::STRING, "message")));

	BIND_ENUM_CONSTANT(SORT_ASC);
	BIND_ENUM_CONSTANT(SORT_DESC);
	BIND_ENUM_CONSTANT(OP_BEST);
	BIND_ENUM_CONSTANT(OP_SET);
	BIND_ENUM_CONSTANT(OP_INCR);
	BIND_ENUM_CONSTANT(OP_DECR);
	BIND_ENUM_CONSTANT(PERIOD_ALL_TIME);
	BIND_ENUM_CONSTANT(PERIOD_DAILY);
	BIND_ENUM_CONSTANT(PERIOD_WEEKLY);
	BIND_ENUM_CONSTANT(PERIOD_MONTHLY);
}

// ===========================================================================
// KomsoftGwTunnel — one /v1/tunnel/ws WebSocket
// ===========================================================================

KomsoftGwTunnel::KomsoftGwTunnel() {}

KomsoftGwTunnel::~KomsoftGwTunnel() {
#ifdef MODULE_WEBSOCKET_ENABLED
	if (ws.is_valid() && state != STATE_CLOSED) {
		ws->disconnect_from_host(1001, "going away");
	}
#endif
	_set_registered(false);
}

void KomsoftGwTunnel::_set_registered(bool p_on) {
	if (registered == p_on) {
		return;
	}
	KomsoftGw *gw = KomsoftGw::get_singleton();
	if (gw) {
		if (p_on) {
			gw->_register_tunnel(this);
		} else {
			gw->_unregister_tunnel(this);
		}
	}
	registered = p_on && gw;
}

Error KomsoftGwTunnel::open(const String &p_device_token) {
	KomsoftGw *gw = KomsoftGw::get_singleton();
	ERR_FAIL_COND_V_MSG(!gw, ERR_UNCONFIGURED, "KomsoftGwTunnel: no KomsoftGw singleton.");
	ERR_FAIL_COND_V_MSG(gw->get_base_url().empty() || gw->get_service().empty(), ERR_UNCONFIGURED, "KomsoftGwTunnel: KomsoftGw.configure() first.");
	ERR_FAIL_COND_V_MSG(p_device_token.empty(), ERR_INVALID_PARAMETER, "KomsoftGwTunnel: no device token.");
	const Error err = open_url(gw->tunnel_url(p_device_token), gw->tunnel_headers());
	if (err == OK) {
		token = p_device_token;
	}
	return err;
}

Error KomsoftGwTunnel::reopen() {
	ERR_FAIL_COND_V_MSG(token.empty(), ERR_UNCONFIGURED, "KomsoftGwTunnel: reopen() before open().");
	return open(token);
}

Error KomsoftGwTunnel::open_url(const String &p_url, const Vector<String> &p_headers) {
#ifdef MODULE_WEBSOCKET_ENABLED
	if (ws.is_valid() && state != STATE_CLOSED) {
		ws->disconnect_from_host(1000, "reopening");
	}
	// a new client per socket: nothing queued for the old one leaks into the new
	ws = Ref<WebSocketClient>(WebSocketClient::create());
	ERR_FAIL_COND_V(ws.is_null(), ERR_UNAVAILABLE);
	ws->connect("connection_established", this, "_on_established");
	ws->connect("data_received", this, "_on_data");
	ws->connect("connection_closed", this, "_on_closed");
	ws->connect("connection_error", this, "_on_error");
	ws->connect("server_close_request", this, "_on_close_request");
	close_code = -1;
	close_reason = String();
	url = p_url;
	const Error err = ws->connect_to_url(p_url, Vector<String>(), false, p_headers);
	if (err != OK) {
		state = STATE_CLOSED;
		return err;
	}
	state = STATE_CONNECTING;
	_set_registered(true);
	return OK;
#else
	ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "KomsoftGwTunnel: the WebSocket module is not enabled in this build.");
#endif
}

Error KomsoftGwTunnel::_send(const uint8_t *p_data, int p_size, bool p_text) {
#ifdef MODULE_WEBSOCKET_ENABLED
	ERR_FAIL_COND_V(state != STATE_OPEN || ws.is_null(), ERR_UNCONFIGURED);
	Ref<WebSocketPeer> peer = ws->get_peer(1);
	ERR_FAIL_COND_V(peer.is_null(), ERR_UNCONFIGURED);
	peer->set_write_mode(p_text ? WebSocketPeer::WRITE_MODE_TEXT : WebSocketPeer::WRITE_MODE_BINARY);
	return peer->put_packet(p_data, p_size);
#else
	return ERR_UNAVAILABLE;
#endif
}

Error KomsoftGwTunnel::send_text(const String &p_text) {
	const CharString utf8 = p_text.utf8();
	return _send((const uint8_t *)utf8.get_data(), utf8.length(), true);
}

Error KomsoftGwTunnel::send_binary(const PoolByteArray &p_data) {
	PoolByteArray::Read r = p_data.read();
	return _send(r.ptr(), p_data.size(), false);
}

Error KomsoftGwTunnel::send_bytes(const uint8_t *p_data, int p_size) {
	return _send(p_data, p_size, false);
}

// Our own close: no closed signal (that is for the other end and the network).
void KomsoftGwTunnel::close(int p_code, const String &p_reason) {
#ifdef MODULE_WEBSOCKET_ENABLED
	if (ws.is_valid() && state != STATE_CLOSED) {
		ws->disconnect_from_host(p_code, p_reason);
	}
#endif
	close_code = p_code;
	close_reason = p_reason;
	state = STATE_CLOSED;
	_set_registered(false);
}

void KomsoftGwTunnel::poll() {
#ifdef MODULE_WEBSOCKET_ENABLED
	if (ws.is_valid() && state != STATE_CLOSED) {
		Ref<KomsoftGwTunnel> keep(this); // a handler may drop the last reference
		Ref<WebSocketClient> keep_ws = ws; // or reopen (a new client)
		keep_ws->poll();
	}
#endif
}

void KomsoftGwTunnel::_finish_close(bool p_clean) {
	if (state == STATE_CLOSED) {
		return;
	}
	state = STATE_CLOSED;
	_set_registered(false);
	if (listener) {
		listener->tunnel_closed(close_code, close_reason, p_clean);
	}
	emit_signal("closed", close_code, close_reason, p_clean);
}

void KomsoftGwTunnel::_on_established(String) {
	state = STATE_OPEN;
	if (listener) {
		listener->tunnel_opened();
	}
	emit_signal("opened");
}

void KomsoftGwTunnel::_on_data() {
#ifdef MODULE_WEBSOCKET_ENABLED
	Ref<WebSocketPeer> peer = ws->get_peer(1);
	while (peer.is_valid() && peer->get_available_packet_count() > 0) {
		const uint8_t *buf = nullptr;
		int len = 0;
		if (peer->get_packet(&buf, len) != OK) {
			break;
		}
		if (peer->was_string_packet()) {
			String text;
			text.parse_utf8((const char *)buf, len);
			if (text.find("\"system.maintenance\"") >= 0 && KomsoftGw::get_singleton()) {
				Variant v;
				String err;
				int line = 0;
				if (JSON::parse(text, v, err, line) == OK && v.get_type() == Variant::DICTIONARY &&
						String(Dictionary(v).get("type", "")) == "system.maintenance") {
					KomsoftGw::get_singleton()->_on_maintenance_notice(Dictionary(v).get("payload", Dictionary()));
				}
			}
			if (listener) {
				listener->tunnel_text(text);
			}
			emit_signal("text_received", text);
		} else {
			if (listener) {
				listener->tunnel_binary(buf, len);
			}
			PoolByteArray data;
			data.resize(len);
			if (len > 0) {
				PoolByteArray::Write w = data.write();
				memcpy(w.ptr(), buf, len);
			}
			emit_signal("binary_received", data);
		}
		if (state != STATE_OPEN) {
			break; // a handler closed or reopened it
		}
	}
#endif
}

void KomsoftGwTunnel::_on_close_request(int p_code, String p_reason) {
	close_code = p_code;
	close_reason = p_reason;
}

void KomsoftGwTunnel::_on_closed(bool p_clean) {
	_finish_close(p_clean);
}

void KomsoftGwTunnel::_on_error() {
	if (close_reason.empty()) {
		close_reason = state == STATE_CONNECTING ? "could not connect" : "connection error";
	}
	_finish_close(false);
}

KomsoftGwTunnel::State KomsoftGwTunnel::get_state() const { return state; }
bool KomsoftGwTunnel::is_open() const { return state == STATE_OPEN; }
String KomsoftGwTunnel::get_url() const { return url; }
String KomsoftGwTunnel::get_token() const { return token; }
int KomsoftGwTunnel::get_close_code() const { return close_code; }
String KomsoftGwTunnel::get_close_reason() const { return close_reason; }
void KomsoftGwTunnel::set_listener(Listener *p_listener) { listener = p_listener; }

void KomsoftGwTunnel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("open", "device_token"), &KomsoftGwTunnel::open);
	ClassDB::bind_method(D_METHOD("reopen"), &KomsoftGwTunnel::reopen);
	ClassDB::bind_method(D_METHOD("send_text", "text"), &KomsoftGwTunnel::send_text);
	ClassDB::bind_method(D_METHOD("send_binary", "data"), &KomsoftGwTunnel::send_binary);
	ClassDB::bind_method(D_METHOD("close", "code", "reason"), &KomsoftGwTunnel::close, DEFVAL(1000), DEFVAL(""));
	ClassDB::bind_method(D_METHOD("poll"), &KomsoftGwTunnel::poll);
	ClassDB::bind_method(D_METHOD("get_state"), &KomsoftGwTunnel::get_state);
	ClassDB::bind_method(D_METHOD("is_open"), &KomsoftGwTunnel::is_open);
	ClassDB::bind_method(D_METHOD("get_url"), &KomsoftGwTunnel::get_url);
	ClassDB::bind_method(D_METHOD("get_token"), &KomsoftGwTunnel::get_token);
	ClassDB::bind_method(D_METHOD("get_close_code"), &KomsoftGwTunnel::get_close_code);
	ClassDB::bind_method(D_METHOD("get_close_reason"), &KomsoftGwTunnel::get_close_reason);

	ClassDB::bind_method(D_METHOD("_on_established"), &KomsoftGwTunnel::_on_established);
	ClassDB::bind_method(D_METHOD("_on_data"), &KomsoftGwTunnel::_on_data);
	ClassDB::bind_method(D_METHOD("_on_closed"), &KomsoftGwTunnel::_on_closed);
	ClassDB::bind_method(D_METHOD("_on_error"), &KomsoftGwTunnel::_on_error);
	ClassDB::bind_method(D_METHOD("_on_close_request"), &KomsoftGwTunnel::_on_close_request);

	ADD_SIGNAL(MethodInfo("opened"));
	ADD_SIGNAL(MethodInfo("text_received", PropertyInfo(Variant::STRING, "text")));
	ADD_SIGNAL(MethodInfo("binary_received", PropertyInfo(Variant::POOL_BYTE_ARRAY, "data")));
	ADD_SIGNAL(MethodInfo("closed", PropertyInfo(Variant::INT, "code"), PropertyInfo(Variant::STRING, "reason"), PropertyInfo(Variant::BOOL, "clean")));

	BIND_ENUM_CONSTANT(STATE_CLOSED);
	BIND_ENUM_CONSTANT(STATE_CONNECTING);
	BIND_ENUM_CONSTANT(STATE_OPEN);
}

// ===========================================================================
// KomsoftGwNode — pumps the singleton every frame
// ===========================================================================

KomsoftGwNode::KomsoftGwNode() {}

void KomsoftGwNode::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			set_process(true);
		} break;

		case NOTIFICATION_PROCESS: {
			if (KomsoftGw::get_singleton()) {
				KomsoftGw::get_singleton()->pump();
			}
		} break;
	}
}

void KomsoftGwNode::_bind_methods() {}

// ===========================================================================
// doctest unit tests (compiled only in DOCTEST builds; see SConstruct)
// ===========================================================================

#ifdef DOCTEST
#include "doctest/doctest_godot.h"
#ifdef MODULE_WEBSOCKET_ENABLED
#include "modules/websocket/websocket_server.h"
#endif
#include "core/io/stream_peer_tcp.h"
#include "core/io/tcp_server.h"
#include "core/message_queue.h"

// ---------------------------------------------------------------------------
// URL joining
// ---------------------------------------------------------------------------

TEST_CASE("[komsoftgw] kgw_join_url concatenates base and path") {
	CHECK(kgw_join_url("https://api.example.com", "/v1/leaderboards") == "https://api.example.com/v1/leaderboards");
}

TEST_CASE("[komsoftgw] kgw_join_url trims a single trailing slash on the base") {
	CHECK(kgw_join_url("https://api.example.com/", "/v1/x") == "https://api.example.com/v1/x");
}

TEST_CASE("[komsoftgw] kgw_join_url leaves a slash-free base untouched") {
	CHECK(kgw_join_url("http://localhost:8080", "/health") == "http://localhost:8080/health");
}

// ---------------------------------------------------------------------------
// Header construction (gateway requires UA + X-Client-Version on every /v1 call)
// ---------------------------------------------------------------------------

static bool kgw_has_header(const Vector<String> &h, const String &prefix) {
	for (int i = 0; i < h.size(); i++) {
		if (h[i].begins_with(prefix)) {
			return true;
		}
	}
	return false;
}

TEST_CASE("[komsoftgw] _make_headers always include the required client headers") {
	KomsoftGw *gw = memnew(KomsoftGw);
	gw->configure("http://x", "testsvc", "secret-key", "uid");
	Vector<String> h = gw->_make_headers(false);
	CHECK(kgw_has_header(h, "User-Agent:"));
	CHECK(kgw_has_header(h, "X-Client-Version:"));
	CHECK(kgw_has_header(h, "X-Device-Id:"));
	CHECK(kgw_has_header(h, "User-Agent: testsvc;Godot ("));
	memdelete(gw);
}

TEST_CASE("[komsoftgw] _make_headers include the api key when set") {
	KomsoftGw *gw = memnew(KomsoftGw);
	gw->configure("http://x", "svc", "secret-key", "uid");
	Vector<String> h = gw->_make_headers(false);
	bool found = false;
	for (int i = 0; i < h.size(); i++) {
		if (h[i] == "x-api-key: secret-key") {
			found = true;
		}
	}
	CHECK(found);
	memdelete(gw);
}

TEST_CASE("[komsoftgw] _make_headers omit the api key when empty") {
	KomsoftGw *gw = memnew(KomsoftGw);
	gw->configure("http://x", "svc", "", "uid");
	Vector<String> h = gw->_make_headers(false);
	CHECK_FALSE(kgw_has_header(h, "x-api-key:"));
	memdelete(gw);
}

TEST_CASE("[komsoftgw] _make_headers add Content-Type only for JSON bodies") {
	KomsoftGw *gw = memnew(KomsoftGw);
	gw->configure("http://x", "svc", "k", "uid");
	CHECK_FALSE(kgw_has_header(gw->_make_headers(false), "Content-Type:"));
	CHECK(kgw_has_header(gw->_make_headers(true), "Content-Type: application/json"));
	memdelete(gw);
}

// ---------------------------------------------------------------------------
// Success predicate
// ---------------------------------------------------------------------------

TEST_CASE("[komsoftgw] kgw_is_ok accepts only 2xx on a transport success") {
	CHECK(kgw_is_ok(BasicHTTPRequest::RESULT_SUCCESS, 200));
	CHECK(kgw_is_ok(BasicHTTPRequest::RESULT_SUCCESS, 201));
	CHECK(kgw_is_ok(BasicHTTPRequest::RESULT_SUCCESS, 299));
}

TEST_CASE("[komsoftgw] kgw_is_ok rejects non-2xx status codes") {
	CHECK_FALSE(kgw_is_ok(BasicHTTPRequest::RESULT_SUCCESS, 401));
	CHECK_FALSE(kgw_is_ok(BasicHTTPRequest::RESULT_SUCCESS, 403));
	CHECK_FALSE(kgw_is_ok(BasicHTTPRequest::RESULT_SUCCESS, 503));
}

TEST_CASE("[komsoftgw] kgw_is_ok rejects transport failures regardless of code") {
	CHECK_FALSE(kgw_is_ok(BasicHTTPRequest::RESULT_TIMEOUT, 200));
	CHECK_FALSE(kgw_is_ok(BasicHTTPRequest::RESULT_CANT_CONNECT, 200));
}

// ---------------------------------------------------------------------------
// UTF-8 / JSON helpers
// ---------------------------------------------------------------------------

TEST_CASE("[komsoftgw] kgw_string_from_utf8 decodes ASCII bytes") {
	PoolByteArray b;
	b.push_back('H');
	b.push_back('i');
	CHECK(kgw_string_from_utf8(b) == "Hi");
}

TEST_CASE("[komsoftgw] kgw_string_from_utf8 handles an empty body") {
	PoolByteArray b;
	CHECK(kgw_string_from_utf8(b) == "");
}

TEST_CASE("[komsoftgw] kgw_parse_json parses a JSON object into a Dictionary") {
	Dictionary d = kgw_parse_json("{\"rank\":3,\"total\":42,\"periodKey\":\"2026-W32\"}");
	REQUIRE(d.has("rank"));
	CHECK((int)d["rank"] == 3);
	CHECK((int)d["total"] == 42);
	CHECK(String(d["periodKey"]) == "2026-W32");
}

TEST_CASE("[komsoftgw] kgw_parse_json returns an empty dict for a non-object top level") {
	// The gateway always returns objects; arrays/scalars are treated as no data.
	CHECK(kgw_parse_json("[1,2,3]").empty());
	CHECK(kgw_parse_json("\"just a string\"").empty());
}

TEST_CASE("[komsoftgw] kgw_parse_json returns an empty dict on malformed JSON") {
	CHECK(kgw_parse_json("{not valid").empty());
	CHECK(kgw_parse_json("").empty());
}

// ---------------------------------------------------------------------------
// Singleton: config + action queue (no networking — pump() is not called).
// Tests reuse the singleton and reset() it for isolation rather than churning
// instances (which would clobber the engine-owned singleton).
// ---------------------------------------------------------------------------

// Return the singleton, creating a throwaway one only if the engine hasn't yet.
static KomsoftGw *kgw_test_singleton() {
	if (!KomsoftGw::get_singleton()) {
		memnew(KomsoftGw); // owned by the singleton; leaked intentionally for the test run
	}
	KomsoftGw *gw = KomsoftGw::get_singleton();
	gw->reset();
	return gw;
}

TEST_CASE("[komsoftgw] reset restores sane defaults") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->set_use_ssl(false);
	gw->set_timeout(1.0);
	gw->configure("http://x", "svc", "key", "uid");
	gw->reset();
	CHECK(gw->get_use_ssl() == true);
	CHECK(gw->get_timeout() == 15.0);
	CHECK(gw->pending_count() == 0);
}

TEST_CASE("[komsoftgw] setters round-trip through getters") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->set_use_ssl(false);
	gw->set_timeout(5.0);
	CHECK_FALSE(gw->get_use_ssl());
	CHECK(gw->get_timeout() == 5.0);
}

TEST_CASE("[komsoftgw] actions are queued until pumped") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://localhost:8080", "pingpal", "key", "abc123xyz Alice");
	CHECK(gw->pending_count() == 0);
	// Each call enqueues one action; nothing is issued because pump() never runs.
	gw->list_leaderboards();
	gw->submit_score("wk", 100, Dictionary(), Dictionary(), "");
	gw->get_rank("wk", 3);
	CHECK(gw->pending_count() == 3);
	// reset() drops the queue without issuing anything.
	gw->reset();
	CHECK(gw->pending_count() == 0);
}

// ---------------------------------------------------------------------------
// Identity: user id, API key, device token
// ---------------------------------------------------------------------------

// Records the signals the tests wait for (bound methods need a registered class).
class KgwTestProbe : public Object {
	GDCLASS(KgwTestProbe, Object);

public:
	String api_key, token, failed_endpoint, failed_message;
	int failed_code = 0;
	Dictionary token_info;
	Ref<KomsoftGwTunnel> held; // dropped from the closed handler
	int closed_count = 0;

	void _api_key(String p_key) { api_key = p_key; }
	void _token(String p_token, Dictionary p_info) {
		token = p_token;
		token_info = p_info;
	}
	void _failed(String p_endpoint, int p_code, String p_message) {
		failed_endpoint = p_endpoint;
		failed_code = p_code;
		failed_message = p_message;
	}
	void _closed_drop(int, String, bool) {
		closed_count++;
		held.unref();
	}

	// WebSocketServer side of the loopback test
	int peer = 0;
	Vector<String> server_text;
	Vector<PoolByteArray> server_binary;
	Ref<WebSocketServer> server;
	void _client_connected(int p_id, String) { peer = p_id; }
	void _server_data(int p_id) {
		Ref<WebSocketPeer> wp = server->get_peer(p_id);
		while (wp->get_available_packet_count() > 0) {
			const uint8_t *buf = nullptr;
			int len = 0;
			wp->get_packet(&buf, len);
			if (wp->was_string_packet()) {
				String s;
				s.parse_utf8((const char *)buf, len);
				server_text.push_back(s);
			} else {
				PoolByteArray b;
				b.resize(len);
				memcpy(b.write().ptr(), buf, len);
				server_binary.push_back(b);
			}
		}
	}

	static void _bind_methods() {
		ClassDB::bind_method(D_METHOD("_api_key"), &KgwTestProbe::_api_key);
		ClassDB::bind_method(D_METHOD("_token"), &KgwTestProbe::_token);
		ClassDB::bind_method(D_METHOD("_failed"), &KgwTestProbe::_failed);
		ClassDB::bind_method(D_METHOD("_closed_drop"), &KgwTestProbe::_closed_drop);
		ClassDB::bind_method(D_METHOD("_client_connected"), &KgwTestProbe::_client_connected);
		ClassDB::bind_method(D_METHOD("_server_data"), &KgwTestProbe::_server_data);
	}
};

static KgwTestProbe *kgw_probe() {
	if (!ClassDB::class_exists("KgwTestProbe")) {
		ClassDB::register_class<KgwTestProbe>();
	}
	return memnew(KgwTestProbe);
}

static PoolByteArray kgw_bytes(const String &p_s) {
	const CharString c = p_s.utf8();
	PoolByteArray b;
	b.resize(c.length());
	if (c.length() > 0) {
		memcpy(b.write().ptr(), c.get_data(), c.length());
	}
	return b;
}

TEST_CASE("[komsoftgw] make_user_id makes the gateway's format: 9 alphanumerics, a space, the name in <>") {
	const String id = KomsoftGw::make_user_id("Red Tiger 42");
	CHECK(KomsoftGw::is_valid_user_id(id));
	CHECK(id.ends_with(" <Red Tiger 42>"));
	CHECK(id.length() == 9 + 1 + String("<Red Tiger 42>").length());
	CHECK(KomsoftGw::make_user_id("").ends_with(" <Player>")); // a name is required
	CHECK(KomsoftGw::is_valid_user_id(KomsoftGw::make_user_id("<x>"))); // no nested <>
	// regression: back to back (the same microsecond) they must still differ
	for (int i = 0; i < 200; i++) {
		CHECK(KomsoftGw::make_user_id("a") != KomsoftGw::make_user_id("a"));
	}
}

TEST_CASE("[komsoftgw] is_valid_user_id follows the gateway (discord.rs parse_user_id)") {
	CHECK(KomsoftGw::is_valid_user_id("a1b2c3d4e <Player>"));
	CHECK(KomsoftGw::is_valid_user_id("ABCDEFGHI <P>"));
	CHECK_FALSE(KomsoftGw::is_valid_user_id("abc123xyz TestPlayer")); // the name must be in <>
	CHECK_FALSE(KomsoftGw::is_valid_user_id("a1b2c3d4 <Player>")); // 8 characters
	CHECK_FALSE(KomsoftGw::is_valid_user_id("a1b2c3d4e5 <Player>")); // 10
	CHECK_FALSE(KomsoftGw::is_valid_user_id("a1b2-3d4e <Player>")); // not alphanumeric
	CHECK_FALSE(KomsoftGw::is_valid_user_id("a1b2c3d4e <>")); // an empty name
	CHECK_FALSE(KomsoftGw::is_valid_user_id("a1b2c3d4e"));
	CHECK_FALSE(KomsoftGw::is_valid_user_id(""));
}

TEST_CASE("[komsoftgw] request_api_key posts {user_id, service} without a key; a bad user id queues nothing") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://localhost:8080/", "karateka", "", "notvalid");
	_print_error_enabled = false;
	gw->request_api_key();
	_print_error_enabled = true;
	CHECK(gw->pending_count() == 0);
	gw->configure("http://localhost:8080/", "karateka", "", "a1b2c3d4e <Player>");
	gw->request_api_key();
	const Array q = gw->_queued_actions();
	REQUIRE(q.size() == 1);
	const Dictionary a = q[0];
	CHECK(String(a["url"]) == "http://localhost:8080/v1/request-api-key");
	CHECK((int)a["method"] == HTTPClient::METHOD_POST);
	const Dictionary body = kgw_parse_json(a["body"]);
	CHECK(String(body["user_id"]) == "a1b2c3d4e <Player>");
	CHECK(String(body["service"]) == "karateka");
	const Array h = a["headers"];
	for (int i = 0; i < h.size(); i++) {
		CHECK_FALSE(String(h[i]).begins_with("x-api-key:"));
	}
	gw->reset();
}

TEST_CASE("[komsoftgw] the API key response is stored and used by the next calls; a failure keeps the old one") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://x", "karateka", "", "a1b2c3d4e <Player>");
	KgwTestProbe *probe = kgw_probe();
	gw->connect("api_key_received", probe, "_api_key");
	gw->connect("request_failed", probe, "_failed");
	gw->call("_on_api_key_completed", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(), kgw_bytes("{\"api_key\":\"k-123\",\"expires_at\":null}"));
	CHECK(probe->api_key == "k-123");
	CHECK(gw->get_api_key() == "k-123");
	CHECK(kgw_has_header(gw->_make_headers(false), "x-api-key: k-123"));
	// an empty pool
	gw->call("_on_api_key_completed", BasicHTTPRequest::RESULT_SUCCESS, 503, PoolStringArray(), kgw_bytes("{\"error\":\"No API keys available. Please contact support.\"}"));
	CHECK(probe->failed_endpoint == "api_key");
	CHECK(probe->failed_code == 503);
	CHECK(probe->failed_message.begins_with("No API keys available"));
	CHECK(gw->get_api_key() == "k-123");
	// a 200 without a key is a failure too, not an empty key
	gw->call("_on_api_key_completed", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(), kgw_bytes("{}"));
	CHECK(probe->failed_message == "no api_key in the response");
	CHECK(gw->get_api_key() == "k-123");
	gw->disconnect("api_key_received", probe, "_api_key");
	gw->disconnect("request_failed", probe, "_failed");
	memdelete(probe);
	gw->reset();
}

TEST_CASE("[komsoftgw] a 2xx with a broken body is a failure, not an empty result") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://x", "karateka", "k", "a1b2c3d4e <Player>");
	KgwTestProbe *probe = kgw_probe();
	gw->connect("request_failed", probe, "_failed");
	const char *callbacks[][2] = { { "_on_list_completed", "list" }, { "_on_token_completed", "token" }, { "_on_submit_completed", "submit" },
		{ "_on_rank_completed", "rank" }, { "_on_top_completed", "top" }, { "_on_distribution_completed", "distribution" },
		{ "_on_friends_completed", "friends" } };
	for (int i = 0; i < 7; i++) {
		probe->failed_endpoint = "";
		gw->call(callbacks[i][0], BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(), kgw_bytes("{\"truncated\": [1, 2, "));
		CHECK_MESSAGE(probe->failed_endpoint == callbacks[i][1], callbacks[i][0]);
		CHECK(probe->failed_code == 200);
		CHECK(probe->failed_message.begins_with("invalid response"));
		// a valid object is not a failure
		probe->failed_endpoint = "";
		gw->call(callbacks[i][0], BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(), kgw_bytes("{}"));
		CHECK(probe->failed_endpoint == "");
	}
	gw->disconnect("request_failed", probe, "_failed");
	memdelete(probe);
	gw->reset();
}

TEST_CASE("[komsoftgw] request_device_token needs the key; posts the room code and this device, authorised by the key") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://x", "karateka", "", "a1b2c3d4e <Player>");
	_print_error_enabled = false;
	gw->request_device_token("ROOM42", "", "", Dictionary());
	_print_error_enabled = true;
	CHECK(gw->pending_count() == 0);
	gw->configure("http://x", "karateka", "k-123", "a1b2c3d4e <Player>");
	gw->set_device_id("dev-7");
	Dictionary meta;
	meta["level"] = "tower";
	gw->request_device_token("ROOM42", "Player A", "desktop", meta);
	const Array q = gw->_queued_actions();
	REQUIRE(q.size() == 1);
	const Dictionary a = q[0];
	CHECK(String(a["url"]) == "http://x/v1/p2p/device-token");
	const Dictionary body = kgw_parse_json(a["body"]);
	CHECK(String(body["user_id"]) == "a1b2c3d4e <Player>");
	CHECK(String(body["service"]) == "karateka");
	CHECK(String(body["access_code"]) == "ROOM42");
	CHECK(String(body["device_id"]) == "dev-7");
	CHECK(String(body["device_name"]) == "Player A");
	CHECK(String(body["device_type"]) == "desktop");
	CHECK(String(Dictionary(body["metadata"])["level"]) == "tower");
	bool keyed = false;
	const Array h = a["headers"];
	for (int i = 0; i < h.size(); i++) {
		keyed = keyed || String(h[i]) == "x-api-key: k-123";
	}
	CHECK(keyed);
	gw->reset();
	gw->set_device_id("komsoftgw-client");
}

TEST_CASE("[komsoftgw] the device token response gives the token and the rest; a 401 is a failure (ask for the key again)") {
	KomsoftGw *gw = kgw_test_singleton();
	KgwTestProbe *probe = kgw_probe();
	gw->connect("device_token_received", probe, "_token");
	gw->connect("request_failed", probe, "_failed");
	gw->call("_on_device_token_completed", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(),
			kgw_bytes("{\"device_token\":\"eyJ.abc.def\",\"namespace\":\"karateka:ROOM42\",\"expires_at\":\"2026-12-14T00:00:00Z\",\"server_peer_id\":\"p\",\"server_addrs\":[]}"));
	CHECK(probe->token == "eyJ.abc.def");
	CHECK(String(probe->token_info["namespace"]) == "karateka:ROOM42");
	gw->call("_on_device_token_completed", BasicHTTPRequest::RESULT_SUCCESS, 401, PoolStringArray(), kgw_bytes("{\"error\":\"Invalid API key\"}"));
	CHECK(probe->failed_endpoint == "device_token");
	CHECK(probe->failed_code == 401);
	gw->disconnect("device_token_received", probe, "_token");
	gw->disconnect("request_failed", probe, "_failed");
	memdelete(probe);
	gw->reset();
}

// ---------------------------------------------------------------------------
// Over a real (local) HTTP connection
// ---------------------------------------------------------------------------

// A one-request-per-connection HTTP server on 127.0.0.1 answering every request
// with one canned response; it records what it was sent.
struct KgwFakeHttp {
	Ref<TCP_Server> server;
	Vector<Ref<StreamPeerTCP>> conns;
	Vector<String> buffers;
	Vector<String> requests;
	int port = 0;
	int status = 200;
	String body = "{}";
	KgwFakeHttp() {
		server.instance();
		for (int p = 18990; p < 19030 && !port; p++) {
			if (server->listen(p, IP_Address("127.0.0.1")) == OK) {
				port = p;
			}
		}
	}
	~KgwFakeHttp() { server->stop(); }
	void poll() {
		while (server->is_connection_available()) {
			conns.push_back(server->take_connection());
			buffers.push_back(String());
		}
		for (int i = conns.size() - 1; i >= 0; i--) {
			Ref<StreamPeerTCP> c = conns[i];
			const int n = c->get_available_bytes();
			if (n > 0) {
				Vector<uint8_t> b;
				b.resize(n);
				int got = 0;
				c->get_partial_data(b.ptrw(), n, got);
				String s;
				s.parse_utf8((const char *)b.ptr(), got);
				buffers.write[i] += s;
			}
			const String &req = buffers[i];
			const int head_end = req.find("\r\n\r\n");
			if (head_end < 0) {
				continue;
			}
			int length = 0;
			const int cl = req.findn("content-length:");
			if (cl >= 0 && cl < head_end) {
				length = req.substr(cl + 15, req.find("\r\n", cl) - cl - 15).strip_edges().to_int();
			}
			if (req.utf8().length() < head_end + 4 + length) {
				continue;
			}
			requests.push_back(req);
			const CharString out_body = body.utf8();
			const String head = "HTTP/1.1 " + itos(status) + " X\r\nContent-Type: application/json\r\nContent-Length: " + itos(out_body.length()) + "\r\nConnection: close\r\n\r\n";
			const CharString out_head = head.utf8();
			c->put_data((const uint8_t *)out_head.get_data(), out_head.length());
			c->put_data((const uint8_t *)out_body.get_data(), out_body.length());
			conns.remove(i);
			buffers.remove(i);
		}
	}
	// pump like a frame: the client's pump, the server, then the deferred calls
	// (the engine flushes the message queue after the frame's processing)
	template <class F>
	bool run_until(F p_done, int p_ms = 5000) {
		const uint64_t end = OS::get_singleton()->get_ticks_msec() + p_ms;
		while (!p_done() && OS::get_singleton()->get_ticks_msec() < end) {
			KomsoftGw::get_singleton()->pump();
			poll();
			MessageQueue::get_singleton()->flush();
			OS::get_singleton()->delay_usec(1000);
		}
		return p_done();
	}
};

TEST_CASE("[komsoftgw] over HTTP: the result reaches the signal (the pump freed the request before its deferred result)") {
	// regression: BasicHTTPRequest delivers through call_deferred("_request_done");
	// pump() dropped the request the moment poll() said done, so it was freed first
	// and no call ever delivered its result
	KomsoftGw *gw = kgw_test_singleton();
	KgwFakeHttp http;
	REQUIRE(http.port != 0);
	http.body = "{\"api_key\":\"k-live\",\"expires_at\":null}";
	gw->configure("http://127.0.0.1:" + itos(http.port), "karateka", "", "a1b2c3d4e <Player>");
	gw->set_use_ssl(false);
	KgwTestProbe *probe = kgw_probe();
	gw->connect("api_key_received", probe, "_api_key");
	gw->connect("request_failed", probe, "_failed");
	gw->request_api_key();
	CHECK(http.run_until([&] { return !probe->api_key.empty() || !probe->failed_endpoint.empty(); }));
	CHECK(probe->api_key == "k-live");
	CHECK(gw->get_api_key() == "k-live");
	REQUIRE(http.requests.size() == 1);
	CHECK(http.requests[0].begins_with("POST /v1/request-api-key HTTP/1.1"));
	CHECK(http.requests[0].find("User-Agent: karateka;Godot (") >= 0);
	CHECK(http.requests[0].find("\"user_id\":\"a1b2c3d4e <Player>\"") >= 0);
	CHECK(http.run_until([&] { return gw->pending_count() == 0; }, 1000)); // nothing left behind

	// an error status reaches request_failed the same way (a leaderboard call too)
	http.status = 401;
	http.body = "{\"error\":\"Invalid API key\"}";
	gw->get_rank("weekly", 0);
	CHECK(http.run_until([&] { return !probe->failed_endpoint.empty(); }));
	CHECK(probe->failed_endpoint == "rank");
	CHECK(probe->failed_code == 401);
	CHECK(probe->failed_message == "Invalid API key");
	CHECK(http.run_until([&] { return gw->pending_count() == 0; }, 1000));
	gw->disconnect("api_key_received", probe, "_api_key");
	gw->disconnect("request_failed", probe, "_failed");
	memdelete(probe);
	gw->reset();
}

// ---------------------------------------------------------------------------
// Tunnel
// ---------------------------------------------------------------------------

TEST_CASE("[komsoftgw] tunnel_url: the base URL as ws(s)://, the token and service escaped") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://localhost:8080/", "karateka", "k", "a1b2c3d4e <P>");
	CHECK(gw->tunnel_url("abc.def") == "ws://localhost:8080/v1/tunnel/ws?token=abc.def&service=karateka");
	gw->configure("https://gw.example.com", "my svc", "k", "a1b2c3d4e <P>");
	CHECK(gw->tunnel_url("a+b/c=") == "wss://gw.example.com/v1/tunnel/ws?token=a%2Bb%2Fc%3D&service=my%20svc");
	gw->configure("gw.example.com", "s", "k", "a1b2c3d4e <P>"); // no scheme: use_ssl decides
	CHECK(gw->tunnel_url("t").begins_with("wss://gw.example.com/"));
	gw->set_use_ssl(false);
	CHECK(gw->tunnel_url("t").begins_with("ws://gw.example.com/"));
	gw->reset();
}

TEST_CASE("[komsoftgw] tunnel_headers: the client headers the gateway wants, never the key") {
	KomsoftGw *gw = kgw_test_singleton();
	gw->configure("http://x", "karateka", "secret", "a1b2c3d4e <P>");
	const Vector<String> h = gw->tunnel_headers();
	CHECK(kgw_has_header(h, "User-Agent: karateka;Godot ("));
	CHECK(kgw_has_header(h, "X-Client-Version:"));
	CHECK(kgw_has_header(h, "X-Device-Id:"));
	CHECK_FALSE(kgw_has_header(h, "x-api-key:"));
	CHECK_FALSE(kgw_has_header(h, "Content-Type:"));
	gw->reset();
}

TEST_CASE("[komsoftgw] a tunnel can't open without a config or a token") {
	KomsoftGw *gw = kgw_test_singleton();
	Ref<KomsoftGwTunnel> t;
	t.instance();
	_print_error_enabled = false;
	CHECK(t->open("tok") == ERR_UNCONFIGURED);
	gw->configure("http://localhost:1", "karateka", "k", "a1b2c3d4e <P>");
	CHECK(t->open("") == ERR_INVALID_PARAMETER);
	CHECK(t->reopen() == ERR_UNCONFIGURED);
	CHECK(t->send_text("x") == ERR_UNCONFIGURED); // not open
	_print_error_enabled = true;
	CHECK(t->get_state() == KomsoftGwTunnel::STATE_CLOSED);
	CHECK(gw->tunnel_count() == 0);
	gw->reset();
}

#ifdef MODULE_WEBSOCKET_ENABLED
struct KgwTestListener : public KomsoftGwTunnel::Listener {
	int opened = 0, closed = 0, close_code = 0;
	String close_reason;
	bool clean = false;
	Vector<String> text;
	Vector<PoolByteArray> binary;
	void tunnel_opened() override { opened++; }
	void tunnel_text(const String &p_text) override { text.push_back(p_text); }
	void tunnel_binary(const uint8_t *p_data, int p_size) override {
		PoolByteArray b;
		b.resize(p_size);
		memcpy(b.write().ptr(), p_data, p_size);
		binary.push_back(b);
	}
	void tunnel_closed(int p_code, const String &p_reason, bool p_clean) override {
		closed++;
		close_code = p_code;
		close_reason = p_reason;
		clean = p_clean;
	}
};

// A local WebSocketServer on a free port; the tunnel is pumped by KomsoftGw.pump().
struct KgwLoopback {
	KgwTestProbe *probe = kgw_probe();
	int port = 0;
	KgwLoopback() {
		probe->server = Ref<WebSocketServer>(WebSocketServer::create());
		probe->server->connect("client_connected", probe, "_client_connected");
		probe->server->connect("data_received", probe, "_server_data");
		for (int p = 18950; p < 18990 && !port; p++) {
			if (probe->server->listen(p) == OK) {
				port = p;
			}
		}
	}
	~KgwLoopback() {
		probe->server->stop();
		probe->server.unref();
		memdelete(probe);
	}
	template <class F>
	bool pump_until(F p_done, int p_ms = 3000) {
		const uint64_t end = OS::get_singleton()->get_ticks_msec() + p_ms;
		while (!p_done() && OS::get_singleton()->get_ticks_msec() < end) {
			probe->server->poll();
			KomsoftGw::get_singleton()->pump();
			OS::get_singleton()->delay_usec(1000);
		}
		return p_done();
	}
};

TEST_CASE("[komsoftgw] tunnel loopback: opens, text and binary both ways, the server's close code reaches the app") {
	KomsoftGw *gw = kgw_test_singleton();
	KgwLoopback lb;
	REQUIRE(lb.port != 0);
	gw->configure("http://127.0.0.1:" + itos(lb.port), "karateka", "k", "a1b2c3d4e <P>");
	gw->set_use_ssl(false);
	Ref<KomsoftGwTunnel> t;
	t.instance();
	KgwTestListener l;
	t->set_listener(&l);
	REQUIRE(t->open("tok-1") == OK);
	CHECK(t->get_state() == KomsoftGwTunnel::STATE_CONNECTING);
	CHECK(gw->tunnel_count() == 1); // polled by the pump
	REQUIRE(lb.pump_until([&] { return t->is_open() && lb.probe->peer != 0; }));
	CHECK(l.opened == 1);
	CHECK(t->get_url().ends_with("/v1/tunnel/ws?token=tok-1&service=karateka"));

	// client -> server: text stays text, binary stays binary (bin! frames start with 'b')
	CHECK(t->send_text("{\"t\":\"race.hello\"}") == OK);
	PoolByteArray bin = kgw_bytes("bin!\x01");
	bin.push_back(0);
	bin.push_back(255);
	CHECK(t->send_binary(bin) == OK);
	REQUIRE(lb.pump_until([&] { return lb.probe->server_text.size() == 1 && lb.probe->server_binary.size() == 1; }));
	CHECK(lb.probe->server_text[0] == "{\"t\":\"race.hello\"}");
	CHECK(lb.probe->server_binary[0].size() == 7);
	CHECK(lb.probe->server_binary[0][6] == 255);

	// server -> client
	Ref<WebSocketPeer> sp = lb.probe->server->get_peer(lb.probe->peer);
	sp->set_write_mode(WebSocketPeer::WRITE_MODE_TEXT);
	const CharString hi = String("{\"t\":\"race.start\"}").utf8();
	sp->put_packet((const uint8_t *)hi.get_data(), hi.length());
	sp->set_write_mode(WebSocketPeer::WRITE_MODE_BINARY);
	const uint8_t raw[3] = { 0x7B, 0, 9 }; // a binary message starting with '{' stays binary
	sp->put_packet(raw, 3);
	REQUIRE(lb.pump_until([&] { return l.text.size() == 1 && l.binary.size() == 1; }));
	CHECK(l.text[0] == "{\"t\":\"race.start\"}");
	CHECK(l.binary[0].size() == 3);
	CHECK(l.binary[0][2] == 9);

	// the gateway closes it (e.g. a replaced slot): the app gets the code and reason
	lb.probe->server->disconnect_peer(lb.probe->peer, 4001, "replaced");
	REQUIRE(lb.pump_until([&] { return l.closed == 1; }));
	CHECK(l.close_code == 4001);
	CHECK(l.close_reason == "replaced");
	CHECK(t->get_state() == KomsoftGwTunnel::STATE_CLOSED);
	CHECK(gw->tunnel_count() == 0);

	// reopen: the same token, a fresh socket
	lb.probe->peer = 0;
	REQUIRE(t->reopen() == OK);
	REQUIRE(lb.pump_until([&] { return t->is_open() && lb.probe->peer != 0; }));
	CHECK(l.opened == 2);
	CHECK(t->get_token() == "tok-1");

	// our own close: no closed callback, unregistered
	t->close(1000, "done");
	CHECK(t->get_state() == KomsoftGwTunnel::STATE_CLOSED);
	CHECK(gw->tunnel_count() == 0);
	CHECK(l.closed == 1);
	t->set_listener(nullptr);
	gw->reset();
}

TEST_CASE("[komsoftgw] tunnel: the app may drop its last reference from the closed handler (the pump holds one)") {
	KomsoftGw *gw = kgw_test_singleton();
	KgwLoopback lb;
	REQUIRE(lb.port != 0);
	gw->configure("http://127.0.0.1:" + itos(lb.port), "karateka", "k", "a1b2c3d4e <P>");
	{
		Ref<KomsoftGwTunnel> t;
		t.instance();
		t->connect("closed", lb.probe, "_closed_drop");
		REQUIRE(t->open("tok-2") == OK);
		lb.probe->held = t;
	}
	REQUIRE(lb.pump_until([&] { return lb.probe->peer != 0 && lb.probe->held.is_valid() && lb.probe->held->is_open(); }));
	lb.probe->server->disconnect_peer(lb.probe->peer, 1000, "bye");
	REQUIRE(lb.pump_until([&] { return lb.probe->closed_count == 1; }));
	CHECK(lb.probe->held.is_null());
	lb.pump_until([] { return false; }, 50); // more pumps with the tunnel gone
	CHECK(gw->tunnel_count() == 0);
	gw->reset();
}

TEST_CASE("[komsoftgw] tunnel: nothing listening -> closed with 'could not connect'") {
	KomsoftGw *gw = kgw_test_singleton();
	KgwLoopback lb; // for the pump helper; the tunnel goes elsewhere
	REQUIRE(lb.port != 0);
	gw->configure("http://127.0.0.1:1", "karateka", "k", "a1b2c3d4e <P>");
	Ref<KomsoftGwTunnel> t;
	t.instance();
	KgwTestListener l;
	t->set_listener(&l);
	if (t->open("tok-3") == OK) {
		REQUIRE(lb.pump_until([&] { return l.closed == 1; }, 5000));
		CHECK_FALSE(l.clean);
		CHECK(l.opened == 0);
	}
	CHECK(t->get_state() == KomsoftGwTunnel::STATE_CLOSED);
	CHECK(gw->tunnel_count() == 0);
	t->set_listener(nullptr);
	gw->reset();
}
#endif // MODULE_WEBSOCKET_ENABLED

#endif // DOCTEST
