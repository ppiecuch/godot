/**************************************************************************/
/*  InAppPurchase.java                                                    */
/**************************************************************************/
/*  Google Play Billing backend for gdextensions/iap (GAndroidInAppPurchaseBackend).
 *  Based on Qt's qtdoc demo (examples/demos/hangman/purchasing), updated to
 *  Play Billing Library 9.
 *
 *  Native callbacks are static and keyed by the backend ObjectID; the native side
 *  forwards them to the Godot main thread, so they may be invoked from any thread.
 *  This source set is only compiled when minSdk >= MIN_SDK (see lib/build.gradle). */
/**************************************************************************/

package com.komsoft.inapp.purchasing;

import android.app.Activity;
import android.content.Context;
import android.os.Build;
import android.util.Log;

import com.android.billingclient.api.AcknowledgePurchaseParams;
import com.android.billingclient.api.BillingClient;
import com.android.billingclient.api.BillingClientStateListener;
import com.android.billingclient.api.BillingFlowParams;
import com.android.billingclient.api.BillingResult;
import com.android.billingclient.api.ConsumeParams;
import com.android.billingclient.api.PendingPurchasesParams;
import com.android.billingclient.api.ProductDetails;
import com.android.billingclient.api.Purchase;
import com.android.billingclient.api.PurchasesUpdatedListener;
import com.android.billingclient.api.QueryProductDetailsParams;
import com.android.billingclient.api.QueryProductDetailsResult;
import com.android.billingclient.api.QueryPurchasesParams;
import com.android.billingclient.api.UnfetchedProduct;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

public class InAppPurchase implements PurchasesUpdatedListener {
	public static final String TAG = "InAppPurchase";

	// Keep in sync with GD_IAP_ANDROID_MIN_SDK (ginapputils.h) and config.gradle#minSdk.
	public static final int MIN_SDK = 23;

	// Keep in sync with GInAppTransaction::FailureReason
	public static final int FAILUREREASON_NOFAILURE = 0;
	public static final int FAILUREREASON_USERCANCELED = 1;
	public static final int FAILUREREASON_ERROR = 2;

	private final Context m_context;
	private volatile long m_nativePointer;
	private volatile String m_publicKey = null;
	private volatile String m_pendingPurchaseId = null;
	private BillingClient m_billingClient;
	private final Map<String, ProductDetails> m_productDetails = new ConcurrentHashMap<>();

	public static boolean isSupported() {
		return Build.VERSION.SDK_INT >= MIN_SDK;
	}

	public InAppPurchase(Context context, long nativePointer) {
		m_context = context;
		m_nativePointer = nativePointer;
	}

	public void initializeConnection() {
		if (!isSupported()) {
			connectionFailed(m_nativePointer, BillingClient.BillingResponseCode.FEATURE_NOT_SUPPORTED, "Android API level " + Build.VERSION.SDK_INT + " < " + MIN_SDK);
			return;
		}
		try {
			m_billingClient = BillingClient.newBuilder(m_context)
									  .setListener(this)
									  .enablePendingPurchases(PendingPurchasesParams.newBuilder().enableOneTimeProducts().build())
									  .enableAutoServiceReconnection()
									  .build();
		} catch (Exception e) {
			Log.e(TAG, "Cannot create BillingClient", e);
			connectionFailed(m_nativePointer, BillingClient.BillingResponseCode.ERROR, String.valueOf(e.getMessage()));
			return;
		}
		m_billingClient.startConnection(new BillingClientStateListener() {
			@Override
			public void onBillingSetupFinished(BillingResult billingResult) {
				if (billingResult.getResponseCode() == BillingClient.BillingResponseCode.OK) {
					connectionReady(m_nativePointer);
				} else {
					Log.w(TAG, "Cannot connect to Billing service: " + describe(billingResult));
					connectionFailed(m_nativePointer, billingResult.getResponseCode(), describe(billingResult));
				}
			}

			@Override
			public void onBillingServiceDisconnected() {
				// enableAutoServiceReconnection() re-establishes the connection on the next request.
				Log.w(TAG, "Billing service disconnected");
			}
		});
	}

