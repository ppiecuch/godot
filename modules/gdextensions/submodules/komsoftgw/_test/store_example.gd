# Example: in-app purchases verified by komsoft-gw (README "Store purchases").
#
# The iap module talks to the platform store (Google Play / App Store; the fake store
# on desktop and in the editor), KomsoftGw sends each purchase to the gateway, which
# verifies it with the store, records it, grants its entitlement and - for
# purchase-gated services - hands out the user's API key.
#
# Usage: attach to a Node, set BASE_URL / SERVICE, map PRODUCT in the dashboard's
# Store tab (and tick "Accept fake store purchases" to try it on desktop).
# Rule of thumb: finalize a transaction only after the gateway verified it, so an
# interrupted purchase is delivered again on the next launch.
extends Node

const BASE_URL := "http://localhost:8080"
const SERVICE := "karateka"
const PRODUCT := "full_game"

var store: GInAppStore

func _ready() -> void:
	add_child(KomsoftGwNode.new())  # drives KomsoftGw's request queue
	KomsoftGw.set_use_ssl(BASE_URL.begins_with("https"))
	KomsoftGw.configure(BASE_URL, SERVICE, "", KomsoftGw.make_user_id("Player"))
	KomsoftGw.connect("purchase_verified", self, "_on_purchase_verified")
	KomsoftGw.connect("purchase_failed", self, "_on_purchase_failed")
	KomsoftGw.connect("api_key_received", self, "_on_api_key")
	KomsoftGw.connect("entitlements_received", self, "_on_entitlements")
	KomsoftGw.connect("request_failed", self, "_on_request_failed")

	store = GInAppStore.new()
	print("[store] ", store.get_store_description())
	store.connect("product_registered", self, "_on_product_registered")
	store.connect("product_unknown", self, "_on_product_unknown")
	store.connect("transaction_ready", self, "_on_transaction_ready")
	store.connect("transaction_pending", self, "_on_transaction_pending")
	store.connect("restore_finished", self, "_on_restore_finished")
	store.register_product(GInAppProduct.Unlockable, PRODUCT)

func _on_product_registered(product: GInAppProduct) -> void:
	# Show product.price (localized) / price_amount_micros + currency_code in the shop
	print("[store] %s: %s (%s)" % [product.identifier, product.title, product.price])

func _on_product_unknown(_type: int, id: String) -> void:
	push_warning("[store] the store doesn't know %s" % id)

# Shop button
func buy() -> void:
	var product = store.registered_product(PRODUCT)
	if product:
		product.purchase()

# "Restore purchases" button (required on iOS)
func restore() -> void:
	store.restore_purchases()

func _on_transaction_pending(t: GInAppTransaction) -> void:
	print("[store] payment pending (e.g. cash at a shop): wait for the approval")

func _on_transaction_ready(t: GInAppTransaction) -> void:
	match t.status:
		GInAppTransaction.PurchaseApproved, GInAppTransaction.PurchaseRestored:
			KomsoftGw.submit_transaction(t)  # verify with the gateway; finalize there
		GInAppTransaction.PurchaseFailed:
			print("[store] purchase failed or cancelled")
			t.finalize()

func _on_purchase_verified(result: Dictionary, transaction) -> void:
	print("[store] verified: ", result.get("purchase", {}).get("status"), " entitlements: ", result.get("entitlements"))
	if transaction:
		transaction.finalize()
	KomsoftGw.get_entitlements()  # e.g. at startup, to unlock what the user owns

func _on_purchase_failed(purchase: Dictionary, code: int, error_code: String, message: String, transaction) -> void:
	# Not verified (refunded, wrong product, store down...): don't unlock. A transient
	# error (network / 5xx) can be retried later: leave the transaction unfinalized and
	# the store delivers it again. A definite rejection (4xx) can be finalized.
	push_warning("[store] %s not verified (%d %s): %s" % [purchase.get("product_id"), code, error_code, message])
	if transaction and code >= 400 and code < 500:
		transaction.finalize()

func _on_api_key(key: String) -> void:
	print("[store] the purchase unlocked an API key (stored in KomsoftGw)")

func _on_entitlements(entitlements: Array, purchases: Array) -> void:
	for e in entitlements:
		print("[store] owns ", e.get("feature"), " (", e.get("source"), ", until ", e.get("expiresAt"), ")")

func _on_restore_finished(success: bool, error: String) -> void:
	print("[store] restore finished: ", success, " ", error)

func _on_request_failed(endpoint: String, code: int, message: String) -> void:
	push_warning("[store] %s failed (%d): %s" % [endpoint, code, message])
