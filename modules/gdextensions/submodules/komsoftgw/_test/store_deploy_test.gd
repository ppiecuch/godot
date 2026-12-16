extends SceneTree
# Automated test: KomsoftGw + the iap fake store against a local komsoft-gw. Driven by
# komsoft-gw's bin/test_godot_client.py (starts the gateway, SIGTERMs and restarts it),
# which reads the "EV {json}" lines this prints. Env: KGW_URL, KGW_SERVICE, KGW_MAINT_SECS.
#   1. purchase: request_api_key is refused (purchase-gated), the fake store sells
#      full_game, submit_transaction verifies it and hands out the API key,
#      get_entitlements lists premium
#   2. maintenance: list_leaderboards every 2 s while the orchestrator announces a
#      deploy, SIGTERMs and restarts the gateway; calls are held, then delivered

var t0 = 0
var phase = "purchase"
var store
var next_call = 0.0
var calls = 0
var received = 0
var maintenance_until = 0.0

func now():
	return (OS.get_ticks_msec() - t0) / 1000.0

func ev(name, data = {}):
	data["ev"] = name
	data["t"] = stepify(now(), 0.1)
	print("EV ", JSON.print(data))

func _initialize():
	t0 = OS.get_ticks_msec()
	var url = OS.get_environment("KGW_URL")
	ProjectSettings.set_setting("gdextensions/iap/fake_store", 1) # Always
	KomsoftGw.set_use_ssl(false)
	KomsoftGw.set_client_version("1.0")
	KomsoftGw.configure(url, OS.get_environment("KGW_SERVICE"), "", KomsoftGw.make_user_id("Godot"))
	for s in ["api_key_received", "request_failed", "purchase_verified", "purchase_failed", "entitlements_received",
			"maintenance_changed", "service_restored", "leaderboards_received"]:
		KomsoftGw.connect(s, self, "_on_" + s)
	store = GInAppStore.new()
	store.set_platform_property("FakeReset", "1")
	store.set_platform_property("FakePendingDelay", "0")
	store.connect("product_registered", self, "_on_product_registered")
	store.connect("transaction_ready", self, "_on_transaction_ready")
	ev("start", {"store": store.get_store_description()})
	KomsoftGw.request_api_key()

func _on_request_failed(endpoint, code, message):
	ev("request_failed", {"endpoint": endpoint, "code": code, "message": message, "phase": phase})
	if phase == "purchase" and endpoint == "api_key":
		store.register_product(GInAppProduct.Unlockable, "full_game")

func _on_product_registered(product):
	ev("product_registered", {"id": product.get_identifier()})
	product.purchase()

func _on_transaction_ready(t):
	ev("transaction_ready", {"status": t.get_status(), "data": t.get_verification_data()})
	KomsoftGw.submit_transaction(t)

func _on_purchase_verified(result, transaction):
	var p = result.get("purchase", {})
	ev("purchase_verified", {"status": p.get("status", ""), "product": p.get("productId", ""), "platform": p.get("platform", ""),
		"has_key": result.get("apiKey", "") != "", "entitlements": result.get("entitlements", []),
		"same_transaction": transaction != null and transaction.get_verification_data().get("product_id") == p.get("productId", "")})
	if transaction:
		transaction.finalize()
	KomsoftGw.get_entitlements()

func _on_purchase_failed(_purchase, code, error_code, message, _transaction):
	ev("purchase_failed", {"code": code, "error_code": error_code, "message": message})

func _on_api_key_received(_key):
	ev("api_key_received")

func _on_entitlements_received(entitlements, purchases):
	ev("entitlements_received", {"entitlements": entitlements, "purchases": purchases.size()})
	phase = "maintenance"
	maintenance_until = now() + float(OS.get_environment("KGW_MAINT_SECS"))
	ev("ready_for_maintenance")

func _on_maintenance_changed(p, info):
	ev("maintenance_changed", {"phase": p, "reason": info.get("reason", ""), "message": info.get("message", "")})

func _on_service_restored(version):
	ev("service_restored", {"version": version})

func _on_leaderboards_received(boards):
	received += 1
	ev("leaderboards_received", {"n": received, "pending": KomsoftGw.pending_count()})

func _idle(_delta):
	KomsoftGw.pump()
	if now() > 120:
		ev("timeout", {"phase": phase})
		return true
	if phase != "maintenance":
		return false
	if now() < maintenance_until:
		if now() >= next_call:
			next_call = now() + 2.0
			calls += 1
			KomsoftGw.list_leaderboards()
		return false
	# stop calling; finish once everything was delivered (or give up after 30 s)
	if received >= calls or now() > maintenance_until + 30:
		ev("done", {"calls": calls, "received": received, "pending": KomsoftGw.pending_count()})
		store = null
		return true
	return false
