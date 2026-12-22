# Adapt Edge AI to your school

This project is school-neutral by default. Fork the repository and make changes in `projects/edge-ai/`. The MIT license allows reuse and modification; preserve its notice. Third-party dependencies retain their own licenses.

## 1. Brand the app

- Edit `web-app/src/config/branding.ts` for the visible app name, logo filename, and accessible logo description.
- Put a school-approved logo in `web-app/public/` and update the favicon, title and description in `web-app/index.html` to match.
- Adjust colors in `web-app/tailwind.config.js` and `web-app/src/index.css` if desired.
- Keep the application name free of student names or other personal information.

## 2. Prepare boards

- Use Arduino Nano 33 BLE Sense Rev1 or Rev2 and install PlatformIO. See [firmware instructions](firmware/README.md).
- From the project directory run `cd firmware`, then `pio run -e nano33ble_rev1 -t upload` or `pio run -e nano33ble_rev2 -t upload` for the correct board.
- By default the board advertises as `NdaniEdgeAI-XXXX` (a short hardware-derived ID). Label each board accordingly, or use the serial monitor (`pio device monitor`) to discover its ID and add classroom-number mappings in `firmware/src/config.h`. The mapping starts disabled; classroom numbers must be nonzero and unique. The short hexadecimal IDs can collide, so confirm that every board in your class has a distinct advertised name.
- If changing the BLE name prefix, change both `firmware/src/config.h` and `web-app/src/config/constants.ts`. Leave the BLE UUIDs and packet/model formats unchanged unless updating and testing both ends. Reflash after changes.

## 3. Run and deploy

From the project directory:

```sh
cd web-app
npm ci
npm run dev
npm test
npm run build
````

Use Chrome or another supported Chromium browser on a platform supporting Web Bluetooth. Use localhost for development or HTTPS for a classroom deployment, and check Bluetooth permissions and school device policies. For GitHub Pages, enable **Settings → Pages → Source: GitHub Actions** in your fork, then run the **Deploy to GitHub Pages** workflow manually from Actions. The Vite base is relative, so the app works at a fork's own repository URL. Alternatively serve `web-app/dist/` from an HTTPS static host. Do not publish student portfolios or data without appropriate permission.

## 4. Adapt the lessons

The [classroom guide](docs/CLASSROOM_GUIDE.md), [student handout](docs/STUDENT_HANDOUT.md), and [knowledge checks](web-app/src/data/knowledgeChecks.ts) are editable. Adjust lesson duration, grade level, gestures, classroom groupings, and challenge goals as needed. The browser trains locally, stores session data in IndexedDB, and sends trained models to the board over BLE; portfolios can be exported by the learner. Clear local sessions when sharing computers, and follow your school's student data policies.

Printable resources: open [the classroom HTML guide](docs/CLASSROOM_GUIDE_rendered.html) and [PlatformIO cheat sheet](docs/platformio_cheatsheet.html) and print to PDF. To regenerate the teacher PDF use `python3 docs/build_classroom_guide_pdf.py` (Chrome/Chromium; set CHROME_BIN if needed). For editable slides use `python3 -m pip install python-pptx` and `python3 docs/build_slides.py`. Generated binaries are not checked in; sources are provided.

## 5. Validate before class

Run web tests/build, `pio test -e native`, and both firmware builds. Then use the [classroom launch checklist](docs/CLASSROOM_LAUNCH_GATE.md) to test real boards: pairing, sensor collection, model upload, inference, lost-connection recovery, and portfolio export. Test multiple simultaneous connections with your actual classroom devices before relying on it for a lesson.
