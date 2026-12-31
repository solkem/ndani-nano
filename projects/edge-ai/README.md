# Ndani Nano Edge AI

Machine learning education platform for Arduino BLE — students train gesture recognition models in the browser and deploy them to real hardware.

## Overview

Ndani Nano Edge AI enables 5th-grade students to collect motion data, train a neural network in their browser, and deploy it to an Arduino Nano 33 BLE for real-time inference. The system teaches core ML concepts through hands-on experience with real hardware.

The current app includes the Spec v2 classroom flow: connection recovery, persistent sessions, knowledge checkpoints, and a final portfolio artifact.

## Vision extension (experimental)

The [vision extension roadmap](docs/VISION_EXTENSION_ROADMAP.md) records the independent-review recommendations, engineering gates, and a standalone local webcam Vision Lab. The XIAO camera integration and managed Chromebook validation are not yet complete. This is not an Edge Impulse workflow.

Firmware v1.2 includes a built-in LED demonstration and powered inference after BLE disconnect; models are still RAM-only. These changes require physical-board validation before classroom use.

## Features

- **Custom Gestures**: Students name their own gestures (2-8 classes) — not locked to presets
- **Final Project Brief + Portfolio**: Students reflect after testing and export/share a final artifact
- **Preview Stage**: Dedicated "What the AI sees" page with live sensor exploration challenges
- **Live Sensor Display**: Collapsible "See what the AI sees" panel shows raw numbers during recording
- **Checkpoint Gates**: 4 short concept checks with teacher override (`Ctrl+Shift+U`) logging
- **Session Recovery**: IndexedDB persistence restores student work after accidental refresh
- **Reconnect UX**: Connection state pill + reconnect modal + user-action fallback for Web Bluetooth limits
- **Badges + Journal**: Lightweight engagement system and design reflection prompts
- **Friendly Device Names**: Each Arduino shows as `NdaniEdgeAI-1`, `NdaniEdgeAI-2`, etc. via configurable lookup table
- **Kid-Friendly UX**: Celebratory feedback, gentle quality validation, step-by-step wizard flow
- **In-Browser Training**: TensorFlow.js trains the model entirely in Chrome — no server needed
- **Over-the-Air Deployment**: Upload trained models to Arduino via Bluetooth
- **Hardware Auto-Detection**: Supports both Rev1 (LSM9DS1) and Rev2 (BMI270) boards

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                        Web App (Browser)                         │
│  React + TypeScript + TensorFlow.js + Tailwind CSS              │
│  - Stage flow + checkpoints + portfolio export                   │
│  - BLE connection state machine + recovery/persistence           │
│  - Collect data → Train in browser → Upload to Arduino           │
└─────────────────────────────────────────────────────────────────┘
                              │ BLE
                              ▼
┌─────────────────────────────────────────────────────────────────┐
│                   Arduino Nano 33 BLE Sense                      │
│  C++ with SimpleNN inference engine                              │
│  - Read IMU sensor data (accelerometer + gyroscope)             │
│  - Run neural network inference on-device                        │
│  - Send predictions back to web app                              │
└─────────────────────────────────────────────────────────────────┘
```

## Student Workflow

```
Connect → Preview → Collect → Train/Deploy → Test → Project Brief → Portfolio
```

1. **Connect** — Plug in Arduino, pair via Bluetooth in Chrome
2. **Preview Sensors** — Explore ax/ay/az and gx/gy/gz with student-paced mini challenges
3. **Collect** — Name gestures and record labeled samples
4. **Train/Deploy** — Collect separate test examples, train in browser, check reserved examples, and upload model via BLE
5. **Test** — Run live inference + challenge scoring
6. **Project Brief** — Capture final reflection (student name, project name, problem, use case)
7. **Portfolio** — Review outcomes and export/share student artifact

Knowledge gates appear at key transitions:
- `Preview -> Collect` (sensor understanding)
- `Collect -> Train` (gesture separability)
- `Train -> Test` (confidence meaning)
- `Test -> Project Brief` (Edge AI concept reinforcement)

## Project Structure

```
projects/edge-ai/
├── firmware/                    # Arduino C++ code (PlatformIO)
│   ├── src/
│   │   ├── main.cpp            # BLE setup, main loop, device naming
│   │   ├── config.h            # Configuration, device name mapping
│   │   ├── simple_nn.cpp/h     # Hand-written neural network engine
│   │   ├── inference.cpp/h     # Sliding window + normalization
│   │   ├── flash_storage.cpp/h # RAM upload buffer + CRC/format validation
│   │   ├── sensor_bmi270.cpp   # BMI270 IMU driver (Rev2)
│   │   └── sensor_lsm9ds1.cpp  # LSM9DS1 IMU driver (Rev1)
│   └── platformio.ini
├── web-app/                     # React + TypeScript + Vite
│   ├── src/
│   │   ├── pages/
│   │   │   ├── ConnectPage.tsx  # BLE device connection
│   │   │   ├── ProjectBriefPage.tsx # Final reflection after test phase
│   │   │   ├── PreviewPage.tsx  # Sensor exploration + mini challenges
│   │   │   ├── CollectPage.tsx  # Gesture setup + data recording
│   │   │   ├── TrainPage.tsx    # Model training + deployment
│   │   │   ├── TestPage.tsx     # Live inference testing
│   │   │   └── PortfolioPage.tsx # Final project artifact/export
│   │   ├── state/
│   │   │   ├── connectionStore.ts # Connection UI state + reconnect signals
│   │   │   └── sessionStore.ts    # Session state + persistence actions
│   │   ├── storage/
│   │   │   ├── db.ts              # IndexedDB stores + migration
│   │   │   └── schema.ts          # Session/sample/journal schema
│   │   ├── data/
│   │   │   └── knowledgeChecks.ts # Checkpoint question bank
│   │   ├── services/
│   │   │   ├── bleService.ts        # BLE connection management
│   │   │   ├── trainingService.ts   # TensorFlow.js training
│   │   │   └── bleModelUploadService.ts # OTA model upload
│   │   ├── badges/
│   │   │   └── badges.ts            # Badge metadata
│   │   └── config/
│   │       └── constants.ts     # Shared constants (must match firmware)
│   └── package.json
└── docs/
    ├── CLASSROOM_GUIDE.md                    # 3-hour lesson plan
    ├── STUDENT_HANDOUT.md                    # One-page student worksheet
    ├── NDANI_EDGE_AI_COMPLETE_SPEC_V2.md    # Spec v2 implementation source of truth
    ├── build_slides.py                       # Rebuilds classroom slide deck
    ├── build_classroom_guide_pdf.py          # Rebuilds classroom PDF from markdown
    └── AI_CONTEXT.md                         # Context handoff doc for AI agents
