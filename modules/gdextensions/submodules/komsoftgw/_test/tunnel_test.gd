# Automated test: KomsoftGwTunnel against a live gateway, driven by the gateway's
# Dev Tools tunnel tools (README "Dev Tools" of komsoft-gw) for this tunnel only.
#
# Opens a real tunnel (/v1/tunnel/ws with a device token), then has the gateway send
# this one peer frames and closes through the admin API and checks what the game
# sees: text_received, KomsoftGw.maintenance_changed for system.maintenance notices,
# closed(code, reason), and after a simulated "draining" notice + 1012 close the
# client's own recovery (service_restored once /health answers, then reopen). Other
# clients of the gateway are never affected.
# A real deploy closes tunnels with 1001 (going away). 1012 (service restart), which
# the gateway used before, needs Godot's wslay patch (thirdparty/wslay/patches/
# close-codes-1012-1014.diff): unpatched, the tunnel stayed "open" with no closed signal.
#
# Run (komsoft-gw's bin/test_godot_client.py does this with a local gateway):
#   KGW_URL=http://127.0.0.1:8080 KGW_SERVICE=karateka KGW_ADMIN_KEY=<admin key> \
#     godot --no-window -s modules/gdextensions/submodules/komsoftgw/_test/tunnel_test.gd
# The gateway needs DEVTOOLS_ENABLED=1, TUNNEL_ENABLED=true (and P2P, for device
# tokens); the service needs keys in its pool.
# Prints "PASS/FAIL <check>" lines (and "EV {json}" for tooling); exits 1 on a failure.
extends SceneTree

var url = ""
var admin_key = ""
var passed = 0
var failed = 0
var token = ""
var tunnel = null
var opened = 0
var texts = []
var closes = []
var phases = []
var infos = []
var restored = 0

func _initialize():
	url = OS.get_environment("KGW_URL")
	admin_key = OS.get_environment("KGW_ADMIN_KEY")
	if url == "" or admin_key == "":
		print("set KGW_URL, KGW_SERVICE and KGW_ADMIN_KEY")
		quit(2)
		return
	KomsoftGw.set_use_ssl(url.begins_with("https"))
	KomsoftGw.set_client_version("1.0")
	KomsoftGw.set_device_id("godot-tunnel-%d" % OS.get_unix_time())
	KomsoftGw.configure(url, OS.get_environment("KGW_SERVICE"), "", KomsoftGw.make_user_id("Tunnel"))
	KomsoftGw.connect("device_token_received", self, "_on_token")
	KomsoftGw.connect("maintenance_changed", self, "_on_maintenance")
	KomsoftGw.connect("service_restored", self, "_on_restored")
	get_root().add_child(KomsoftGwNode.new()) # drives requests and open tunnels
	call_deferred("_run")

# ── helpers ──────────────────────────────────────────────────────────────────

func check(ok, name):
	if ok:
		passed += 1
		print("PASS ", name)
	else:
		failed += 1
		print("FAIL ", name)
	print("EV ", JSON.print({"ev": "check", "name": name, "ok": ok}))

func _on_token(t, _info):
	token = t

func _on_opened():
	opened += 1

func _on_text(text):
	var p = JSON.parse(text)
	texts.append(p.result if p.error == OK else {"raw": text})

func _on_closed(code, reason, clean):
	closes.append([code, reason, clean])

func _on_maintenance(phase, info):
	phases.append(phase)
	infos.append(info)

func _on_restored(_version):
	restored += 1

func wait(seconds):
	var t = create_timer(seconds)
	yield(t, "timeout")

# Polls `cond` (a method name of this script) until true or `seconds` pass.
# Always yields at least once: callers do yield(wait_for(...), "completed").
func wait_for(cond, seconds = 10.0):
	var t0 = OS.get_ticks_msec()
	yield(wait(0.01), "completed")
	while not call(cond) and OS.get_ticks_msec() - t0 < seconds * 1000:
		yield(wait(0.05), "completed")
	return call(cond)

func has_key():
	return KomsoftGw.get_api_key() != ""

func has_token():
	return token != ""

func is_open():
	return tunnel != null and tunnel.is_open()

func got_close():
	return closes.size() > 0

func got_restored():
	return restored > 0

func admin(method, path, body = null):
	var req = HTTPRequest.new()
	get_root().add_child(req)
	var headers = ["x-api-key: " + admin_key, "Content-Type: application/json", "User-Agent: tunnel-test;Godot (1.0)",
		"X-Client-Version: 1.0", "X-Device-Id: tunnel-test-admin"]
	req.request(url + path, headers, url.begins_with("https"), method, JSON.print(body) if body != null else "")
	var r = yield(req, "request_completed")
	req.queue_free()
	var parsed = JSON.parse(r[3].get_string_from_utf8())
	return [r[1], parsed.result if parsed.error == OK else {}]

# This client's peer id, from the gateway's peers list (by user id + service)
func find_peer():
	var r = yield(admin(HTTPClient.METHOD_GET, "/v1/admin/dev/tunnel/peers"), "completed")
	var unique = KomsoftGw.get_user_id().split(" ")[0]
	for p in r[1].get("peers", []):
		if p.get("user") == unique and p.get("service") == OS.get_environment("KGW_SERVICE"):
			return p.get("peerId")
	return ""

func last_text_of(type):
	for i in range(texts.size() - 1, -1, -1):
		if texts[i].get("type") == type:
			return texts[i]
	return null

