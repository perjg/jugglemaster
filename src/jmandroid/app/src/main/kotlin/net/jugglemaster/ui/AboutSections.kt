package net.jugglemaster.ui

import android.content.ClipData
import android.content.Context
import android.content.Intent
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.SaveAlt
import androidx.compose.material.icons.outlined.Info
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextDecoration
import androidx.compose.ui.unit.dp
import androidx.core.content.FileProvider
import java.io.File
import java.io.IOException
import net.jugglemaster.R
import net.jugglemaster.engine.JugglerModel

/** Who made JuggleMaster and its patterns. Kept in step with CREDITS and the web app's About tab. */
internal object Credits {
    val authors = listOf(
        "Per Johan Groland" to R.string.about_roleJmlib,
        "Ken Matsuoka" to R.string.about_roleJuggleMaster,
        "Brian Apps" to R.string.about_roleJuggleSaver,
        "Gary Briggs (Chunky Kibbles)" to R.string.about_roleJmdlx,
    )

    val contributors = listOf(
        "Barton Chittenden", "Aidan Burns", "Jorgen Cederlof", "Paul Norton", "Tim Gradwell",
        "Tom Davie (Scotch Tom)", "Simon Elliston Ball", "Arkanes", "Greg Gilbert", "catstar",
    )

    val juggleMasterPatternAuthors = listOf(
        "Isaac Orr", "Barton Chittenden (JMPatt)", "JAG", "Toshiyuki Mori", "Paul Norton", "Chunky Kibbles",
        "Tim Andrews", "Ryuhan", "Tom Davie",
    )

    val juggleSaverPatternAuthors = listOf(
        "Isaac Orr", "Greg Kennedy", "Brian Apps", "Matt Macauley", "Matt Shacklady", "Bendy Dan", "Bruce Tiemann",
        "Guy Tavori", "Steve Nagosky", "JAG", "Henrik Nilsson", "Duncan Hoyle",
    )

    val passingSources = listOf(
        "Madison Area Jugglers' Pattern Book (Michael Newton and the Madison Area Jugglers; " +
            "madjugglers.com/majpatternbook; CC BY 3.0, creativecommons.org/licenses/by/3.0)",
        "Modern Club Passing (Christian Kästner; modernpassing.com; CC BY 4.0, creativecommons.org/licenses/by/4.0)",
        "Juggling Lab's pattern lists (Jack Boyce and the Juggling Lab contributors)", "Juggloid",
        "Passing Patterns Compendium (Mark Weston)",
    )

    @Composable
    fun copyrights(): List<String> = listOf(
        "JuggleMaster 1.60 © 1995–1996 Ken Matsuoka",
        "JuggleSaver, Juggler3D © 2005–2008 Brian Apps",
        "jmlib © 2000–2008, 2025–2026 Per Johan Groland, © 2003 Gary Briggs",
        "JMDlx © 2002–2008 Per Johan Groland, © 2003–2004 Gary Briggs",
        "${stringResource(R.string.about_copyrightApps)} © 2025–2026 Per Johan Groland",
        "${stringResource(R.string.about_copyrightPatterns)} © 1999 Isaac Orr",
        "gltrackball © 2002, 2005 Jamie Zawinski; trackball © 1993, 1994 Silicon Graphics, Inc.",
    )

    @Composable
    fun patternLines(): List<String> = listOf(
        "${stringResource(R.string.about_jmLibrary)} ${juggleMasterPatternAuthors.joinToString(", ")}.",
        "${stringResource(R.string.about_jsLibrary)} ${juggleSaverPatternAuthors.joinToString(", ")}.",
        "${stringResource(R.string.about_passingPatterns)} Per Johan Groland.",
        "${stringResource(R.string.about_passingSources)} ${passingSources.joinToString("; ")}. " +
            stringResource(R.string.about_passingSourcesNote),
    )
}

/** The engines' history and what is new. Kept in step with the web app's HowItWorksDialog and index.html. */
private object HowItWorks {
    const val PROJECT_URL = "https://github.com/perjg/jugglemaster"
    const val WEB_URL = "https://jugglemaster.net"

    val paragraphs = listOf(
        R.string.history_p1, R.string.history_p2, R.string.history_p3, R.string.history_p4, R.string.history_p5,
        R.string.history_p6, R.string.history_p7, R.string.history_p8, R.string.history_p9, R.string.history_p10,
        R.string.history_p11, R.string.history_p12,
    )
    val enhancements = listOf(
        R.string.history_e1, R.string.history_e2, R.string.history_e3, R.string.history_e4, R.string.history_e5,
        R.string.history_e6, R.string.history_e7, R.string.history_e8,
    )
}

