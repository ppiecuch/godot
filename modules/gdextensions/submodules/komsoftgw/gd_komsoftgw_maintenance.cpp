/**************************************************************************/
/*  gd_komsoftgw_maintenance.cpp                                          */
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

// The komsoft-gw deploy protocol on the client (gateway >= 1.68, its README
// "Deploy protocol"):
//
//   announced  X-Maintenance: announced headers / a tunnel system.maintenance frame
//              -> maintenance_changed("announced", info); calls still work.
//   draining   503 {"code":"MAINTENANCE"} + Retry-After: the request was not
//              processed, so it is held; new calls stay queued. After Retry-After
//              /health is probed.
//   down       no backend while the machine is swapped: connection failures and
//              proxy 502/503/504 are held too (only while a maintenance is known).
//   back       /health healthy -> held calls are re-queued first, then the rest;
//              maintenance_changed("normal"), service_restored(version).
//
// A request that timed out is never retried (it may have been processed).
// After maintenance_max_wait seconds the held calls are delivered as failures.

#include "gd_komsoftgw.h"

#include "common/gd_core.h"
#include "core/io/json.h"
#include "core/math/math_funcs.h"
#include "core/os/os.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

static Dictionary kgw_maint_json(const PoolByteArray &p_body) {
	String s;
	if (p_body.size() > 0) {
		PoolByteArray::Read r = p_body.read();
		s.parse_utf8((const char *)r.ptr(), p_body.size());
	}
	Variant v;
	String err;
	int line = 0;
	if (s.empty() || JSON::parse(s, v, err, line) != OK || v.get_type() != Variant::DICTIONARY) {
		return Dictionary();
	}
	return v;
}

// "Name: value" header lookup, case-insensitive
static String kgw_header(const PoolStringArray &p_headers, const String &p_name) {
	const String prefix = p_name.to_lower() + ":";
	for (int i = 0; i < p_headers.size(); i++) {
		const String h = p_headers[i];
		if (h.to_lower().begins_with(prefix)) {
			return h.substr(prefix.length(), h.length() - prefix.length()).strip_edges();
		}
	}
	return String();
}

static uint64_t kgw_jitter_ms() {
	return Math::rand() % 1000;
}

static bool kgw_away(const String &p_phase) {
	return p_phase == "draining" || p_phase == "down";
}

Dictionary KomsoftGw::_action_to_dict(const PendingAction &p_action) const {
	Dictionary d;
	d["callback"] = p_action.callback;
	d["url"] = p_action.url;
	d["method"] = p_action.method;
	d["body"] = p_action.body;
	PoolStringArray h;
	for (int i = 0; i < p_action.headers.size(); i++) {
		h.push_back(p_action.headers[i]);
	}
	d["headers"] = h;
	Array binds;
	for (int i = 0; i < p_action.binds.size(); i++) {
		binds.push_back(p_action.binds[i]);
	}
	d["binds"] = binds;
	return d;
}

KomsoftGw::PendingAction KomsoftGw::_action_from_dict(const Dictionary &p_action) const {
	PendingAction a;
	a.callback = p_action.get("callback", "");
	a.url = p_action.get("url", "");
	a.method = p_action.get("method", 0);
	a.body = p_action.get("body", "");
	const PoolStringArray h = p_action.get("headers", PoolStringArray());
	for (int i = 0; i < h.size(); i++) {
		a.headers.push_back(h[i]);
	}
	const Array binds = p_action.get("binds", Array());
	for (int i = 0; i < binds.size(); i++) {
		a.binds.push_back(binds[i]);
	}
	return a;
}

// The endpoint callback with (result, code, headers, body, binds...)
void KomsoftGw::_deliver(const PendingAction &p_action, int p_result, int p_code, const PoolStringArray &p_headers, const PoolByteArray &p_body) {
	Vector<Variant> args;
	args.push_back(p_result);
	args.push_back(p_code);
	args.push_back(p_headers);
	args.push_back(p_body);
	for (int i = 0; i < p_action.binds.size(); i++) {
		args.push_back(p_action.binds[i]);
	}
	Vector<const Variant *> argp;
	for (int i = 0; i < args.size(); i++) {
		argp.push_back(&args[i]);
	}
	Variant::CallError ce;
	call(StringName(p_action.callback), argp.ptrw(), argp.size(), ce);
	if (ce.error != Variant::CallError::CALL_OK) {
		ERR_PRINT("KomsoftGw: delivering to '" + p_action.callback + "' failed (call error " + itos(ce.error) + ").");
	}
}

