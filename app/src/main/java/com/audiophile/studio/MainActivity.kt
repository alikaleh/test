package com.audiophile.studio

import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.audiophile.studio.domain.audio.PlaybackMode
import com.audiophile.studio.nativebridge.NativeAudioCore
import com.audiophile.studio.nativebridge.WavInspection
import com.audiophile.studio.ui.theme.*
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { AudiophileStudioTheme { StudioApp() } }
    }
}

private enum class Screen(val title: String, val shortLabel: String) {
    PLAYER("Player", "PLAY"),
    STUDIO("Studio DSP", "DSP"),
    LIBRARY("Library", "LIB"),
    AUDIOGRAM("Hearing Profile", "HEAR"),
    DAC("DAC Monitor", "DAC"),
}

private data class SelectedTrack(val uri: Uri, val name: String, val inspection: WavInspection)
private data class SelectionResult(val track: SelectedTrack? = null, val error: String? = null)

@Composable
private fun StudioApp() {
    var screen by remember { mutableStateOf(Screen.PLAYER) }
    var mode by remember { mutableStateOf(PlaybackMode.DIRECT) }
    var selectedTrack by remember { mutableStateOf<SelectedTrack?>(null) }
    var selectionError by remember { mutableStateOf<String?>(null) }
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val filePicker = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) {
            scope.launch {
                val result = withContext(Dispatchers.IO) {
                    runCatching {
                        val inspection = context.contentResolver.openAssetFileDescriptor(uri, "r")?.use { asset ->
                            NativeAudioCore.inspectWav(
                                fd = asset.parcelFileDescriptor.fd,
                                startOffset = asset.startOffset,
                                declaredLength = asset.length,
                            )
                        } ?: error("The selected document could not be opened")
                        if (!inspection.isSupported) error("Unsupported or invalid WAV file (${inspection.errorCode})")
                        val name = uri.lastPathSegment?.substringAfterLast('/') ?: "Local WAV"
                        SelectionResult(track = SelectedTrack(uri, name, inspection))
                    }.getOrElse { SelectionResult(error = it.message ?: "Unable to inspect the selected file") }
                }
                selectedTrack = result.track
                selectionError = result.error
            }
        }
    }

    Scaffold(
        containerColor = StudioBackground,
        topBar = { StudioTopBar(screen) },
        bottomBar = {
            NavigationBar(containerColor = Color(0xFF171D22)) {
                Screen.entries.forEach { item ->
                    NavigationBarItem(
                        selected = screen == item,
                        onClick = { screen = item },
                        icon = { Text(item.shortLabel, fontSize = 10.sp, fontWeight = FontWeight.Bold) },
                        label = { Text(item.title.substringBefore(' '), fontSize = 10.sp) },
                        colors = NavigationBarItemDefaults.colors(
                            selectedIconColor = StudioCyan,
                            selectedTextColor = StudioCyan,
                            indicatorColor = StudioSurfaceRaised,
                            unselectedIconColor = StudioMuted,
                            unselectedTextColor = StudioMuted,
                        ),
                    )
                }
            }
        },
    ) { padding ->
        Box(Modifier.padding(padding).fillMaxSize()) {
            when (screen) {
                Screen.PLAYER -> PlayerScreen(
                    mode = mode,
                    track = selectedTrack,
                    selectionError = selectionError,
                    onModeChange = { mode = it },
                    onOpenFile = { filePicker.launch(arrayOf("audio/wav", "audio/x-wav", "audio/*")) },
                )
                Screen.STUDIO -> StudioScreen()
                Screen.LIBRARY -> EmptyFeature("Your offline library is empty", "Media scanning arrives in Phase 4.")
                Screen.AUDIOGRAM -> EmptyFeature("No hearing profile", "Uncalibrated tests will be labeled as relative thresholds.")
                Screen.DAC -> DacMonitorScreen()
            }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun StudioTopBar(screen: Screen) {
    TopAppBar(
        title = {
            Column {
                Text(screen.title, fontWeight = FontWeight.SemiBold)
                Text("ON-DEVICE AUDIO WORKSTATION", color = StudioMuted, fontSize = 10.sp, letterSpacing = 1.sp)
            }
        },
        colors = TopAppBarDefaults.topAppBarColors(containerColor = Color(0xFF171D22)),
    )
}

@Composable
private fun PlayerScreen(
    mode: PlaybackMode,
    track: SelectedTrack?,
    selectionError: String?,
    onModeChange: (PlaybackMode) -> Unit,
    onOpenFile: () -> Unit,
) {
    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(20.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            ModeButton("DIRECT", mode == PlaybackMode.DIRECT, Modifier.weight(1f)) { onModeChange(PlaybackMode.DIRECT) }
            ModeButton("STUDIO DSP", mode == PlaybackMode.STUDIO, Modifier.weight(1f)) { onModeChange(PlaybackMode.STUDIO) }
        }

        Box(
            Modifier.size(174.dp).background(StudioSurfaceRaised, RoundedCornerShape(24.dp)),
            contentAlignment = Alignment.Center,
        ) {
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                Text("LOCAL WAV", color = StudioMuted, letterSpacing = 2.sp, fontSize = 12.sp)
                Spacer(Modifier.height(8.dp))
                Text("♪", color = StudioCyan, fontSize = 48.sp)
            }
        }

        Text(track?.name ?: "No track selected", fontSize = 22.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.Center)
        Text(
            track?.inspection?.displayFormat ?: selectionError ?: "Open a local WAV file for native inspection",
            color = if (selectionError != null) StudioDanger else StudioMuted,
            textAlign = TextAlign.Center,
        )
        OutlinedButton(onClick = onOpenFile) { Text(if (track == null) "OPEN WAV" else "CHANGE FILE") }

        StatusCard(
            title = "OUTPUT STATUS",
            status = "UNSUPPORTED",
            color = StudioAmber,
            rows = listOf(
                "Input" to (track?.inspection?.displayFormat ?: "—"),
                "Output" to "Not prepared",
                "DSP" to if (mode == PlaybackMode.STUDIO) "Selected, not active" else "OFF",
                "Resampler" to "UNKNOWN",
            ),
        )

        Row(horizontalArrangement = Arrangement.spacedBy(22.dp), verticalAlignment = Alignment.CenterVertically) {
            TransportButton("PREV", enabled = false)
            Button(
                onClick = {},
                enabled = false,
                modifier = Modifier.size(70.dp),
                shape = RoundedCornerShape(35.dp),
            ) { Text("PLAY", fontSize = 11.sp) }
            TransportButton("NEXT", enabled = false)
        }
    }
}

