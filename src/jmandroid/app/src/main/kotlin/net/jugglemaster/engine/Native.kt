package net.jugglemaster.engine

/**
 * jm_capi.h (the engine) and jm_core.h (the apps' shared logic) as src/main/cpp/jni.cpp exposes them. The
 * engine's functions run on the main thread with the GL context current ([GLContext]); the core's (from
 * [stateFromQuery] down) on any thread. A string is null where the C function returns NULL.
 */
internal object Native {
    init {
        System.loadLibrary("jmandroid")
    }

    @JvmStatic external fun capiInit(width: Int, height: Int): Int
    @JvmStatic external fun resize(width: Int, height: Int)
    @JvmStatic external fun frame()
    @JvmStatic external fun draw()
    @JvmStatic external fun setPaused(paused: Int)
    @JvmStatic external fun getPaused(): Int
    @JvmStatic external fun playToNextThrow()
    @JvmStatic external fun getStepping(): Int
    @JvmStatic external fun tapDiagram(hit: Boolean, time: Float)
    @JvmStatic external fun getDiagramTarget(): Float
    @JvmStatic external fun nextFrame()

    @JvmStatic external fun setPattern(name: String, site: String, height: Float, dwell: Float): Int
    @JvmStatic external fun setStyle(style: String)
    @JvmStatic external fun defineStyle(name: String, rows: ByteArray)
    @JvmStatic external fun getPatternName(): String?
    @JvmStatic external fun getStyle(): String?
    @JvmStatic external fun getEngine(): Int
    @JvmStatic external fun setEngine(engine: Int): Int
    @JvmStatic external fun canSwitchEngine(): Int
    @JvmStatic external fun getPatternEngine(): Int
    @JvmStatic external fun setSpeed(speed: Float)
    @JvmStatic external fun getSpeed(): Float

    @JvmStatic external fun isValidPattern(pattern: String): Int
    @JvmStatic external fun isValidJmPattern(pattern: String): Int
    @JvmStatic external fun isValidJsPattern(pattern: String): Int
    @JvmStatic external fun getObjectCount(pattern: String): Int
    @JvmStatic external fun getPatternJugglerCount(pattern: String): Int

    @JvmStatic external fun getSite(): String?
    @JvmStatic external fun getSiteposStart(): Int
    @JvmStatic external fun getSiteposStop(): Int

    @JvmStatic external fun getJugglerCount(): Int
    @JvmStatic external fun getIsFeed(): Int
    @JvmStatic external fun setFeedWidth(width: Int)
    @JvmStatic external fun getFeedWidth(): Int
    @JvmStatic external fun getFeedWidthCount(): Int
    @JvmStatic external fun getFeedWidthMetres(width: Int): Float
    @JvmStatic external fun setJugglerColors(on: Int)
    @JvmStatic external fun getJugglerColors(): Int
    @JvmStatic external fun setHands(on: Int)
    @JvmStatic external fun getHands(): Int
    @JvmStatic external fun setFloor(mode: Int)
    @JvmStatic external fun getFloor(): Int
    @JvmStatic external fun setShadows(mode: Int)
    @JvmStatic external fun getShadows(): Int
    @JvmStatic external fun setLegs(mode: Int)
    @JvmStatic external fun getLegs(): Int
    @JvmStatic external fun setStage(stage: Int)
    @JvmStatic external fun getStage(): Int
    @JvmStatic external fun setTrails(mode: Int)
    @JvmStatic external fun getTrails(): Int
    @JvmStatic external fun setObjectColoring(mode: Int)
    @JvmStatic external fun getObjectColoring(): Int
    @JvmStatic external fun getJugglerColor(juggler: Int): Int

    @JvmStatic external fun getSiteRows(): Int
    @JvmStatic external fun getRowSite(row: Int): String?
    @JvmStatic external fun getRowSiteposStart(row: Int): Int
    @JvmStatic external fun getRowSiteposStop(row: Int): Int
    @JvmStatic external fun getPartStart(): Int
    @JvmStatic external fun getPartStop(): Int
    @JvmStatic external fun getPartThrowStart(juggler: Int): Int
    @JvmStatic external fun getPartThrowStop(juggler: Int): Int
    @JvmStatic external fun shownSite(site: String): String?
    @JvmStatic external fun shownSitePos(site: String, pos: Int): Int

