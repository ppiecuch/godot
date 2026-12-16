/**************************************************************************/
/*  gd_komsoftgw.h                                                        */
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

#ifndef GD_KOMSOFTGW_H
#define GD_KOMSOFTGW_H

#include "common/basic_http_request.h"
#include "core/dictionary.h"
#include "core/object.h"
#include "core/reference.h"
#include "core/ustring.h"
#include "core/vector.h"
#include "scene/main/node.h"

#include "modules/modules_enabled.gen.h"
#ifdef MODULE_WEBSOCKET_ENABLED
#include "modules/websocket/websocket_client.h"
#endif

class KomsoftGwTunnel;

// The leaderboard client is split in two, mirroring the SilentWolf design:
//
//   * [KomsoftGw]     — a global singleton that holds the config and exposes every
//                       action (submit, rank, top, …). Calls made anywhere are
//                       queued and only issued/polled while something pumps it, so
//                       the API is usable from any script without a node reference.
//   * [KomsoftGwNode] — a lightweight scene-tree node whose only job is to pump the
//                       singleton every frame. Drop one into your scene once.
//
//   func _ready():
//       add_child(KomsoftGwNode.new())          # drives processing
//       KomsoftGw.configure(url, svc, key, uid)  # singleton holds all actions
//       KomsoftGw.connect("score_submitted", self, "_on_submitted")
//       KomsoftGw.submit_score("weekly_highscore", 4200)
//
// Identity (every /v1 call but the key request needs the user's key):
//
//   user_id = KomsoftGw.make_user_id("Player")     # "a1b2c3d4e <Player>"; keep it
//   KomsoftGw.configure(url, svc, "", user_id)
//   KomsoftGw.request_api_key()                    # -> api_key_received(key); stored
//   KomsoftGw.request_device_token("ROOM42")       # -> device_token_received(token, info)
//
// Tunnel (/v1/tunnel/ws, see [KomsoftGwTunnel]): a device token + the config
// above; it is polled by the same pump.
//
class KomsoftGw : public Object {
	GDCLASS(KomsoftGw, Object);

public:
	// Informational enums mirroring the server's board config vocabulary.
	enum SortOrder { SORT_ASC,
		SORT_DESC };
	enum ScoreOperator { OP_BEST,
		OP_SET,
		OP_INCR,
		OP_DECR };
	enum ResetPeriod { PERIOD_ALL_TIME,
		PERIOD_DAILY,
		PERIOD_WEEKLY,
		PERIOD_MONTHLY };

private:
	static KomsoftGw *singleton;

	String base_url;
	String service;
	String api_key;
	String user_id;
	String client_version = "1.0";
	String device_id = "komsoftgw-client";
	bool use_ssl = true;
	double timeout_seconds = 15.0;

	// A queued call: created by an API method, issued by the next pump().
	struct PendingAction {
		String callback;
		String url;
		Vector<String> headers;
		int method = 0; // HTTPClient::Method
		String body;
		Vector<Variant> binds; // appended to the callback's arguments
	};
	Vector<PendingAction> queue; // not yet issued
	Vector<Ref<BasicHTTPRequest>> active; // issued, being polled
	// Done, but the result is still on its way: BasicHTTPRequest delivers it with
	// call_deferred, so the request must live until then (dropping it freed it
	// first, and the result was lost). Kept until delivered, or a safety limit.
	struct Finishing {
		Ref<BasicHTTPRequest> req;
		int pumps = 0;
	};
	Vector<Finishing> finishing;
	Vector<ObjectID> delivered; // requests whose request_completed has fired
	void _on_request_delivered(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body, ObjectID p_req);
	Vector<ObjectID> tunnels; // open tunnels, polled by pump()

	void _enqueue(const String &p_callback, int p_method, const String &p_url, bool p_json, const String &p_body);
	void _fail(const String &p_endpoint, int p_result, int p_code, const PoolByteArray &p_body);

