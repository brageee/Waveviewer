#include "Helpers.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gui
{
    bool InputInt64(const char *label, int64_t *value)
    {
        const int64_t step = 1, stepFast = 100;
        return ImGui::InputScalar(label, ImGuiDataType_S64, value, &step, &stepFast);
    }

    bool ViewScrollbar(const char *id, int64_t &start, int64_t viewLength, int64_t total)
    {
        ImGuiWindow *window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;
        const float height = ImGui::GetFrameHeight();
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        if (width <= 0.0f)
            return false;
        const ImRect bb(pos, ImVec2(pos.x + width, pos.y + height));
        ImGui::ItemSize(bb);

        total = std::max<int64_t>(total, 1);
        viewLength = std::clamp<int64_t>(viewLength, 1, total);
        const int64_t maxStart = total - viewLength;
        ImS64 v = std::clamp<int64_t>(start, 0, maxStart);
        const ImS64 before = v;

        // Grab width is viewLength/total of the track, but never too small to pick
        ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, std::max(3.0f * height, 30.0f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        // Clicking the track jumps there (a seek bar), rather than paging by one
        // view, which is no use in a file of billions of samples.
        ImGuiIO &io = ImGui::GetIO();
        const bool byPage = io.ConfigScrollbarScrollByPage;
        io.ConfigScrollbarScrollByPage = false;
        ImGui::ScrollbarEx(bb, window->GetID(id), ImGuiAxis_X, &v, viewLength, total);
        io.ConfigScrollbarScrollByPage = byPage;
        // imgui computes the position in float (24-bit mantissa): with billions
        // of samples the far end comes out a few samples short, so snap it.
        if (v != before && v > maxStart - (maxStart >> 20))
            v = maxStart;
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        // Wheel over the bar scrolls by a tenth of the view
        if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0.0f) {
            const int64_t step = std::max<int64_t>(viewLength / 10, 1);
            v = std::clamp<int64_t>(v - static_cast<int64_t>(ImGui::GetIO().MouseWheel) * step, 0, maxStart);
        }

        // "first – last of total" centred on the bar
        char label[96];
        snprintf(label, sizeof(label), "%lld - %lld  of %lld", (long long)v, (long long)(v + viewLength - 1), (long long)total);
        const ImVec2 ts = ImGui::CalcTextSize(label);
        window->DrawList->AddText(ImVec2(bb.Min.x + (width - ts.x) * 0.5f, bb.Min.y + (height - ts.y) * 0.5f),
                                  ImGui::GetColorU32(ImGuiCol_Text), label);

        start = v;
        return v != before;
    }

    bool InputStrAndEvaluateToInt(const char *label, std::string &value)
    {
        bool res = false;
        std::string backup = value;        
        bool evaluate = false;
        double dresult = 0.0;        
        if(ImGui::InputText(label, &value))        
        {
            evaluate = true;
            res = true;
        }
        if(evaluate)
        {            
            expression_t expression;
            parser_t parser;

            if (parser.compile(value,expression) && !std::isnan(dresult = expression.value())) // NaN (e.g. 0/0): keep the old value
            {
                //std::cout << "Result was " << dresult << std::endl;
                // 64-bit: sample indices go beyond 2^31 in large captures
                const double limit = 9.0e18;
                long long result = static_cast<long long>(std::llround(std::clamp(dresult, -limit, limit)));
                value = std::to_string(result);
                //printf("Result: %19.15 \n",dresult);
            }
            else
            {
                //printf("Error in expression. \n");
                value = backup;
            }                
        }        
        return res;
    }

    bool InputStrAndEvaluateToDouble(const char *label, std::string &value)
    {
        bool res = false;
        std::string backup = value;        
        bool evaluate = false;
        double result = 0.0;        
        if(ImGui::InputText(label, &value))        
        {
            evaluate = true;
            res = true;
        }
        if(evaluate)
        {            
            expression_t expression;
            parser_t parser;

            if (parser.compile(value,expression))
            {
                result= expression.value();                
                value = std::to_string(result);             
            }
            else
            {                
                value = backup;
            }                
        }        
        return res;
    }

    std::string formatSIValue(double value, unsigned int decimals)
    {
        std::map<int, std::string> prefixes =
        {
            {  9,   "G" },
            {  6,   "M" },
            {  3,   "k" },
            {  0,   ""  },
            { -3,   "m" },
            { -6,   "u" },
            { -9,   "n" },
        };

        bool isNegative = (value < 0.0f) ? true: false;

        if(isNegative) value = value * -1.0f;

        int power = 0;
        while (value < 1.0f && power > -9)
        {
            value *= 1e3;
            power -= 3;
        }
        while (value >= 1e3 && power < 9)
        {
            value *= 1e-3;
            power += 3;
        }

        if(isNegative) value = value * -1.0f;
        
        std::ostringstream streamObj;
        // Set Fixed -Point Notation
        streamObj << std::fixed;
        // Set precision
        streamObj << std::setprecision(decimals);
        //Add double to stream
        streamObj << value;

        return streamObj.str() + prefixes[power];
    }


    bool isNumber(const std::string& s)
    {
        try
        {
            std::stod(s);
        }
        catch(...)
        {
            return false;
        }
        return true;
    }

} // namespace gui
