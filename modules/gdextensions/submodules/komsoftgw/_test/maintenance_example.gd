# Example: reacting to gateway deploys (README "Deploys (maintenance)").
#
# KomsoftGw handles deploys by itself: during a deploy, calls are held (never
# reported as request_failed) and sent when the gateway is back. The game only
# decides what to show and what not to start:
#   announced - a deploy starts in info.startsInSecs: finish quick work, don't
#               start long sessions (races, matches)
#   draining / down - the gateway is away: show "updating, back in ~N s"
#   normal    - back (service_restored(version) is emitted once)
#
# Try it without a deploy: the dashboard's Dev Tools tab (or the admin API) can run
# a "Full deploy cycle" for one device only. This example prints the device id.
extends Node

const BASE_URL := "http://localhost:8080"
const SERVICE := "karateka"

onready var label := Label.new()

func _ready() -> void:
	add_child(label)
	add_child(KomsoftGwNode.new())
	KomsoftGw.set_use_ssl(BASE_URL.begins_with("https"))
	KomsoftGw.configure(BASE_URL, SERVICE, "", KomsoftGw.make_user_id("Player"))
	KomsoftGw.set_maintenance_max_wait(600)  # give up on held calls after 10 min
	KomsoftGw.connect("maintenance_changed", self, "_on_maintenance_changed")
	KomsoftGw.connect("service_restored", self, "_on_service_restored")
	KomsoftGw.connect("leaderboards_received", self, "_on_leaderboards")
	KomsoftGw.request_api_key()
	print("[deploy] device id for Dev Tools: ", KomsoftGw.get_device_id())
	var timer := Timer.new()
	timer.wait_time = 5.0
	timer.autostart = true
	timer.connect("timeout", KomsoftGw, "list_leaderboards")  # some regular traffic
	add_child(timer)

func can_start_long_session() -> bool:
	return KomsoftGw.get_maintenance_phase() == "normal"

func _on_maintenance_changed(phase: String, info: Dictionary) -> void:
	match phase:
		"announced":
			label.text = "Server update in %d s" % int(info.get("startsInSecs", 0))
		"draining", "down":
			var msg: String = info.get("message", "")
			label.text = (msg if msg != "" else "Updating the server") + " - back in ~%d s" % int(info.get("retryAfterSecs", info.get("expectedSecs", 60)))
		"normal":
			label.text = ""
	print("[deploy] ", phase, " ", info)

func _on_service_restored(version: String) -> void:
	print("[deploy] the gateway is back (version %s): held calls are being sent" % version)

func _on_leaderboards(boards: Array) -> void:
	print("[deploy] leaderboards: %d (pending %d)" % [boards.size(), KomsoftGw.pending_count()])