	// Per-endpoint completion callbacks (bound so BasicHTTPRequest can target them).
	void _on_list_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_token_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_submit_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_rank_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_top_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_distribution_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_friends_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_api_key_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _on_device_token_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);

	// Deploy protocol (gd_komsoftgw_maintenance.cpp; komsoft-gw README "Deploy
	// protocol"). Requests the gateway rejected with 503 MAINTENANCE - and, while a
	// maintenance is known, connection failures / proxy 502-504 - are held, /health is
	// probed after Retry-After, and they're re-queued (first) once it is healthy.
	String maintenance_phase = "normal"; // normal | announced | draining | down
	Dictionary maintenance_info;
	uint64_t maintenance_retry_at = 0; // OS ticks (ms)
	uint64_t maintenance_since = 0;
	double maintenance_max_wait = 600.0; // then held requests fail
	bool maintenance_probe_in_flight = false;
	Vector<PendingAction> held;
	Dictionary _action_to_dict(const PendingAction &p_action) const;
	PendingAction _action_from_dict(const Dictionary &p_action) const;
	void _deliver(const PendingAction &p_action, int p_result, int p_code, const PoolStringArray &p_headers, const PoolByteArray &p_body);
	void _on_request_finished(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body, Dictionary p_action);
	void _on_health_probe(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	void _maintenance_pump();
	bool _maintenance_blocks_issue() const;
	void _set_maintenance(const String &p_phase, const Dictionary &p_info);
	void _observe_maintenance_headers(const PoolStringArray &p_headers);
	void _reset_maintenance();
	static void _bind_maintenance_methods();

	// Store purchases (gd_komsoftgw_store.cpp).
	void _on_purchase_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body, Dictionary p_context);
	void _on_entitlements_completed(int p_result, int p_code, PoolStringArray p_headers, PoolByteArray p_body);
	static void _bind_store_methods();

protected:
	static void _bind_methods();

public:
	static KomsoftGw *get_singleton();

	Vector<String> _make_headers(bool p_json) const;

	void configure(const String &p_base_url, const String &p_service, const String &p_api_key, const String &p_user_id);
	// Clear config back to defaults and drop any queued/in-flight requests.
	void reset();
	void set_use_ssl(bool p_v);
	bool get_use_ssl() const;
	void set_timeout(double p_seconds);
	double get_timeout() const;
	void set_client_version(const String &p_v);
	String get_client_version() const;
	void set_device_id(const String &p_v);
	String get_device_id() const;
	String get_base_url() const;
	String get_service() const;
	String get_api_key() const;
	String get_user_id() const;

	// Identity. The gateway's user id is 9 ASCII alphanumerics, a space, and the
	// display name in <> ("a1b2c3d4e <Player>"); make one on first launch and keep it.
	static String make_user_id(const String &p_display_name);
	static bool is_valid_user_id(const String &p_user_id);
	String _make_user_id(const String &p_display_name) const { return make_user_id(p_display_name); } // bound (no static binds in 3.x)
	bool _is_valid_user_id(const String &p_user_id) const { return is_valid_user_id(p_user_id); }
	// POST /v1/request-api-key {user_id, service}: a key from the service's pool. The
	// same user id always gets the same key back. On success the key is stored here
	// (used by every later call) and api_key_received(api_key) fires; an empty pool
	// is request_failed("api_key", 503, ...). Rate limited per IP (~1 a minute).
	void request_api_key();
	// POST /v1/p2p/device-token, authorised by the user's key: the token a tunnel
	// opens with. access_code = the room (both players of a race use the same one).
	// -> device_token_received(token, info {namespace, expires_at, ...}); a 401
	// means the gateway doesn't know the key: request_api_key() again.
	void request_device_token(const String &p_access_code, const String &p_device_name, const String &p_device_type, const Dictionary &p_metadata);

	// Store purchases (gd_komsoftgw_store.cpp). POST /v1/store/purchases: the gateway
	// verifies the purchase with its store (Google Play, App Store; "fake" if the
	// service allows it), records it, grants the product's entitlement and - when the
	// service gates its API keys on it - returns the user's key, which is stored here.
	//   -> purchase_verified(result {purchase, entitlements, apiKey?}, transaction)
	//   -> purchase_failed(purchase, code, error_code, message, transaction)
	// Finalize the store transaction only after purchase_verified (or a purchase_failed
	// the app treats as final, e.g. PURCHASE_NOT_FOUND), so it is redelivered otherwise.
	void submit_purchase(const Dictionary &p_purchase, const Variant &p_transaction = Variant());
	// The same for a GInAppTransaction (its get_verification_data()); the transaction is
	// passed back in the signals.
	void submit_transaction(Object *p_transaction);
	// POST /v1/store/entitlements (the user's key) -> entitlements_received(entitlements, purchases)
	void get_entitlements();

	// Deploy protocol: "normal", "announced" (an update starts soon: flush work, don't
	// start races), "draining" (the gateway rejects requests; they are held and retried)
	// or "down" (no backend during the swap). -> maintenance_changed(phase, info);
	// service_restored(version) when /health is healthy again (reopen tunnels then).
	String get_maintenance_phase() const;
	Dictionary get_maintenance_info() const;
	void set_maintenance_max_wait(double p_seconds);
	double get_maintenance_max_wait() const;
	// A tunnel's system.maintenance frame (KomsoftGwTunnel forwards it).
	void _on_maintenance_notice(const Dictionary &p_payload);

	// The tunnel URL for a device token: the base URL as ws(s):// + /v1/tunnel/ws.
	String tunnel_url(const String &p_device_token) const;
	// The headers a tunnel handshake sends (no Content-Type, no key).
	Vector<String> tunnel_headers() const;
	void _register_tunnel(KomsoftGwTunnel *p_tunnel);
	void _unregister_tunnel(KomsoftGwTunnel *p_tunnel);
	int tunnel_count() const;

	// Leaderboard API — each call is queued and processed on the next pump().
	void list_leaderboards();
	void request_submit_token(const String &p_board_key);
	void submit_score(const String &p_board_key, int64_t p_score, const Dictionary &p_metadata, const Dictionary &p_context, const String &p_token);
	void get_rank(const String &p_board_key, int p_around);
	void get_top(const String &p_board_key, const String &p_period_key, int p_limit, const String &p_cursor);
	void get_distribution(const String &p_board_key);
	void get_friends(const String &p_board_key, const Array &p_friend_ids);

	// Issue queued calls and poll in-flight ones. Called by KomsoftGwNode each frame;
	// safe to call manually if you drive processing yourself.
	void pump();

	// Number of queued + in-flight requests, results not yet delivered included (0 when idle).
	int pending_count() const;
	// The queued (not yet issued) calls as {url, method, body, headers}: for tests.
	Array _queued_actions() const;

	KomsoftGw();
	~KomsoftGw();
};

