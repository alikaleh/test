package com.audiophile.studio.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

val StudioBackground = Color(0xFF1E242B)
val StudioSurface = Color(0xFF252D35)
val StudioSurfaceRaised = Color(0xFF2B353E)
val StudioCyan = Color(0xFF4DD8E8)
val StudioGreen = Color(0xFF5FDB9D)
val StudioAmber = Color(0xFFFFBE55)
val StudioDanger = Color(0xFFFF6B6B)
val StudioText = Color(0xFFE8EEF2)
val StudioMuted = Color(0xFF94A3AD)

private val StudioColors = darkColorScheme(
    primary = StudioCyan,
    secondary = StudioGreen,
    tertiary = StudioAmber,
    background = StudioBackground,
    surface = StudioSurface,
    surfaceVariant = StudioSurfaceRaised,
    onPrimary = Color(0xFF052F35),
    onSecondary = Color(0xFF052B1D),
    onBackground = StudioText,
    onSurface = StudioText,
    onSurfaceVariant = StudioMuted,
    error = StudioDanger,
)

@Composable
fun AudiophileStudioTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = StudioColors, content = content)
}
