package dev.chimera.app

import android.opengl.GLSurfaceView
import android.os.Bundle
import android.widget.FrameLayout
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class MetalDemoActivity : AppCompatActivity() {
    private lateinit var surface: GLSurfaceView
    private lateinit var status: TextView

    private val renderer = object : GLSurfaceView.Renderer {
        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            gl?.glClearColor(0.06f, 0.07f, 0.09f, 1f)
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            gl?.glViewport(0, 0, width, height)
        }

        override fun onDrawFrame(gl: GL10?) {
            val rc = Native.metalTriangle(surface.width, surface.height)
            if (rc != 0) {
                runOnUiThread {
                    if (status.text.isEmpty()) status.text = "metal demo rc=$rc\n" + Native.metalLog()
                }
            }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        surface = GLSurfaceView(this).apply {
            setEGLContextClientVersion(2)
            setRenderer(renderer)
            renderMode = GLSurfaceView.RENDERMODE_CONTINUOUSLY
        }
        status = TextView(this).apply {
            text = ""
            setTextColor(0xffffffff.toInt())
            textSize = 13f
        }
        val root = FrameLayout(this)
        root.addView(surface, FrameLayout.LayoutParams(-1, -1))
        root.addView(status, FrameLayout.LayoutParams(-2, -2))
        setContentView(root)
    }

    override fun onResume() {
        super.onResume()
        surface.onResume()
    }

    override fun onPause() {
        surface.onPause()
        super.onPause()
    }
}