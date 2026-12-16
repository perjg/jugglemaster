package net.jugglemaster.engine

import android.content.Context
import android.view.Choreographer
import android.view.SurfaceHolder
import android.view.SurfaceView

/**
 * Hosts the engine in a SurfaceView and drives it from the display's frames, on the main thread. Only one
 * should be on screen at a time: the engine is a singleton.
 */
class JugglerSurface(context: Context) : SurfaceView(context), SurfaceHolder.Callback, Choreographer.FrameCallback {
    /** Called before the first frame of a new surface size, once the engine is running. */
    var onStart: (() -> Unit)? = null

    /** Called after every rendered frame, e.g. to poll engine state. */
    var onFrame: (() -> Unit)? = null

    private var isAnimating = false

    init {
        holder.addCallback(this)
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        GLContext.attach(holder.surface)
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        if (!GLContext.isAttached(holder.surface) || width <= 0 || height <= 0) return
        if (Engine.isStarted) Engine.resize(width, height) else Engine.start(width, height)
        if (!Engine.isStarted) return
        onStart?.invoke()
        renderFrame(advance = false)
        if (!isAnimating) {
            isAnimating = true
            Choreographer.getInstance().postFrameCallback(this)
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        isAnimating = false
        Choreographer.getInstance().removeFrameCallback(this)
        GLContext.detach(holder.surface)
    }

    override fun doFrame(frameTimeNanos: Long) {
        if (!isAnimating) return
        renderFrame(advance = true)
        Choreographer.getInstance().postFrameCallback(this)
    }

    private fun renderFrame(advance: Boolean) {
        if (!Engine.isStarted || !GLContext.isAttached(holder.surface)) return
        if (advance) Engine.frame() else Engine.draw()
        GLContext.present()
        onFrame?.invoke()
    }
}
