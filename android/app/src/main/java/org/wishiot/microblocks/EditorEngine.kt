package org.wishiot.microblocks

import android.view.View

/**
 * Boundary between the Android host and the block-programming editor.
 *
 * Milestone 1 uses WebViewEditorEngine. A future native Kotlin editor can
 * implement this interface without changing the Activity or BLE layers.
 */
interface EditorEngine {
    fun view(): View
    fun load()
    fun dispose()
}
