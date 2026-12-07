package org.wishiot.microblocks

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.*
import android.content.Context
import android.content.pm.PackageManager
import android.os.ParcelUuid
import android.os.Handler
import android.os.Looper
import android.util.Base64
import android.util.Log
import android.webkit.JavascriptInterface
import android.webkit.WebView
import java.util.UUID

class AndroidBleBridge(private val context: Context, private val webView: WebView) {
    companion object {
        private const val SERVICE = "bb37a001-b922-4018-8e74-e14824b3a638"
        private const val CCC = "00002902-0000-1000-8000-00805f9b34fb"
    }
    private val adapter = BluetoothAdapter.getDefaultAdapter()
    private var device: BluetoothDevice? = null
    private var gatt: BluetoothGatt? = null
    private var requestId: String? = null
    private var connectId: String? = null
    private var disconnectId: String? = null
    private var notifyId: String? = null
    private var scanning = false
    private val handler = Handler(Looper.getMainLooper())
    private var scanTimeout: Runnable? = null
    private var connectTimeout: Runnable? = null
    private var disconnectTimeout: Runnable? = null

    private fun callback(name: String, vararg values: String) {
        val args = values.joinToString(",") { org.json.JSONObject.quote(it) }
        webView.post { webView.evaluateJavascript("AndroidBleCallbacks.$name($args)", null) }
    }

    private fun permissionsGranted(): Boolean =
        android.os.Build.VERSION.SDK_INT < 31 || (
            context.checkSelfPermission(android.Manifest.permission.BLUETOOTH_SCAN) == PackageManager.PERMISSION_GRANTED &&
                context.checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED
            )

    @SuppressLint("MissingPermission")
    @JavascriptInterface fun requestDevice(id: String) {
        try {
            if (!permissionsGranted()) { callback("reject", id, "Bluetooth permissions have not been granted"); return }
            val scanner = adapter?.bluetoothLeScanner
            if (scanner == null) { callback("reject", id, "BLE unavailable"); return }
            if (scanning) {
                scanner.stopScan(scanCallback)
                scanning = false
            }
            scanTimeout?.let { handler.removeCallbacks(it) }
            requestId = id
            scanner.startScan(
                listOf(ScanFilter.Builder().setServiceUuid(ParcelUuid.fromString(SERVICE)).build()),
                ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(),
                scanCallback
            )
            scanning = true
            scanTimeout = Runnable {
                if (!scanning) return@Runnable
                scanner.stopScan(scanCallback)
                scanning = false
                requestId?.let { callback("reject", it, "BLE scan timed out") }
                requestId = null
            }.also { handler.postDelayed(it, 10_000) }
        } catch (error: Throwable) {
            scanning = false
            requestId = null
            Log.e("AndroidBleBridge", "BLE scan failed", error)
            callback("reject", id, "BLE scan failed: ${error.message ?: error.javaClass.simpleName}")
        }
    }

    @SuppressLint("MissingPermission")
    @JavascriptInterface fun connect(id: String) {
        try {
            if (!permissionsGranted()) { callback("reject", id, "Bluetooth permissions have not been granted"); return }
            val target = device
            if (target == null) { callback("reject", id, "No BLE device selected"); return }
            connectId = id
            gatt?.close()
            gatt = target.connectGatt(context, false, gattCallback)
            connectTimeout?.let { handler.removeCallbacks(it) }
            connectTimeout = Runnable {
                connectId?.let { callback("reject", it, "BLE connection timed out") }
                connectId = null
                gatt?.disconnect()
                gatt?.close()
                gatt = null
            }.also { handler.postDelayed(it, 15_000) }
        } catch (error: Throwable) {
            connectId = null
            Log.e("AndroidBleBridge", "BLE connect failed", error)
            callback("reject", id, "BLE connect failed: ${error.message ?: error.javaClass.simpleName}")
        }
    }

    @SuppressLint("MissingPermission")
    @JavascriptInterface fun startNotifications(id: String, uuid: String) {
        val characteristic = characteristic(uuid)
        val connection = gatt
        if (characteristic == null || connection == null) { callback("reject", id, "BLE characteristic unavailable"); return }
        notifyId = id
        connection.setCharacteristicNotification(characteristic, true)
        val descriptor = characteristic.getDescriptor(UUID.fromString(CCC))
        if (descriptor == null) { callback("reject", id, "Notification descriptor unavailable"); return }
        descriptor.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
        connection.writeDescriptor(descriptor)
    }

