package net.jugglemaster

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.QuickControl
import net.jugglemaster.engine.SpeedMultiple
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.CommandTable
import net.jugglemaster.kit.Diagram
import net.jugglemaster.kit.DiagramMode
import net.jugglemaster.kit.EngineId
import net.jugglemaster.kit.GeneratorOptions
import net.jugglemaster.kit.MemoryStore
import net.jugglemaster.kit.PatternLibrary
import net.jugglemaster.kit.PatternShuffler
import net.jugglemaster.kit.RecentSiteswap
import net.jugglemaster.kit.RecentStore
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** The kit over the shared core (jm_core.h): no engine and no GL. */
@RunWith(AndroidJUnit4::class)
class KitTest {
    private val assets get() = InstrumentationRegistry.getInstrumentation().targetContext.assets

    @Test
    fun defaultsWriteOnlyThePattern() {
        assertEquals("pattern=3", AppState.defaults.query)
        assertEquals("3", AppState.defaults.pattern)
        assertEquals("${AppState.WEB_URL}?pattern=3", AppState.defaults.webLink)
    }

    @Test
    fun linksRoundTrip() {
        val query = "pattern=531&siteswap=1&object=club&stage=park&diagram=ladder"
        val state = AppState.fromQuery(query)
        assertEquals("531", state.pattern)
        assertTrue(state.showSiteswap)
        assertEquals(AppState.Objects.CLUB, state.objects)
        assertEquals(AppState.Stage.PARK, state.stage)
        assertEquals(DiagramMode.LADDER, state.diagram)
        assertEquals(state, AppState.fromQuery("?" + state.query))
        assertEquals("${AppState.WEB_URL}?${state.query}", state.webLink)
    }

    @Test
    fun textOutsideAsciiCrossesToTheCoreAndBack() {
        val name = "Kästner’s 🤹 mønster"
        val state = AppState.fromQuery("pattern=3&name=" + java.net.URLEncoder.encode(name, "UTF-8"))
        assertEquals(name, state.name)
        assertEquals(name, AppState.fromQuery(state.query).name)
    }

    @Test
    fun invalidLinkValuesTakeTheDefaults() {
        val state = AppState.fromQuery("stage=moon&speed=999&diagram=pie")
        assertEquals(AppState.Stage.PLAIN, state.stage)
        assertNull(state.diagram)
        assertTrue(state.speed in AppState.speedRange)
    }

    @Test
    fun settingsHaveTheEnginesValues() {
        assertEquals(2, AppState.Scene.AUTO.engineValue)
        assertEquals(0, AppState.Scene.OFF.engineValue)
        assertEquals(5, AppState.Stage.PARK.engineValue)
        assertEquals(AppState.Objects.RING, AppState.Objects.of(AppState.Objects.RING.engineValue))
    }

    @Test
    fun libraryReadsFromTheAssets() {
        PatternLibrary.load(assets).use { library ->
            assertTrue(library.patterns.size > 100)
            assertTrue(library.categoryGroups.isNotEmpty())
            val category = library.categoryGroups.first().categories.first()
            val patterns = library.patterns(category.id)
            assertTrue(patterns.isNotEmpty())
            assertEquals(patterns.first(), library.pattern(patterns.first().id))
            assertTrue(library.styles.containsKey("Mills Mess"))
            assertTrue(library.search("cascade").isNotEmpty())
            assertTrue(library.search("no such pattern anywhere").isEmpty())
            assertTrue(library.exportJuggleMaster().isNotEmpty())
            assertTrue(library.exportJuggleSaver().isNotEmpty())
        }
    }

    @Test
    fun libraryPatternsSayWhatTheyPlay() {
        PatternLibrary.load(assets).use { library ->
            for (pattern in library.patterns) {
                val version = pattern.openVersion()
                assertTrue(pattern.id, pattern.hasVersion(version))
                assertNotNull(pattern.id, pattern.play(version))
                assertTrue(pattern.id, pattern.categories.all { library.category(it)?.isLeaf == true })
            }
            val both = library.patterns.first { it.jm != null && it.js != null && it.only == null }
            assertEquals(EngineId.JM, both.openVersion(EngineId.JM))
            assertEquals(EngineId.JS, both.openVersion(EngineId.JS))
        }
    }

    @Test
    fun shufflerPicksLibraryPatterns() {
        PatternLibrary.load(assets).use { library ->
            PatternShuffler(library).use { shuffler ->
                assertTrue(shuffler.candidateCount > 0)
                val picks = List(20) { shuffler.next() }
                assertTrue(picks.all { it != null && library.pattern(it.pattern.id) != null })
                assertTrue(picks.take(PatternShuffler.recentLimit).map { it?.pattern?.id }.distinct().size ==
                    PatternShuffler.recentLimit)
            }
        }
    }