void KomsoftGw::_set_maintenance(const String &p_phase, const Dictionary &p_info) {
	const bool changed = p_phase != maintenance_phase;
	if (kgw_away(p_phase) && !kgw_away(maintenance_phase)) {
		maintenance_since = OS::get_singleton()->get_ticks_msec();
	}
	maintenance_phase = p_phase;
	if (p_phase == "normal") {
		maintenance_info = Dictionary();
	} else {
		if (!p_info.empty()) {
			maintenance_info = p_info.duplicate();
		}
		maintenance_info["phase"] = p_phase;
	}
	if (changed) {
		emit_signal("maintenance_changed", maintenance_phase, maintenance_info);
	}
}

void KomsoftGw::_observe_maintenance_headers(const PoolStringArray &p_headers) {
	if (kgw_away(maintenance_phase)) {
		return; // only a healthy /health ends draining / down
	}
	const String phase = kgw_header(p_headers, "X-Maintenance");
	if (phase == "announced") {
		Dictionary info;
		info["phase"] = "announced";
		info["startsInSecs"] = kgw_header(p_headers, "X-Maintenance-Starts-In").to_int();
		info["startsAt"] = kgw_header(p_headers, "X-Maintenance-Starts-At");
		info["expectedSecs"] = kgw_header(p_headers, "X-Maintenance-Expected-Secs").to_int();
		const String reason = kgw_header(p_headers, "X-Maintenance-Reason"); // gateway 1.69+
		if (!reason.empty()) {
			info["reason"] = reason;
		}
		const bool news = maintenance_phase != "announced" || String(maintenance_info.get("startsAt", "")) != String(info["startsAt"]);
		if (news && maintenance_phase == "announced") {
			maintenance_phase = ""; // re-announced (another time): signal again
		}
		_set_maintenance("announced", info);
	} else if (maintenance_phase == "announced") {
		_set_maintenance("normal", Dictionary()); // cancelled
	}
}

void KomsoftGw::_on_maintenance_notice(const Dictionary &p_payload) {
	const String phase = p_payload.get("phase", "");
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	if (phase == "announced") {
		if (!kgw_away(maintenance_phase)) {
			_set_maintenance("announced", p_payload);
		}
	} else if (phase == "draining") {
		const int retry = MAX(1, int(p_payload.get("retryAfterSecs", 5)));
		maintenance_retry_at = now + uint64_t(retry) * 1000 + kgw_jitter_ms();
		_set_maintenance("draining", p_payload);
	} else if (phase == "normal" && maintenance_phase == "announced") {
		_set_maintenance("normal", Dictionary());
	}
}

void KomsoftGw::_on_request_finished(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body, Dictionary p_action) {
	const PendingAction action = _action_from_dict(p_action);
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	const bool known = maintenance_phase != "normal";

	bool maintenance_503 = false;
	Dictionary body;
	if (p_result == BasicHTTPRequest::RESULT_SUCCESS && p_code == 503) {
		body = kgw_maint_json(p_body);
		maintenance_503 = String(body.get("code", "")) == "MAINTENANCE";
	}
	// Retry only what the gateway cannot have processed: refused / unresolvable /
	// failed-handshake connections, a dropped connection or a proxy error while it is
	// known to be away. Never a timeout.
	const bool not_connected = p_result == BasicHTTPRequest::RESULT_CANT_CONNECT || p_result == BasicHTTPRequest::RESULT_CANT_RESOLVE ||
			p_result == BasicHTTPRequest::RESULT_SSL_HANDSHAKE_ERROR;
	const bool dropped = p_result == BasicHTTPRequest::RESULT_CONNECTION_ERROR || p_result == BasicHTTPRequest::RESULT_NO_RESPONSE;
	const bool proxy_error = p_result == BasicHTTPRequest::RESULT_SUCCESS && (p_code == 502 || p_code == 503 || p_code == 504);

	if (maintenance_503) {
		held.push_back(action);
		Dictionary info = body.get("maintenance", Dictionary());
		int retry = body.get("retryAfter", 0);
		if (retry <= 0) {
			retry = kgw_header(p_headers, "Retry-After").to_int();
		}
		retry = CLAMP(retry, 1, 120);
		info["retryAfterSecs"] = retry;
		if (!maintenance_probe_in_flight) {
			maintenance_retry_at = MAX(maintenance_retry_at, now + uint64_t(retry) * 1000 + kgw_jitter_ms());
		}
		_set_maintenance("draining", info);
		return;
	}
	if (known && (not_connected || (kgw_away(maintenance_phase) && (dropped || proxy_error)))) {
		held.push_back(action);
		if (!maintenance_probe_in_flight) {
			maintenance_retry_at = MAX(maintenance_retry_at, now + 3000 + kgw_jitter_ms());
		}
		if (maintenance_phase != "draining") {
			_set_maintenance("down", maintenance_info);
		}
		return;
	}
	if (p_result == BasicHTTPRequest::RESULT_SUCCESS) {
		_observe_maintenance_headers(p_headers);
	}
	_deliver(action, p_result, p_code, p_headers, p_body);
}