	public void endConnection() {
		m_nativePointer = 0;
		if (m_billingClient != null) {
			m_billingClient.endConnection();
			m_billingClient = null;
		}
	}

	public void setPublicKey(String publicKey) {
		m_publicKey = (publicKey == null || publicKey.isEmpty()) ? null : publicKey;
	}

	// Products

	private static QueryProductDetailsParams productDetailsParams(List<String> ids) {
		List<QueryProductDetailsParams.Product> products = new ArrayList<>();
		for (String id : ids) {
			products.add(QueryProductDetailsParams.Product.newBuilder()
							.setProductId(id)
							.setProductType(BillingClient.ProductType.INAPP)
							.build());
		}
		return QueryProductDetailsParams.newBuilder().setProductList(products).build();
	}

	public void queryDetails(final String[] productIds) {
		final List<String> requested = new ArrayList<>(Arrays.asList(productIds));
		if (requested.isEmpty()) {
			return;
		}
		m_billingClient.queryProductDetailsAsync(productDetailsParams(requested), (BillingResult billingResult, QueryProductDetailsResult result) -> {
			final long nativePointer = m_nativePointer;
			final Set<String> unresolved = new HashSet<>(requested);
			final List<String> registered = new ArrayList<>();

			if (billingResult.getResponseCode() != BillingClient.BillingResponseCode.OK) {
				Log.e(TAG, "queryDetails: cannot retrieve product details: " + describe(billingResult));
			} else if (result != null) {
				for (ProductDetails details : result.getProductDetailsList()) {
					final String id = details.getProductId();
					final ProductDetails.OneTimePurchaseOfferDetails offer = details.getOneTimePurchaseOfferDetails();
					if (!unresolved.remove(id)) {
						continue;
					}
					if (offer == null) {
						Log.e(TAG, "queryDetails: " + id + " is not a one-time product");
						queryFailed(nativePointer, id);
						continue;
					}
					m_productDetails.put(id, details);
					registered.add(id);
					registerProduct(nativePointer, id, offer.getFormattedPrice(), details.getTitle(), details.getDescription());
				}
				for (UnfetchedProduct unfetched : result.getUnfetchedProductList()) {
					Log.w(TAG, "queryDetails: unknown product " + unfetched.getProductId() + " (status " + unfetched.getStatusCode() + ")");
				}
			}
			for (String id : unresolved) {
				queryFailed(nativePointer, id);
			}
			if (!registered.isEmpty()) {
				queryPurchases(registered.toArray(new String[0]));
			}
		});
	}

	// Purchases

	public void launchBillingFlow(final String identifier) {
		final ProductDetails details = m_productDetails.get(identifier);
		if (details == null) {
			purchaseFailed(m_nativePointer, identifier, FAILUREREASON_ERROR, "Product not registered: " + identifier);
			return;
		}
		if (!(m_context instanceof Activity)) {
			purchaseFailed(m_nativePointer, identifier, FAILUREREASON_ERROR, "No activity to launch the billing flow");
			return;
		}
		final Activity activity = (Activity)m_context;
		activity.runOnUiThread(() -> {
			List<BillingFlowParams.ProductDetailsParams> params = new ArrayList<>();
			params.add(BillingFlowParams.ProductDetailsParams.newBuilder().setProductDetails(details).build());
			m_pendingPurchaseId = identifier;
			BillingResult result = m_billingClient.launchBillingFlow(activity, BillingFlowParams.newBuilder().setProductDetailsParamsList(params).build());
			if (result.getResponseCode() != BillingClient.BillingResponseCode.OK) {
				m_pendingPurchaseId = null;
				reportFailure(identifier, result);
			}
		});
	}

