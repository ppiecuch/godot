# Automated test: how KomsoftGw reacts to gateway failures, injected with the
# gateway's Dev Tools (README "Dev Tools" of komsoft-gw) for this client only.
#
# Each scenario creates a Dev Tools rule targeted at this client's device id through
# the admin API, makes calls, checks what the game sees (signals), removes the rule.
# Other clients of the gateway are never affected, so this can also run against a
# shared/staging gateway started with DEVTOOLS_ENABLED=1.
#
# Run (komsoft-gw's bin/test_godot_client.py does this with a local gateway):
#   KGW_URL=http://127.0.0.1:8080 KGW_SERVICE=karateka KGW_ADMIN_KEY=<admin key> \
#     godot --no-window -s modules/gdextensions/submodules/komsoftgw/_test/devtools_test.gd
# Prints "PASS/FAIL/XFAIL <scenario>" lines (and "EV {json}" for tooling); exits 1 on a failure.
# XFAIL: a known client gap, reported but not failing the run.
extends SceneTree

var url = ""
var admin_key = ""
var device = ""
var passed = 0
var failed = 0
var xfailed = 0
# outcome of the current call: "" (waiting), "ok:<n boards>", "fail:<code>:<message>"
var outcome = ""
var phases = []
var infos = []
var restored = 0
var fail_count = 0
var rule_ids = []

func _initialize():
	url = OS.get_environment("KGW_URL")
	admin_key = OS.get_environment("KGW_ADMIN_KEY")
	if url == "" or admin_key == "":
		print("set KGW_URL, KGW_SERVICE and KGW_ADMIN_KEY")
		quit(2)
		return
	# A device id of our own: the rules target exactly this client
	device = "godot-devtools-%d" % OS.get_unix_time()
	KomsoftGw.set_use_ssl(url.begins_with("https"))
	KomsoftGw.set_client_version("1.0")
	KomsoftGw.set_device_id(device)
	KomsoftGw.configure(url, OS.get_environment("KGW_SERVICE"), "", KomsoftGw.make_user_id("DevTools"))
	KomsoftGw.connect("leaderboards_received", self, "_on_boards")
	KomsoftGw.connect("request_failed", self, "_on_failed")
	KomsoftGw.connect("maintenance_changed", self, "_on_maintenance")
	KomsoftGw.connect("service_restored", self, "_on_restored")
	get_root().add_child(KomsoftGwNode.new()) # drives the request queue
	call_deferred("_run")

# ── helpers ──────────────────────────────────────────────────────────────────

func check(ok, name, known_gap = false):
	if ok:
		passed += 1
		print("PASS ", name)
	elif known_gap:
		xfailed += 1
		print("XFAIL ", name)
	else:
		failed += 1
		print("FAIL ", name)
	print("EV ", JSON.print({"ev": "check", "name": name, "ok": ok, "known_gap": known_gap}))

func _on_boards(boards):
	outcome = "ok:%d" % boards.size()

func _on_failed(endpoint, code, message):
	fail_count += 1
	if endpoint == "list":
		outcome = "fail:%d:%s" % [code, message]

func _on_maintenance(phase, info):
	phases.append(phase)
	infos.append(info)

func _on_restored(_version):
	restored += 1

func wait(seconds):
	var t = create_timer(seconds)
	yield(t, "timeout")

# Admin API call -> [http code, parsed body]
func admin(method, path, body = null):
	var req = HTTPRequest.new()
	get_root().add_child(req)
	var headers = ["x-api-key: " + admin_key, "Content-Type: application/json", "User-Agent: devtools-test;Godot (1.0)",
		"X-Client-Version: 1.0", "X-Device-Id: devtools-test-admin"]
	req.request(url + path, headers, url.begins_with("https"), method, JSON.print(body) if body != null else "")
	var r = yield(req, "request_completed")
	req.queue_free()
	var parsed = JSON.parse(r[3].get_string_from_utf8())
	return [r[1], parsed.result if parsed.error == OK else {}]

func add_rule(spec):
	spec["device"] = device
	var r = yield(admin(HTTPClient.METHOD_POST, "/v1/admin/dev/rules", spec), "completed")
	if r[0] != 201:
		print("rule not added: ", r)
	else:
		rule_ids.append(r[1]["id"])
	return r[1].get("id", "")

# Removes the rules this test created (never other people's)
func remove_rules():
	for id in rule_ids:
		yield(admin(HTTPClient.METHOD_DELETE, "/v1/admin/dev/rules/" + id), "completed")
	rule_ids.clear()
	yield(wait(0.01), "completed")

