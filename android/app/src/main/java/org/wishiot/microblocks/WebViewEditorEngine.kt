package org.wishiot.microblocks

import android.annotation.SuppressLint
import android.content.Context
import android.net.Uri
import android.util.Log
import android.webkit.WebView
import android.webkit.WebViewClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebChromeClient
import java.io.ByteArrayInputStream
import java.io.IOException

class WebViewEditorEngine(context: Context) : EditorEngine {
    private val assetHost = "microblocks.local"
    private val webView = WebView(context)
    private val bleBridge = AndroidBleBridge(context, webView)

    init {
        webView.webViewClient = object : WebViewClient() {
            override fun shouldInterceptRequest(
                view: WebView,
                request: WebResourceRequest
            ): WebResourceResponse? {
                return assetResponse(request.url)
            }

            @Suppress("DEPRECATION")
            override fun shouldInterceptRequest(
                view: WebView,
                url: String
            ): WebResourceResponse? {
                return assetResponse(Uri.parse(url))
            }

            override fun onReceivedError(
                view: WebView,
                request: WebResourceRequest,
                error: android.webkit.WebResourceError
            ) {
                Log.e("MicroBlocksWebView", "${request.url}: ${error.description}")
                super.onReceivedError(view, request, error)
            }

            override fun onPageFinished(view: WebView, url: String) {
                try {
                    val script = view.context.assets.open("android-ble.js")
                        .bufferedReader().use { it.readText() }
                    view.evaluateJavascript(script, null)
                } catch (error: IOException) {
                    Log.e("MicroBlocksWebView", "Could not inject Android BLE bridge", error)
                }
                super.onPageFinished(view, url)
            }
        }
        webView.webChromeClient = object : WebChromeClient() {
            override fun onConsoleMessage(message: android.webkit.ConsoleMessage): Boolean {
                Log.d(
                    "MicroBlocksWebView",
                    "${message.message()} (${message.sourceId()}:${message.lineNumber()})"
                )
                return true
            }
        }
        webView.settings.javaScriptEnabled = true
        webView.settings.domStorageEnabled = true
        webView.settings.allowFileAccess = false
        webView.settings.allowContentAccess = false
        webView.settings.useWideViewPort = true
        webView.settings.loadWithOverviewMode = false
        webView.settings.setSupportZoom(false)
        webView.settings.cacheMode = android.webkit.WebSettings.LOAD_NO_CACHE
        webView.overScrollMode = WebView.OVER_SCROLL_NEVER
        webView.addJavascriptInterface(bleBridge, "AndroidBle")
    }

    override fun view() = webView

    @SuppressLint("SetJavaScriptEnabled")
    override fun load() {
        // A synthetic HTTPS origin allows Emscripten's fetch() calls for the
        // .data and .wasm files to work inside Android WebView. The requests
        // never reach the network; they are served from APK assets below.
        // Do not let a previous APK's WebView cache keep an older bundled
        // gp_wasm.data/runtime after the Android IDE is updated.
        webView.clearCache(true)
        webView.loadUrl("https://$assetHost/microblocks.html?androidHost=1")
    }

    override fun dispose() {
        webView.stopLoading()
        bleBridge.close()
        webView.destroy()
    }

    private fun assetResponse(uri: Uri): WebResourceResponse? {
        if (uri.scheme != "https" || uri.host != assetHost) return null

        val relativePath = uri.path.orEmpty().removePrefix("/")
        if (relativePath.isEmpty() || relativePath.contains("..")) return null

        // The APK already contains all MicroBlocks files. The browser IDE's
        // cache service worker is not needed and cannot be installed reliably
        // on this synthetic WebView origin.
        if (relativePath == "sw.js") {
            return WebResourceResponse(
                "text/javascript",
                "UTF-8",
                ByteArrayInputStream("// Android host: offline assets are bundled in the APK.\n".toByteArray())
            )
        }

        return try {
            val stream = webView.context.assets.open("microblocks/$relativePath")
            WebResourceResponse(mimeType(relativePath), encoding(relativePath), stream)
        } catch (_: IOException) {
            Log.e("MicroBlocksWebView", "Missing asset: $relativePath")
            null
        }
    }

    private fun mimeType(path: String): String = when {
        path.endsWith(".html") -> "text/html"
        path.endsWith(".js") -> "text/javascript"
        path.endsWith(".wasm") -> "application/wasm"
        path.endsWith(".json") -> "application/json"
        path.endsWith(".css") -> "text/css"
        path.endsWith(".ico") -> "image/x-icon"
        path.endsWith(".png") -> "image/png"
        else -> "application/octet-stream"
    }

    private fun encoding(path: String): String? = when {
        path.endsWith(".html") || path.endsWith(".js") || path.endsWith(".json") || path.endsWith(".css") -> "UTF-8"
        else -> null
    }
}
