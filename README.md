# libcineform
This filter decodes GoPro CineForm (CFHD) video - YUV 4:2:2, RGB 4:4:4, RGBA 4:4:4:4, Bayer - found in QuickTime and AVI files, to RGB.

## What it reads

CineForm (SMPTE ST 2073, VC-5) is GoPro's wavelet intra codec for editing. Every encoded format the CineForm SDK decodes is accepted:

| Encoded format | Precision | Output |
|---|---|---|
| YUV 4:2:2 | 10 bits | RGB, through the SDK's conversion (BT.709 unless the sample says otherwise) |
| RGB 4:4:4 | 12 bits | RGB |
| RGBA 4:4:4:4 | 12 bits | RGB, alpha dropped |
| Bayer | 12 bits | RGB, demosaiced by the SDK (not covered by the tests) |

It is a chain link, not a whole-file decoder: `isobmff_1` (`.mov`) or `avidmx_1` (`.avi`) reads the file and hands over the `CFHD` samples, and the output is RGB24 - the SDK's 16-bit RGB rounded to 8 bits. To play it in a `<video>` tag, convert to YUV and re-encode:

```html
<video is="universal-video_1" src="clip.mov" using="mm_solver_1.0.8"
       with="isobmff_1;libcineform_1;rgbyuv_1;isobmff_1;libx264_1" controls></video>
```

The decoding is GoPro's own CineForm SDK (Apache-2.0 or MIT), built for WebAssembly with two adaptations: its thread pools run their work on the caller's thread, since a WebAssembly side module has no threads, and its SSE2 code runs on emscripten's SSE emulation, so the browser must support WebAssembly SIMD. On the test signals the result is the same, byte for byte, as a native build of the SDK.

## Requirements

[CMake](https://cmake.org/) is used as a build system. To install it, follow
[Debian build instructions](developing_in_debian.md).

[Emscripten SDK](https://emscripten.org/) is required for building
WebAssembly artifacts. To install it, follow the
[Download and Install](https://emscripten.org/docs/getting_started/downloads.html)
guide:

```bash
cd $OPT

# Get the emsdk repo.
git clone https://github.com/emscripten-core/emsdk.git

# Enter that directory.
cd emsdk

# Download and install the latest SDK tools.
./emsdk install latest

# Make the "latest" SDK "active" for the current user. (writes ~/.emscripten file)
./emsdk activate latest
```

## Building the accessor

```bash
# Setup EMSDK and other environment variables. In practice EMSDK is set to be
# $OPT/emsdk.
source $OPT/emsdk/emsdk_env.sh

# Assuming you are in the root level of the cloned repo :
emcmake cmake .
emmake make
```

Once built, you can use and distribute libcineform_1.wasm with your universal tags.

## Documentation

For more details, please visit our documentation at https://bevara.com/documentation/develop/.
