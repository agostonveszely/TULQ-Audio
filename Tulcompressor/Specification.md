# TULQ AUDIO — Tulcompressor
## Complete Audio Plugin Development Specification

Develop **Tulcompressor**, a professional analog-inspired multifunctional audio plugin manufactured by TULQ Audio, combining frequency-selective saturation, a five-band equalizer, FET-style compression, parallel processing, automatic loudness matching, and brickwall limiting.

The main objective is to achieve a distinctive analog character, intuitive operation, musical responsiveness, realistic hardware interaction, and professional-grade audio quality while maintaining an efficient workflow.

The plugin should feel like operating a premium physical studio processor, including realistic control movement, motorized parameter recall, responsive metering, and natural interaction.

---

## 1. Project Information

- **Manufacturer:** TULQ Audio
- **Plugin Name:** Tulcompressor
- **Plugin Type:** Audio Effect
- **Programming Language:** C++
- **Platforms:** Windows x64 and macOS Apple Silicon
- **Formats:** VST3 and AUv2
- **Channel Configurations:** Mono and Stereo
- **Processing:** Real-time and offline rendering
- **Build System:** CMake

All plugin formats must share the same DSP engine and deliver identical audio processing behavior.

---

## 2. Signal Flow

Implement the following processing order:

```text
INPUT PRE
    ↓
HPF / LPF
    ↓
DRIVE + 5-BAND SATURATION MIX
    ↓
5-BAND EQ
    ↓
INPUT POST
    ↓
FET COMPRESSOR
    ↓
GLOBAL DRY/WET MIX
    ↓
OUTPUT GAIN
    ↓
MATCH GAIN COMPENSATION
    ↓
BRICKWALL LIMITER
    ↓
OUTPUT
```

The original unprocessed input signal must also be routed independently to the global Dry/Wet Mix stage with appropriate latency compensation.

---

## 3. INPUT Section

Implement a single INPUT knob with two independently adjustable operating modes, selectable using a PRE/POST switch.

### 3.1. PRE Mode

Controls the input gain before the filtering, saturation, and equalization stages.

This parameter determines how strongly the incoming signal drives the nonlinear saturation circuit.

### 3.2. POST Mode

Controls the gain of the processed signal after saturation and equalization, immediately before the compressor.

This allows the user to independently control how strongly the compressor is driven.

### 3.3. Parameter Behavior

Both gain parameters must have:

- Range of −24 dB to +24 dB.
- Default value of 0 dB.
- Independent parameter storage.
- Independent DAW automation.
- Smooth, click-free gain adjustment.

Both gain stages remain active simultaneously.

The PRE/POST switch exclusively determines which parameter the INPUT knob controls.

Switching modes must trigger a smooth motorized rotation animation toward the stored position of the newly selected parameter, without affecting the audio signal or resetting either parameter.

### 3.4. High-Pass and Low-Pass Filters

Implement two independent filter controls positioned below the INPUT knob.

| Parameter | Specification |
|---|---|
| HPF | 20–1000 Hz |
| LPF | 1000–20000 Hz |
| Slope | 12 dB/octave |
| Frequency scaling | Logarithmic |
| Default state | Bypassed |

Both filters must provide smooth frequency adjustment, musical frequency responses, and complete bypass at their respective default positions.

---

## 4. DRIVE / SATURATION / EQ Section

This section consists of five shared vertical faders, a SAT/EQ mode selector, and a global DRIVE knob.

### 4.1. Global DRIVE

Implement a nonlinear saturation engine inspired by analog recording console preamplifiers and overdriven studio hardware.

The DRIVE control determines the intensity of the nonlinear processing across the entire frequency spectrum.

**Control range: 0–100%.**

| Drive | Target Character |
|---|---|
| 0% | Completely clean signal |
| 10–20% | Subtle analog warmth |
| 20–40% | Audible preamp saturation |
| 40–60% | Pronounced harmonic coloration |
| 60–80% | Heavily overdriven preamp |
| 80–100% | Aggressive, intense distortion |

The saturation should be highly responsive to incoming signal levels and playing dynamics.

The upper end of the DRIVE range must be capable of producing genuinely aggressive distortion suitable for creative sound design, distorted drums, bass guitars, vocals, and parallel processing.

DSP requirements:

- Smooth nonlinear transfer characteristics.
- Slightly asymmetric saturation.
- A musically balanced combination of even and odd harmonics.
- Progressive waveform compression.
- Input-level-dependent harmonic generation.
- Minimum 4× oversampling during nonlinear processing.
- High-quality anti-aliasing filtering.
- DC offset removal.
- Drive-dependent output gain compensation.
- Smooth transitions throughout the entire parameter range.
- Transparent processing at 0% DRIVE.

The DRIVE knob controls the intensity of saturation globally. The five SAT faders independently determine how much of that saturated signal is introduced within each frequency range.

### 4.2. Five-Band Saturation Mix

In SAT mode, each of the five faders controls the Dry/Wet balance between the clean and saturated signals within its assigned frequency range.

Use the following crossover frequencies as initial specifications:

| Band | Frequency Range |
|---|---|
| LOW | Below 120 Hz |
| LOW MID | 120–500 Hz |
| MID | 500 Hz–2 kHz |
| HIGH MID | 2–6 kHz |
| HIGH | Above 6 kHz |

Each fader operates on a percentage scale.

| Fader Position | Processing |
|---|---|
| 0% | Completely clean |
| 25% | 25% saturated signal |
| 50% | Equal clean and saturated signals |
| 75% | 75% saturated signal |
| 100% | Fully saturated signal |

Generate a clean signal path and a globally saturated signal path. Apply identical, phase-matched frequency decomposition to both paths.

Blend the corresponding frequency bands independently before recombining them.

For each band, use the following mixing principle:

```cpp
bandOutput = cleanBand * (1.0f - mix)
           + saturatedBand * mix;
```

The crossover architecture must provide accurate signal reconstruction, appropriate phase alignment, and latency compensation.

When all SAT faders are at 0%, the saturation stage must reproduce the clean signal. When all faders are at 100%, it must reproduce the fully saturated signal.

This architecture should allow users to heavily distort the midrange of a bass guitar while preserving clean low frequencies, for example.

### 4.3. Five-Band Equalizer

In EQ mode, the same five faders operate as a conventional graphic equalizer.

| Band | Center Frequency | Filter Type |
|---|---:|---|
| LOW | 80 Hz | Low Shelf |
| LOW MID | 300 Hz | Bell |
| MID | 1 kHz | Bell |
| HIGH MID | 3.5 kHz | Bell |
| HIGH | 10 kHz | High Shelf |

Specifications:

- Gain range of −12 dB to +12 dB.
- Default value of 0 dB.
- Bell filter Q of approximately 0.8.
- Smooth, musical frequency responses.
- Transparent processing at zero gain.
- Continuous, artifact-free parameter adjustment.

The EQ operates after the saturation stage.

### 4.4. SAT/EQ Mode Switching

The five graphical faders must control ten independent DSP parameters.

- Five saturation mix parameters.
- Five equalizer gain parameters.

The SAT/EQ selector determines which parameter bank is displayed and edited.

Both processing stages remain active simultaneously.

**Expected workflow**

1. The user adjusts the five saturation faders.
2. The user switches to EQ mode.
3. All five faders smoothly travel to their stored EQ positions, initially centered at 0 dB.
4. The previously configured saturation remains active.
5. The user adjusts the equalizer.
6. Switching back to SAT mode causes the faders to smoothly return to their previous saturation positions.
7. Both sets of parameters continue processing simultaneously.

Mode switching must preserve all parameter values and introduce no audible changes.

The global DRIVE knob remains accessible and operational in both modes.

### 4.5. Dynamic Fader Scales

The numerical scales surrounding the five faders must dynamically change according to the selected operating mode.

**SAT Mode**

- Percentage-based scale.
- Minimum value of 0%.
- Maximum value of 100%.
- Center position represents 50%.

**EQ Mode**

- Decibel-based scale.
- Minimum value of −12 dB.
- Maximum value of +12 dB.
- Center position represents 0 dB.

When switching modes, the numerical scales must smoothly crossfade into the newly selected scale while the faders perform their motorized movement.

The frequency band labels remain consistent across both modes.

---

## 5. FET Compressor

Develop an analog-inspired transistor-based compressor with a fast, punchy, dynamic, and musically aggressive character.

