/**************************************************************************/
/*  gd_komsoftgw_store.cpp                                                */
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

// KomsoftGw store purchases: server-side verification of in-app purchases
// (komsoft-gw >= 1.67, src/store). Works with the gdextensions iap module's
// transactions (GInAppTransaction.get_verification_data()) without depending on it.
//
//   GdInAppStore.connect("transaction_completed", self, "_on_transaction")
//   KomsoftGw.connect("purchase_verified", self, "_on_verified")
//   KomsoftGw.connect("purchase_failed", self, "_on_purchase_failed")
//
//   func _on_transaction(t):
//       if t.status in [GInAppTransaction.PurchaseApproved, GInAppTransaction.PurchaseRestored]:
//           KomsoftGw.submit_transaction(t)    # finalize once the gateway has it
//       else:
//           t.finalize()
//
//   func _on_verified(result, t):
//       # result.entitlements, result.purchase.status; KomsoftGw.get_api_key() is set
//       # when the service gates its keys on the purchase
//       t.finalize()

#include "gd_komsoftgw.h"

#include "core/io/json.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

static String kgw_store_utf8(const PoolByteArray &p_data) {
	String s;
	if (p_data.size() > 0) {
		PoolByteArray::Read r = p_data.read();
		s.parse_utf8((const char *)r.ptr(), p_data.size());
	}
	return s;
}

static Dictionary kgw_store_json(const PoolByteArray &p_body) {
	Variant data;
	String error_string;
	int error_line = 0;
	if (JSON::parse(kgw_store_utf8(p_body), data, error_string, error_line) != OK || data.get_type() != Variant::DICTIONARY) {
		return Dictionary();
	}
	return data;
}

static String kgw_store_url(const String &p_base, const String &p_path) {
	return (p_base.ends_with("/") ? p_base.substr(0, p_base.length() - 1) : p_base) + p_path;
}

// emit_signal(name, a, b, ...) stops at the first NIL argument; a null transaction is
// a normal last argument here, so pass the arguments explicitly.
static void kgw_store_emit(Object *p_obj, const StringName &p_signal, const Vector<Variant> &p_args) {
	Vector<const Variant *> argp;
	for (int i = 0; i < p_args.size(); i++) {
		argp.push_back(&p_args[i]);
	}
	p_obj->emit_signal(p_signal, argp.ptrw(), argp.size());
}

// The fields of a purchase the gateway reads (GInAppTransaction.get_verification_data()
// gives them; others, like the Play signature, aren't needed: it asks the store).
static const char *KGW_PURCHASE_FIELDS[] = { "platform", "product_id", "product_type", "purchase_token",
	"transaction_id", "original_transaction_id", "order_id", "expires_at", nullptr };

void KomsoftGw::submit_purchase(const Dictionary &p_purchase, const Variant &p_transaction) {
	ERR_FAIL_COND_MSG(!is_valid_user_id(user_id), "KomsoftGw: submit_purchase needs a valid user id (make_user_id()): '" + user_id + "'.");
	ERR_FAIL_COND_MSG(String(p_purchase.get("platform", "")).empty() || String(p_purchase.get("product_id", "")).empty(),
			"KomsoftGw: submit_purchase needs at least platform and product_id.");
	Dictionary payload;
	for (int i = 0; KGW_PURCHASE_FIELDS[i]; i++) {
		const Variant v = p_purchase.get(KGW_PURCHASE_FIELDS[i], Variant());
		if (v.get_type() != Variant::NIL && !(v.get_type() == Variant::STRING && String(v).empty())) {
			payload[KGW_PURCHASE_FIELDS[i]] = v;
		}
	}
	payload["service"] = service;
	payload["user_id"] = user_id;

	PendingAction a;
	a.callback = "_on_purchase_completed";
	a.method = HTTPClient::METHOD_POST;
	a.url = kgw_store_url(base_url, "/v1/store/purchases");
	a.headers = _make_headers(true);
	a.body = JSON::print(payload);
	Dictionary context; // one bind: method binds take at most 5 arguments
	context["purchase"] = p_purchase;
	context["transaction"] = p_transaction;
	a.binds.push_back(context);
	queue.push_back(a);
}

void KomsoftGw::submit_transaction(Object *p_transaction) {
	ERR_FAIL_NULL_MSG(p_transaction, "KomsoftGw: submit_transaction needs a transaction.");
	ERR_FAIL_COND_MSG(!p_transaction->has_method("get_verification_data"), "KomsoftGw: submit_transaction needs a GInAppTransaction (get_verification_data()).");
	const Dictionary data = p_transaction->call("get_verification_data");
	submit_purchase(data, Variant(p_transaction));
}