@Composable
private fun ModeButton(label: String, selected: Boolean, modifier: Modifier, onClick: () -> Unit) {
    OutlinedButton(
        onClick = onClick,
        modifier = modifier,
        colors = ButtonDefaults.outlinedButtonColors(
            containerColor = if (selected) StudioCyan.copy(alpha = 0.14f) else Color.Transparent,
            contentColor = if (selected) StudioCyan else StudioMuted,
        ),
        border = BorderStroke(1.dp, if (selected) StudioCyan else StudioMuted.copy(alpha = .4f)),
    ) { Text(label, fontWeight = FontWeight.Bold, fontSize = 12.sp) }
}

@Composable
private fun TransportButton(label: String, enabled: Boolean) {
    OutlinedButton(onClick = {}, enabled = enabled, modifier = Modifier.width(78.dp)) { Text(label, fontSize = 10.sp) }
}

@Composable
private fun StudioScreen() {
    var preamp by remember { mutableFloatStateOf(-6f) }
    Column(
        Modifier.fillMaxSize().padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        StatusPill("DSP NOT RUNNING", StudioAmber)
        Text("Signal Chain", fontSize = 22.sp, fontWeight = FontWeight.SemiBold)
        Text("Controls are staged until an output stream is prepared.", color = StudioMuted)

        StudioCard {
            Text("PRE-GAIN", color = StudioCyan, fontWeight = FontWeight.Bold, letterSpacing = 1.sp)
            Spacer(Modifier.height(12.dp))
            Row(verticalAlignment = Alignment.CenterVertically) {
                Slider(value = preamp, onValueChange = { preamp = it }, valueRange = -18f..0f, modifier = Modifier.weight(1f))
                Text("%.1f dB".format(preamp), modifier = Modifier.width(72.dp), textAlign = TextAlign.End)
            }
            Text("Headroom is reserved before boost stages.", color = StudioMuted, fontSize = 12.sp)
        }

        listOf(
            "PERSONAL EQ" to "Bypassed",
            "PARAMETRIC EQ · 10 BAND" to "Flat",
            "DYNAMIC EQ" to "Bypassed",
            "BASS / HARMONICS" to "Bypassed",
            "SATURATION / STEREO" to "Bypassed",
            "PEAK LIMITER" to "Required before playback",
        ).forEach { (name, value) ->
            Surface(color = StudioSurface, shape = RoundedCornerShape(14.dp), modifier = Modifier.fillMaxWidth()) {
                Row(Modifier.padding(16.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                    Text(name, fontWeight = FontWeight.Medium, fontSize = 13.sp)
                    Text(value, color = StudioMuted, fontSize = 12.sp)
                }
            }
        }
    }
}

@Composable
private fun DacMonitorScreen() {
    Column(Modifier.fillMaxSize().padding(20.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
        StatusCard(
            title = "ACTIVE OUTPUT",
            status = "NO DAC CONNECTED",
            color = StudioAmber,
            rows = listOf(
                "Device" to "Android default output",
                "Audio API" to "Not opened",
                "Input format" to "—",
                "Output format" to "—",
                "Exclusive path" to "Not verified",
                "Estimated latency" to "Unknown",
                "XRuns / Underruns" to "0 / 0",
            ),
        )
        StudioCard {
            Text("VERIFICATION POLICY", color = StudioCyan, fontWeight = FontWeight.Bold)
            Spacer(Modifier.height(8.dp))
            Text(
                "Bit-perfect is shown only after exact format negotiation, a verified exclusive path, and an active configured transport.",
                color = StudioMuted,
                lineHeight = 20.sp,
            )
        }
        Text("Native ${NativeAudioCore.version()}", color = StudioMuted, fontSize = 11.sp)
    }
}

@Composable
private fun StatusCard(title: String, status: String, color: Color, rows: List<Pair<String, String>>) {
    StudioCard {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Text(title, color = StudioMuted, fontSize = 11.sp, letterSpacing = 1.4.sp)
            StatusPill(status, color)
        }
        Spacer(Modifier.height(12.dp))
        rows.forEachIndexed { index, (key, value) ->
            if (index > 0) HorizontalDivider(color = StudioMuted.copy(alpha = .12f))
            Row(Modifier.fillMaxWidth().padding(vertical = 8.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                Text(key, color = StudioMuted, fontSize = 13.sp)
                Text(value, fontWeight = FontWeight.Medium, fontSize = 13.sp)
            }
        }
    }
}

@Composable
private fun StatusPill(text: String, color: Color) {
    Text(
        text,
        color = color,
        fontSize = 10.sp,
        fontWeight = FontWeight.Bold,
        modifier = Modifier.background(color.copy(alpha = .12f), RoundedCornerShape(20.dp)).padding(horizontal = 10.dp, vertical = 6.dp),
    )
}

@Composable
private fun StudioCard(content: @Composable ColumnScope.() -> Unit) {
    Card(
        modifier = Modifier.fillMaxWidth(),
        colors = CardDefaults.cardColors(containerColor = StudioSurface),
        shape = RoundedCornerShape(18.dp),
    ) { Column(Modifier.padding(18.dp), content = content) }
}

@Composable
private fun EmptyFeature(title: String, detail: String) {
    Column(
        Modifier.fillMaxSize().padding(32.dp),
        verticalArrangement = Arrangement.Center,
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text(title, fontSize = 22.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.Center)
        Spacer(Modifier.height(10.dp))
        Text(detail, color = StudioMuted, textAlign = TextAlign.Center, lineHeight = 20.sp)
    }
}