The sonic inspiration should come from classic FET studio compressors, particularly the responsiveness and transient behavior associated with 1176-style hardware.

The compressor should be capable of both subtle dynamic control and aggressive compression.

### 5.1. Controls

| Parameter | Range |
|---|---|
| THRESHOLD | −60 to 0 dBFS |
| ATTACK | 0.02–30 ms |
| RELEASE | 20–1500 ms |
| KNEE | 0–12 dB |
| RATIO | 2:1, 4:1, 8:1, 12:1, 20:1 |

Implement one large THRESHOLD knob, three smaller ATTACK, RELEASE, and KNEE knobs, and five mutually exclusive ratio selection buttons.

### 5.2. Threshold

Determines the signal level at which compression begins.

Lowering the threshold progressively increases gain reduction according to the selected ratio and knee characteristics.

### 5.3. Attack

Controls how quickly the compressor reacts to signals exceeding the threshold.

Use logarithmic parameter scaling to provide precise control over fast attack times.

### 5.4. Release

Controls how quickly gain reduction returns toward zero after the signal level decreases.

Use logarithmic parameter scaling and smooth envelope behavior.

### 5.5. Knee

Provides continuous adjustment between hard-knee and soft-knee compression.

- 0 dB produces a hard-knee response.
- 12 dB produces a gradual soft-knee transition.

### 5.6. Ratio

Implement five selectable compression ratios.

- **2:1** — Gentle compression and bus processing.
- **4:1** — General-purpose compression.
- **8:1** — Pronounced dynamic control.
- **12:1** — Aggressive compression.
- **20:1** — Heavy compression and limiting-style behavior.

Only one ratio button may be selected at a time.

### 5.7. Internal Processing

Implement the following features:

- FET-inspired gain reduction behavior.
- Fast and stable envelope detection.
- Subtle transistor-style harmonic coloration.
- Automatic makeup gain.
- Fully linked stereo detection.
- Stable transient handling.
- Smooth parameter transitions.
- Accurate gain reduction calculation.

Automatic makeup gain should compensate for the perceived level loss caused by compression without introducing excessive gain, audible pumping, or unnecessary amplification during silence.

### 5.8. Gain Reduction Meter

Implement an analog-style gain reduction meter displaying the actual gain reduction applied by the compressor before makeup gain.

The meter must feature:

- Realistic mechanical needle ballistics.
- Smooth acceleration and deceleration.
- Natural mechanical damping.
- Subtle physical inertia.
- Accurate gain reduction reporting.
- Smooth return to the resting position.

The compressor must remain limited to the specified controls. No additional user-adjustable compressor parameters are required.

---

## 6. OUTPUT Section

The final processing section provides global parallel mixing, output gain adjustment, automatic loudness matching, brickwall limiting, and signal metering.

### 6.1. Global MIX

Implement a global Dry/Wet control that blends the original input signal with the fully processed signal after compression.

| Position | Result |
|---|---|
| 0% | Original input signal |
| 50% | Equal dry and processed signals |
| 100% | Fully processed signal |

The dry signal must be captured before the INPUT PRE stage.

Ensure accurate latency compensation and appropriate phase alignment between both signal paths.

OUTPUT GAIN, MATCH, and LIMITER remain active after the global MIX stage.

### 6.2. OUTPUT GAIN

Implement a dedicated output gain control.

- Range of −24 dB to +24 dB.
- Default value of 0 dB.
- Smooth gain adjustment.
- Positioned before MATCH and LIMITER.

The OUTPUT knob also determines how strongly the final limiter is driven.

### 6.3. MATCH — Automatic Loudness Matching

Implement a one-button loudness matching system that allows users to compare processed and unprocessed audio at approximately equal perceived loudness.

When the MATCH button is pressed during playback:

1. Measure the original input signal and processed output signal simultaneously for five seconds.
2. Calculate integrated loudness using ITU-R BS.1770-compliant LUFS measurement.
3. Determine the loudness difference between both signals.
4. Calculate and smoothly apply the required gain compensation.
5. Maintain the calculated compensation until MATCH is disabled or a new measurement is initiated.

Measure the processed signal after OUTPUT GAIN and before MATCH compensation and limiting.

**Measurement example**

