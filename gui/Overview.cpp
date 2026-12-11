#include "Overview.h"

#include <algorithm>
#include <complex>
#include <vector>

#include "imgui.h"
#include "implot.h"
#include "SampleSource.h"
#include "SignalOverview.h"

namespace gui
{
    namespace
    {
        struct Cache
        {
            std::weak_ptr<AbstractSampleSource> src;
            size_t count = 0;
            double rate = 0.0;
            unsigned generation = 0;
            bool valid = false;
            bool exact = false;
            std::vector<double> x, ymin, ymax;
            double lo = -1.0, hi = 1.0;
        };
        Cache cache;
        unsigned generation = 1;
        ImGuiID dragging = 0;

        void Rebuild(const std::shared_ptr<AbstractSampleSource> &src)
        {
            processing::Overview ov;
            if (auto c = std::dynamic_pointer_cast<SampleSource<std::complex<float>>>(src))
                ov = processing::BuildOverview(*c);
            else if (auto f = std::dynamic_pointer_cast<SampleSource<float>>(src))
                ov = processing::BuildOverview(*f);

            const size_t n = ov.min.size();
            cache.x.resize(n);
            cache.ymin.assign(ov.min.begin(), ov.min.end());
            cache.ymax.assign(ov.max.begin(), ov.max.end());
            for (size_t b = 0; b < n; b++)
                cache.x[b] = (static_cast<double>(b) + 0.5) * static_cast<double>(ov.total) / static_cast<double>(n);
            cache.lo = n ? *std::min_element(cache.ymin.begin(), cache.ymin.end()) : -1.0;
            cache.hi = n ? *std::max_element(cache.ymax.begin(), cache.ymax.end()) : 1.0;
            if (!(cache.hi > cache.lo)) { cache.lo -= 1.0; cache.hi += 1.0; }
            const double pad = 0.05 * (cache.hi - cache.lo);
            cache.lo -= pad;
            cache.hi += pad;

            cache.src = src;
            cache.count = src->Count();
            cache.rate = src->Rate();
            cache.generation = generation;
            cache.valid = true;
            cache.exact = ov.exact;
        }
    }

    void InvalidateOverview() { generation++; }

    static float StripHeight() { return 3.0f * ImGui::GetFrameHeight(); }

    float OverviewReservedHeight()
    {
        return StripHeight() + ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().ItemSpacing.y;
    }

    float PlotAreaHeight()
    {
        const float h = ImGui::GetWindowHeight() - 2.0f * ImGui::GetStyle().WindowPadding.y
                        - OverviewReservedHeight() - ImGui::GetStyle().ItemSpacing.y;
        return std::max(h, 50.0f);
    }

    bool OverviewStrip(const char *id, const std::shared_ptr<AbstractSampleSource> &src,
                       int64_t &start, int64_t viewLength, int64_t total)
    {
        if (!src || total <= 0)
            return false;
        if (!cache.valid || cache.src.lock() != src || cache.count != src->Count() ||
            cache.rate != src->Rate() || cache.generation != generation)
            Rebuild(src);

        total = std::max<int64_t>(total, 1);
        viewLength = std::clamp<int64_t>(viewLength, 1, total);
        const int64_t before = start;
        const ImGuiID myId = ImGui::GetID(id);
        const float height = StripHeight();

        ImPlot::PushStyleVar(ImPlotStyleVar_PlotPadding, ImVec2(0, 0));
        if (ImPlot::BeginPlot(id, ImVec2(-1, height), ImPlotFlags_CanvasOnly | ImPlotFlags_NoInputs | ImPlotFlags_NoFrame))
        {
            const ImPlotAxisFlags af = ImPlotAxisFlags_NoDecorations | ImPlotAxisFlags_Lock;
            ImPlot::SetupAxes(nullptr, nullptr, af, af);
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, static_cast<double>(total), ImPlotCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, cache.lo, cache.hi, ImPlotCond_Always);

            // Background so the strip reads as a control, then the envelope
            const ImVec2 pos = ImPlot::GetPlotPos(), size = ImPlot::GetPlotSize();
            ImDrawList *dl = ImPlot::GetPlotDrawList();
            dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), ImGui::GetColorU32(ImGuiCol_FrameBg));
            const ImVec4 accent(0.409f, 0.510f, 0.835f, 1.0f);
            const int n = static_cast<int>(cache.x.size());
            ImPlot::PlotShaded("##env", cache.x.data(), cache.ymin.data(), cache.ymax.data(), n,
                               ImPlotSpec(ImPlotProp_FillColor, accent, ImPlotProp_FillAlpha, 0.75f));

            // Grey box over the current view, at least a few pixels wide
            ImPlot::PushPlotClipRect();
            float x0 = ImPlot::PlotToPixels(static_cast<double>(start), 0.0).x;
            float x1 = ImPlot::PlotToPixels(static_cast<double>(start + viewLength), 0.0).x;
            if (x1 - x0 < 4.0f) { const float c = 0.5f * (x0 + x1); x0 = c - 2.0f; x1 = c + 2.0f; }
            dl->AddRectFilled(ImVec2(x0, pos.y), ImVec2(x1, pos.y + size.y), IM_COL32(200, 200, 200, 70));
            dl->AddRect(ImVec2(x0, pos.y), ImVec2(x1, pos.y + size.y), IM_COL32(220, 220, 220, 170));
            ImPlot::PopPlotClipRect();

            // Click or drag to centre the view at the mouse
            const bool hovered = ImGui::IsWindowHovered() &&
                                 ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
            if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                dragging = myId;
            if (dragging == myId)
            {
                if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
                    dragging = 0;
                else if (size.x > 0.0f)
                {
                    const double frac = std::clamp((ImGui::GetMousePos().x - pos.x) / size.x, 0.0f, 1.0f);
                    const int64_t centre = static_cast<int64_t>(frac * static_cast<double>(total));
                    start = std::clamp<int64_t>(centre - viewLength / 2, 0, total - viewLength);
                }
            }
            if (hovered)
                ImGui::SetTooltip("Whole signal, real part%s.\nClick or drag to move the view.",
                                  cache.exact ? "" : " (sampled: short bursts may not show)");
            ImPlot::EndPlot();
        }
        ImPlot::PopStyleVar();
        return start != before;
    }
}
