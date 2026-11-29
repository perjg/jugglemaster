# Tests

## Engine tests

JuggleSaver engine and passing tests, plus the ladder/causal diagram tests, compiled with no GL:

```bash
cd engine
make check    # compare every JuggleSaver library pattern against golden.txt, then run the other tests
make record   # rewrite golden.txt: only for intentional engine changes
```

## Visual regression tests

Playwright screenshots of the wasm renderer. `visual/jmwasm.{js,wasm}` are symlinks to the build in
`src/jmwasm`, so build it first (`cd ../src/jmwasm && make`).

```bash
npm install
npx playwright install chromium
npm test              # compare with the baselines
npm run test:update   # update the baselines
npm run test:report   # open the report
```

## Structure

```
tests/
├── engine/                 # C++ engine, passing and diagram tests (make check)
└── visual/
    ├── test_harness.html   # minimal wasm loader
    ├── visual.spec.ts      # test definitions
    ├── jmwasm.js, jmwasm.wasm -> ../../src/jmwasm/
    └── snapshots/          # baseline images
```