# One list_leaderboards call -> its outcome (and how long it took)
func list_call(max_wait = 20.0):
	outcome = ""
	var t0 = OS.get_ticks_msec()
	KomsoftGw.list_leaderboards()
	while outcome == "" and (OS.get_ticks_msec() - t0) < max_wait * 1000:
		yield(wait(0.05), "completed")
	return [outcome if outcome != "" else "none", (OS.get_ticks_msec() - t0) / 1000.0]

func is_ok(o):
	return o[0].begins_with("ok:")

func code_of(o):
	return int(o[0].split(":")[1]) if o[0].begins_with("fail:") else 200

# ── scenarios ────────────────────────────────────────────────────────────────

func _run():
	var r = yield(admin(HTTPClient.METHOD_GET, "/v1/admin/dev/rules"), "completed")
	if r[0] != 200:
		print("Dev Tools API not available (HTTP %d): start the gateway with DEVTOOLS_ENABLED=1 and pass KGW_ADMIN_KEY" % r[0])
		quit(2)
		return
	print("device id: ", device)

	# A user API key (the service's key pool must have keys: POST /v1/admin/generate-keys)
	KomsoftGw.request_api_key()
	var t = OS.get_ticks_msec()
	while KomsoftGw.get_api_key() == "" and OS.get_ticks_msec() - t < 10000:
		yield(wait(0.05), "completed")
	check(KomsoftGw.get_api_key() != "", "request_api_key gives this client a key")

	var o = yield(list_call(), "completed")
	check(is_ok(o), "baseline: list_leaderboards works (%s)" % o[0])

	# Plain errors are delivered to the game as request_failed (not retried)
	yield(add_rule({"action": "status", "status": 500}), "completed")
	o = yield(list_call(), "completed")
	check(code_of(o) == 500 and o[0].find("Injected by Dev Tools") >= 0, "HTTP 500 -> request_failed(list, 500, gateway message) (%s)" % o[0])
	yield(remove_rules(), "completed")

	yield(add_rule({"action": "status", "status": 429, "retryAfter": 5, "message": "slow down"}), "completed")
	o = yield(list_call(), "completed")
	check(o[0] == "fail:429:slow down", "HTTP 429 -> request_failed with the gateway's message (%s)" % o[0])
	yield(remove_rules(), "completed")

	yield(add_rule({"action": "status", "status": 500, "everyNth": 2}), "completed")
	var seq = []
	for i in range(4):
		o = yield(list_call(), "completed")
		seq.append(code_of(o))
	check(seq == [200, 500, 200, 500], "every 2nd call fails, the others succeed (%s)" % str(seq))
	yield(remove_rules(), "completed")

	# Slow responses are waited for (within set_timeout)
	yield(add_rule({"action": "delay", "delayMs": 1500}), "completed")
	o = yield(list_call(), "completed")
	check(is_ok(o) and o[1] >= 1.4, "a 1.5 s delay is waited out (%s in %.1f s)" % [o[0], o[1]])
	# ...a timeout fails the call (never retried: the gateway may have processed it)
	var old_timeout = KomsoftGw.get_timeout()
	KomsoftGw.set_timeout(0.7)
	o = yield(list_call(), "completed")
	KomsoftGw.set_timeout(old_timeout)
	check(o[0].begins_with("fail:") and o[1] < 1.4, "a response slower than set_timeout() fails the call (%s in %.1f s)" % [o[0], o[1]])
	yield(remove_rules(), "completed")
	yield(wait(1.6), "completed") # let the slow server-side response finish

	# Broken transport outside a maintenance: delivered as failures
	yield(add_rule({"action": "drop"}), "completed")
	o = yield(list_call(), "completed")
	check(o[0].begins_with("fail:"), "a dropped connection -> request_failed (%s)" % o[0])
	yield(remove_rules(), "completed")

	yield(add_rule({"action": "proxy_down"}), "completed")
	o = yield(list_call(), "completed")
	check(code_of(o) == 502, "a proxy 502 with no maintenance known -> request_failed(list, 502) (%s)" % o[0])
	yield(remove_rules(), "completed")

	yield(add_rule({"action": "bad_json"}), "completed")
	o = yield(list_call(), "completed")
	check(o[0].begins_with("fail:200:invalid response"), "a 200 with a broken JSON body -> request_failed(list, 200, invalid response) (%s)" % o[0])
	yield(remove_rules(), "completed")

	o = yield(list_call(), "completed")
	check(is_ok(o), "rules removed: served normally again (%s)" % o[0])

	# A deploy, simulated for this device only: announced 3 s, draining 3 s, down 3 s
	phases.clear()
	infos.clear()
	restored = 0
	fail_count = 0
	yield(add_rule({"action": "maintenance", "noticeSecs": 3, "drainSecs": 3, "downSecs": 3, "expectedSecs": 10, "message": "simulated deploy"}), "completed")
	var outcomes = []
	var t0 = OS.get_ticks_msec()
	while (OS.get_ticks_msec() - t0) < 12000:
		KomsoftGw.list_leaderboards() # fire and forget, like a game would
		yield(wait(1.0), "completed")
	# everything issued is delivered once the simulated deploy is over
	var t1 = OS.get_ticks_msec()
	while KomsoftGw.pending_count() > 0 and (OS.get_ticks_msec() - t1) < 20000:
		yield(wait(0.2), "completed")
	check(phases.size() > 0 and phases[0] == "announced", "simulated deploy: announced first (%s)" % str(phases))
	check(infos.size() > 0 and infos[0].get("reason") == "deploy" and int(infos[0].get("expectedSecs", 0)) == 10,
		"...the announcement carries the reason and expected downtime (%s)" % str(infos[0] if infos.size() else {}))
	check("draining" in phases, "...then draining (503 MAINTENANCE: calls held)")
	var drain_info = infos[phases.find("draining")] if "draining" in phases else {}
	check(drain_info.get("message", "") == "simulated deploy", "...draining carries the message (%s)" % drain_info.get("message", ""))
	check(restored == 1 and phases.back() == "normal", "...service_restored once, back to normal")
	check(fail_count == 0, "...no request_failed during the deploy (%d)" % fail_count)
	check(KomsoftGw.pending_count() == 0, "...every held call was delivered (pending %d)" % KomsoftGw.pending_count())
	yield(remove_rules(), "completed")

	# Request inspector: what this client really sent, seen from the gateway
	o = yield(list_call(), "completed")
	r = yield(admin(HTTPClient.METHOD_GET, "/v1/admin/dev/requests?limit=200&device=" + device.percent_encode()), "completed")
	var mine = r[1].get("requests", [])
	check(r[0] == 200 and mine.size() > 0, "inspector: this device's requests are recorded (%d)" % mine.size())
	var headers_ok = true
	for e in mine:
		if e.get("clientVersion") != "1.0" or e.get("service") != OS.get_environment("KGW_SERVICE"):
			headers_ok = false
	check(headers_ok, "...each with this client's version and service (User-Agent prefix)")
	var held = 0
	for e in mine:
		if int(e.get("status", 0)) == 503 and e.get("rule") != null:
			held += 1
	check(held > 0, "...the simulated drain's 503s are there, tagged with the rule (%d)" % held)
	r = yield(admin(HTTPClient.METHOD_GET, "/v1/admin/dev/requests?limit=200&status=maintenance&device=" + device.percent_encode()), "completed")
	var told = {}
	for e in r[1].get("requests", []):
		told[e.get("maintenance")] = true
	check(r[0] == 200 and told.has("announced") and told.has("draining"),
		"...status=maintenance: the calls that told this client about the deploy, with their phase (%s)" % str(told.keys()))
	var newest = mine[0] if mine.size() else {}
	check(String(newest.get("path", "")).find("leaderboards") >= 0, "...newest first: the last list_leaderboards (%s)" % newest.get("path", ""))
	r = yield(admin(HTTPClient.METHOD_GET, "/v1/admin/dev/requests/%d" % int(newest.get("id", 0))), "completed")
	var sent_key = ""
	for h in r[1].get("requestHeaders", []):
		if h[0] == "x-api-key":
			sent_key = h[1]
	var key = KomsoftGw.get_api_key()
	check(key.length() > 4 and sent_key == "***" + key.right(key.length() - 4), "...the API key was sent, and the inspector shows it masked (%s)" % sent_key)
	check(JSON.print(r[1]).find(key) < 0, "...the full key appears nowhere in the inspector")
	check(String(r[1].get("curl", "")).find("$API_KEY") >= 0, "...its curl command reproduces the call with $API_KEY")

	print("RESULT %d passed, %d failed, %d known gaps" % [passed, failed, xfailed])
	print("EV ", JSON.print({"ev": "done", "passed": passed, "failed": failed, "xfailed": xfailed}))
	quit(1 if failed > 0 else 0)