| Measurement | Value |
|---|---:|
| Original Input | −18 LUFS |
| Processed Signal | −13 LUFS |
| MATCH Compensation | −5 dB |

### 6.4. MATCH Button Illumination

The MATCH button must feature an integrated illuminated indicator with three operating states.

| State | Visual Behavior |
|---|---|
| Disabled | Illumination off |
| Measuring | Smoothly pulsing amber illumination |
| Active | Continuous amber illumination |

During the five-second measurement period, the button should pulse smoothly, simulating the illumination behavior of a physical studio hardware button.

Once measurement is complete, the illumination becomes constant.

Pressing the active button disables compensation and smoothly restores the uncompensated gain.

Additional requirements:

- A subsequent activation initiates a new measurement.
- Reject invalid measurements during silence.
- Apply safe compensation limits.
- Smoothly transition between compensation values.
- Preserve the original OUTPUT knob position.
- Store the active compensation value within the plugin state.
- Avoid generating invalid compensation values when playback stops.

MATCH must operate as a measurement-based, fixed gain correction system. Once measurement is complete, the compensation remains constant.

### 6.5. Brickwall Limiter

Implement a transparent, mastering-style brickwall limiter inspired by the simplicity and functionality of classic digital peak limiters such as the Waves L2.

User controls:

- LIMITER ON/OFF.
- CEILING adjustable from −12 to 0 dBTP.

Internal processing requirements:

- High-quality lookahead processing.
- Program-dependent automatic release.
- Minimum 4× oversampled True Peak detection.
- Intersample peak protection.
- Fully linked stereo processing.
- Accurate ceiling enforcement.
- Smooth gain reduction.
- Minimal distortion and transient degradation.
- Dedicated LED-based limiter gain reduction meter.

The OUTPUT GAIN control determines the amount of signal entering the limiter. A separate limiter threshold control is unnecessary.

The limiter must remain the final audio processing stage.

### 6.6. Signal Metering

Implement a dual-channel stereo LED level meter with the following functionality:

- IN/OUT source selection.
- Independent left and right channel metering.
- Peak hold.
- Clipping indication.
- Accurate real-time signal monitoring.
- Natural meter decay behavior.

IN mode measures the original plugin input.

OUT mode measures the final signal after all processing stages, including the limiter.

---

## 7. Motorized Hardware-Style Control Animation

Implement realistic motorized hardware-style animations for all shared controls when switching between parameter banks.

The intended experience should closely resemble operating a premium studio mixing console equipped with motorized faders and automated control recall.

### 7.1. Motorized INPUT Knob

When switching between PRE and POST modes, the INPUT knob must smoothly rotate from its current displayed position to the stored position of the newly selected parameter.

The movement should resemble a physically motorized rotary potentiometer.

**Example**

- PRE is set to +12 dB.
- POST is set to −6 dB.
- The user switches from PRE to POST.
- The knob smoothly rotates counterclockwise from +12 dB to −6 dB.
- Switching back smoothly rotates the knob to +12 dB.

Both underlying gain values remain unchanged throughout the entire movement.

### 7.2. Motorized SAT/EQ Faders

When switching between SAT and EQ modes, all five faders must smoothly travel to their respective stored positions, simulating the motorized faders found on professional studio mixing consoles.

Each fader must move independently according to the distance between its current and target positions.

**Example**

| Band | SAT Position | EQ Position |
|---|---:|---:|
| LOW | 85% | +3 dB |
| LOW MID | 30% | −4 dB |
| MID | 100% | +2 dB |
| HIGH MID | 65% | −6 dB |
| HIGH | 15% | 0 dB |

When switching to EQ mode, every fader must physically appear to travel toward its corresponding EQ position.

When switching back to SAT mode, every fader must return to its previously stored saturation position.

The movements should begin simultaneously, with natural differences in travel speed and duration based on the distance each fader needs to cover.

### 7.3. Animation Characteristics

All motorized movements must feature:

- Smooth acceleration and deceleration.
- Natural mechanical movement.
- Subtle physical inertia.
- Distance-dependent movement duration.
- Approximately 250–400 ms travel time for substantial movements.
- Shorter travel times for small position changes.
- Fluid animation at 60 FPS or higher where supported.
- Frame-rate-independent animation timing.
- Exact final positioning.
- No instantaneous position jumps.
- No excessive bouncing or artificial overshoot.
- No unnecessary movement when both positions are identical.