bool KomsoftGw::_maintenance_blocks_issue() const {
	return kgw_away(maintenance_phase);
}

void KomsoftGw::_maintenance_pump() {
	if (!kgw_away(maintenance_phase)) {
		return;
	}
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	if (double(now - maintenance_since) > maintenance_max_wait * 1000.0) {
		// Give up: the held calls fail with the gateway's own error shape.
		Vector<PendingAction> failed = held;
		held.clear();
		maintenance_probe_in_flight = false;
		_set_maintenance("normal", Dictionary());
		const String msg = "{\"error\":\"the service is still being updated\",\"code\":\"MAINTENANCE\"}";
		const CharString c = msg.utf8();
		PoolByteArray b;
		b.resize(c.length());
		{
			PoolByteArray::Write w = b.write();
			memcpy(w.ptr(), c.get_data(), c.length());
		}
		for (int i = 0; i < failed.size(); i++) {
			_deliver(failed[i], BasicHTTPRequest::RESULT_SUCCESS, 503, PoolStringArray(), b);
		}
		return;
	}
	if (maintenance_probe_in_flight || now < maintenance_retry_at || base_url.empty()) {
		return;
	}
	maintenance_probe_in_flight = true;
	String url = base_url.ends_with("/") ? base_url.substr(0, base_url.length() - 1) : base_url;
	Ref<BasicHTTPRequest> req = newref(BasicHTTPRequest);
	req->set_timeout(MIN(timeout_seconds, 10.0));
	req->connect("request_completed", this, "_on_health_probe");
	req->connect("request_completed", this, "_on_request_delivered", varray(req->get_instance_id()));
	req->request(url + "/health", _make_headers(false), use_ssl, HTTPClient::METHOD_GET, "");
	active.push_back(req);
}

void KomsoftGw::_on_health_probe(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	maintenance_probe_in_flight = false;
	if (!kgw_away(maintenance_phase)) {
		return; // reset / given up meanwhile
	}
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	if (p_result != BasicHTTPRequest::RESULT_SUCCESS || p_code < 200 || p_code >= 300) {
		maintenance_retry_at = now + 3000 + kgw_jitter_ms();
		if (maintenance_phase != "down") {
			_set_maintenance("down", maintenance_info);
		}
		return;
	}
	const Dictionary d = kgw_maint_json(p_body);
	if (String(d.get("status", "")) == "maintenance") {
		Dictionary info = d.get("maintenance", Dictionary());
		const int retry = CLAMP(int(info.get("retryAfterSecs", 5)), 1, 120);
		maintenance_retry_at = now + uint64_t(retry) * 1000 + kgw_jitter_ms();
		_set_maintenance("draining", info);
		return;
	}
	// Back ("healthy", or "suspended" = a manual API block: its own errors then).
	Vector<PendingAction> resumed = held;
	held.clear();
	for (int i = 0; i < queue.size(); i++) {
		resumed.push_back(queue[i]);
	}
	queue = resumed;
	const String version = d.get("version", "");
	_set_maintenance("normal", Dictionary());
	emit_signal("service_restored", version);
}