void KomsoftGw::get_entitlements() {
	ERR_FAIL_COND_MSG(api_key.empty(), "KomsoftGw: get_entitlements needs the user's API key.");
	Dictionary payload;
	payload["service"] = service;
	payload["user_id"] = user_id;
	_enqueue("_on_entitlements_completed", HTTPClient::METHOD_POST, kgw_store_url(base_url, "/v1/store/entitlements"), true, JSON::print(payload));
}

void KomsoftGw::_on_purchase_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body, Dictionary p_context) {
	const Dictionary p_purchase = p_context.get("purchase", Dictionary());
	const Variant p_transaction = p_context.get("transaction", Variant());
	const Dictionary d = kgw_store_json(p_body);
	if (p_result != BasicHTTPRequest::RESULT_SUCCESS || p_code < 200 || p_code >= 300 || !d.has("purchase")) {
		String message = d.get("error", "");
		if (message.empty()) {
			message = "request failed (result " + itos(p_result) + ", http " + itos(p_code) + ")";
		}
		const int code = p_result == BasicHTTPRequest::RESULT_SUCCESS ? p_code : 0;
		Vector<Variant> args;
		args.push_back(p_purchase);
		args.push_back(code);
		args.push_back(d.get("code", ""));
		args.push_back(message);
		args.push_back(p_transaction);
		kgw_store_emit(this, "purchase_failed", args);
		return;
	}
	const String key = d.get("apiKey", "");
	if (!key.empty() && key != api_key) {
		api_key = key;
		emit_signal("api_key_received", key);
	}
	Vector<Variant> args;
	args.push_back(d);
	args.push_back(p_transaction);
	kgw_store_emit(this, "purchase_verified", args);
}

void KomsoftGw::_on_entitlements_completed(int p_result, int p_code, PoolStringArray, PoolByteArray p_body) {
	const Dictionary d = kgw_store_json(p_body);
	if (p_result != BasicHTTPRequest::RESULT_SUCCESS || p_code < 200 || p_code >= 300) {
		String message = d.get("error", "");
		if (message.empty()) {
			message = "request failed (result " + itos(p_result) + ", http " + itos(p_code) + ")";
		}
		emit_signal("request_failed", "entitlements", p_code, message);
		return;
	}
	emit_signal("entitlements_received", d.get("entitlements", Array()), d.get("purchases", Array()));
}

void KomsoftGw::_bind_store_methods() {
	ClassDB::bind_method(D_METHOD("submit_purchase", "purchase", "transaction"), &KomsoftGw::submit_purchase, DEFVAL(Variant()));
	ClassDB::bind_method(D_METHOD("submit_transaction", "transaction"), &KomsoftGw::submit_transaction);
	ClassDB::bind_method(D_METHOD("get_entitlements"), &KomsoftGw::get_entitlements);
	ClassDB::bind_method(D_METHOD("_on_purchase_completed"), &KomsoftGw::_on_purchase_completed);
	ClassDB::bind_method(D_METHOD("_on_entitlements_completed"), &KomsoftGw::_on_entitlements_completed);

	ADD_SIGNAL(MethodInfo("purchase_verified", PropertyInfo(Variant::DICTIONARY, "result"), PropertyInfo(Variant::NIL, "transaction")));
	ADD_SIGNAL(MethodInfo("purchase_failed", PropertyInfo(Variant::DICTIONARY, "purchase"), PropertyInfo(Variant::INT, "code"),
			PropertyInfo(Variant::STRING, "error_code"), PropertyInfo(Variant::STRING, "message"), PropertyInfo(Variant::NIL, "transaction")));
	ADD_SIGNAL(MethodInfo("entitlements_received", PropertyInfo(Variant::ARRAY, "entitlements"), PropertyInfo(Variant::ARRAY, "purchases")));
}

// ===========================================================================
// doctest unit tests
// ===========================================================================

#ifdef DOCTEST
#include "doctest/doctest_godot.h"

namespace {

PoolByteArray kgw_store_bytes(const String &p_s) {
	PoolByteArray out;
	const CharString c = p_s.utf8();
	out.resize(c.length());
	PoolByteArray::Write w = out.write();
	for (int i = 0; i < c.length(); i++) {
		w[i] = c[i];
	}
	return out;
}

Dictionary kgw_store_context(const Dictionary &p_purchase, const Variant &p_transaction) {
	Dictionary c;
	c["purchase"] = p_purchase;
	c["transaction"] = p_transaction;
	return c;
}

class KgwStoreProbe : public Reference {
	GDCLASS(KgwStoreProbe, Reference);

public:
	Dictionary verified, failed_purchase, purchase;
	Variant transaction;
	int failed_code = -1, verified_count = 0;
	String failed_error_code, failed_message, api_key, failed_endpoint;
	Array entitlements, purchases;

