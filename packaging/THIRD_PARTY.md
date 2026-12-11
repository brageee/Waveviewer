# Third-party software in the Waveviewer binaries

Waveviewer itself is MIT licensed (see `License.txt`). The release binaries
link the libraries below statically. They also embed the fonts listed.

**FFTW is licensed under the GNU GPL, version 2 or later. A binary that
includes it is therefore distributed under the terms of the GPL as a whole.**
The complete source code is available at
https://github.com/brageee/Waveviewer, with the source of each component at
the links below.

| Component | License | Source |
|---|---|---|
| FFTW 3 (single precision) | GPL-2.0-or-later | https://www.fftw.org |
| liquid-dsp | MIT | https://github.com/jgaeddert/liquid-dsp |
| GLFW | zlib | https://www.glfw.org |
| Dear ImGui | MIT | https://github.com/ocornut/imgui |
| ImPlot | MIT | https://github.com/epezent/implot |
| imgui-filebrowser | MIT | https://github.com/AirGuanZ/imgui-filebrowser |
| glad (OpenGL loader) | MIT / public domain (generated code) | https://github.com/Dav1dde/glad |
| stb_image | MIT / public domain | https://github.com/nothings/stb |
| Roboto, Roboto Mono fonts | Apache-2.0 | https://fonts.google.com/specimen/Roboto |
| Font Awesome 5 Free fonts | SIL OFL 1.1 | https://fontawesome.com |
| GCC runtime (Windows build) | GPL-3.0 with the GCC Runtime Library Exception | https://gcc.gnu.org |
| mingw-w64 runtime (Windows build) | ZPL-2.1 and others | https://www.mingw-w64.org |

The license texts that the components ship are included in the `licenses`
folder next to this file.
