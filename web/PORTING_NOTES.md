# ANTAR VIJAY – Browser Version

## 1. Project Overview

ANTAR VIJAY is an interactive 3D game developed using C++ and OpenGL. The project was originally designed as a desktop application and was later ported to the web so that users can experience the game directly through a web browser.

The browser version uses **Emscripten** to compile C++ code into WebAssembly, allowing the game to run without requiring users to install the original desktop application.

### Key Highlights

- Original game developed using C++ and OpenGL.
- Ported to WebGL 2.0 for browser compatibility.
- Compiled into WebAssembly using Emscripten.
- Browser-based gameplay without installation.
- Audio assets integrated into the browser version.
- Responsive game display with a maintained 16:10 aspect ratio.

---

## 2. Technologies Used

| Technology | Purpose |
|---|---|
| C++ | Game logic and application development |
| OpenGL | Original desktop graphics rendering |
| WebGL 2.0 | Browser-based graphics rendering |
| Emscripten | Compiling C++ into WebAssembly |
| WebAssembly (WASM) | Running compiled game code in browsers |
| HTML5 | Browser game interface |
| JavaScript | Browser and audio integration |
| GLFW | Window and input management |
| GLAD | OpenGL function loading |

---

## 3. Project Structure

```text
ANTAR VIJAY/
│
├── assets/
│   ├── audio/
│   └── screenshots/
│
├── include/
│   ├── glad/
│   ├── GLFW/
│   └── KHR/
│
├── lib/
│
├── src/
│   ├── main.cpp
│   └── glad.c
│
├── web/
│   ├── assets/
│   │   └── audio/
│   │
│   ├── src/
│   │   └── main.cpp
│   │
│   ├── build.bat
│   ├── index.html
│   ├── index.js
│   ├── index.wasm
│   ├── shell.html
│   └── PORTING_NOTES.md
│
├── .vscode/
├── glfw3.dll
└── README.md
```

The project maintains separate desktop and browser implementations. Browser-specific modifications are contained inside the `web/` directory, keeping the original desktop project independent.

---

## 4. How the Browser Port Works

The browser version follows this execution process:

1. The original C++ game code is adapted for browser compatibility.
2. Emscripten compiles the browser-specific C++ source.
3. The compiled application is converted into WebAssembly.
4. JavaScript loads and initializes the WebAssembly module.
5. HTML provides the browser interface and game canvas.
6. WebGL 2.0 handles graphics rendering inside the browser.

### Main Browser Files

| File | Description |
|---|---|
| `index.html` | Main browser interface |
| `index.js` | Generated JavaScript runtime |
| `index.wasm` | Compiled WebAssembly application |
| `build.bat` | Browser build script |
| `shell.html` | HTML shell used by the build process |
| `web/src/main.cpp` | Browser-specific C++ source |

---

## 5. Building the Browser Version

### Prerequisites

- Windows operating system
- Emscripten SDK
- Python (for local testing)

### Step 1: Configure Emscripten

Open PowerShell in the project directory.

Run:

```powershell
cmd /c "call C:\Users\praga\emsdk\emsdk_env.bat && web\build.bat"
```

This initializes the Emscripten environment and executes the browser build script.

**Note:** The Emscripten installation path may differ on another computer.

### Step 2: Generate Browser Files

After a successful build, the following files should be available inside `web/`:

- `index.html`
- `index.js`
- `index.wasm`

These files are required to run the browser version.

---

## 6. Running the Game Locally

WebAssembly applications should be served through a local HTTP server rather than opened directly as files.

### Step 1: Open the Web Directory

```powershell
cd web
```

### Step 2: Start the Local Server

```powershell
python -m http.server 8000
```

### Step 3: Open the Browser

Visit:

```text
http://localhost:8000/
```

The game should load inside the browser.

Keep the terminal running while testing.

---

## 7. Deployment

The browser version can be hosted using static website hosting services such as Netlify.

### Netlify Deployment

1. Sign in to Netlify.
2. Open the project dashboard.
3. Select the manual deployment option.
4. Upload the complete `web/` directory.
5. Wait for deployment to finish.
6. Open the generated public website URL.

Visitors can then access the game directly through the website without installing the desktop application.

### Important Deployment Files

Make sure the deployment includes:

- `index.html`
- `index.js`
- `index.wasm`
- `assets/`
- Any other files referenced by the browser application.

---

## 8. Audio Integration

The browser version includes audio assets stored inside:

```text
web/assets/audio/
```

The audio files are loaded through the browser application.

Audio playback may depend on browser autoplay restrictions. Users may need to interact with the page before audio can start.

---

## 9. Browser Compatibility

The browser version is designed for modern browsers supporting:

- WebAssembly
- WebGL 2.0
- JavaScript
- HTML5 Audio

A browser with WebGL 2.0 support is required for graphics rendering.

---

## 10. Important Notes

- The original desktop version remains separate from the browser port.
- Browser-specific source modifications are maintained inside `web/src/`.
- Rebuild the browser version whenever its C++ source changes.
- Keep generated JavaScript and WebAssembly files together.
- Do not rename generated files unless the HTML loader is updated accordingly.
- Always test the game locally before deploying an updated version.
- Do not upload passwords, API keys, or private credentials to a public repository.

---

## 11. Future Improvements

Possible future enhancements include:

- Improved browser performance.
- Better support for different screen sizes.
- Additional browser input options.
- Loading screens and progress indicators.
- Further audio and interaction improvements.

---

## 12. Project Goal

The primary goal of the browser port is to make ANTAR VIJAY accessible to a wider audience.

By using WebAssembly and WebGL 2.0, the game can be experienced directly through a public website without requiring users to download or install the original desktop application.