    @JvmStatic external fun getDiagram(): String?
    @JvmStatic external fun getDiagramTime(): Float
    @JvmStatic external fun getDiagramObjects(): String?
    @JvmStatic external fun getPatternSheet(): String?
    @JvmStatic external fun getPatternKey(pattern: String): String?
    @JvmStatic external fun generate(
        kind: Int, objects: Int, maxPeriod: Int, maxThrow: Int, multiplex: Int, bounce: Int, flags: Int, limit: Int,
    ): String?

    @JvmStatic external fun setRenderMode(mode: Int)
    @JvmStatic external fun setObjectType(type: Int)
    @JvmStatic external fun getObjectType(): Int
    @JvmStatic external fun setObjectStyle(kind: Int, style: Int)
    @JvmStatic external fun getObjectStyle(kind: Int): Int
    @JvmStatic external fun setPatternObjectStyle(style: String)
    @JvmStatic external fun getObjectKinds(): Int
    @JvmStatic external fun setClubDecoration(decoration: Int)
    @JvmStatic external fun getClubDecoration(): Int
    @JvmStatic external fun setSmoothChanges(enabled: Int)
    @JvmStatic external fun getSmoothChanges(): Int

    @JvmStatic external fun orbitCamera(dx: Float, dy: Float)
    @JvmStatic external fun panCamera(dx: Float, dy: Float)
    @JvmStatic external fun setCameraMotion(motion: Int)
    @JvmStatic external fun getCameraMotion(): Int
    @JvmStatic external fun setFollow(follow: Int)
    @JvmStatic external fun getFollow(): Int
    @JvmStatic external fun resetCamera()
    @JvmStatic external fun setCameraPreset(preset: Int)
    @JvmStatic external fun zoom(delta: Float)
    @JvmStatic external fun resetZoom()
    @JvmStatic external fun getZoom(): Float

    @JvmStatic external fun stateFromQuery(query: String): String?
    @JvmStatic external fun stateToQuery(state: String): String?
    @JvmStatic external fun stateSchema(): String?

    @JvmStatic external fun libraryNew(index: String): Long
    @JvmStatic external fun libraryAddFile(library: Long, file: String): Int
    @JvmStatic external fun libraryFree(library: Long)
    @JvmStatic external fun libraryJson(library: Long): String?
    @JvmStatic external fun libraryErrors(library: Long): String?
    @JvmStatic external fun libraryFind(
        library: Long, site: String, name: String, categoryId: String, style: String,
    ): String?
    @JvmStatic external fun libraryFindCurrent(library: Long, current: String): String?
    @JvmStatic external fun libraryCurrentCategory(library: Long, patternId: String, current: String): String?
    @JvmStatic external fun libraryPatternsIn(library: Long, categoryId: String): String?
    @JvmStatic external fun libraryCategoryGroups(library: Long): String?
    @JvmStatic external fun libraryAdjacentPattern(library: Long, current: String, step: Int): String?
    @JvmStatic external fun libraryAdjacentCategory(library: Long, current: String, step: Int): String?
    @JvmStatic external fun librarySearch(library: Long, text: String, key: String, keys: String): String?
    @JvmStatic external fun libraryExportJm(library: Long): String?
    @JvmStatic external fun libraryExportJs(library: Long): String?
    /** `library` 0 for the built-in Normal. */
    @JvmStatic external fun libraryStyleRows(library: Long, name: String): String?
    @JvmStatic external fun styleBlock(name: String, rows: String): String?
    @JvmStatic external fun patternDerive(pattern: String): String?
    @JvmStatic external fun patternTitle(name: String, site: String): String?

    @JvmStatic external fun shufflerNew(library: Long): Long
    @JvmStatic external fun shufflerFree(shuffler: Long)
    @JvmStatic external fun shufflerCandidates(shuffler: Long): Int
    @JvmStatic external fun shufflerNext(shuffler: Long, seed: Int): String?
    @JvmStatic external fun shufflerSettings(): String?

    @JvmStatic external fun generatorOptions(options: String): String?
    @JvmStatic external fun generatorSchema(): String?
    @JvmStatic external fun generatorArgs(options: String): String?
    @JvmStatic external fun commands(): String?

    /** `objects` null for none. */
    @JvmStatic external fun layoutDiagram(
        mode: String, diagram: String, objects: String?, now: Double, width: Double, height: Double,
    ): String?
    @JvmStatic external fun layoutStripHeight(mode: String, diagram: String): Double
    @JvmStatic external fun layoutTimeline(period: Double, width: Double): String?
    @JvmStatic external fun layoutValueColor(beats: Double): Int
}
