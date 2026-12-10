#pragma once
//#include "imgui.h"
#include "imgui_internal.h"
#include "Parser/exprtk.hpp"
#include <iostream>
#include "misc/cpp/imgui_stdlib.h"
#include <sstream>
#include <fstream>
#include "Structs.h"
#include "AppCore.h"
#include <iomanip>
#include <map>

typedef exprtk::expression<double> expression_t;
typedef exprtk::parser<double>         parser_t;

namespace gui
{
    /** ImGui::InputInt for 64-bit values (+/- buttons included). */
    bool InputInt64(const char *label, int64_t *value);

    /** Horizontal scrollbar over [0, total) whose grab spans the visible
     *  [start, start+viewLength) proportionally (with a minimum width).
     *  Returns true when the user moved it. */
    bool ViewScrollbar(const char *id, int64_t &start, int64_t viewLength, int64_t total);
    bool InputStrAndEvaluateToInt(const char *label, std::string &value);    

    bool InputStrAndEvaluateToDouble(const char *label, std::string &value); 

    bool isNumber(const std::string& s);

    std::string formatSIValue(double value, unsigned int decimals);

}