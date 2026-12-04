package dev.chimera.app

class Native {
    companion object {
        val executor = java.util.concurrent.Executors.newSingleThreadExecutor()
        init {
            System.loadLibrary("chimera")
        }

        @JvmStatic
        external fun load(path: String, sandbox: String, width: Int, height: Int): String

        @JvmStatic
        external fun run(): String

        @JvmStatic
        external fun report(): String

        @JvmStatic
        external fun pump(): Int

        @JvmStatic
        external fun ready(): Boolean

        @JvmStatic
        external fun tick(nanos: Long, period: Double): Int

        @JvmStatic
        external fun transferProgress(token: Long, done: Long, total: Long): Int

        @JvmStatic
        external fun surface(surface: android.view.Surface?, width: Int, height: Int)

        @JvmStatic
        external fun metalActive(): Boolean
        @JvmStatic
        external fun metalTriangle(width: Int, height: Int): Int
        @JvmStatic
        external fun metalLog(): String

        @JvmStatic
        external fun paint(target: FramePainter, width: Int, height: Int): Int

        @JvmStatic
        external fun tap(downX: Double, downY: Double, upX: Double, upY: Double): Int

        @JvmStatic
        external fun pan(phase: Int, x: Double, y: Double): Int

        @JvmStatic
        external fun focusedField(): Long

        @JvmStatic
        external fun fieldText(placeholder: Boolean): ByteArray

        @JvmStatic
        external fun fieldOptions(): Int

        @JvmStatic
        external fun editText(token: Long, text: ByteArray, commit: Boolean): Int

        @JvmStatic
        external fun nextRequest(): NetworkRequest?

        @JvmStatic
        external fun completeRequest(token: Long, status: Int, body: ByteArray, headers: String, error: String): Int

        @JvmStatic
        external fun release()
    }
}