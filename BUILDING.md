# Building Harmonic Thread

Use CMake 3.22 or later and a C++17-capable compiler. The release builds use MSVC on Windows x64 and Apple Clang on macOS arm64. Build in a separate directory. The dependencies are pinned to the revisions below and included as sibling folders in the corresponding-source archive.

| Dependency | Revision | CMake path |
| --- | --- | --- |
| [JUCE](https://github.com/juce-framework/JUCE) | `91ad83ae34a81e0833b1a2b0866f54846370ae53` | `JUCE_DIR` |
| [CLAP JUCE Extensions](https://github.com/free-audio/clap-juce-extensions) | `cacbc07d54a86f35c2c4430ab37cdb57b6b746da` | `HARMONIC_THREAD_CLAP_DIR` |
| [Xaymar VST2 compatibility headers](https://github.com/Xaymar/vst2sdk) | `339d4f31590bf77c0d0d248e09a380ac6285e069` | `HARMONIC_THREAD_VST2_HEADERS` |

For a Git checkout of CLAP JUCE Extensions, run `git submodule update --init --recursive` after checking out the pinned commit. The CLAP submodule is `195b42a004144fab0b3cf95e9c067187d15365b7`. CLAP Helpers is `a380c978f429103e08afc1d17e9efbf3e3c96ee2`.

From the Harmonic Thread source folder in the corresponding-source archive:

```text
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR=../JUCE -DHARMONIC_THREAD_CLAP_DIR=../clap-juce-extensions -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Windows, run the commands in a Visual Studio x64 developer shell. Add `-DHARMONIC_THREAD_VST2_HEADERS=../vst2sdk/include -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` to configure the legacy DLL as in the release. On macOS, add `-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0` to match the packaged architecture and deployment target. You can use `Unix Makefiles` in place of Ninja on macOS.

CMake builds VST3 by default, and AU on macOS. Providing the optional dependency paths adds CLAP and the Windows legacy DLL. The plug-ins are under `build/HarmonicThread_artefacts/Release` and the legacy DLL is under `build/VST2` with a single-configuration generator.

## Schwung on Ableton Move

The Schwung build uses the same JUCE revision and the [Schwung v2 ABI header](https://github.com/charlesvestal/schwung/blob/5271768839ae375aed42c6c7971e5c8e75916aa1/src/host/plugin_api_v1.h). The release was built with Zig 0.15.2 for ARM64 Linux with glibc 2.34. The Schwung corresponding-source archive includes JUCE and the header as sibling directories. [Schwung build and install instructions](Schwung/README.md)
