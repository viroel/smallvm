package org.wishiot.microblocks

import android.app.Activity
import android.Manifest
import android.os.Bundle

class MainActivity : Activity() {
    private lateinit var editor: EditorEngine

    private fun startEditor() {
        editor = WebViewEditorEngine(this)
        setContentView(editor.view())
        editor.load()
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (android.os.Build.VERSION.SDK_INT >= 31) {
            requestPermissions(
                arrayOf(
                    Manifest.permission.BLUETOOTH_SCAN,
                    Manifest.permission.BLUETOOTH_CONNECT
                ),
                100
            )
        } else {
            requestPermissions(
                arrayOf(Manifest.permission.ACCESS_FINE_LOCATION),
                101
            )
        }
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == 100 || requestCode == 101) startEditor()
    }

    override fun onDestroy() {
        if (::editor.isInitialized) editor.dispose()
        super.onDestroy()
    }
}
