
Waveviewer is a tool to analyze signals. It builds on Windows (MSYS2 UCRT64), Linux and macOS.

[![CI](https://github.com/brageee/Waveviewer/actions/workflows/ci.yml/badge.svg)](https://github.com/brageee/Waveviewer/actions/workflows/ci.yml)

<img src="gui/Images/screenshot1.png" alt="Power spectrum" width="600" height="300">

## Download ##

Prebuilt binaries for Windows and Linux (x86-64) are on the
[releases page](https://github.com/brageee/Waveviewer/releases). Unpack and run
`waveviewer` (or `waveviewer.exe`); nothing needs installing. The Linux build
needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 and later) and
an OpenGL 3.3 driver. The binaries include FFTW and are distributed under the
GPL as a result; see `THIRD_PARTY.md` in the archive.

## Building ##

Dependencies: GLFW, FFTW (single precision), OpenGL 3, liquid-dsp and CMake 3.21+.
liquid-dsp and GLFW are downloaded and built automatically when they are not
installed; the test framework (doctest) is always fetched. Clone with submodules:

    git clone --recurse-submodules https://github.com/brageee/Waveviewer
    cd Waveviewer

### Windows (MSYS2 UCRT64) ###

Install [MSYS2](https://www.msys2.org/), open the **UCRT64** shell and run:

    pacman -S --needed git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,glfw,fftw}
    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/waveviewer.exe

The executable is linked statically, so `build/waveviewer.exe` can be copied
to and run on other Windows machines without MSYS2.

### Linux ###

    sudo apt install build-essential git cmake ninja-build pkg-config libglfw3-dev libfftw3-dev
    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/waveviewer [file]

An installed liquid-dsp (`sudo make install` from its repository) is used if
found; otherwise v1.8.4 is built as part of the project.

### Options ###

| Option | Default | |
|---|---|---|
| `WAVEVIEWER_BUILD_GUI` | ON | Build the application (OFF builds only the processing library and tests) |
| `WAVEVIEWER_BUILD_TESTS` | ON | Build the unit tests |
| `WAVEVIEWER_NATIVE_ARCH` | OFF | `-march=native` and SIMD in liquid-dsp; the binary may not run on other CPUs |
| `WAVEVIEWER_STATIC_DEPS` | ON on Windows | Prefer static libraries |
| `WAVEVIEWER_FETCH_DEPS` | ON | Download GLFW / liquid-dsp when they are not installed |

### Tests ###

    ctest --test-dir build --output-on-failure

The tests cover file decoding for every sample format, the DSP helpers, the
dialog parsers and settings, and that every processing block gives the same
samples whichever part of the file is requested (scrolling must not change
the result).

## Config ##
Settings are stored per user, in `%APPDATA%\waveviewer` on Windows and
`$XDG_CONFIG_HOME/waveviewer` (usually `~/.config/waveviewer`) elsewhere:
`waveviewer.ini` holds the default file-dialog path and whether it should
follow the last opened file (`updatePath`); `imgui.ini` holds the window layout.

The window only redraws while you interact with it, so it uses next to no CPU
when idle. *View > Low-power idle* turns this off; *View > Show frame time*
shows how long each frame takes.

## Usage ##

### Opening files ###
Raw sample files are configured in the dialog that opens with the file: complex
or real; int8, uint8, int16, float32 or float64; byte order; sample rate. Common
filename suffixes (`.cs16`, `.cf32`, `.cu8`, ...) preselect the format.

These formats are recognised from their content, with the format, sample rate
and metadata read from the file:

- **Rohde & Schwarz waveforms (`.wv`)**: int16 I/Q from the `WAVEFORM` tag,
  sample rate from `CLOCK`. The checksum is verified when the file sets one.
  Encrypted waveforms cannot be read.
- **NumPy `.npy`**: complex64/128, float32/64, int16, int8, uint8. An array of
  shape (N, 2) is read as interleaved I/Q.
- **NumPy `.npz`** (from `np.savez`): the largest array is the signal; a scalar
  named `fs`, `sample_rate`, `samp_rate` or `rate` sets the sample rate.
  Archives from `np.savez_compressed` are not supported.

Samples are processed as 32-bit floats; float64 files are converted on reading.

### Plot domains ###
Waveviewer currently provides four plot domains to visualize signals: time domain, power spectrum, spectrogram and scatter plot.

### Power levels ###
The power spectrum and spectrogram are in dBFS: 0 dBFS is a full-scale
sinusoid, i.e. a complex tone of magnitude 1 or a real sine of peak amplitude 1
(integer formats are scaled so their full range is +-1). Real signals are shown
one-sided. Levels are corrected for the window's coherent gain, so a tone reads
the same whatever the window or FFT size. Noise does not: its level per bin
depends on the resolution bandwidth (RBW, shown under *Spectral parameters*).
The power spectrum uses Welch's method: windowed segments with 50 % overlap,
averaged.

### Navigation ###
The bar below each plot shows which part of the signal is in view: its width is
the fraction of the signal shown. Drag it, click to jump, or use the mouse wheel
over it. Positions are 64-bit, so files with more than 2^31 samples work. A
single view reads at most 2^26 samples (2^24 in the time domain).

Above that bar, every tab shows an overview of the whole signal: the min/max
envelope of its real part, with the current view as a grey box. Click or drag
in it to move the view there. Signals up to 2M samples are read in full; longer
ones are sampled at a few evenly spread points per bucket, so the cost stays
the same however big the file is (a very short burst can fall between them).

### Processing ###
Waveviewer can also perform some processing on signals. For instance filtering or frequency shifting. This is done by right-clicking the signal name at the upper-left corner and choosing an operation. Waveviewer will then perform the chosen operation and display its output in the plot domain(s). Note that Waveviewer only does the processing for the amount of data required to display the output.

<img src="gui/Images/screenshot2.png" alt="Power spectrum" width="400" height="264">

#### Take / skip ####
This operation uses different key characters to specify a pattern of keeping, skipping and inserting (0s) samples. 
- tX keeps X samples
- sX drops X samples
- dX inserts X zeros
- ()X repeats command in parenthesis X times

For instance t1s1 keeps one sample and skips the next, and repeats. In an OFDM signal with 64 FFT, perhaps the first and last 4 samples are empty. These can then be dropped by s4t56s4. If every 8th sample in the remaining 56 samples are pilots that you want to drop you can modify the command to s4(t7s1)7s4.

## Credits ##
This project uses code from many projects. GUI uses https://github.com/ocornut/imgui and https://github.com/epezent/implot that have made plotting super easy. Original project was inspired by implot's demos https://github.com/epezent/implot_demos.  I also use https://github.com/AirGuanZ/imgui-filebrowser as file browser.

Many processing operations uses https://github.com/jgaeddert/liquid-dsp, the best DSP library out there. I use https://www.fftw.org/ for FFTs.

The concept of sample sources was inspired by https://github.com/miek/inspectrum. 

A Largest-Triangle-Three-Buckets downsampler is included from https://github.com/parkertomatoes/lttb-cpp.

The OFDM equalizer contains a spline interpolator obtained from https://kluge.in-chemnitz.de/opensource/spline/.

Some fields such as Sample index and Samples/Row can be evaluated (e.g. 10*2+5 = 25). I have used https://github.com/ArashPartow/exprtk expression evaluator.

Tests use https://github.com/doctest/doctest.

## Releasing ##

1. Set the version in `CMakeLists.txt` (`project(waveviewer VERSION x.y.z)`).
2. Commit, then tag and push: `git tag vx.y.z && git push origin vx.y.z`.

The *Release* workflow checks that the tag matches the version, builds and
tests on Linux and Windows, and publishes both archives as a GitHub release.
Run it by hand (*Actions > Release > Run workflow*) for a dry run that only
builds the archives.