	@Override
	public void onPurchasesUpdated(BillingResult billingResult, List<Purchase> purchases) {
		final String pendingId = m_pendingPurchaseId;
		m_pendingPurchaseId = null;

		if (billingResult.getResponseCode() == BillingClient.BillingResponseCode.OK) {
			if (purchases == null || purchases.isEmpty()) {
				if (pendingId != null) {
					purchaseFailed(m_nativePointer, pendingId, FAILUREREASON_ERROR, "Data missing from result");
				}
				return;
			}
			for (Purchase purchase : purchases) {
				handlePurchase(purchase);
			}
		} else if (pendingId != null) {
			reportFailure(pendingId, billingResult);
		} else {
			Log.w(TAG, "onPurchasesUpdated: " + describe(billingResult));
		}
	}

	private void reportFailure(String identifier, BillingResult result) {
		final int code = result.getResponseCode();
		if (code == BillingClient.BillingResponseCode.USER_CANCELED) {
			purchaseFailed(m_nativePointer, identifier, FAILUREREASON_USERCANCELED, "User canceled the purchase.");
			return;
		}
		purchaseFailed(m_nativePointer, identifier, FAILUREREASON_ERROR, describe(result));
		if (code == BillingClient.BillingResponseCode.ITEM_ALREADY_OWNED) {
			// Re-publish the owned (unfinalized) purchase so the application can finalize it.
			queryPurchases(new String[] { identifier });
		}
	}

	private boolean verified(Purchase purchase) {
		final String key = m_publicKey;
		if (key == null) {
			return true;
		}
		try {
			return Security.verifyPurchase(key, purchase.getOriginalJson(), purchase.getSignature());
		} catch (Exception e) {
			Log.e(TAG, "Signature verification error", e);
			return false;
		}
	}

	private static String productId(Purchase purchase) {
		List<Purchase.Product> products = purchase.getProductsList();
		return (products == null || products.isEmpty()) ? "" : products.get(0).getProductId();
	}

	private void handlePurchase(Purchase purchase) {
		final String id = productId(purchase);
		final int state = purchase.getPurchaseState();
		if (state == Purchase.PurchaseState.PENDING) {
			// Completed later (e.g. cash payment); onPurchasesUpdated fires again when it does.
			Log.i(TAG, "Purchase pending for " + id);
			return;
		}
		if (state != Purchase.PurchaseState.PURCHASED) {
			purchaseFailed(m_nativePointer, id, FAILUREREASON_ERROR, "Unexpected purchase state " + state);
			return;
		}
		if (!verified(purchase)) {
			purchaseFailed(m_nativePointer, id, FAILUREREASON_ERROR, "Signature could not be verified");
			return;
		}
		purchaseSucceeded(m_nativePointer, id, purchase.getSignature(), purchase.getOriginalJson(),
				purchase.getPurchaseToken(), nonNull(purchase.getOrderId()), purchase.getPurchaseTime());
	}

	// Reports owned purchases of the given products (registerPurchased) and then
	// purchasesQueried() once done - also on error, so the native side never stalls.
	public void queryPurchases(final String[] productIds) {
		final Set<String> ids = new HashSet<>(Arrays.asList(productIds));
		m_billingClient.queryPurchasesAsync(
				QueryPurchasesParams.newBuilder().setProductType(BillingClient.ProductType.INAPP).build(),
				(BillingResult billingResult, List<Purchase> purchases) -> {
					final long nativePointer = m_nativePointer;
					if (billingResult.getResponseCode() != BillingClient.BillingResponseCode.OK) {
						Log.e(TAG, "queryPurchases: cannot retrieve purchases: " + describe(billingResult));
					} else if (purchases != null) {
						for (Purchase purchase : purchases) {
							final String id = productId(purchase);
							if (!ids.contains(id) || purchase.getPurchaseState() != Purchase.PurchaseState.PURCHASED || !verified(purchase)) {
								continue;
							}
							registerPurchased(nativePointer, id, purchase.getSignature(), purchase.getOriginalJson(),
									purchase.getPurchaseToken(), nonNull(purchase.getOrderId()), purchase.getPurchaseTime(),
									purchase.isAcknowledged());
						}
					}
					purchasesQueried(nativePointer);
				});
	}

