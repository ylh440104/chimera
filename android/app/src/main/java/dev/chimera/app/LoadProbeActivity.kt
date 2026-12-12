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
    private val probeStarted = java.util.concurrent.atomic.AtomicBoolean(false)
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
                text = "load Monument2"
                setOnClickListener { probe() }
            },
            LinearLayout.LayoutParams(-1, -2)
        )
        root.addView(ScrollView(this).apply { addView(log) }, LinearLayout.LayoutParams(-1, 0, 1f))
        setContentView(root)
        probe()
    }

    private fun probe() {
        if (!probeStarted.compareAndSet(false, true)) return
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
                    // The guest entry point only runs initialisers and returns;
                    // the app then lives on threads started by the UI, so pump
                    // the emulator's queues and watch what still fails.
                    for (step in 1..12) {
                        Thread.sleep(2500)
                        append("pump $step: ${Native.pump()}")
                        append(Native.report())
                    }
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