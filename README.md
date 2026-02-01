# 1073 PRE - Vintage-Style EQ Plugin

A JUCE-based audio plugin emulating the classic 1073 preamp/EQ module with modern interactive features.

> **Single source of truth:** This README is the authoritative project overview and documentation index.

## About the Neve 1073 (Technical Overview)
The original Neve 1073 is a transformer‑balanced, discrete class‑A preamp/EQ module known for musical saturation and broad, characterful EQ. Common characteristics:

- **Signal path**: Transformer‑balanced input/output with discrete class‑A gain stages
- **EQ topology**: Inductor‑based mid band, stepped frequency selections, gentle shelves
- **Saturation character**: Smooth, low‑order harmonic enrichment from transformers and class‑A stages, with gentle compression when driven

### 1073 80‑Series Preamp & EQ (Reference Specs)
- **Gain**: Line/Mic level control with up to 80 dB of gain
- **High shelf**: ±16 dB at 12 kHz (fixed frequency)
- **Mid peak**: ±18 dB, fixed Q, selectable centers at 0.36, 0.7, 1.6, 3.2, 4.8, 7.2 kHz
- **Low shelf**: ±16 dB, selectable centers at 35, 60, 110, 220 Hz
- **High‑pass filter**: 18 dB/oct, switchable at 50, 80, 160, 300 Hz
- **Phase**: Polarity reverse (180°)
- **EQL**: EQ in/out switch

This project aims to emulate those behaviors while providing a modern, visual workflow.

## Quick Start (Windows)
1. Open `1073_pre.jucer` in Projucer
2. Generate the Visual Studio project
3. Open `Builds/VisualStudio2022/1073_pre.sln`
4. Build **Release | x64**
5. Output: `Builds/VisualStudio2022/x64/Release/VST3/1073_pre.vst3`

## Features
### Signal Chain
- **Input Gain**: -24dB to +24dB with soft-clipping saturation
- **3-Band Parametric EQ**:
  - Low Shelf (20Hz - 400Hz)
  - Mid Peak (200Hz - 7kHz)
  - High Shelf (2kHz - 18kHz)
- **Output Trim**: -24dB to +24dB

### Interactive EQ Graph
- **Real-time spectrum analyzer** with auto-scaling FFT display
- **Draggable frequency handles** to change band center frequency
- **Mouse wheel Q control** to adjust curvature (bandwidth)
- **Live EQ curve overlay** for combined response

## UI Controls (Non-Obvious Behavior)
- **EQ Graph Handles**:
  - Drag left/right to move frequency center
  - Mouse wheel over a handle adjusts **Q (curvature)**
- **Knobs**:
  - Low/Mid/High knobs control **gain** only
  - Frequency/Q are handled in the EQ graph
- **Settings Button (SET)**:
  - Opens color panel for knob tints
  - Toggle tooltips on/off

## Documentation Index
- **Knob sprite migration**: `MIGRATION_COMPLETE.md`
- **Art reference README**: `1073_pre__art referemce only/README.md`
- **Build notes**: `1073_pre__art referemce only/BUILD_COMPLETE.md`
- **Local reference images (ignored by git)**: `reference images/`

## Roadmap (Audio Quality Focus)
Priority is sound quality after documentation/UI clarity. Planned improvements:
1. **Saturation refinement**: oversampled soft-clipper and drive calibration
2. **Filter coefficient smoothing**: reduce zipper noise on fast automation
3. **EQ accuracy**: verify shelf/peak curves against analog reference targets
4. **Noise floor & headroom**: calibrated reference level and output trim headroom

## License
TBD

## Credits
Built with JUCE (https://juce.com)