    @Test
    fun commandsComeFromTheCore() {
        assertTrue(CommandTable.shared.commands.isNotEmpty())
        assertEquals(Command.PATTERN_BROWSER, Command.forKey('p'))
        assertEquals(Command.PATTERN_BROWSER, Command.forKey('P'))
        assertEquals(Command.PAUSE, Command.forKey(' '))
        assertEquals(Command.HELP, Command.forKey('?'))
        assertNull(Command.forKey('f'))
        assertTrue(Command.available.all { it.keys.isNotEmpty() })
        assertEquals(Command.Group.entries.size, Command.Group.ordered.size)
        assertTrue(QuickControl.available.containsAll(QuickControl.defaultPinned))
        val pinned = listOf(QuickControl.HELP, QuickControl.SPEED)
        val allKnown = QuickControl.saved(QuickControl.available)
        assertEquals(pinned, QuickControl.pinned(QuickControl.saved(pinned), allKnown))
        assertEquals(Command.NEXT_THROW, Command.forKey('n'))
        assertEquals(Command.CAMERA_MOTION, Command.forKey('v'))
        assertEquals(Command.FOLLOW, Command.forKey('j'))
    }

    @Test
    fun aControlAddedSinceThePinsWereSavedIsPinnedIfItIsByDefault() {
        assertTrue(QuickControl.SCENE in QuickControl.defaultPinned)
        val pinned = listOf(QuickControl.SPEED, QuickControl.OBJECTS)
        assertEquals(pinned + QuickControl.SCENE, QuickControl.pinned("speed,objects"))
        assertEquals(pinned, QuickControl.pinned("speed,objects", QuickControl.saved(QuickControl.available)))
    }

    @Test
    fun theCameraMotionAndTheFollowAreInTheLink() {
        val state = AppState.fromQuery("camera=sweep&follow=b")
        assertEquals(AppState.CameraMotion.SWEEP, state.camera)
        assertEquals(AppState.Follow.B, state.follow)
        assertEquals("camera=sweep&follow=b", state.query)
        assertEquals(AppState.CameraMotion.STILL, AppState.defaults.camera)
        assertEquals(AppState.CameraMotion.ROTATE, AppState.fromQuery("autorotate=1").camera)
        assertEquals(AppState.CameraMotion.RANDOM, AppState.fromQuery("camera=random").camera)
        assertEquals(listOf(AppState.Follow.OFF), AppState.Follow.choices(1))
        assertEquals(AppState.Follow.entries.take(5), AppState.Follow.choices(3))
    }

    @Test
    fun speedStepsAndLabels() {
        assertEquals("1×", SpeedMultiple.label(1.0))
        assertEquals("0.5×", SpeedMultiple.label(0.5))
        assertEquals("1.25×", SpeedMultiple.label(1.25))
        assertEquals(1.25, SpeedMultiple.step(1.0, 1), 0.0)
        assertEquals(0.75, SpeedMultiple.step(1.0, -1), 0.0)
        assertEquals(1.0, SpeedMultiple.step(0.8, 1), 0.0)
        assertEquals(3.0, SpeedMultiple.step(3.0, 1), 0.0)
    }

    @Test
    fun generatorOptionsAreKept() {
        val store = MemoryStore()
        assertEquals(GeneratorOptions.defaults, GeneratorOptions.load(store))
        val options = GeneratorOptions.defaults.copy(objects = 5, kind = GeneratorOptions.Kind.SYNC, multiplex = true)
        options.save(store)
        assertEquals(options, GeneratorOptions.load(store))
        assertEquals(GeneratorOptions.Bounce.OFF, options.copy(bounce = GeneratorOptions.Bounce.LIFT).effectiveBounce)
        assertEquals(5, options.engineArguments.objects)
        store.set(GeneratorOptions.STORAGE_KEY, """{"objects":999}""")
        assertEquals(GeneratorOptions.objectsRange.last, GeneratorOptions.load(store).objects)
    }

    @Test
    fun recentsKeepFavouritesFirst() {
        val store = MemoryStore()
        val recents = RecentStore.siteswaps(store)
        for (site in listOf("3", "441", "531")) recents.push(RecentSiteswap(site, "Normal"))
        assertEquals(listOf("531", "441", "3"), recents.items.map { it.site })
        recents.toggleFavorite(recents.items.last())
        assertEquals(listOf("3", "531", "441"), recents.items.map { it.site })
        recents.push(RecentSiteswap("3", "Shower"))
        assertTrue(recents.items.first().isFavorite)
        assertEquals("Shower", recents.items.first().style)
        repeat(RecentStore.DEFAULT_MAX_ITEMS + 5) { recents.push(RecentSiteswap("9$it", "Normal")) }
        assertEquals(RecentStore.DEFAULT_MAX_ITEMS, recents.items.count { !it.isFavorite })
        assertEquals("3", recents.items.first().site)
        assertEquals(recents.items, RecentStore.siteswaps(store).items)
        recents.remove(recents.items.first())
        assertFalse(recents.items.any { it.site == "3" })
    }

    @Test
    fun timelineShowsNowPartOfTheWayAcross() {
        val timeline = Diagram.timeline(3.0, 300.0)
        assertTrue(timeline.nowX > 0 && timeline.nowX < 300)
        assertTrue(timeline.beatWidth > 0)
        assertNull(Diagram.fromJson("{}"))
    }
}
