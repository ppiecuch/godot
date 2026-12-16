# komsoftgw — KomSoft Gateway client for Godot

A Godot 3.x engine submodule that talks to the KomSoft Gateway: identity (API key,
device token), the **leaderboard** API, and the **tunnel** WebSocket.
Built on the shared `common/basic_http_request.h` HTTP helper; all calls are
asynchronous and deliver results via signals.

It is split in two (mirroring the SilentWolf design):

- **`KomsoftGw`** — a global singleton holding the config and every action
  (submit, rank, top, distribution, friends). Callable from any script. Each call
  is queued and only issued/polled when the singleton is pumped.
- **`KomsoftGwNode`** — a lightweight `Node` whose only job is to pump the
  singleton every frame. Add one instance to your scene once.
- **`KomsoftGwTunnel`** — one `/v1/tunnel/ws` WebSocket (a device token = a slot
  in a room). Polled by the same pump while open.

## Build

This submodule follows the standard `gdextensions` wiring:

1. It is registered in `modules/gdextensions/config.py` (`"komsoftgw"` in `modules`).
2. It is registered in `modules/gdextensions/register_types.cpp` (include +
   `KomsoftGw` / `KomsoftGwNode` / `KomsoftGwTunnel` classes).
   The tunnel needs the `websocket` module (`MODULE_WEBSOCKET_ENABLED`); without
   it `KomsoftGwTunnel.open()` returns `ERR_UNAVAILABLE`.
3. All `.cpp` live at the submodule root, so the generic `SCsub` glob compiles
   them — no `SCsub` edit needed.

Build the engine as usual, e.g.:

```
scons platform=osx module_gdextensions_enabled=yes gdext_enable_submodules=all
```

(or list specific submodules in `gdext_enable_submodules`).

## Usage

```gdscript
func _ready():
    # Add the pump node once; it drives the singleton's request queue each frame.
    add_child(KomsoftGwNode.new())

    # user_id: 9 alphanumerics, a space, the name in <> ("a1b2c3d4e <Alice>").
    # Make one with KomsoftGw.make_user_id("Alice") on first launch and keep it.
    KomsoftGw.configure("https://api.example.com", "pingpal", api_key, user_id)
    KomsoftGw.connect("score_submitted", self, "_on_submitted")
    KomsoftGw.connect("request_failed", self, "_on_failed")
    KomsoftGw.submit_score("weekly_highscore", 4200, {"level": 7})

func _on_submitted(result):
    # result = { rank, score, numScore, total, periodKey }  (your own private-safe view)
    print("You are rank %d of %d" % [result.rank, result.total])
```

Actions are queued the moment you call them and issued on the next pump, so
`KomsoftGw` is safe to call from anywhere — just make sure one `KomsoftGwNode`
exists in the tree. The client automatically sends the headers the gateway
requires (`User-Agent`, `X-Client-Version`, `x-api-key`).

**Obtain a key first.** Every call but the key request itself is authenticated
with a per-user API key. `request_api_key()` gets one from the service's pool
(`POST /v1/request-api-key`) and stores it; the same user id always gets the same
key back, and the gateway rate-limits the request per IP (about one a minute), so
save the key with the user id. Calls without a valid key for the configured
`user_id`/`service` are rejected with `401`.

### Identity and the tunnel

```gdscript
var tunnel := KomsoftGwTunnel.new()

func _ready():
    add_child(KomsoftGwNode.new())
    KomsoftGw.configure(url, "karateka", saved_key, saved_user_id)  # key "" on first launch
    KomsoftGw.set_device_id(saved_device_id)
    KomsoftGw.connect("api_key_received", self, "_on_key")
    KomsoftGw.connect("device_token_received", self, "_on_token")
    if saved_key == "":
        KomsoftGw.request_api_key()
    else:
        _on_key(saved_key)

func _on_key(key):
    # save key; then a token for the room (both players use the same code)
    KomsoftGw.request_device_token("ROOM42", "Player", "desktop")

func _on_token(token, info):
    tunnel.connect("text_received", self, "_on_text")      # JSON frames
    tunnel.connect("binary_received", self, "_on_binary")  # the app's binary frames
    tunnel.connect("closed", self, "_on_closed")           # the other end / the network
    tunnel.open(token)

func _on_closed(code, reason, clean):
    tunnel.reopen()  # same token = same slot (within the gateway's grace)
```

C++ code (a protocol client in an app) can use `KomsoftGwTunnel::set_listener()`
instead of the signals, and `send_bytes()` to send without a copy.

### Methods

| Method | Signal | Notes |
|--------|--------|-------|
| `list_leaderboards()` | `leaderboards_received(Array)` | public board metadata |
| `request_submit_token(board_key)` | `submit_token_received(token, expires_in)` | for boards that require a token |
| `submit_score(board_key, score, metadata:={}, context:={}, token:="")` | `score_submitted(Dictionary)` | returns your own rank only |
| `get_rank(board_key, around:=0)` | `rank_received(Dictionary)` | personal rank + `around` neighbors |
| `get_top(board_key, period_key:="", limit:=50, cursor:="")` | `top_received(entries, next_cursor)` | public boards only |
| `get_distribution(board_key)` | `distribution_received(Dictionary)` | percentile bands + histogram, no names |
| `get_friends(board_key, friend_ids)` | `friends_received(Array)` | board filtered to your id set |
| `make_user_id(name)` / `is_valid_user_id(id)` | — | the gateway's user id format |
| `request_api_key()` | `api_key_received(api_key)` | stored; empty pool = `503` |
| `request_device_token(access_code, device_name:="", device_type:="", metadata:={})` | `device_token_received(token, info)` | `401` = the key is unknown: ask for it again |