	public void consumePurchase(String purchaseToken) {
		m_billingClient.consumeAsync(ConsumeParams.newBuilder().setPurchaseToken(purchaseToken).build(), (BillingResult billingResult, String token) -> {
			if (billingResult.getResponseCode() != BillingClient.BillingResponseCode.OK) {
				Log.e(TAG, "Unable to consume purchase: " + describe(billingResult));
			}
		});
	}

	public void acknowledgeUnlockablePurchase(String purchaseToken) {
		m_billingClient.acknowledgePurchase(AcknowledgePurchaseParams.newBuilder().setPurchaseToken(purchaseToken).build(), (BillingResult billingResult) -> {
			if (billingResult.getResponseCode() != BillingClient.BillingResponseCode.OK) {
				Log.e(TAG, "Unable to acknowledge purchase: " + describe(billingResult));
			}
		});
	}

	// Helpers

	private static String nonNull(String s) {
		return s == null ? "" : s;
	}

	private static String describe(BillingResult result) {
		String error;
		switch (result.getResponseCode()) {
			case BillingClient.BillingResponseCode.OK:
				error = "OK";
				break;
			case BillingClient.BillingResponseCode.USER_CANCELED:
				error = "User canceled";
				break;
			case BillingClient.BillingResponseCode.SERVICE_UNAVAILABLE:
				error = "Service unavailable";
				break;
			case BillingClient.BillingResponseCode.BILLING_UNAVAILABLE:
				error = "Billing unavailable";
				break;
			case BillingClient.BillingResponseCode.ITEM_UNAVAILABLE:
				error = "Item unavailable";
				break;
			case BillingClient.BillingResponseCode.DEVELOPER_ERROR:
				error = "Developer error";
				break;
			case BillingClient.BillingResponseCode.ERROR:
				error = "Fatal error occurred";
				break;
			case BillingClient.BillingResponseCode.ITEM_ALREADY_OWNED:
				error = "Item already owned";
				break;
			case BillingClient.BillingResponseCode.ITEM_NOT_OWNED:
				error = "Item not owned";
				break;
			case BillingClient.BillingResponseCode.NETWORK_ERROR:
				error = "Network error";
				break;
			case BillingClient.BillingResponseCode.SERVICE_DISCONNECTED:
				error = "Service disconnected";
				break;
			case BillingClient.BillingResponseCode.FEATURE_NOT_SUPPORTED:
				error = "Feature not supported";
				break;
			default:
				error = "Unknown billing error " + result.getResponseCode();
				break;
		}
		final String debug = result.getDebugMessage();
		return (debug == null || debug.isEmpty()) ? error : error + " (" + debug + ")";
	}

	// Native callbacks (registered by GAndroidInAppPurchaseBackend). nativePointer == 0 is ignored.
	private static native void connectionReady(long nativePointer);
	private static native void connectionFailed(long nativePointer, int responseCode, String message);
	private static native void queryFailed(long nativePointer, String productId);
	private static native void registerProduct(long nativePointer, String productId, String price, String title, String description);
	private static native void registerPurchased(long nativePointer, String productId, String signature, String data,
			String purchaseToken, String orderId, long timestamp, boolean acknowledged);
	private static native void purchasesQueried(long nativePointer);
	private static native void purchaseSucceeded(long nativePointer, String productId, String signature, String data,
			String purchaseToken, String orderId, long timestamp);
	private static native void purchaseFailed(long nativePointer, String productId, int failureReason, String errorString);
}