	void _verified(Dictionary p_result, Variant p_t) {
		verified = p_result;
		transaction = p_t;
		verified_count++;
	}
	void _failed(Dictionary p_purchase, int p_code, String p_error_code, String p_message, Variant p_t) {
		failed_purchase = p_purchase;
		failed_code = p_code;
		failed_error_code = p_error_code;
		failed_message = p_message;
		transaction = p_t;
	}
	void _api_key(String p_key) { api_key = p_key; }
	void _entitlements(Array p_e, Array p_p) {
		entitlements = p_e;
		purchases = p_p;
	}
	void _request_failed(String p_endpoint, int p_code, String) {
		failed_endpoint = p_endpoint;
		failed_code = p_code;
	}
	// a stand-in for GInAppTransaction
	Dictionary get_verification_data() const { return purchase; }

protected:
	static void _bind_methods() {
		ClassDB::bind_method(D_METHOD("_verified"), &KgwStoreProbe::_verified);
		ClassDB::bind_method(D_METHOD("_failed"), &KgwStoreProbe::_failed);
		ClassDB::bind_method(D_METHOD("_api_key"), &KgwStoreProbe::_api_key);
		ClassDB::bind_method(D_METHOD("_entitlements"), &KgwStoreProbe::_entitlements);
		ClassDB::bind_method(D_METHOD("_request_failed"), &KgwStoreProbe::_request_failed);
		ClassDB::bind_method(D_METHOD("get_verification_data"), &KgwStoreProbe::get_verification_data);
	}
};

KomsoftGw *kgw_store_singleton() {
	if (!KomsoftGw::get_singleton()) {
		memnew(KomsoftGw); // owned by the singleton; leaked intentionally for the test run
	}
	KomsoftGw *gw = KomsoftGw::get_singleton();
	gw->reset();
	return gw;
}

Ref<KgwStoreProbe> kgw_store_probe(KomsoftGw *p_gw) {
	if (!ClassDB::class_exists("KgwStoreProbe")) {
		ClassDB::register_class<KgwStoreProbe>();
	}
	Ref<KgwStoreProbe> probe = memnew(KgwStoreProbe);
	p_gw->connect("purchase_verified", probe.ptr(), "_verified");
	p_gw->connect("purchase_failed", probe.ptr(), "_failed");
	p_gw->connect("api_key_received", probe.ptr(), "_api_key");
	p_gw->connect("entitlements_received", probe.ptr(), "_entitlements");
	p_gw->connect("request_failed", probe.ptr(), "_request_failed");
	return probe;
}

void kgw_store_disconnect(KomsoftGw *p_gw, Ref<KgwStoreProbe> p_probe) {
	p_gw->disconnect("purchase_verified", p_probe.ptr(), "_verified");
	p_gw->disconnect("purchase_failed", p_probe.ptr(), "_failed");
	p_gw->disconnect("api_key_received", p_probe.ptr(), "_api_key");
	p_gw->disconnect("entitlements_received", p_probe.ptr(), "_entitlements");
	p_gw->disconnect("request_failed", p_probe.ptr(), "_request_failed");
	p_gw->reset();
}

} // namespace

TEST_CASE("[komsoftgw] submit_transaction posts the transaction's verification data") {
	KomsoftGw *gw = kgw_store_singleton();
	gw->configure("http://localhost:8080/", "mygame", "", "a1b2c3d4e <Player>");
	Ref<KgwStoreProbe> t = memnew(KgwStoreProbe);
	t->purchase["platform"] = "google_play";
	t->purchase["product_id"] = "full_game";
	t->purchase["product_type"] = "unlockable";
	t->purchase["purchase_token"] = "tok-1";
	t->purchase["purchase_data"] = "{...}"; // not sent: the gateway asks the store
	t->purchase["signature"] = "sig";
	t->purchase["order_id"] = "";
	gw->submit_transaction(t.ptr());
	const Array q = gw->_queued_actions();
	REQUIRE(q.size() == 1);
	const Dictionary a = q[0];
	CHECK(String(a["url"]) == "http://localhost:8080/v1/store/purchases");
	CHECK((int)a["method"] == HTTPClient::METHOD_POST);
	CHECK(String(a["callback"]) == "_on_purchase_completed");
	Variant body;
	String err;
	int line = 0;
	REQUIRE(JSON::parse(a["body"], body, err, line) == OK);
	const Dictionary b = body;
	CHECK(String(b["service"]) == "mygame");
	CHECK(String(b["user_id"]) == "a1b2c3d4e <Player>");
	CHECK(String(b["platform"]) == "google_play");
	CHECK(String(b["product_id"]) == "full_game");
	CHECK(String(b["product_type"]) == "unlockable");
	CHECK(String(b["purchase_token"]) == "tok-1");
	CHECK_FALSE(b.has("purchase_data"));
	CHECK_FALSE(b.has("signature"));
	CHECK_FALSE(b.has("order_id")); // empty
	gw->reset();
}

