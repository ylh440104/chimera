package dev.chimera.app

import android.os.Bundle
import android.util.Log
import android.content.ContentValues
import android.os.Build
import android.provider.MediaStore
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity

class LoadProbeActivity : AppCompatActivity() {
    private lateinit var log: TextView
    private val base get() = java.io.File(filesDir, "Payload/Monument2.app").absolutePath
    private fun append(text: String) {
        Log.i("ChimeraProbe", text)
        runOnUiThread { log.text = "${log.text}\n$text" }
        try {
            java.io.File(filesDir, "probe.log").appendText("$text\n")
        } catch (e: Throwable) {
            val failure = "probe.log write failed: ${e.javaClass.simpleName}: ${e.message}"
            Log.e("ChimeraProbe", failure)
            log.post { log.text = "${log.text}\n$failure" }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        log = TextView(this).apply {
            text = "probe: $base"
            setTextColor(0xffffffff.toInt())
            textSize = 11f
        }
        val root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        root.addView(
            Button(this).apply {
                text = "export game bundle for proot"
                setOnClickListener { exportProotBundle() }
            },
            LinearLayout.LayoutParams(-1, -2)
        )
        root.addView(
            Button(this).apply {
                text = "load Monument2"
                setOnClickListener { probe() }
            },
            LinearLayout.LayoutParams(-1, -2)
        )
        root.addView(ScrollView(this).apply { addView(log) }, LinearLayout.LayoutParams(-1, 0, 1f))
        setContentView(root)
    }

    private fun exportProotBundle() {
        Thread {
            var uri: android.net.Uri? = null
            try {
                val source = java.io.File(filesDir, "Monument2.app.tar.gz")
                check(source.isFile && source.length() > 0) { "app-private Monument2.app.tar.gz missing" }
                val resolver = contentResolver
                val collection = MediaStore.Downloads.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY)
                val values = ContentValues().apply {
                    put(MediaStore.MediaColumns.DISPLAY_NAME, "Monument2.app.tar.gz")
                    put(MediaStore.MediaColumns.MIME_TYPE, "application/gzip")
                    if (Build.VERSION.SDK_INT >= 29) {
                        put(MediaStore.MediaColumns.RELATIVE_PATH, "Download/Apple/chimera-proot/Payload")
                        put(MediaStore.MediaColumns.IS_PENDING, 1)
                    }
                }
                val outputUri = resolver.insert(collection, values) ?: error("MediaStore insert returned null")
                uri = outputUri
                resolver.openOutputStream(outputUri, "w")!!.use { output ->
                    source.inputStream().use { input ->
                        val buffer = ByteArray(1024 * 1024)
                        var total = 0L
                        while (true) {
                            val count = input.read(buffer)
                            if (count < 0) break
                            output.write(buffer, 0, count)
                            total += count
                            if (total % (32L * 1024 * 1024) < count) {
                                Log.i("ChimeraProbe", "bundle export bytes=$total/${source.length()}")
                            }
                        }
                        output.flush()
                        check(total == source.length()) { "export size mismatch: $total/${source.length()}" }
                    }
                }
                if (Build.VERSION.SDK_INT >= 29) {
                    resolver.update(uri, ContentValues().apply { put(MediaStore.MediaColumns.IS_PENDING, 0) }, null, null)
                }
                append("proot bundle exported: Download/Apple/chimera-proot/Payload/Monument2.app.tar.gz bytes=${source.length()}")
            } catch (e: Throwable) {
                if (uri != null) contentResolver.delete(uri, null, null)
                val failure = "proot bundle export failed: ${e.javaClass.simpleName}: ${e.message}"
                Log.e("ChimeraProbe", failure, e)
                append(failure)
            }
        }.start()
    }

    private fun probe() {
        val executable = "$base/Monument2"
        val sandbox = java.io.File(filesDir, "mv2-sandbox")
        append("sandbox ${sandbox.absolutePath} ${sandbox.isDirectory || sandbox.mkdirs()}")
        Native.executor.execute {
            val started = System.currentTimeMillis()
            try {
                append("load start")
                val report = Native.load(executable, sandbox.absolutePath, 720, 1600)
                append("report: $report")
                append("ready: ${Native.ready()}  (${System.currentTimeMillis() - started} ms)")
                if (Native.ready()) {
                    append("run start")
                    val result = Native.run()
                    append("run: $result")
                }
                append(Native.report())
            } catch (e: Throwable) {
                val text = "exception: ${e.javaClass.simpleName}: ${e.message}"
                Log.e("ChimeraProbe", text, e)
                append(text)
            }
        }
    }
}