# Tests

## Engine tests

JuggleSaver engine and passing tests, plus the ladder/causal diagram tests, compiled with no GL:

```bash
cd engine
make check    # compare every JuggleSaver library pattern against golden.txt, then run the other tests
make record   # rewrite golden.txt: only for intentional engine changes
```

A report of collisions in the JuggleSaver library patterns (not part of `make check`): objects going into a
juggler or into each other, and arms going through the body, by kind and worst first. It saves the flagged
patterns to `build/collisions.txt`.

```bash
make collisions                                   # the report
make collisions ARGS="--pattern btb-3-clubs-right" # every collision in one pattern (or a site)
make collisions ARGS=--flagged                    # the flagged patterns again, from the library as it is now
make collisions ARGS=-i                           # look at them one by one, open them in the web app
make collisions ARGS=--help                       # the options
```

## Playwright tests

Screenshots of the wasm renderer (`visual/`), and the web app itself (`app/`): changing the pattern with the
quick bar, the siteswap box and the library. `visual/jmwasm.{js,wasm}` are symlinks to the build in
`src/jmwasm`, and the app tests start the web app's dev server, so build the wasm first
(`cd ../src/jmwasm && make`).

```bash
npm install
npx playwright install chromium
npm test              # both: compare with the baselines, and test the app
npx playwright test app   # the app tests only
npm run test:update   # update the baselines
npm run test:report   # open the report
```

## On GitHub

`.github/workflows/tests.yml` runs both on every push, along with every port's own build, lint and tests.

## Structure

```
tests/
├── engine/                 # C++ engine, passing and diagram tests (make check)
├── app/
│   └── app.spec.ts         # the web app (dev server on port 5180)
└── visual/
    ├── test_harness.html   # minimal wasm loader
    ├── visual.spec.ts      # test definitions
    ├── jmwasm.js, jmwasm.wasm -> ../../src/jmwasm/
    └── snapshots/          # baseline images
```