void KomsoftGw::_reset_maintenance() {
	maintenance_phase = "normal";
	maintenance_info = Dictionary();
	maintenance_retry_at = 0;
	maintenance_since = 0;
	maintenance_probe_in_flight = false;
	held.clear();
}

String KomsoftGw::get_maintenance_phase() const { return maintenance_phase; }
Dictionary KomsoftGw::get_maintenance_info() const { return maintenance_info; }
void KomsoftGw::set_maintenance_max_wait(double p_seconds) { maintenance_max_wait = MAX(0.0, p_seconds); }
double KomsoftGw::get_maintenance_max_wait() const { return maintenance_max_wait; }

void KomsoftGw::_bind_maintenance_methods() {
	ClassDB::bind_method(D_METHOD("get_maintenance_phase"), &KomsoftGw::get_maintenance_phase);
	ClassDB::bind_method(D_METHOD("get_maintenance_info"), &KomsoftGw::get_maintenance_info);
	ClassDB::bind_method(D_METHOD("set_maintenance_max_wait", "seconds"), &KomsoftGw::set_maintenance_max_wait);
	ClassDB::bind_method(D_METHOD("get_maintenance_max_wait"), &KomsoftGw::get_maintenance_max_wait);
	ClassDB::bind_method(D_METHOD("_on_request_finished"), &KomsoftGw::_on_request_finished);
	ClassDB::bind_method(D_METHOD("_on_health_probe"), &KomsoftGw::_on_health_probe);
	ClassDB::bind_method(D_METHOD("_on_maintenance_notice", "payload"), &KomsoftGw::_on_maintenance_notice);

	ADD_SIGNAL(MethodInfo("maintenance_changed", PropertyInfo(Variant::STRING, "phase"), PropertyInfo(Variant::DICTIONARY, "info")));
	ADD_SIGNAL(MethodInfo("service_restored", PropertyInfo(Variant::STRING, "version")));
}

// ===========================================================================
// doctest unit tests
// ===========================================================================

#ifdef DOCTEST
#include "doctest/doctest_godot.h"

namespace {

PoolByteArray kgw_m_bytes(const String &p_s) {
	PoolByteArray out;
	const CharString c = p_s.utf8();
	out.resize(c.length());
	PoolByteArray::Write w = out.write();
	for (int i = 0; i < c.length(); i++) {
		w[i] = c[i];
	}
	return out;
}

class KgwMaintProbe : public Reference {
	GDCLASS(KgwMaintProbe, Reference);

public:
	Vector<String> phases;
	String restored = "-";
	String api_key;
	String failed_endpoint;
	int failed_code = 0;
	void _changed(String p_phase, Dictionary) { phases.push_back(p_phase); }
	void _restored(String p_version) { restored = p_version; }
	void _api_key(String p_key) { api_key = p_key; }
	void _failed(String p_endpoint, int p_code, String) {
		failed_endpoint = p_endpoint;
		failed_code = p_code;
	}

protected:
	static void _bind_methods() {
		ClassDB::bind_method(D_METHOD("_changed"), &KgwMaintProbe::_changed);
		ClassDB::bind_method(D_METHOD("_restored"), &KgwMaintProbe::_restored);
		ClassDB::bind_method(D_METHOD("_api_key"), &KgwMaintProbe::_api_key);
		ClassDB::bind_method(D_METHOD("_failed"), &KgwMaintProbe::_failed);
	}
};

struct KgwMaintFixture {
	KomsoftGw *gw;
	Ref<KgwMaintProbe> probe;
	KgwMaintFixture() {
		if (!KomsoftGw::get_singleton()) {
			memnew(KomsoftGw); // owned by the singleton; leaked intentionally for the test run
		}
		gw = KomsoftGw::get_singleton();
		gw->reset();
		gw->configure("http://127.0.0.1:1", "karateka", "", "a1b2c3d4e <Player>");
		gw->set_use_ssl(false);
		if (!ClassDB::class_exists("KgwMaintProbe")) {
			ClassDB::register_class<KgwMaintProbe>();
		}
		probe = Ref<KgwMaintProbe>(memnew(KgwMaintProbe));
		gw->connect("maintenance_changed", probe.ptr(), "_changed");
		gw->connect("service_restored", probe.ptr(), "_restored");
		gw->connect("api_key_received", probe.ptr(), "_api_key");
		gw->connect("request_failed", probe.ptr(), "_failed");
	}
	~KgwMaintFixture() {
		gw->disconnect("maintenance_changed", probe.ptr(), "_changed");
		gw->disconnect("service_restored", probe.ptr(), "_restored");
		gw->disconnect("api_key_received", probe.ptr(), "_api_key");
		gw->disconnect("request_failed", probe.ptr(), "_failed");
		gw->reset();
	}
	// the dispatcher's bind for an api-key request
	Dictionary api_key_action() const {
		Dictionary a;
		a["callback"] = "_on_api_key_completed";
		a["url"] = "http://127.0.0.1:1/v1/request-api-key";
		a["method"] = (int)HTTPClient::METHOD_POST;
		a["body"] = "{}";
		a["headers"] = PoolStringArray();
		a["binds"] = Array();
		return a;
	}
	void finish(int p_result, int p_code, const PoolStringArray &p_headers, const String &p_body) {
		gw->call("_on_request_finished", p_result, p_code, p_headers, kgw_m_bytes(p_body), api_key_action());
	}
};

const char *KGW_MAINT_503 = "{\"error\":\"Updating\",\"code\":\"MAINTENANCE\",\"retryAfter\":30,\"maintenance\":{\"phase\":\"draining\",\"reason\":\"deploy\"}}";

} // namespace

