# jmwasm

jmlib built for the browser with Emscripten: WebGL 2 (OpenGL ES 3.0) and the shader renderer. The web
app itself is the React UI in [ui/](ui/); this directory builds the engine it loads.

* `jmwasm.cpp`: WebGL context and the animation loop. Everything else goes through the C API in
  `../jmlib/jm_capi.h`, shared with the Apple apps.
* `jmcore.js`/`jmcore.wasm`: the apps' shared logic without GL (`../jmlib/core`, `jm_core.h`), a module
  of its own that the UI loads before it renders.
* `index.html`: a bare test page, also the shell of the Emscripten build.

## Build

Needs Emscripten (`brew install emscripten`; `which emcc` should find it).

```bash
make
```

This builds `jmwasm.html`, `jmwasm.js`, `jmwasm.wasm`, `jmcore.js` and `jmcore.wasm`, and copies the four
`.js`/`.wasm` files, the pattern library (`data/library/*.json` into `ui/public/library/`) and the original
pattern files (`data/patterns.jm`, `data/moresites.txt`, offered for download) into `ui/public/`. Headers in
`../jmlib` are dependencies, so a header change rebuilds. The visual tests load the build through the symlinks
`tests/visual/jmwasm.{js,wasm}`.

## Test page

```bash
make serve   # http://localhost:8000/jmwasm.html
```

Query parameters: `pattern`, `name`, `style`, `mode` (`2d`, `3d`), `object`, `showsite`, and `debug`
(`nospec`, `solid`, `all`) for rendering checks. Example:
`http://localhost:8000/jmwasm.html?pattern=441&name=Mills%20Mess&style=Mills%20Mess`.
