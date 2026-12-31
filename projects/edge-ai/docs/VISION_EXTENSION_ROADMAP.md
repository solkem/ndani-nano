# Ndani Nano vision extension — engineering and classroom validation

Status: experimental, not classroom-certified. This document records decisions from the independent review and the first implementation. No managed student Chromebook, physical Nano, XIAO camera, or child trial has been validated by this change.

## Goal
Give fifth graders a reason to build: teach a model, deploy it, and see a physical device react. Motion and vision are different modalities; a successful motion project does not invalidate vision. Keep training local to the browser, preserve our own open-source platform, and use actual microcontroller inference rather than a browser pretending to be a board.

## Two parallel tracks

| Gate | Work | Evidence and decision |
| --- | --- | --- |
| N1 motion | Separate fresh captures from fit; show practice versus new-example accuracy. Firmware v1.2 keeps running while powered in inference mode; the first non-Idle class **only if it is index 0** powers the built-in LED at confidence ≥80%. | Flash each Nano revision; demonstrate LED on the intended class and off for other classes/idle, disconnect Bluetooth while maintaining USB power, reconnect and compare predictions. No external wiring yet. |
| N2 learning | Compare short, matched motion and object-photo tasks. Give both a visible outcome and meaningful student choice; observe the effect of a physical output separately from the sensing modality. | Same approximate time and teacher help, order varied if feasible. Track completion, independent steps, adult interventions, time to first success, engagement, explanation of train/test/inference, and misconceptions. Webcam-only vision is not board inference. |
| A transport | Two XIAO ESP32S3 Sense or XIAOML core kits (verify exact camera and SKU before buying); teacher preflashes a USB serial sketch. | On an actual managed student Chromebook, exercise Web Serial chooser, reconnect, reset, and frame integrity across repeated sessions. Record firmware ID, USB VID/PID, camera sensor, Chrome version, policy, data cable and actual frame rate. Start with one device then two. |
| B training | Isolated browser Vision Lab (present in this change) using a 24×24 grayscale dense network. Compare compact CNN only if it improves independent generalization enough to justify added complexity. | Engineer captures ≥40 independent fresh photos/class across sessions, lighting, angles, objects/background. Separate training and evaluation before augmentation or tuning; use a newly captured final set after tuning. Report counts, per-class recall, confusion matrix, model bytes, peak RAM, training and inference latency. Student lab uses 5+ train and 3+ reserved examples per class as a formative exercise only. |
| C1 transfer & parity | Define versioned binary model/frame protocol with length, dimensions, label order, preprocessing ID and CRC; use USB serial. Board capture and browser preprocessing must match. | Compare identical raw frames through both paths, including pixel values and full probability vectors (tolerance stated before test), not just top class. Upload a browser-trained model and classify live camera frames on the board. |
| C2 autonomy | Power board via safe USB power source, disconnect the Chromebook. | Observe actual physical output for new objects without browser connection. Retain no raw photos by default. |
| C3 persistence | Design and implement validated flash slots/versioning; commit only after integrity verification. | Reboot and verify model identity and predictions; explicit teacher reset removes student model data. Nano RAM transaction improvement is not flash persistence. |
| C4 recovery | Interrupt upload, corrupt CRC/header, use wrong format or power-cycle mid-write. | Previous known-good model remains usable or safe no-model state; no output when invalid/stale. Record recovery steps and time. |
| D classroom readiness | Heat, cable strain relief, power, safe output/enclosure, reset, six stations. | Review surface temperatures in intended enclosure and workload; school safety policies and actual supervision determine clearance. Check multiple managed Chromebooks and teachers. |
| E grade-5 pilot | Small supervised classroom trial after safety and engineering gates. | Compare learning and engagement results; decide whether to integrate vision into the core app and scale purchases. No mass buying until pilot evidence. |

A failed N1 or A–C gate means fix or redesign the affected capability, not abandon the other track. A successful webcam lab supports educational exploration but cannot establish microcontroller feasibility. Integrate the production UI only after gates A–C and educational value are demonstrated; conduct D before any student physical-board pilot.

## First implementation

- Existing motion learner uses independent reserved examples, with explicit train/test labels. No validationSplit on augmented rows. Browser evaluation scores only held-out real examples with at least two per class. Reusing this score to tune a model makes it formative; obtain another final test set. Confidence is not accuracy. A synthetic Idle class is not valid test coverage.
- Nano firmware retains the BLE protocol and existing model format. On disconnect, pending RAM uploads are canceled; the inference window resets and independent inference resumes after fresh samples. A malformed staged model does not overwrite the existing model. Power loss still clears all RAM state. On the board, select TRAIN/UPLOAD, then the on-board Test mode before disconnecting. A fresh inference window takes roughly four seconds at 25 Hz. Return to Collect mode to stop the demonstration. Only the built-in LED is supported; no relay, servo or motor is wired or approved.
- The browser Vision Lab deliberately lives outside the production app entry point. Start it from a local development server:

  ```sh
  cd projects/edge-ai/web-app
  npm ci
  npm run dev
  ```

  Open the local server's `/vision-lab.html` (normally http://localhost:5173/vision-lab.html). Use two objects plus background. Train with varied views, then collect fresh test photos. The webcam permission is requested only when Start camera is clicked. All photo tensors remain in RAM; closing/reloading clears them. Diagnostic JSON is downloadable; it is **not** compatible with the motion firmware or a XIAO deployment format. No student accounts or external AI training service.

## Vision contract v1 (experimental)
- Browser webcam capture center-crops a square and resizes it to 24×24 using canvas. Capture scaling may differ from the board; parity is an open gate.
- Per-pixel luma: (77R + 150G + 29B + 128) >> 8, then divide by 255; row-major; alpha ignored. No contrast normalization in baseline. Evaluate normalization as an explicit experiment with isolated test sets.
- Dense network: 576 input values, 32 ReLU hidden units, 3 softmax classes; 18,563 parameters, 74,252 bytes float32 weights/biases before metadata. Export TF.js dense kernels input-major. A board runtime must explicitly handle/transpose this layout.
- Firmware next: identify camera sensor and supported frame formats; implement teacher-only camera preview protocol with checksummed, sequenced frames; test browser receiving and decoding. Define model manifest, validate dimensions/weights, implement on-device dense inference, parity vectors, safe physical output, and transactional nonvolatile storage on target. Avoid adding a new dependency to the student motion workflow.
- Future common app abstractions: device capability descriptor, modality-specific preprocessing and training, transport, deployment/status, output mapping, session schema migration and modality-specific portfolio. Keep vision captures separate from motion schema until migration and privacy review are designed.

## Evidence capture
For every gate record test ID, date, commit, exact hardware and OS/browser, setup, expected result, actual result, pass/fail, latency/counts/temperature where relevant, and artifact or screenshot location. Mark not run distinctly from fail. Use object-only data and anonymized aggregate classroom evidence; no faces, biometric identification, student names or cloud image uploads. Do not represent automated synthetic-data tests as classroom results.

## First purchase decision
Prototype only: two same-variant camera boards/kits, known USB data cables, vendor-supplied heat mitigation, simple stands/enclosures. The core XIAOML kit may offer a useful display/IMU; confirm actual price and components before procurement. Skip the optional SD toolkit initially. Existing Nano boards and webcams cover the classroom comparison without new class-set hardware.