`KomsoftGwTunnel`: `open(token)`, `reopen()`, `send_text()`, `send_binary()`,
`close()`, `poll()`, `get_state()`; signals `opened`, `text_received`,
`binary_received`, `closed(code, reason, clean)` (not after your own `close()`).

Any failure emits `request_failed(endpoint, code, message)`.

`context` is a free-form dictionary stored server-side for later anti-cheat audit.
Scores outside a board's plausibility bounds are silently shadow-flagged by the
server (hidden from public reads) — the client still receives a normal response.

See `_test/leaderboard_test.gd` for a runnable example, and `memo.md` for the
bug history and tests (`--doctest-test-case="[komsoftgw]*"`).

### Store purchases

Server-side verification of in-app purchases (komsoft-gw 1.67+, its dashboard's
*Store* page holds the store credentials). The gateway asks Google Play / the App
Store about the purchase, records it, grants the product's entitlement and — when
the service gates its API keys on that entitlement — returns the user's API key
(stored here, `api_key_received` fires). Works with the gdextensions `iap` module's
transactions: their `get_verification_data()` carries what the gateway needs.

```gdscript
func _ready():
    GdInAppStore.connect("transaction_completed", self, "_on_transaction")
    KomsoftGw.connect("purchase_verified", self, "_on_verified")
    KomsoftGw.connect("purchase_failed", self, "_on_purchase_failed")

func _on_transaction(t):
    if t.status in [GInAppTransaction.PurchaseApproved, GInAppTransaction.PurchaseRestored]:
        KomsoftGw.submit_transaction(t)   # finalize once the gateway has it
    else:
        t.finalize()

func _on_verified(result, t):
    # result: {purchase: {status, productId, expiresAt, ...}, entitlements: [...], apiKey?}
    t.finalize()

func _on_purchase_failed(purchase, code, error_code, message, t):
    if error_code in ["PURCHASE_NOT_FOUND", "PURCHASE_MISMATCH"]:
        t.finalize()   # not a real purchase; anything else: retry later (it is redelivered)
```

| Method | Signal | Notes |
|--------|--------|-------|
| `submit_transaction(transaction)` | `purchase_verified(result, transaction)` / `purchase_failed(purchase, code, error_code, message, transaction)` | a `GInAppTransaction` (anything with `get_verification_data()`) |
| `submit_purchase(purchase, transaction:=null)` | same | `{platform, product_id, product_type?, purchase_token \| transaction_id, ...}` |
| `get_entitlements()` | `entitlements_received(entitlements, purchases)` | needs the user's key |

`error_code` is the gateway's: `PURCHASE_NOT_FOUND`, `PURCHASE_MISMATCH` (final),
`STORE_NOT_CONFIGURED`, `STORE_UNAVAILABLE`, `RATE_LIMIT_EXCEEDED` (retry); `code` 0 = no
connection. `platform` is `google_play`, `app_store` or `fake` (the iap fake store;
the gateway accepts it only when the service's *Allow fake* is on). A purchase
restored under another user id moves to that user.

### Deploys (maintenance)

komsoft-gw 1.68+ announces its deploys (gateway README, *Deploy protocol*), and
the client follows the protocol on its own:

* **announced:** responses carry `X-Maintenance` headers and tunnels get a
  `system.maintenance` frame. `maintenance_changed("announced", info)` fires
  (`info.startsInSecs`, `expectedSecs`). Calls still work. Flush your work, and
  don't start a race.
* **draining:** a call rejected with 503 `MAINTENANCE` is **held**, not
  failed. New calls stay queued. After `Retry-After`, `/health` is probed.
* **down** (the machine swap): refused connections and proxy 502/503/504 are
  held too, but only while a maintenance is known. A timeout is never retried,
  since it may have been processed.
* **back:** when `/health` is healthy, the held calls are sent first, then the
  queue. `maintenance_changed("normal", {})` and `service_restored(version)`
  fire. You get each call's normal result signal.
* After `set_maintenance_max_wait(seconds)` (600) the held calls fail with
  `request_failed(endpoint, 503, ...)`.

```gdscript
KomsoftGw.connect("maintenance_changed", self, "_on_maintenance")
KomsoftGw.connect("service_restored", self, "_on_restored")

func _on_maintenance(phase, info):
    $Banner.visible = phase != "normal"   # "announced" | "draining" | "down"

func _on_restored(version):
    if not tunnel.is_open():   # closed by the drain
        tunnel.reopen()
```

A tunnel is closed with **1001** (going away) when the gateway drains, and
`closed(1001, reason, clean)` fires after the `system.maintenance` notice. Don't
test for one code: gateways before 1.69.0 sent 1012, which Godot accepts only
with the wslay patch (`thirdparty/wslay/patches/close-codes-1012-1014.diff`).
Reopen it after `service_restored`. `reopen()` keeps
the same slot only within the gateway's grace period (about 15 s). A swap that
takes longer gives you a new slot, so a race in progress is lost. That is why
races shouldn't start while `announced`.
