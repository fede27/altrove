# altrove_engine

Native engine of Altrove: Web Audio building blocks with Chromium's semantics, the generative
world (from phase 3) and the Oboe output, exposed to Dart through `dart:ffi`.
See [docs/ARCHITECTURE.md](../../docs/ARCHITECTURE.md).

## Host tests

```sh
# from the repository root (CMake from the Android SDK works; any VS with C++20 support)
cmake -S packages/altrove_engine -B build/host -G "Visual Studio 16 2019" -A x64
cmake --build build/host --config Release
build/host/Release/altrove_tests.exe          # unit tests + Chrome golden comparisons
build/host/Release/altrove_bench.exe 60 15    # load benchmark (seconds, component mask)
```

Golden data comes from the reference itself (`tools/reference`, Node 24):

```sh
node tools/reference/golden.mjs          # hash/rng/dream values
node tools/reference/render-chrome.mjs   # Web Audio graphs rendered by the installed Chrome
```
