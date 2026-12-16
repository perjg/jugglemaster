package net.jugglemaster.engine

import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.EGLContext
import android.opengl.EGLDisplay
import android.opengl.EGLExt
import android.opengl.EGLSurface
import android.util.Log
import android.view.Surface

/**
 * The one OpenGL ES 3 context the engine draws with. The renderer caches GL objects for the life of the
 * process, so the context is made once and stays current on the main thread: on the window's surface while
 * there is one, otherwise on a small off-screen one, so that settings changed in the background still have it.
 */
internal object GLContext {
    private const val TAG = "JuggleMaster"

    private var display: EGLDisplay = EGL14.EGL_NO_DISPLAY
    private var config: EGLConfig? = null
    private var context: EGLContext = EGL14.EGL_NO_CONTEXT
    private var offscreen: EGLSurface = EGL14.EGL_NO_SURFACE
    private var window: EGLSurface = EGL14.EGL_NO_SURFACE
    private var attached: Surface? = null

    /** Whether `surface` is the one drawn into. */
    fun isAttached(surface: Surface): Boolean = attached === surface

    /**
     * Makes the context on first use, current on the off-screen surface; false when the device has no OpenGL
     * ES 3.
     */
    fun prepare(): Boolean {
        if (context != EGL14.EGL_NO_CONTEXT) return true
        val display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        val version = IntArray(2)
        if (display == EGL14.EGL_NO_DISPLAY || !EGL14.eglInitialize(display, version, 0, version, 1)) {
            return fail("eglInitialize")
        }
        // multisampled where the device has it, as the other ports draw
        val config = chooseConfig(display, samples = 4) ?: chooseConfig(display, samples = 0)
            ?: return fail("eglChooseConfig")
        val context = EGL14.eglCreateContext(
            display, config, EGL14.EGL_NO_CONTEXT, intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 3, EGL14.EGL_NONE), 0,
        )
        if (context == null || context == EGL14.EGL_NO_CONTEXT) return fail("eglCreateContext")
        val offscreen = EGL14.eglCreatePbufferSurface(
            display, config, intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE), 0,
        )
        if (offscreen == null || offscreen == EGL14.EGL_NO_SURFACE) {
            EGL14.eglDestroyContext(display, context)
            return fail("eglCreatePbufferSurface")
        }
        if (!EGL14.eglMakeCurrent(display, offscreen, offscreen, context)) {
            fail("eglMakeCurrent")
            EGL14.eglDestroySurface(display, offscreen)
            EGL14.eglDestroyContext(display, context)
            return false
        }
        this.display = display
        this.config = config
        this.context = context
        this.offscreen = offscreen
        return true
    }

    private fun chooseConfig(display: EGLDisplay, samples: Int): EGLConfig? {
        val attributes = mutableListOf(
            EGL14.EGL_RENDERABLE_TYPE, EGLExt.EGL_OPENGL_ES3_BIT_KHR,
            EGL14.EGL_SURFACE_TYPE, EGL14.EGL_WINDOW_BIT or EGL14.EGL_PBUFFER_BIT,
            EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_ALPHA_SIZE, 8,
            EGL14.EGL_DEPTH_SIZE, 24, EGL14.EGL_STENCIL_SIZE, 8,
        )
        if (samples > 0) attributes += listOf(EGL14.EGL_SAMPLE_BUFFERS, 1, EGL14.EGL_SAMPLES, samples)
        attributes += EGL14.EGL_NONE
        val configs = arrayOfNulls<EGLConfig>(1)
        val count = IntArray(1)
        val found = EGL14.eglChooseConfig(display, attributes.toIntArray(), 0, configs, 0, 1, count, 0)
        return if (found && count[0] > 0) configs[0] else null
    }

    private fun makeCurrent(surface: EGLSurface): Boolean =
        EGL14.eglMakeCurrent(display, surface, surface, context) || fail("eglMakeCurrent")

    /** Draws into `surface` from now on; false if it cannot. */
    fun attach(surface: Surface): Boolean {
        if (!prepare()) return false
        release()
        val window = EGL14.eglCreateWindowSurface(display, config, surface, intArrayOf(EGL14.EGL_NONE), 0)
        if (window == null || window == EGL14.EGL_NO_SURFACE) return fail("eglCreateWindowSurface")
        this.window = window
        attached = surface
        if (!makeCurrent(window)) {
            release()
            return false
        }
        // frames are paced by the Choreographer, so a swap never waits on the display
        EGL14.eglSwapInterval(display, 0)
        return true
    }

    /** Back to the off-screen surface, before `surface` goes away; not if another one has been attached since. */
    fun detach(surface: Surface) {
        if (attached === surface) release()
    }

    private fun release() {
        if (window == EGL14.EGL_NO_SURFACE) return
        makeCurrent(offscreen)
        EGL14.eglDestroySurface(display, window)
        window = EGL14.EGL_NO_SURFACE
        attached = null
    }

    /** Shows the frame drawn. */
    fun present() {
        if (window != EGL14.EGL_NO_SURFACE) EGL14.eglSwapBuffers(display, window)
    }

    private fun fail(what: String): Boolean {
        Log.e(TAG, "$what failed: 0x${Integer.toHexString(EGL14.eglGetError())}")
        return false
    }
}