Use a smooth interpolation curve such as a minimum-jerk trajectory to create realistic acceleration and deceleration.

A suitable interpolation function is:

```cpp
float motorizedEase(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);

    return t * t * t
         * (10.0f + t * (-15.0f + 6.0f * t));
}
```

The animation must use elapsed time to calculate movement progress independently of the current UI refresh rate.

### 7.4. Dynamic Scale Animation

During SAT/EQ switching, the numerical scales must transition smoothly between percentage and decibel markings.

The previous scale should gradually fade out while the newly selected scale fades in.

The scale transition must be synchronized with the motorized fader movement.

By the time the faders reach their target positions, the new scale must be fully visible and accurately aligned.

### 7.5. User Interaction During Animation

All motorized animations must remain interruptible.

If the user manually grabs a moving fader or knob:

- Immediately stop the current animation for that control.
- Transfer control to the user.
- Begin manual movement from the current displayed position without a visual jump.
- Apply intentional user adjustments to the newly selected parameter.

If the user performs several consecutive mode changes, the animation must smoothly redirect from its current displayed position toward the latest target position.

Avoid restarting animations from outdated positions.

### 7.6. Audio Processing Independence

**Motorized animation must operate exclusively within the graphical interface.**

Maintain separate representations for:

- Actual DSP parameter values.
- Current graphical control positions.
- Target graphical control positions.
- Animation progress.

The following requirements are mandatory:

- Both parameter banks remain active throughout the animation.
- Animation must never modify underlying DSP parameter values.
- No audible gain changes during mode switching.
- No parameter sweeps caused by graphical movement.
- No clicks, pops, or audible artifacts.
- No unintended DAW automation events.
- No unnecessary host parameter notifications.
- No audio-thread dependency on graphical animation.
- The displayed control must always settle at the correct stored parameter position.
- No artificial motor sound effects.

---

## 8. Default Parameter Values

| Parameter | Default Value |
|---|---:|
| INPUT PRE | 0 dB |
| INPUT POST | 0 dB |
| INPUT Mode | PRE |
| HPF | OFF |
| LPF | OFF |
| DRIVE | 0% |
| SAT LOW | 100% |
| SAT LOW MID | 100% |
| SAT MID | 100% |
| SAT HIGH MID | 100% |
| SAT HIGH | 100% |
| EQ LOW | 0 dB |
| EQ LOW MID | 0 dB |
| EQ MID | 0 dB |
| EQ HIGH MID | 0 dB |
| EQ HIGH | 0 dB |
| SAT/EQ Mode | SAT |
| THRESHOLD | 0 dBFS |
| ATTACK | 10 ms |
| RELEASE | 100 ms |
| KNEE | 3 dB |
| RATIO | 4:1 |
| MIX | 100% |
| OUTPUT | 0 dB |
| MATCH | OFF |
| LIMITER | OFF |
| CEILING | −1 dBTP |
| Meter Mode | OUT |

The saturation faders default to 100% so that increasing DRIVE immediately introduces saturation across the full frequency spectrum.

The plugin should initialize with a transparent, unity-gain signal path under normal operating levels.

---

## 9. Graphical User Interface

The final graphical user interface design, TULQ Audio logo, Tulcompressor branding, and visual reference materials will be uploaded separately.

Follow the supplied design as closely as possible, preserving its proportions, materials, typography, control placement, lighting, and overall visual identity.

All interactive elements must be individually functional and independently rendered or animated.

The uploaded reference image must serve as the visual direction for the complete interactive interface.

The numerical ranges and parameter specifications defined in this document take priority over illustrative scale markings appearing in the reference image.

---

## 10. Technical Requirements

### 10.1. DSP Architecture

Develop a modular, maintainable DSP architecture with independent processing modules for:

- Input gain.
- Input filtering.
- Nonlinear saturation.
- Multiband frequency decomposition.
- Saturation mixing.
- Equalization.
- FET compression.
- Parallel processing.
- Loudness measurement.
- Gain compensation.
- True Peak limiting.
- Metering.

Each module must be independently testable and reusable.

### 10.2. Real-Time Performance

