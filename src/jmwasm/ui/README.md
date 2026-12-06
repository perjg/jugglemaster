# JuggleMaster web app

React, TypeScript and Vite. It loads the engine built in `..` (`make` there copies `jmwasm.js`,
`jmwasm.wasm` and the pattern files into `public/`).

```bash
npm install
npm run dev            # development server
npm run lint
npm run build          # type check and build to dist/
npm run typesafe-i18n  # regenerate i18n types after changing src/i18n
./serve.sh             # build, then serve dist/ on http://localhost:5173
```

Read [DEVELOPMENT_RULES.md](DEVELOPMENT_RULES.md) before changing the UI. Every setting is a URL query
parameter (`src/hooks/useUrlParams.ts`); the Apple apps read the same links.

The site is static (no server code), so it can be hosted anywhere that serves `.wasm` files.
`deploy.sh` builds and uploads `dist/` to DreamHost; it needs `DREAMHOST_HOST`, `DREAMHOST_USER` and
SSH key access.
