# jmwasm

WebAssembly version of JuggleMaster / JuggleSaver for the web, with a React UI.

This version of JuggleMaster is officially served from
https://jugglemaster.net

## Build and run

Needs Emscripten (`brew install emscripten`) and Node.js.

```bash
cd src/jmwasm
make                # builds the engine and copies it and the pattern files into ui/public
cd ui
npm install
npm run dev         # development server
npm run build       # static site in ui/dist, ready to deploy
```

`make serve` in `src/jmwasm` serves a bare test page of the engine at http://localhost:8000/jmwasm.html.

See [ui/README.md](ui/README.md) for working on the UI.
