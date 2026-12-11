#include <fstream>
#include <iostream>
#include <string>
#include "MainGui.h"

using namespace gui;

int main(int argc, char const *argv[])
{
    std::string argInputFile;

    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--version") {
            std::cout << "waveviewer " WAVEVIEWER_VERSION << std::endl;
            return 0;
        }
        std::ifstream input_file(argv[i], std::ios::in | std::ios::binary);
        if (!input_file.is_open())
            std::cerr << "Could not open input file '" << argv[i] << "'!\n";
        else
            argInputFile = argv[i];
    }

    // Stack object: the destructor shuts down ImGui/GLFW cleanly (and saves
    // imgui.ini). It used to be leaked with `new`.
    MainGui gui("Waveviewer " WAVEVIEWER_VERSION, 1500, 800, argInputFile);
    gui.Render();
    return 0;
}