TEST_CASE("[komsoftgw] a 503 MAINTENANCE is held, not delivered, and new calls wait") {
	KgwMaintFixture f;
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 503, PoolStringArray(), KGW_MAINT_503);
	CHECK(f.gw->get_maintenance_phase() == "draining");
	REQUIRE(f.probe->phases.size() == 1);
	CHECK(f.probe->phases[0] == "draining");
	CHECK(f.probe->failed_endpoint == ""); // not delivered
	CHECK(int(f.gw->get_maintenance_info()["retryAfterSecs"]) == 30);
	CHECK(f.gw->pending_count() == 1);
	f.gw->request_api_key();
	f.gw->pump(); // Retry-After not over: no probe, nothing issued
	CHECK(f.gw->_queued_actions().size() == 1);
	CHECK(f.gw->pending_count() == 2);
}

TEST_CASE("[komsoftgw] a healthy /health resumes: held calls first, then the queue") {
	KgwMaintFixture f;
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 503, PoolStringArray(), KGW_MAINT_503);
	f.gw->list_leaderboards(); // queued while draining
	// still draining
	f.gw->call("_on_health_probe", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(),
			kgw_m_bytes("{\"status\":\"maintenance\",\"maintenance\":{\"phase\":\"draining\",\"retryAfterSecs\":7}}"));
	CHECK(f.gw->get_maintenance_phase() == "draining");
	// the machine is being swapped
	f.gw->call("_on_health_probe", BasicHTTPRequest::RESULT_CANT_CONNECT, 0, PoolStringArray(), PoolByteArray());
	CHECK(f.gw->get_maintenance_phase() == "down");
	// back
	f.gw->call("_on_health_probe", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(), kgw_m_bytes("{\"status\":\"healthy\",\"version\":\"1.68.1\"}"));
	CHECK(f.gw->get_maintenance_phase() == "normal");
	CHECK(f.probe->restored == "1.68.1");
	REQUIRE(f.probe->phases.size() == 3);
	CHECK(f.probe->phases[1] == "down");
	CHECK(f.probe->phases[2] == "normal");
	const Array q = f.gw->_queued_actions();
	REQUIRE(q.size() == 2);
	CHECK(String(Dictionary(q[0])["url"]).ends_with("/v1/request-api-key")); // the held one first
	CHECK(String(Dictionary(q[1])["url"]).find("/v1/leaderboards?") >= 0);
}

