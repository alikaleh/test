# Native audio engine and DSP contracts

These C++ contracts define semantics before implementation. The actual headers should remain platform-neutral; Android backend types stay in implementation files.

## Engine

```cpp
enum class EngineMode { Direct, Studio };
enum class EngineState { Idle, Preparing, Ready, Playing, Paused, Seeking, Stopping, Error };

struct StreamFormat {
  uint32_t sample_rate;
  uint16_t channels;
  uint16_t significant_bits;
  uint16_t container_bits;
  SampleEncoding encoding;
};

struct PrepareRequest {
  EngineMode mode;
  MediaSource source;
  OutputDeviceId output;
  DirectFallbackPolicy direct_fallback;
};

class IAudioEngine {
 public:
  virtual ~IAudioEngine() = default;
  virtual Result<void> Prepare(const PrepareRequest&) = 0; // control thread
  virtual Result<void> Start() = 0;
  virtual Result<void> Pause() = 0;
  virtual Result<void> SeekToFrame(uint64_t) = 0;
  virtual Result<void> Stop() = 0;
  virtual Result<void> Submit(const ControlEvent&) = 0;     // bounded, nonblocking
  virtual EngineSnapshot Snapshot() const = 0;
};
```

State-changing calls are asynchronous commands. Acceptance does not imply completion; completion appears in an event/snapshot with a monotonic sequence number.

## Callback contract

```cpp
struct AudioBlock {
  float* const* channels; // Studio internal representation
  uint32_t channel_count;
  uint32_t frame_count;
  uint64_t timeline_frame;
};

enum class CallbackResult { Continue, Drain, Stop };
class IRenderPipeline {
 public:
  virtual CallbackResult Render(OutputBuffer&, uint32_t frames) noexcept = 0;
};
```

`Render` is `noexcept`, performs no allocation, filesystem/network/JNI call, blocking synchronization, graph construction, or logging. All buffers, node states, resampler history, and meter storage are prepared before start.

Direct mode does not convert to float. It retains the decoded integer/DSD container representation required by the negotiated backend. Studio mode may use float32 internally and must report that it changes content.

## Decoder

```cpp
class IAudioDecoder {
 public:
  virtual Result<DecodedStreamInfo> Open(const MediaSource&) = 0;
  virtual DecodeResult Decode(PcmPacket& preallocated_packet) = 0;
  virtual Result<void> Seek(uint64_t source_frame) = 0;
  virtual void Close() noexcept = 0;
};
```

Codec support is build- and license-dependent. The capability registry is generated from codecs actually compiled and tested; UI does not advertise formats from a hard-coded marketing list.

## DSP graph

```cpp
class IDspNode {
 public:
  virtual ~IDspNode() = default;
  virtual NodeId Id() const noexcept = 0;
  virtual Result<void> Prepare(const ProcessSpec&) = 0;
  virtual void Reset() noexcept = 0;
  virtual void Process(AudioBlock&) noexcept = 0;
  virtual bool Bypassed() const noexcept = 0;
  virtual Result<void> SetParameter(ParameterEvent) noexcept = 0;
  virtual SerializedNodeState Serialize() const = 0; // never audio thread
};

class IDspGraph {
 public:
  virtual Result<void> Prepare(const GraphConfig&, const ProcessSpec&) = 0;
  virtual void Process(AudioBlock&) noexcept = 0;
  virtual Result<void> Enqueue(ParameterEvent) noexcept = 0;
  virtual GraphDiagnostics Diagnostics() const noexcept = 0;
};
```

### Required processing rules

- At least 10 PEQ bands; peak, shelves, low/high pass, and notch.
- Coefficients are computed off-thread or with a bounded stable method.
- Gain/parameter transitions are smoothed; topology changes use crossfade or an atomic prepared graph exchange.
- Studio output always includes peak protection. A true-peak claim requires validated oversampled inter-sample peak estimation; until then label it `sample-peak limiter`.
- Bypass latency is compensated for A/B. A/B loudness match is measured and ramped, never switched discontinuously.
- Stereo width includes a bounded correlation/mono-compatibility guard.

## Output backend

```cpp
class IOutputBackend {
 public:
  virtual ~IOutputBackend() = default;
  virtual BackendCapabilities Probe(const OutputDeviceId&) = 0;
  virtual NegotiationResult Negotiate(const StreamFormat&, EngineMode,
                                      FallbackPolicy) = 0;
  virtual Result<OpenedStream> Open(const NegotiationResult&, IRenderPipeline&) = 0;
  virtual Result<void> Start() = 0;
  virtual Result<void> Stop() = 0;
  virtual OutputDiagnostics Diagnostics() const noexcept = 0;
};
```

Backends are `OboeOutputBackend` and, only when technically available, `UsbAudioOutputBackend`. Negotiation produces reason codes and an evidence record. It never silently changes rate, bit depth, channels, DSD mode, or exclusivity.

## Status truth policy

`BitPerfectVerified` can be emitted only when all are true:

1. Direct mode and no content-changing stages.
2. Decoder output representation equals negotiated sink representation.
3. No software resampler, mixer, gain, dithering, or channel conversion.
4. Backend has exclusive/direct ownership or equivalent evidence that a platform mixer cannot alter the stream.
5. Active transfer configuration matches the selected USB alternate setting/endpoint (for USB).
6. No diagnostic contradiction occurred after stream start.

Otherwise use the most specific honest status: direct output, hardware resampling, software resampling, DSP active, or unsupported.

## Telemetry

Counters are atomics or lock-free snapshots: callback duration high-water mark, estimated CPU load, x-runs, underruns, queue overflow, decoded/output frames, active format, buffer frames, and backend latency estimate. Hardware latency is `unknown` unless measured/reported; estimated end-to-end latency must label unknown components.