TEST_CASE("[komsoftgw] a verified purchase stores the returned API key and passes the transaction back") {
	KomsoftGw *gw = kgw_store_singleton();
	gw->configure("http://x", "mygame", "", "a1b2c3d4e <Player>");
	Ref<KgwStoreProbe> probe = kgw_store_probe(gw);
	Ref<KgwStoreProbe> t = memnew(KgwStoreProbe);
	Dictionary purchase;
	purchase["platform"] = "fake";
	purchase["product_id"] = "premium";
	gw->call("_on_purchase_completed", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(),
			kgw_store_bytes("{\"purchase\":{\"status\":\"active\",\"productId\":\"premium\"},\"entitlements\":[\"premium\"],\"apiKey\":\"k-9\"}"),
			kgw_store_context(purchase, Variant(t.ptr())));
	CHECK(probe->verified_count == 1);
	CHECK(Array(probe->verified["entitlements"]).size() == 1);
	CHECK(String(Dictionary(probe->verified["purchase"])["status"]) == "active");
	CHECK(Object::cast_to<KgwStoreProbe>(probe->transaction) == t.ptr());
	CHECK(probe->api_key == "k-9");
	CHECK(gw->get_api_key() == "k-9");
	// no key in the response (keys not gated): the stored one stays
	gw->call("_on_purchase_completed", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(),
			kgw_store_bytes("{\"purchase\":{\"status\":\"active\"},\"entitlements\":[]}"), kgw_store_context(purchase, Variant()));
	CHECK(probe->verified_count == 2);
	CHECK(gw->get_api_key() == "k-9");
	kgw_store_disconnect(gw, probe);
}

TEST_CASE("[komsoftgw] a rejected purchase reports the gateway's error code and the purchase") {
	KomsoftGw *gw = kgw_store_singleton();
	gw->configure("http://x", "mygame", "", "a1b2c3d4e <Player>");
	Ref<KgwStoreProbe> probe = kgw_store_probe(gw);
	Dictionary purchase;
	purchase["platform"] = "app_store";
	purchase["product_id"] = "premium";
	gw->call("_on_purchase_completed", BasicHTTPRequest::RESULT_SUCCESS, 422, PoolStringArray(),
			kgw_store_bytes("{\"error\":\"purchase not found\",\"code\":\"PURCHASE_NOT_FOUND\"}"), kgw_store_context(purchase, Variant()));
	CHECK(probe->verified_count == 0);
	CHECK(probe->failed_code == 422);
	CHECK(probe->failed_error_code == "PURCHASE_NOT_FOUND");
	CHECK(probe->failed_message == "purchase not found");
	CHECK(String(probe->failed_purchase["product_id"]) == "premium");
	// a transport failure: code 0, no error code
	gw->call("_on_purchase_completed", BasicHTTPRequest::RESULT_CANT_CONNECT, 0, PoolStringArray(), PoolByteArray(), kgw_store_context(purchase, Variant()));
	CHECK(probe->failed_code == 0);
	CHECK(probe->failed_error_code == "");
	CHECK(probe->failed_message.begins_with("request failed"));
	kgw_store_disconnect(gw, probe);
}

TEST_CASE("[komsoftgw] get_entitlements sends the user's key and delivers the lists") {
	KomsoftGw *gw = kgw_store_singleton();
	gw->configure("http://x", "mygame", "k-1", "a1b2c3d4e <Player>");
	Ref<KgwStoreProbe> probe = kgw_store_probe(gw);
	gw->get_entitlements();
	const Array q = gw->_queued_actions();
	REQUIRE(q.size() == 1);
	const Dictionary a = q[0];
	CHECK(String(a["url"]) == "http://x/v1/store/entitlements");
	bool has_key = false;
	const Array h = a["headers"];
	for (int i = 0; i < h.size(); i++) {
		has_key = has_key || String(h[i]) == "x-api-key: k-1";
	}
	CHECK(has_key);
	gw->call("_on_entitlements_completed", BasicHTTPRequest::RESULT_SUCCESS, 200, PoolStringArray(),
			kgw_store_bytes("{\"entitlements\":[{\"feature\":\"premium\",\"source\":\"purchase\",\"expiresAt\":null}],\"purchases\":[{\"productId\":\"premium\"}]}"));
	CHECK(probe->entitlements.size() == 1);
	CHECK(probe->purchases.size() == 1);
	gw->call("_on_entitlements_completed", BasicHTTPRequest::RESULT_SUCCESS, 401, PoolStringArray(),
			kgw_store_bytes("{\"error\":\"invalid API key for this user\",\"code\":\"AUTH_ERROR\"}"));
	CHECK(probe->failed_endpoint == "entitlements");
	CHECK(probe->failed_code == 401);
	kgw_store_disconnect(gw, probe);
}

#endif // DOCTEST
