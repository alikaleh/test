# USB DAC abstraction and Android constraints

## Important platform boundary

Android USB Host APIs expose enumeration, descriptors, interfaces, endpoints, control transfers, and bulk/interrupt request mechanisms. Portable public SDK support for user-space isochronous USB audio streaming is not equivalent across Android versions/devices. Oboe/AAudio can route through Android's audio framework but do not by themselves provide exclusive direct control of an arbitrary USB DAC.

Therefore USB support is split into two backends and no universal direct-UAC promise is made:

1. **Platform-routed USB** — Android owns the USB audio device; the app uses Oboe/AAudio. Actual mixer/resampling behavior may be unknown, so bit-perfect is not claimed without verifiable evidence.
2. **Direct USB transport** — optional backend using a proven, legally compatible native USB implementation with working isochronous support on the target Android/device set. Enabled only after compatibility tests. It must not rely on root or hidden APIs in a production Play-distributed build.

If the direct backend cannot be implemented with supported APIs for a target, the application exposes the limitation and falls back to platform-routed output or marks the mode unsupported.

## Abstraction

```kotlin
interface UsbDacManager {
    fun observeDevices(): Flow<List<UsbDacDescriptor>>
    suspend fun requestPermission(deviceKey: String): PermissionResult
    suspend fun inspect(deviceKey: String): UsbInspectionResult
    suspend fun open(deviceKey: String, request: UsbStreamRequest): UsbOpenResult
    suspend fun close(deviceKey: String)
}

data class UsbDacDescriptor(
    val deviceKey: String,
    val manufacturer: String?,
    val product: String?,
    val vendorId: Int,
    val productId: Int,
    val uacVersion: UacVersion?,
    val configurations: List<UsbAudioConfiguration>,
    val evidence: DescriptorEvidence
)
```

Native transport:

```cpp
class IUsbAudioTransport {
 public:
  virtual UsbProbeResult Probe(const UsbDeviceHandle&) = 0;
  virtual Result<void> Select(const UsbAlternateSetting&) = 0;
  virtual Result<void> ConfigureClock(const UsbClockRequest&) = 0;
  virtual Result<void> Start(IsochronousPacketSource&) = 0;
  virtual Result<void> Stop() = 0;
  virtual UsbTransferDiagnostics Diagnostics() const noexcept = 0;
};
```

## Descriptor inspection

Store raw descriptor bytes plus parsed, evidence-linked values:

- VID/PID and optional manufacturer/product strings
- audio control/streaming interface class/subclass/protocol
- UAC version when derivable
- alternate settings
- endpoint address, direction, synchronization/usage type, interval, max packet size
- channel count/configuration and subslot/bit resolution
- discrete or ranged sample rates
- UAC2 clock entities and controls where present

Malformed, ambiguous, or vendor-specific descriptors produce `UNKNOWN`, not guessed capabilities.

## Negotiation policy

1. Build candidates from confirmed alternate settings.
2. Prefer exact source rate, channels, significant bits, container, and encoding.
3. In strict Direct mode, fail if no exact candidate exists.
4. In permissive Direct mode, require user-approved conversion and downgrade the truth status.
5. In Studio mode, choose a supported sink format minimizing resampling/channel conversion cost.
6. Record every decision as stable reason codes shown in diagnostics/UI.

Example reason: `SOURCE_RATE_UNSUPPORTED_SELECTED_96000`, not a silent fallback.

## DSD

Native DSD, DoP, and DSD-to-PCM are distinct capabilities. DoP requires exact marker/container framing and a confirmed DAC mode. DSD-to-PCM is conversion and never bit-perfect. The UI advertises only modes confirmed by descriptors plus a tested device rule when descriptors alone are insufficient; such rules are versioned and identify their evidence.

## Permission and lifecycle

- Register attach/detach handling only while required.
- Request permission for the selected device through the Android USB permission flow.
- Treat detach as an immediate terminal backend event; stop transfers, release handles, and move playback to a recoverable error/output-selection state.
- Do not key persistent profiles solely by device path; combine VID/PID, serial when permission exposes it, and user disambiguation.
- Device quirks are data-driven, versioned, test-covered, and never broaden capabilities.

## Verification levels

- `DESCRIPTOR_CONFIRMED`: capability appears in parsed descriptors.
- `STREAM_CONFIGURED`: interface/clock/endpoint setup succeeded.
- `TRANSFER_ACTIVE`: packets are being accepted without contradiction.
- `EXTERNALLY_VALIDATED`: test fixture confirms rate/content behavior for the device/build.

Production `BIT_PERFECT_VERIFIED` requires at least stream-configured/active evidence and all native-core truth conditions. External measurement remains the preferred objective validation and is shown separately rather than implied.