VARIANT_ENUM_CAST(KomsoftGw::SortOrder);
VARIANT_ENUM_CAST(KomsoftGw::ScoreOperator);
VARIANT_ENUM_CAST(KomsoftGw::ResetPeriod);

// KomsoftGwTunnel - one /v1/tunnel/ws WebSocket (a device token = a slot in a
// room). Text frames carry JSON, binary frames whatever the app sends (Karateka:
// its race protocol). The URL and handshake headers come from the KomsoftGw config;
// while open it is polled by KomsoftGw.pump() (KomsoftGwNode), or poll() it yourself.
// Reconnecting is the app's call: reopen() uses the same token, which the gateway
// treats as the same slot (within its grace period).
//
//   var t = KomsoftGwTunnel.new()
//   t.connect("text_received", self, "_on_text")
//   t.open(device_token)
//   ... t.send_text(JSON.print(msg)) / t.send_binary(bytes)
//
// C++ users (a protocol client in an app) can set a Listener instead of signals.
class KomsoftGwTunnel : public Reference {
	GDCLASS(KomsoftGwTunnel, Reference);

public:
	enum State { STATE_CLOSED,
		STATE_CONNECTING,
		STATE_OPEN };

	struct Listener {
		virtual ~Listener() {}
		virtual void tunnel_opened() {}
		virtual void tunnel_text(const String &p_text) {}
		virtual void tunnel_binary(const uint8_t *p_data, int p_size) {}
		virtual void tunnel_closed(int p_code, const String &p_reason, bool p_clean) {}
	};

private:
#ifdef MODULE_WEBSOCKET_ENABLED
	Ref<WebSocketClient> ws;
#endif
	State state = STATE_CLOSED;
	String token;
	String url;
	int close_code = -1;
	String close_reason;
	Listener *listener = nullptr;
	bool registered = false;

	void _set_registered(bool p_on);
	void _finish_close(bool p_clean);
	Error _send(const uint8_t *p_data, int p_size, bool p_text);

	void _on_established(String p_protocol);
	void _on_data();
	void _on_closed(bool p_clean);
	void _on_error();
	void _on_close_request(int p_code, String p_reason);

protected:
	static void _bind_methods();

public:
	// Open with a device token, using the KomsoftGw singleton's config.
	Error open(const String &p_device_token);
	// Open the same token again (after a close): the same slot on the gateway.
	Error reopen();
	// Open any URL with these handshake headers (open() uses this; tests too).
	Error open_url(const String &p_url, const Vector<String> &p_headers);
	Error send_text(const String &p_text);
	Error send_binary(const PoolByteArray &p_data);
	Error send_bytes(const uint8_t *p_data, int p_size); // C++: binary without a copy
	void close(int p_code = 1000, const String &p_reason = "");
	void poll();

	State get_state() const;
	bool is_open() const;
	String get_url() const;
	String get_token() const;
	int get_close_code() const;
	String get_close_reason() const;
	void set_listener(Listener *p_listener);

	KomsoftGwTunnel();
	~KomsoftGwTunnel();
};

VARIANT_ENUM_CAST(KomsoftGwTunnel::State);

// Pump driver: add one instance to the scene tree and it advances the singleton's
// queued/in-flight requests every frame. Holds no state of its own.
class KomsoftGwNode : public Node {
	GDCLASS(KomsoftGwNode, Node);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	KomsoftGwNode();
};

#endif // GD_KOMSOFTGW_H