TEST_CASE("[komsoftgw] connection failures are held only while a maintenance is known; timeouts never") {
	KgwMaintFixture f;
	// nothing known: an offline device gets its failure
	f.finish(BasicHTTPRequest::RESULT_CANT_CONNECT, 0, PoolStringArray(), "");
	CHECK(f.probe->failed_endpoint == "api_key");
	CHECK(f.gw->get_maintenance_phase() == "normal");
	// announced: a refused connection means the swap started
	f.probe->failed_endpoint = "";
	PoolStringArray h;
	h.push_back("X-Maintenance: announced");
	h.push_back("X-Maintenance-Starts-In: 30");
	h.push_back("X-Maintenance-Starts-At: 2026-12-16T09:00:00Z");
	h.push_back("X-Maintenance-Reason: deploy");
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 200, h, "{\"api_key\":\"k-1\"}");
	CHECK(f.probe->api_key == "k-1");
	CHECK(f.gw->get_maintenance_phase() == "announced");
	CHECK(int(f.gw->get_maintenance_info()["startsInSecs"]) == 30);
	CHECK(String(f.gw->get_maintenance_info()["reason"]) == "deploy");
	f.finish(BasicHTTPRequest::RESULT_CANT_CONNECT, 0, PoolStringArray(), "");
	CHECK(f.probe->failed_endpoint == "");
	CHECK(f.gw->get_maintenance_phase() == "down");
	// a proxy 502 while away: held
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 502, PoolStringArray(), "");
	CHECK(f.probe->failed_endpoint == "");
	CHECK(f.gw->pending_count() == 2);
	// a timeout may have been processed: delivered
	f.finish(BasicHTTPRequest::RESULT_TIMEOUT, 0, PoolStringArray(), "");
	CHECK(f.probe->failed_endpoint == "api_key");
}

TEST_CASE("[komsoftgw] an announcement ends when responses stop carrying it; tunnel notices count too") {
	KgwMaintFixture f;
	PoolStringArray h;
	h.push_back("x-maintenance: announced");
	h.push_back("x-maintenance-starts-at: 2026-12-16T09:00:00Z");
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 200, h, "{\"api_key\":\"k\"}");
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 200, h, "{\"api_key\":\"k\"}"); // same: no new signal
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(), "{\"api_key\":\"k\"}");
	REQUIRE(f.probe->phases.size() == 2);
	CHECK(f.probe->phases[0] == "announced");
	CHECK(f.probe->phases[1] == "normal");
	Dictionary notice;
	notice["phase"] = "draining";
	notice["retryAfterSecs"] = 20;
	f.gw->_on_maintenance_notice(notice);
	CHECK(f.gw->get_maintenance_phase() == "draining");
	notice["phase"] = "normal"; // only cancels an announcement, never a drain
	f.gw->_on_maintenance_notice(notice);
	CHECK(f.gw->get_maintenance_phase() == "draining");
}

TEST_CASE("[komsoftgw] held calls fail after the maximum wait") {
	KgwMaintFixture f;
	f.gw->set_maintenance_max_wait(0.0);
	f.finish(BasicHTTPRequest::RESULT_SUCCESS, 503, PoolStringArray(), KGW_MAINT_503);
	OS::get_singleton()->delay_usec(2000);
	f.gw->pump();
	CHECK(f.gw->get_maintenance_phase() == "normal");
	CHECK(f.probe->failed_endpoint == "api_key");
	CHECK(f.probe->failed_code == 503);
	CHECK(f.gw->pending_count() == 0);
	f.gw->set_maintenance_max_wait(600.0);
}

TEST_CASE("[komsoftgw] the dispatcher passes binds through (store purchases)") {
	KgwMaintFixture f;
	Dictionary purchase;
	purchase["platform"] = "fake";
	purchase["product_id"] = "premium";
	f.gw->submit_purchase(purchase);
	const Array q = f.gw->_queued_actions();
	REQUIRE(q.size() == 1);
	CHECK(String(Dictionary(q[0])["callback"]) == "_on_purchase_completed");
	// the bind as pump() builds it
	Dictionary ctx;
	ctx["purchase"] = purchase;
	ctx["transaction"] = Variant();
	Dictionary a;
	a["callback"] = "_on_purchase_completed";
	a["url"] = "x";
	a["method"] = 0;
	a["body"] = "";
	a["headers"] = PoolStringArray();
	Array binds;
	binds.push_back(ctx);
	a["binds"] = binds;
	f.gw->call("_on_request_finished", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(),
			kgw_m_bytes("{\"purchase\":{\"status\":\"active\"},\"entitlements\":[],\"apiKey\":\"k-7\"}"), a);
	CHECK(f.probe->api_key == "k-7");
}

#endif // DOCTEST