    @SuppressLint("MissingPermission")
    @JavascriptInterface fun write(id: String, uuid: String, data: String) {
        val characteristic = characteristic(uuid)
        val connection = gatt
        if (characteristic == null || connection == null) { callback("reject", id, "BLE is not connected"); return }
        characteristic.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        characteristic.value = Base64.decode(data, Base64.DEFAULT)
        if (!connection.writeCharacteristic(characteristic)) {
            callback("reject", id, "BLE write could not be queued")
        } else {
            // WRITE_TYPE_NO_RESPONSE is not required to produce an Android
            // onCharacteristicWrite callback. Resolve after Android accepts
            // the packet so MicroBlocks can continue its own pacing.
            callback("resolve", id, "written")
        }
    }

    @SuppressLint("MissingPermission")
    @JavascriptInterface fun disconnect(id: String) {
        try {
            connectTimeout?.let { handler.removeCallbacks(it) }
            connectTimeout = null
            val connection = gatt
            if (connection != null) {
                // Let Android deliver the disconnection to the ESP32 before
                // closing the local GATT object. This allows the ESP32 server
                // to resume advertising normally.
                disconnectTimeout?.let { handler.removeCallbacks(it) }
                disconnectId = id
                disconnectTimeout = Runnable {
                    val pending = disconnectId
                    disconnectId = null
                    gatt?.close()
                    gatt = null
                    device = null
                    if (pending != null) callback("resolve", pending, "disconnected")
                    callback("disconnected")
                }.also { handler.postDelayed(it, 5_000) }
                connection.disconnect()
            } else {
                device = null
                callback("resolve", id, "disconnected")
                callback("disconnected")
            }
        } catch (error: Throwable) {
            disconnectId = null
            Log.e("AndroidBleBridge", "BLE disconnect failed", error)
            callback("reject", id, "BLE disconnect failed: ${error.message ?: error.javaClass.simpleName}")
        }
    }

    @SuppressLint("MissingPermission")
    fun close() {
        scanTimeout?.let { handler.removeCallbacks(it) }
        connectTimeout?.let { handler.removeCallbacks(it) }
        disconnectTimeout?.let { handler.removeCallbacks(it) }
        adapter?.bluetoothLeScanner?.let { if (scanning) it.stopScan(scanCallback) }
        scanning = false
        gatt?.disconnect()
        gatt?.close()
        gatt = null
        requestId = null
        connectId = null
        disconnectId = null
        device = null
    }

    private fun characteristic(uuid: String) = gatt?.getService(UUID.fromString(SERVICE))
        ?.getCharacteristic(UUID.fromString(uuid))

    private val scanCallback = object : ScanCallback() {
        @SuppressLint("MissingPermission") override fun onScanResult(type: Int, result: ScanResult) {
            adapter?.bluetoothLeScanner?.stopScan(this)
            scanTimeout?.let { handler.removeCallbacks(it) }
            scanning = false
            device = result.device
            requestId?.let { callback("resolve", it, "selected") }
            requestId = null
        }
        override fun onScanFailed(error: Int) {
            scanTimeout?.let { handler.removeCallbacks(it) }
            scanning = false
            requestId?.let { callback("reject", it, "BLE scan failed: $error") }
            requestId = null
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, state: Int) {
            if (state == BluetoothProfile.STATE_CONNECTED) {
                // MicroBlocks sends chunks larger than the default 20-byte
                // ATT payload. Request a larger MTU before discovering the
                // service; devices may reject it, in which case discovery
                // still proceeds and the bridge will report write failures.
                if (!g.requestMtu(247)) g.discoverServices()
            }
            if (state == BluetoothProfile.STATE_DISCONNECTED) {
                connectTimeout?.let { handler.removeCallbacks(it) }
                connectTimeout = null
                disconnectTimeout?.let { handler.removeCallbacks(it) }
                disconnectTimeout = null
                connectId?.let { callback("reject", it, "BLE connection failed: $status") }
                connectId = null
                disconnectId?.let { callback("resolve", it, "disconnected") }
                disconnectId = null
                if (gatt === g) gatt = null
                device = null
                g.close()
                callback("disconnected")
            }
        }
        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            g.discoverServices()
        }
        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            connectTimeout?.let { handler.removeCallbacks(it) }
            connectTimeout = null
            connectId?.let { if (status == BluetoothGatt.GATT_SUCCESS) callback("resolve", it, "connected") else callback("reject", it, "service discovery failed: $status") }
            connectId = null
        }
        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            notifyId?.let { if (status == BluetoothGatt.GATT_SUCCESS) callback("resolve", it, "notifications") else callback("reject", it, "notification setup failed: $status") }
            notifyId = null
        }
        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) { }
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            callback("notify", Base64.encodeToString(c.value, Base64.NO_WRAP))
        }
    }
}
