package net.jugglemaster.ui

import android.os.Build
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.dynamicLightColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext

/** Translucent backing used by the overlays on top of the juggler (web: rgba(0,0,0,0.45)). */
val OverlayBackground = Color.Black.copy(alpha = 0.45f)

/** The highlighted throw in the siteswap overlay (web: #ff4444). */
val ActiveThrowColor = Color(0xFFFF4444)

/** A quick bar button that is on (web: purple). */
val OverlayOnColor = Color(0xFF9333EA).copy(alpha = 0.85f)

/** A colour from 0xRRGGBB. */
fun rgbColor(rgb: Int): Color = Color(0xFF000000 or (rgb.toLong() and 0xFFFFFF))

/** The menus and sheets in the device's own colours (Material You where it has them), light or dark. */
@Composable
fun JuggleMasterTheme(content: @Composable () -> Unit) {
    val dark = isSystemInDarkTheme()
    val colors = when {
        Build.VERSION.SDK_INT >= Build.VERSION_CODES.S ->
            if (dark) dynamicDarkColorScheme(LocalContext.current) else dynamicLightColorScheme(LocalContext.current)
        dark -> darkColorScheme()
        else -> lightColorScheme()
    }
    MaterialTheme(colorScheme = colors, content = content)
}