func text_arrived(type, seconds = 5.0):
	var t0 = OS.get_ticks_msec()
	yield(wait(0.01), "completed")
	while last_text_of(type) == null and OS.get_ticks_msec() - t0 < seconds * 1000:
		yield(wait(0.05), "completed")
	return last_text_of(type)

# ── scenarios ────────────────────────────────────────────────────────────────

func _run():
	var r = yield(admin(HTTPClient.METHOD_GET, "/v1/admin/dev/tunnel/peers"), "completed")
	if r[0] != 200:
		print("Dev Tools tunnel tools not available (HTTP %d): the gateway needs DEVTOOLS_ENABLED=1 and TUNNEL_ENABLED=true" % r[0])
		quit(2)
		return

	KomsoftGw.request_api_key()
	check(yield(wait_for("has_key"), "completed"), "request_api_key gives this client a key")
	KomsoftGw.request_device_token("GODOTTUNNEL", "Godot tunnel test", "desktop", {})
	check(yield(wait_for("has_token"), "completed"), "request_device_token gives a tunnel token")

	tunnel = KomsoftGwTunnel.new()
	tunnel.connect("opened", self, "_on_opened")
	tunnel.connect("text_received", self, "_on_text")
	tunnel.connect("closed", self, "_on_closed")
	tunnel.open(token)
	check(yield(wait_for("is_open"), "completed") and opened == 1, "the tunnel opens (signal opened)")
	var peer = yield(find_peer(), "completed")
	check(peer != "", "the gateway lists this tunnel among its peers (%s)" % peer)

	# A custom frame: delivered as text_received
	r = yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/frame" % peer, {"type": "system.notice", "payload": {"text": "hello from the gateway"}}), "completed")
	var notice = yield(text_arrived("system.notice"), "completed")
	check(r[0] == 200 and notice != null and notice.get("payload", {}).get("text") == "hello from the gateway" and notice.get("from") == "gateway",
		"a gateway frame arrives as text_received (%s)" % str(notice))

	# system.maintenance notices reach KomsoftGw (maintenance_changed)
	yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/frame" % peer, {"maintenance": "announced", "inSecs": 120, "expectedSecs": 60, "message": "tunnel test"}), "completed")
	yield(text_arrived("system.maintenance"), "completed")
	yield(wait(0.2), "completed")
	check(phases.size() == 1 and phases[0] == "announced" and infos[0].get("message") == "tunnel test" and int(infos[0].get("expectedSecs", 0)) == 60,
		"an announced notice -> maintenance_changed(announced) with its message (%s)" % str(phases))
	texts.clear()
	yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/frame" % peer, {"maintenance": "normal"}), "completed")
	yield(text_arrived("system.maintenance"), "completed")
	yield(wait(0.2), "completed")
	check(phases.size() == 2 and phases[1] == "normal", "a normal notice after it -> maintenance_changed(normal): cancelled (%s)" % str(phases))

	# A close with a code: closed(code, reason)
	r = yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/close" % peer, {"code": 4000, "reason": "tunnel test bye"}), "completed")
	yield(wait_for("got_close"), "completed")
	check(r[0] == 200 and closes.size() == 1 and closes[0][0] == 4000 and closes[0][1] == "tunnel test bye",
		"a close from the gateway -> closed(4000, reason) (%s)" % str(closes))
	check(not tunnel.is_open() and tunnel.get_close_code() == 4000, "...the tunnel is closed and remembers the code")

	# Reopen with the same token
	tunnel.reopen()
	check(yield(wait_for("is_open"), "completed") and opened == 2, "reopen() opens it again")
	peer = yield(find_peer(), "completed")

	# 1012 (service restart): needs the wslay patch
	closes.clear()
	yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/close" % peer, {"code": 1012, "reason": "restart"}), "completed")
	yield(wait_for("got_close"), "completed")
	check(closes.size() == 1 and closes[0][0] == 1012, "a 1012 close -> closed(1012) (wslay close-codes patch) (%s)" % str(closes))
	tunnel.reopen()
	check(yield(wait_for("is_open"), "completed") and opened == 3, "...and reopen() after it")
	peer = yield(find_peer(), "completed")

	# A simulated deploy for this tunnel: draining notice + 1001 close, then the
	# client's own recovery (it probes /health -> service_restored) and a reopen
	closes.clear()
	texts.clear()
	yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/frame" % peer, {"maintenance": "draining", "expectedSecs": 2, "message": "simulated deploy"}), "completed")
	r = yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/tunnel/peers/%s/close" % peer, {"code": 1001, "reason": "deploy"}), "completed")
	yield(wait_for("got_close"), "completed")
	check(r[0] == 200 and closes.size() == 1 and closes[0][0] == 1001 and closes[0][1] == "deploy",
		"simulated deploy: closed(1001, deploy), as a real deploy closes (%s)" % str(closes))
	check("draining" in phases, "...maintenance_changed(draining) first (%s)" % str(phases))
	check(yield(wait_for("got_restored", 20.0), "completed"), "...the client probes /health on its own -> service_restored")
	tunnel.reopen()
	check(yield(wait_for("is_open"), "completed") and opened == 4, "...and the tunnel reopens after it")
	tunnel.close(1000, "done")

	print("RESULT %d passed, %d failed" % [passed, failed])
	print("EV ", JSON.print({"ev": "done", "passed": passed, "failed": failed}))
	quit(1 if failed > 0 else 0)
