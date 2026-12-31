# Ndani Nano

An open-source home for Arduino Nano projects, hands-on electronics and embedded intelligence. Ndani Nano is designed for experimentation, education and practical applications at the edge.

## Projects

| Project | Description | Hardware |
| --- | --- | --- |
| [Edge AI](projects/edge-ai/) | Classroom-ready learning platform: collect motion data, train a neural network in a browser, deploy via Bluetooth, and test inference on the board. | Arduino Nano 33 BLE Sense Rev1/Rev2 |

Start with the [Edge AI quick start](projects/edge-ai/#quick-start) or [school customization guide](projects/edge-ai/CUSTOMIZE.md). Educators can use the [classroom guide](projects/edge-ai/docs/CLASSROOM_GUIDE.md) and [student handout](projects/edge-ai/docs/STUDENT_HANDOUT.md).

The [experimental vision extension roadmap](projects/edge-ai/docs/VISION_EXTENSION_ROADMAP.md) covers the motion foundations, webcam lab, and staged XIAO feasibility testing. Vision hardware is not yet supported in the classroom app.

## Repository layout

```text
ndani-nano/
├── projects/
│   └── edge-ai/
│       ├── firmware/    # C++ / PlatformIO
│       ├── web-app/     # React / TensorFlow.js
│       ├── docs/        # Classroom and technical materials
│       └── CUSTOMIZE.md
├── .github/workflows/  # Build, test and deployment
└── LICENSE
````

Future Nano projects belong in their own directories under `projects/`, with hardware requirements, firmware, tests, and a README.

## License

[MIT](LICENSE). Schools, learners, developers and makers are welcome to fork, adapt, and redistribute the project under the license terms. Dependencies retain their respective licenses.

Maintained by [Solomon Kembo](https://github.com/solkem).
