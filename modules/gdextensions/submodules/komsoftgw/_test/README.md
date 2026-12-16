# KomsoftGw scripts

Examples (attach to a Node in a scene; set `BASE_URL` / `SERVICE`):

| Script | Shows |
|---|---|
| `leaderboard_test.gd` | leaderboard calls (list, submit, rank, top, distribution, friends) |
| `store_example.gd` | iap store + gateway verification, entitlements, purchase-gated API key, restore |
| `maintenance_example.gd` | reacting to gateway deploys (announced / draining / down / restored) |

Automated tests (`godot --no-window -s <script>`, against a komsoft-gw):

| Script | Tests | Needs |
|---|---|---|
| `store_deploy_test.gd` | fake store purchase verified by the gateway; a real deploy cycle (announce, SIGTERM, restart) with every call held and delivered | run by komsoft-gw's `bin/test_godot_client.py` (it controls the gateway) |
| `devtools_test.gd` | the client's reaction to errors, 429, delays, timeouts, dropped connections, proxy 502, broken JSON, and a simulated deploy; then, through the request inspector, what it really sent (version, service, masked API key) and which responses told it about the deploy (maintenance phase) | a gateway with `DEVTOOLS_ENABLED=1`; env `KGW_URL`, `KGW_SERVICE` (with keys in its pool), `KGW_ADMIN_KEY` |
| `tunnel_test.gd` | `KomsoftGwTunnel` driven by the gateway's tunnel tools: a gateway frame as `text_received`, `system.maintenance` notices as `maintenance_changed` (announced, cancelled), closes with a code (`closed(4000, reason)`), `reopen()`, and a simulated deploy (draining + close 1012 → `service_restored` → reopen) | as above, plus `TUNNEL_ENABLED=true` (and P2P for device tokens) |

`devtools_test.gd` injects failures with Dev Tools rules targeted at its own device id,
and `tunnel_test.gd` sends frames and closes to its own tunnel only, so both can also run
against a shared gateway without affecting other clients.

A close with 1012 (what a real deploy sends) needs Godot's wslay patch
`thirdparty/wslay/patches/close-codes-1012-1014.diff`: unpatched, wslay rejected the
code and the tunnel stayed "open" without a `closed` signal.
Lines start with `PASS` / `FAIL` / `XFAIL` (a known client gap); the exit code is 1 on a failure.

All three run from the gateway repo with a local gateway:

    GODOT_BIN=<godot>/bin/godot.osx.opt.tools.arm64 python3 bin/test_godot_client.py

The C++ doctests: `godot --no-window --doctest-test-case="[komsoftgw]*"` (and `"[iap]*"`).