- Fully real-time-safe audio processing.
- No dynamic memory allocation on the audio thread.
- No blocking operations or mutex locks on the audio thread.
- No file operations on the audio thread.
- Efficient CPU and memory usage.
- Denormal protection.
- NaN and infinity protection.
- Smooth parameter interpolation.
- Sample-rate-independent processing.
- Support for sample rates from 44.1 kHz to 192 kHz.
- Support for variable buffer sizes.
- Correct latency reporting and host delay compensation.
- Stable behavior during playback, automation, and offline rendering.
- Consistent latency when enabling or disabling processing stages wherever possible.

### 10.3. Parameter Management

All audio processing parameters must support:

- Independent DAW automation.
- Persistent parameter storage.
- Preset saving and loading.
- Complete session recall.
- Consistent parameter identifiers.
- Accurate synchronization between DSP and graphical controls.
- Smooth automation playback.
- Double-click parameter reset to default values.
- Fine adjustment using a modifier key.

Shared graphical controls must retain independent underlying parameters.

Changing the visible parameter bank must never overwrite stored values or interrupt automation.

### 10.4. GUI Performance

- Hardware-accelerated rendering where appropriate.
- High-DPI and Retina display support.
- Smooth and efficient graphical animations.
- Responsive mouse interaction.
- Efficient graphical resource caching.
- Independent GUI and audio processing threads.
- Efficient rendering when multiple plugin instances are open.
- Suspend unnecessary graphical animation processing when the editor is closed.
- Preserve visual quality when resizing the interface.

### 10.5. Platform Compatibility

Provide the following plugin builds:

| Platform | Format | Architecture |
|---|---|---|
| Windows | VST3 | x64 |
| macOS | VST3 | Apple Silicon arm64 |
| macOS | AUv2 | Apple Silicon arm64 |

Ensure compatibility with major DAWs, particularly:

- Logic Pro
- FL Studio
- Ableton Live
- Cubase
- REAPER
- Studio One

---

## 11. Testing and Validation

Perform comprehensive DSP and graphical interface testing using generated test signals and real-world audio material.

### Audio Processing Validation

- Frequency response of all filters.
- Harmonic generation across the DRIVE range.
- Independent operation of all five saturation bands.
- Accurate crossover reconstruction.
- SAT/EQ parameter independence.
- PRE/POST parameter independence.
- Audio transparency during parameter bank switching.
- Compressor transfer curves and ratio accuracy.
- Attack, release, and knee behavior.
- Gain reduction meter accuracy.
- Dry/Wet phase and latency alignment.
- LUFS measurement accuracy.
- MATCH compensation accuracy.
- True Peak limiter ceiling compliance.
- Stereo image preservation.
- Automation behavior.
- Preset and session recall.
- CPU consumption.
- Stability across supported sample rates and buffer sizes.

### Graphical Interface Validation

- Smooth motorized fader movement.
- Smooth motorized INPUT knob rotation.
- Accurate parameter position recall.
- SAT/EQ scale crossfading.
- Rapid consecutive mode switching.
- Manual interaction during motorized movement.
- Accurate button illumination states.
- MATCH measurement indication.
- Analog needle movement.
- LED meter responsiveness.
- Consistent animation timing across different refresh rates.
- Correct synchronization between graphical and DSP parameter values.

Use null tests, frequency sweeps, impulse responses, harmonic analysis, transient signals, and loudness measurements where appropriate.

---

## 12. Deliverables

Provide:

- Complete, organized C++ source code.
- Modular DSP implementation.
- Complete parameter management system.
- Fully interactive graphical user interface.
- Motorized control animation system.
- VST3 and AUv2 integration.
- CMake build configuration.
- Platform-specific build instructions.
- Automated DSP tests.
- Technical documentation.
- Compiled plugin binaries for each available target platform.
- A detailed validation report containing measured results and platform-specific build status.

Every implemented control must be connected to functional audio processing or its specified interface behavior.

All processing stages must be production-ready, fully integrated, and designed for professional music production.

Do not introduce additional processing modules, controls, or visual elements beyond the supplied specification and design without approval.

**The primary development priorities are sound quality, musical character, realistic hardware interaction, intuitive operation, processing accuracy, stability, and CPU efficiency.**

**Tulcompressor should feel like a premium piece of physical studio hardware brought into the digital production environment.**
