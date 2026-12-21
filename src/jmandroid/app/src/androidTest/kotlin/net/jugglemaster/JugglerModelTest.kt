package net.jugglemaster

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import net.jugglemaster.engine.CameraPreset
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.Engine
import net.jugglemaster.engine.EngineType
import net.jugglemaster.engine.GLContext
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.engine.ObjectType
import net.jugglemaster.engine.RenderMode
import net.jugglemaster.engine.run
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.DiagramMode
import net.jugglemaster.kit.EngineId
import net.jugglemaster.kit.MemoryStore
import net.jugglemaster.kit.PatternLibrary
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** The model driving the engine, on the main thread with the off-screen GL context. */
@RunWith(AndroidJUnit4::class)
class JugglerModelTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()

    /** Runs `test` on the main thread with a started engine, a model of its own and the library. */
    private fun withModel(
        initial: AppState? = null, store: MemoryStore = MemoryStore(), test: (JugglerModel, PatternLibrary) -> Unit,
    ) {
        instrumentation.runOnMainSync {
            assertTrue(GLContext.prepare())
            if (!Engine.isStarted) assertTrue(Engine.start(64, 64))
            val model = JugglerModel(initial, store)
            model.engineDidStart()
            PatternLibrary.load(instrumentation.targetContext.assets).use { library ->
                model.use(library)
                test(model, library)
                model.isRandomizing = false
            }
        }
    }

    @Test
    fun startsWithTheDefaultPattern() = withModel { model, _ ->
        assertEquals("3", model.state.pattern)
        assertEquals(EngineType.JUGGLE_MASTER, model.actualEngine)
        assertEquals(RenderMode.THREE_D, model.renderMode)
        assertNotNull(model.diagram)
        assertEquals(1, model.jugglerCount)
    }

    @Test
    fun aLinkOpensItsState() = withModel(AppState.fromQuery("pattern=531&object=club&siteswap=1&stage=park")) { model, _ ->
        assertEquals("531", Engine.site)
        assertEquals(ObjectType.CLUB, model.objectType)
        assertTrue(model.showSiteswap)
        assertEquals(AppState.Stage.PARK, model.stage)
        assertEquals(AppState.Stage.PARK.engineValue, Engine.stage)
        model.load(AppState.fromQuery("pattern=441"))
        assertEquals("441", Engine.site)
        assertEquals(AppState.Stage.PLAIN.engineValue, Engine.stage)
    }

    @Test
    fun typedSiteswapsAreValidatedAndKept() {
        val store = MemoryStore()
        withModel(store = store) { model, _ ->
            assertNull(model.validate("  "))
            assertTrue(model.validate("531")!!.isValid)
            assertFalse(model.validate("532")!!.isValid)
            assertFalse(model.submitSiteswap("532"))
            assertEquals("3", model.state.pattern)
            assertTrue(model.submitSiteswap(" 531 "))
            assertEquals("531", model.state.pattern)
            assertFalse(model.state.fromLibrary)
            assertEquals("531", model.recentSiteswaps.items.first().site)
            assertEquals("pattern=531", store.string(JugglerModel.STATE_KEY))
            assertTrue(model.shareUrl.endsWith("?pattern=531"))
        }
        // the next launch restores it
        withModel(store = store) { model, _ -> assertEquals("531", model.state.pattern) }
    }

    @Test
    fun shuffleOnlyPlaysStarredSiteswaps() = withModel { model, _ ->
        for (site in listOf("3", "531", "441")) {
            assertTrue(model.submitSiteswap(site))
            if (site != "3") model.toggleCurrentFavorite()
        }
        val before = model.recentSiteswaps.items
        model.shuffleFavorites(JugglerModel.FavoriteSource.SITESWAPS)
        assertTrue(model.isRandomizing)
        val current = model.state.pattern
        model.nextRandomPattern()
        assertEquals(if (current == "441") "531" else "441", model.state.pattern)
        assertEquals(before, model.recentSiteswaps.items)
        model.toggleCurrentFavorite()
        model.nextRandomPattern()
        assertFalse(model.isRandomizing)
    }

    @Test
    fun libraryPatternsPlayAndStep() = withModel { model, library ->
        val category = library.categoryGroups.first { group -> group.categories.any { library.patterns(it.id).size > 2 } }
            .categories.first { library.patterns(it.id).size > 2 }
        val patterns = library.patterns(category.id)
        assertTrue(model.apply(patterns[0], category.id))
        assertTrue(model.state.fromLibrary)
        assertEquals(patterns[0].id, model.currentLibraryPattern?.id)
        assertEquals(category.id, model.currentCategoryId)
        assertEquals(patterns[0].name, model.recentPatterns.items.first().name)
        assertTrue(model.canStepPattern)
        assertTrue(model.stepPattern(1))
        assertEquals(patterns[1].id, model.currentLibraryPattern?.id)
        assertTrue(model.stepPattern(-2))
        assertEquals(patterns.last().id, model.currentLibraryPattern?.id)
        assertTrue(model.stepCategory(1))
        assertNotEquals(category.id, model.currentCategoryId)
        // stepping does not add to the recents
        assertEquals(1, model.recentPatterns.items.size)
    }

    @Test
    fun aPatternWithBothVersionsSwitchesEngine() = withModel { model, library ->
        val pattern = library.patterns.first { it.jm != null && it.js != null && it.only == null }
        assertTrue(model.apply(pattern))
        assertTrue(model.canSwitchEngine)
        val other =
            if (model.actualEngine == EngineType.JUGGLE_SAVER) EngineType.JUGGLE_MASTER else EngineType.JUGGLE_SAVER
        model.setEngine(other)
        assertEquals(other, model.actualEngine)
        assertEquals(pattern.id, model.currentLibraryPattern?.id)
        // its link opens in the engine it was switched to
        val linked = JugglerModel(AppState.fromQuery(model.state.query), MemoryStore())
        linked.engineDidStart()
        assertEquals(other, Engine.engineType)
    }

    @Test
    fun theFixedEngineOpensPatternsWhereItCan() = withModel { model, library ->
        val both = library.patterns.first { it.jm != null && it.js != null && it.only == null }
        model.setFixedEngine(EngineType.JUGGLE_MASTER)
        assertTrue(model.apply(both))
        assertEquals(EngineType.JUGGLE_MASTER, model.actualEngine)
        model.setFixedEngine(EngineType.JUGGLE_SAVER)
        assertEquals(EngineType.JUGGLE_SAVER, model.actualEngine)
        assertEquals(both.id, model.currentLibraryPattern?.id)
        // a pattern of one engine stays in it
        library.patterns.firstOrNull { it.only == EngineId.JM }?.let { only ->
            assertTrue(model.apply(only))
            assertEquals(EngineType.JUGGLE_MASTER, model.actualEngine)
            assertFalse(model.canSwitchEngine)
        }
    }

    @Test
    fun aFavouriteKeepsItsObjects() = withModel { model, library ->
        val pattern = library.patterns.first { it.js == null && it.jm != null }
        assertTrue(model.apply(pattern))
        model.objectType = ObjectType.CLUB
        model.toggleFavorite(model.recentPatterns.items.first())
        val favourite = model.recentPatterns.items.first()
        assertTrue(favourite.isFavorite)
        assertEquals("club", favourite.objects)
        assertTrue(model.submitSiteswap("3"))
        model.objectType = ObjectType.BALL
        assertTrue(model.applyRecent(favourite))
        assertEquals(pattern.id, model.currentLibraryPattern?.id)
        assertEquals(ObjectType.CLUB, model.objectType)
        model.toggleFavorite(favourite)
        assertNull(model.recentPatterns.items.first().objects)
    }

    @Test
    fun aPreviewLeavesNoTraceWhenCancelled() {
        val store = MemoryStore()
        withModel(AppState.fromQuery("pattern=531"), store) { model, library ->
            val pattern = library.patterns.first { it.jm != null }
            model.preview(pattern)
            assertTrue(model.isPreviewing)
            assertEquals(pattern.id, model.currentLibraryPattern?.id)
            model.persist()
            assertEquals("pattern=531", store.string(JugglerModel.STATE_KEY))
            model.cancelPreview()
            assertFalse(model.isPreviewing)
            assertEquals("531", model.state.pattern)
            assertEquals("531", Engine.site)
            assertTrue(model.recentPatterns.items.isEmpty())
            model.preview(pattern)
            assertTrue(model.commitPreview(pattern))
            assertEquals(pattern.name, model.recentPatterns.items.first().name)
            assertEquals(pattern.id, model.currentLibraryPattern?.id)
        }
    }

    @Test
    fun randomizeWaitsWhileTheAppIsOutOfView() = withModel { model, _ ->
        model.isInView = false
        model.isRandomizing = true
        assertTrue(model.isRandomizing)
        assertFalse(model.controlsHidden)
        model.isInView = true
        assertTrue(model.isRandomizing)
    }

    @Test
    fun settingsReachTheEngineAndTheLink() = withModel { model, _ ->
        model.floor = AppState.Scene.ON
        assertFalse(model.hands)
        model.hands = true
        model.trails = AppState.Trails.FULL
        model.renderMode = RenderMode.TWO_D
        model.diagramMode = DiagramMode.CAUSAL
        model.setSpeedMultiple(0.5)
        assertEquals(AppState.Scene.ON.engineValue, Engine.floorMode)
        assertTrue(Engine.hands)
        assertEquals(AppState.Trails.FULL.engineValue, Engine.trails)
        assertEquals(AppState.defaultSpeed / 2, Engine.speed.toDouble(), 1e-6)
        val linked = AppState.fromQuery(model.state.query)
        assertEquals(AppState.Scene.ON, linked.floor)
        assertTrue(linked.hands)
        assertEquals(AppState.Trails.FULL, linked.trails)
        assertEquals(AppState.Mode.TWO_D, linked.mode)
        assertEquals(DiagramMode.CAUSAL, linked.diagram)
        assertEquals(0.5, linked.speed / AppState.defaultSpeed, 1e-6)
    }

    @Test
    fun commandsRun() = withModel { model, _ ->
        assertTrue(model.run(Command.PAUSE))
        assertTrue(model.isPaused)
        assertTrue(model.run(Command.PAUSE))
        assertFalse(model.isPaused)
        assertTrue(model.run(Command.FASTER))
        assertEquals(1.25, model.speedMultiple, 1e-6)
        assertTrue(model.run(Command.BASE_SPEED))
        assertTrue(model.run(Command.NEXT_DIAGRAM))
        assertEquals(DiagramMode.LADDER, model.diagramMode)
        assertTrue(model.run(Command.CAMERA1))
        assertEquals(Command.CAMERA1.cameraPreset, model.cameraPreset)
        assertTrue(model.run(Command.NEXT_OBJECT))
        assertEquals(ObjectType.CLUB, model.objectType)
        assertFalse(model.run(Command.INFO))
        assertTrue(model.run(Command.RANDOMIZE))
        assertTrue(model.isRandomizing)
        assertTrue(model.state.randomize)
    }

    @Test
    fun generatedPatternsStepThroughTheList() = withModel { model, _ ->
        val sites = model.generated.sites
        assertTrue(sites.size > 2)
        assertTrue(model.chooseGenerated(sites[1]))
        assertEquals(1, model.generatedIndex)
        assertTrue(model.stepPattern(1))
        assertEquals(sites[2], model.state.pattern)
        model.toggleFavoriteSiteswap(sites[2])
        assertTrue(model.isFavoriteSiteswap(sites[2]))
    }

    @Test
    fun theCurrentPatternHasAnInfoASheetAndDiagrams() = withModel(AppState.fromQuery("pattern=531")) { model, _ ->
        val info = model.patternInfo
        assertEquals("531", info.site)
        assertEquals(3, info.objects)
        val sheet = model.patternSheet
        assertNotNull(sheet)
        assertEquals(3, sheet!!.sheet.period)
        val diagram = model.diagram!!
        assertTrue(diagram.stripHeight(DiagramMode.LADDER) > 0)
        assertTrue(diagram.ladder(0.0, 300.0, 60.0)!!.nodes.isNotEmpty())
        assertTrue(diagram.causal(0.0, 300.0, 60.0, model.diagramObjects)!!.arrows.isNotEmpty())
    }

    @Test
    fun cameraInteractionStopsAutoRotation() = withModel(AppState.fromQuery("autorotate=1")) { model, _ ->
        assertTrue(model.autoRotate)
        assertEquals(AppState.CameraMotion.ROTATE, model.camera)
        model.orbit(0.1f, 0f)
        assertFalse(model.autoRotate)
        assertEquals(AppState.CameraMotion.STILL.engineValue, Engine.cameraMotion)
        model.toggleAutoRotate()
        assertEquals(AppState.CameraMotion.ROTATE, model.state.camera)
        model.chooseCameraPreset(CameraPreset.HIGH)
        assertEquals(AppState.CameraMotion.STILL, model.state.camera)
    }

    @Test
    fun aTourIsACameraMotionThatAPresetOrADragStops() {
        val store = MemoryStore()
        withModel(AppState.fromQuery("camera=rotate"), store) { model, _ ->
            model.camera = AppState.CameraMotion.GLIDE
            assertEquals(AppState.CameraMotion.GLIDE.engineValue, Engine.cameraMotion)
            assertTrue(model.state.query.contains("camera=glide"))
            model.chooseCameraPreset(CameraPreset.LEFT)
            assertEquals(AppState.CameraMotion.STILL, model.camera)
            assertTrue(model.run(Command.CAMERA_MOTION))
            assertEquals(AppState.CameraMotion.ROTATE, model.camera)
            model.run(Command.CAMERA_MOTION)
            assertEquals(AppState.CameraMotion.GLIDE, model.camera)
            assertNull(model.cameraPreset)
            model.orbit(0.1f, 0f)
            assertEquals(AppState.CameraMotion.STILL, model.camera)
            model.camera = AppState.CameraMotion.ZOOM
            model.toggleAutoRotate()
            assertEquals(AppState.CameraMotion.STILL, model.camera)
            assertFalse(model.state.query.contains("camera"))
            model.camera = AppState.CameraMotion.RANDOM
            assertTrue(model.state.query.contains("camera=random"))
        }
        // the next launch restores it
        withModel(store = store) { model, _ -> assertEquals(AppState.CameraMotion.RANDOM, model.camera) }
    }

    @Test
    fun theCameraFollowsAJugglerOfThePatternPlaying() = withModel(AppState.fromQuery("pattern=J2%3A966")) { model, _ ->
        val follows = AppState.Follow.entries
        assertEquals(follows.take(4), model.followChoices)
        model.run(Command.FOLLOW)
        model.run(Command.FOLLOW)
        assertEquals(AppState.Follow.A, model.follow)
        assertEquals(AppState.Follow.A.engineValue, Engine.follow)
        model.run(Command.FOLLOW)
        model.run(Command.FOLLOW)
        assertEquals(AppState.Follow.OFF, model.follow)
        model.follow = AppState.Follow.B
        assertTrue(model.state.query.contains("follow=b"))
        assertTrue(model.submitSiteswap("531"))
        assertEquals(listOf(AppState.Follow.OFF), model.followChoices)
        model.run(Command.FOLLOW)
        assertEquals(AppState.Follow.B, model.follow)
    }

    @Test
    fun diagramFreezesThenAdvancesToAStationaryThrow() = withModel(AppState.fromQuery("pattern=531&diagram=ladder")) { model, _ ->
        model.isPaused = false
        val start = model.diagramTime
        val target = kotlin.math.floor(start) + 2
        model.tapDiagram(target)
        Engine.frame()
        assertTrue(model.isPaused)
        assertEquals(start, model.diagramTime, 0.0)
        assertNull(model.diagramPauseTarget)
        model.tapDiagram(target)
        assertEquals(target, model.diagramPauseTarget!!, 0.001)
        repeat(300) {
            if (Engine.isStepping) {
                Thread.sleep(10)
                Engine.frame()
            }
        }
        assertTrue(model.isPaused)
        assertNull(model.diagramPauseTarget)
        assertEquals(target % model.diagram!!.period, model.diagramTime, 0.25)
        model.tapDiagram(null)
        assertFalse(model.isPaused)
        model.tapDiagram(null)
        model.tapDiagram(model.diagramTime + 2)
        model.tapDiagram(null)
        assertTrue(model.isPaused && !Engine.isStepping)
        model.tapDiagram(null)
        assertFalse(model.isPaused)
    }

    @Test
    fun nextThrowPlaysOnToTheThrowAndStaysPaused() = withModel(AppState.fromQuery("pattern=531")) { model, _ ->
        val start = model.diagramTime
        assertTrue(model.run(Command.NEXT_THROW))
        assertTrue(model.isPaused)
        assertTrue(Engine.isStepping)
        // the engine's clock is the wall clock's
        repeat(300) {
            if (Engine.isStepping) {
                Thread.sleep(10)
                Engine.frame()
            }
        }
        assertFalse(Engine.isStepping)
        assertTrue(model.isPaused)
        // 531 throws every beat: the next throw is under a beat on, the clock coming round once a period
        val period = model.diagram?.period ?: 1.0
        val moved = (model.diagramTime - start + period) % period
        assertTrue("moved $moved", moved > 0 && moved < 1.1)
        val stopped = model.diagramTime
        Engine.frame()
        assertEquals(stopped, model.diagramTime, 0.0)
    }

    @Test
    fun nextFramePausesAndMovesOnAFrame() = withModel(AppState.fromQuery("pattern=531")) { model, _ ->
        val start = model.diagramTime
        assertTrue(model.run(Command.NEXT_FRAME))
        assertTrue(model.isPaused)
        val moved = model.diagramTime - start
        assertTrue("moved $moved", moved > 0 && moved < 0.1)
    }
}