/** The Details text, to scroll through. */
@Composable
private fun HowItWorksSheet(onDismiss: () -> Unit) {
    val links = LocalUriHandler.current
    PanelSheet(stringResource(R.string.history_title), "howItWorks", onDismiss) {
        for ((label, url) in listOf(
            R.string.history_projectPage to HowItWorks.PROJECT_URL, R.string.history_webVersion to HowItWorks.WEB_URL,
        )) {
            Row {
                Text("${stringResource(label)}: ")
                Text(
                    url, color = MaterialTheme.colorScheme.primary, textDecoration = TextDecoration.Underline,
                    modifier = Modifier.clickable(role = Role.Button) {
                        try {
                            links.openUri(url)
                        } catch (_: IllegalArgumentException) {
                            // no app on the device opens links
                        }
                    },
                )
            }
        }
        for (paragraph in HowItWorks.paragraphs) Text(stringResource(paragraph))
        Text(
            stringResource(R.string.history_enhancements), style = MaterialTheme.typography.titleMedium,
            modifier = Modifier.semantics { heading() },
        )
        for (enhancement in HowItWorks.enhancements) Text("• ${stringResource(enhancement)}")
    }
}

@Composable
private fun AboutText(text: String, small: Boolean = false, dim: Boolean = false) {
    Text(
        text, style = if (small) MaterialTheme.typography.bodySmall else MaterialTheme.typography.bodyMedium,
        color = if (dim) MaterialTheme.colorScheme.onSurfaceVariant else MaterialTheme.colorScheme.onSurface,
        modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 6.dp),
    )
}

/** A row of a section that does something when tapped. */
@Composable
private fun ActionRow(title: String, icon: androidx.compose.ui.graphics.vector.ImageVector, tag: String, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().heightIn(min = 48.dp).clickable(role = Role.Button, onClick = onClick)
            .padding(horizontal = 16.dp).testTag(tag),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Icon(icon, null, tint = MaterialTheme.colorScheme.primary)
        Text(title, Modifier.padding(start = 12.dp), color = MaterialTheme.colorScheme.primary)
    }
}

/** The About page as sections of the menu. */
internal fun LazyListScope.aboutSections(model: JugglerModel) {
    item {
        var showsHowItWorks by remember { mutableStateOf(false) }
        MenuSection {
            AboutText(stringResource(R.string.about_tagline))
            ActionRow(stringResource(R.string.history_title), Icons.Outlined.Info, "howItWorksButton") {
                showsHowItWorks = true
            }
        }
        if (showsHowItWorks) HowItWorksSheet { showsHowItWorks = false }
    }
    item {
        MenuSection(title = stringResource(R.string.about_authors)) {
            for ((name, role) in Credits.authors) {
                Column(Modifier.padding(horizontal = 16.dp, vertical = 6.dp)) {
                    Text(name)
                    Text(
                        stringResource(role), style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                }
            }
        }
    }
    item {
        MenuSection(title = stringResource(R.string.about_contributors)) {
            AboutText("${stringResource(R.string.about_contributorsNote)}:", small = true, dim = true)
            AboutText(Credits.contributors.joinToString(", "))
        }
    }
    item {
        MenuSection(title = stringResource(R.string.about_patterns)) {
            for (line in Credits.patternLines()) AboutText(line)
        }
    }
    item {
        MenuSection(title = stringResource(R.string.about_copyright)) {
            for (line in Credits.copyrights()) AboutText(line, small = true)
            AboutText(stringResource(R.string.about_license), small = true, dim = true)
        }
    }
    item {
        val context = LocalContext.current
        MenuSection(title = stringResource(R.string.about_libraryFiles)) {
            AboutText("${stringResource(R.string.about_libraryFilesNote)}:", small = true, dim = true)
            val library = model.library
            if (library != null) {
                ActionRow(stringResource(R.string.about_exportJm), Icons.Default.SaveAlt, "exportJm") {
                    shareFile(context, "patterns.jm") { it.writeText(library.exportJuggleMaster()) }
                }
                ActionRow(stringResource(R.string.about_exportJs), Icons.Default.SaveAlt, "exportJs") {
                    shareFile(context, "moresites.txt") { it.writeText(library.exportJuggleSaver()) }
                }
            }
            ActionRow(stringResource(R.string.about_originalJm), Icons.Default.SaveAlt, "originalJm") {
                shareFile(context, "patterns.jm") { copyAsset(context, "patterns.jm", it) }
            }
            ActionRow(stringResource(R.string.about_originalJs), Icons.Default.SaveAlt, "originalJs") {
                shareFile(context, "moresites.txt") { copyAsset(context, "moresites.txt", it) }
            }
        }
    }
}

private fun copyAsset(context: Context, name: String, to: File) {
    context.assets.open(name).use { source -> to.outputStream().use { source.copyTo(it) } }
}

/** Writes a file to the cache and hands it to the system's share sheet, to send or save. */
private fun shareFile(context: Context, name: String, write: (File) -> Unit) {
    val file = File(File(context.cacheDir, "shared").apply { mkdirs() }, name)
    try {
        write(file)
    } catch (_: IOException) {
        return
    }
    val uri = FileProvider.getUriForFile(context, "${context.packageName}.files", file)
    val send = Intent(Intent.ACTION_SEND).apply {
        type = "text/plain"
        putExtra(Intent.EXTRA_STREAM, uri)
        // the grant reaches the app chosen through the clip
        clipData = ClipData.newRawUri(name, uri)
        addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
    }
    context.startActivity(Intent.createChooser(send, null))
}
