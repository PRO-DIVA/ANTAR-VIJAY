# 🪔 ANTAR VIJAY
### The Victory Within – An Interactive Computer Graphics Project

<p align="center">
  An interactive 3D experience inspired by the Ramayana, exploring the journey of overcoming human weaknesses.
</p>

---

## 🌐 Play Online

**Play ANTAR VIJAY directly in your browser — no installation required!**

👉 **Website:** [Play ANTAR VIJAY](https://antar-vijay.netlify.app/)

---

## 📖 About The Project

**ANTAR VIJAY** is an interactive computer graphics project developed using C++ and OpenGL, inspired by the ancient Indian epic, the Ramayana.

The project represents Ravana's ten heads as ten human emotions and weaknesses. It provides an interactive graphical experience that symbolises the journey of recognising and overcoming these negative qualities.

**ANTAR (अंतर)** means *within*, and **VIJAY (विजय)** means *victory*.

The project is available in two versions:

- **Desktop Version:** Built using C++ and OpenGL.
- **Web Version:** Ported using Emscripten, WebGL 2.0 and WebAssembly, allowing users to play directly through a web browser.

---

## ✨ Key Features

- Interactive landing screen with an animated dialogue box.
- YES/NO buttons with mouse hover and click interactions.
- Ten heads representing different human weaknesses.
- Sequential interaction with each head.
- Visual highlighting of active heads.
- Animated transitions and graphical effects.
- Background music and audio integration.
- Sound effects for an immersive experience.
- Browser-based gameplay without requiring installation.

### Ten Heads – Ten Human Weaknesses

| Emotion | Meaning |
|---|---|
| Kaam | Uncontrolled desire |
| Krodha | Anger |
| Moha | Attachment |
| Lobha | Greed |
| Mada | Pride |

---

## 📸 Screenshots

### Landing Page
![Home Screen](assets/screenshots/Landing_page.png)

### Gameplay
![Gameplay](assets/screenshots/Game_Play.png)

---

## 🛠️ Technologies Used

| Technology | Purpose |
|---|---|
| C++ | Core programming and game logic |
| OpenGL | Desktop graphics rendering |
| WebGL 2.0 | Browser graphics rendering |
| GLFW | Window management and input |
| GLAD | OpenGL function loading |
| GLSL | Shader programming |
| Emscripten | Compiling C++ into WebAssembly |
| WebAssembly | Running the game in browsers |
| HTML5 | Browser interface |
| JavaScript | Browser integration and audio handling |

**Desktop Development Environment:** Visual Studio Code, MSYS2 UCRT64 and GCC Compiler.

**Web Development Environment:** Visual Studio Code and Emscripten SDK.

---

## 📂 Project Structure

```text
ANTAR-VIJAY/
│
├── .vscode/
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
├── glfw3.dll
└── README.md
```

The `web/` directory contains the browser-specific implementation, keeping it separate from the original desktop project.

---

## 💻 Desktop Version – Installation and Setup

### Prerequisites

- Windows
- Visual Studio Code
- MSYS2 UCRT64
- GCC Compiler
- GLFW and GLAD libraries

### Steps to Run

**1. Clone the repository**

```bash
git clone https://github.com/PRO-DIVA/ANTAR-VIJAY.git
```

**2. Navigate to the project directory**

```bash
cd ANTAR-VIJAY
```

**3. Open the project in Visual Studio Code.**

**4. Build the project**

Press `Ctrl + Shift + B` in Visual Studio Code to build the project.

**5. Run the application**

After successful compilation, run the generated executable to launch ANTAR VIJAY.

---

## 🌐 Web Version – Run in Browser

The desktop game was ported to the web using Emscripten, WebGL 2.0 and WebAssembly.

### Prerequisites

- Emscripten SDK
- Python
- A modern web browser supporting WebGL 2.0 and WebAssembly

### Step 1: Build the Web Version

Activate the Emscripten environment and run:

```powershell
web\build.bat
```

The browser build generates the JavaScript and WebAssembly files inside the `web/` directory.

### Step 2: Start a Local Server

Navigate to the web directory:

```powershell
cd web
```

Start the local server:

```powershell
python -m http.server 8000
```

### Step 3: Open the Game

Visit:

```text
http://localhost:8000/
```

The game will load directly in your browser.

---

**"True victory is achieved not by conquering others, but by conquering the weaknesses within ourselves."**

### 🪔 ANTAR VIJAY – The Victory Within.