```

## Quick Start

### Firmware

```bash
cd projects/edge-ai/firmware  # From repository root
pio run -t upload    # Build and flash to Arduino
pio device monitor   # View serial output (115200 baud)
```

### Web App

Run locally or deploy your own fork via GitHub Pages. See [customization and deployment](CUSTOMIZE.md).

```bash
cd projects/edge-ai/web-app  # From repository root
npm ci
npm run dev          # Start dev server at localhost:5173
npm test             # Run unit tests
npm run build        # Type-check + production build
```

Open in **Chrome** (BLE requires Chromium). Connect to your Arduino and follow the wizard.

## Technology Stack

| Component | Technology |
|-----------|-----------|
| Hardware | Arduino Nano 33 BLE Sense (Rev1/Rev2) |
| Firmware | PlatformIO + SimpleNN (hand-written inference engine) |
| Communication | Web Bluetooth (25Hz, int16, CRC-8) |
| Web App | React 19 + TypeScript + Vite + Tailwind CSS |
| ML Training | TensorFlow.js (in-browser) |
| Model Format | SimpleNN (dense layers, float32 weights) |

## Neural Network

```
Input: 600 values (100 timesteps × 6 axes)
  → Flatten
  → Dense(32, ReLU)
  → Dense(N, Softmax)    # N = number of gesture classes
  → Prediction
```

Trained in ~30 seconds on a laptop. Model size: ~78 KB. Inference on Arduino: real-time.

## Adding Classroom Arduinos

Each board auto-detects its hardware ID. Map it to a friendly number in `firmware/src/config.h`:

```cpp
static const DeviceMapping DEVICE_MAP[] = {
  {0x0000, 0},  // Disabled sentinel; keep this entry
  // Add your own {hardware ID, classroom number} pairs here.
};
```

Flash the same firmware to all boards — each resolves its own name at boot.

## Documentation

- [Classroom Guide](docs/CLASSROOM_GUIDE.md) — 3-hour lesson plan with The Swap Challenge contest
- [Student Handout](docs/STUDENT_HANDOUT.md) — One-page student worksheet (Preview/Train/Test first, full brief at end)
- [Spec v2](docs/NDANI_EDGE_AI_COMPLETE_SPEC_V2.md) — Implementation source of truth for current app architecture
- [AI Context](docs/AI_CONTEXT.md) — Complete project context for AI agents
- [Neural Network Basics](firmware/docs/NEURAL_NETWORK_BASICS.md) — Educational explanation for students
- [PlatformIO Cheat Sheet](docs/platformio_cheatsheet.html) — Open in a browser and print to PDF
- [CLAUDE.md](CLAUDE.md) — AI assistant development context

### Rebuild Classroom Assets

```bash
cd projects/edge-ai  # From repository root
# Rebuild 5-slide classroom deck
python3 -m pip install python-pptx
python3 docs/build_slides.py

# Rebuild printable classroom guide PDF from markdown
python3 docs/build_classroom_guide_pdf.py
```

## License

[MIT](../../LICENSE). Fork, customize, and share under the license terms.
