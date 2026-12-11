#include "Overview.h"

#include <algorithm>
#include <atomic>
#include <complex>
#include <thread>
#include <vector>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "implot.h"
#include "SampleSource.h"
#include "SignalOverview.h"

namespace gui
{
    namespace
    {
        std::mutex sourceMutex;

        // One overview build. The worker thread owns a reference, so a job
        // that is replaced can finish (quickly, once cancelled) on its own.
        struct Job
        {
            std::atomic<bool> cancel{false};
            std::atomic<bool> finished{false};
            std::atomic<int64_t> samplesRead{0};
            int64_t expectedReads = 1;
            processing::Overview result; // written by the worker before finished is set
        };

        /**
         * Reads the real source under SourceMutex, one request at a time, so
         * the GUI can run between requests. Count is captured up front, on the
         * GUI thread. Once the job is cancelled every read fails at once.
         */
        template <typename T>
        class LockedSource : public SampleSource<T>
        {
        public:
            LockedSource(std::shared_ptr<SampleSource<T>> s, std::shared_ptr<Job> j)
                : src(std::move(s)), job(std::move(j)), count(src->Count()) {}
            size_t Count() override { return count; }
            std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override
            {
                if (job->cancel)
                    return nullptr;
                std::unique_ptr<std::vector<T>> data;
                {
                    std::lock_guard<std::mutex> lock(sourceMutex);
                    if (job->cancel)
                        return nullptr;
                    data = src->GetSamples(start, length);
                }
                // Wake the GUI now and then so the progress shows.
                const int64_t step = std::max<int64_t>(job->expectedReads / 20, 1);
                const int64_t before = job->samplesRead.fetch_add(static_cast<int64_t>(length));
                if (before / step != (before + static_cast<int64_t>(length)) / step)
                    glfwPostEmptyEvent();
                return data;
            }

        private:
            std::shared_ptr<SampleSource<T>> src;
            std::shared_ptr<Job> job;
            size_t count;
        };

        // What the strip shows: the last finished overview and what it is of.
        struct Shown
        {
            std::weak_ptr<AbstractSampleSource> src;
            size_t count = 0;
            double rate = 0.0;
            unsigned generation = 0;
            bool ready = false;
            bool exact = false;
            std::vector<double> x, ymin, ymax;
            double lo = -1.0, hi = 1.0;
        };
        Shown shown;
        std::shared_ptr<Job> job;          // the build in progress, if any
        unsigned generation = 1;
        ImGuiID dragging = 0;

        // Overviews are read in small requests so the GUI never waits long for the lock.
        constexpr int kBuckets = 2048;
        constexpr int64_t kBudget = int64_t(1) << 21;
        constexpr int kProbes = 4;
        constexpr int64_t kBlock = int64_t(1) << 16;

        struct Worker { std::thread thread; std::shared_ptr<Job> job; };
        std::vector<Worker> pool; // joined once finished, or at shutdown

        void ReapWorkers()
        {
            for (auto it = pool.begin(); it != pool.end();)
            {
                if (it->job->finished)
                {
                    it->thread.join();
                    it = pool.erase(it);
                }
                else
                    ++it;
            }
        }

        template <typename T>
        void StartJob(const std::shared_ptr<SampleSource<T>> &src)
        {
            auto j = std::make_shared<Job>();
            const int64_t total = static_cast<int64_t>(src->Count());
            j->expectedReads = std::max<int64_t>(1, std::min(total, kBudget));
            auto locked = std::make_shared<LockedSource<T>>(src, j);
            job = j;
            pool.push_back({std::thread([j, locked]() {
                j->result = processing::BuildOverview(*locked, kBuckets, kBudget, kProbes, kBlock);
                j->finished = true;
                glfwPostEmptyEvent();
            }), j});
        }

        void Show(const processing::Overview &ov)
        {
            const size_t n = ov.min.size();
            shown.x.resize(n);
            shown.ymin.assign(ov.min.begin(), ov.min.end());
            shown.ymax.assign(ov.max.begin(), ov.max.end());
            for (size_t b = 0; b < n; b++)
                shown.x[b] = (static_cast<double>(b) + 0.5) * static_cast<double>(ov.total) / static_cast<double>(n);
            shown.lo = n ? *std::min_element(shown.ymin.begin(), shown.ymin.end()) : -1.0;
            shown.hi = n ? *std::max_element(shown.ymax.begin(), shown.ymax.end()) : 1.0;
            if (!(shown.hi > shown.lo)) { shown.lo -= 1.0; shown.hi += 1.0; }
            const double pad = 0.05 * (shown.hi - shown.lo);
            shown.lo -= pad;
            shown.hi += pad;
            shown.exact = ov.exact;
            shown.ready = true;
        }

        /** Called each frame, on the GUI thread (which holds SourceMutex). */
        void Refresh(const std::shared_ptr<AbstractSampleSource> &src)
        {
            ReapWorkers();
            const bool same = shown.src.lock() == src && shown.count == src->Count() &&
                              shown.rate == src->Rate() && shown.generation == generation;
            if (!same)
            {
                // A different signal (or a changed one): drop what is shown and
                // start over. The old job is cancelled and finishes by itself;
                // it cannot be joined here, as it may be waiting for the lock
                // this thread holds.
                if (job) job->cancel = true;
                job.reset();
                shown = Shown();
                shown.src = src;
                shown.count = src->Count();
                shown.rate = src->Rate();
                shown.generation = generation;
                if (auto c = std::dynamic_pointer_cast<SampleSource<std::complex<float>>>(src))
                    StartJob(c);
                else if (auto f = std::dynamic_pointer_cast<SampleSource<float>>(src))
                    StartJob(f);
            }
            if (job && job->finished)
            {
                Show(job->result);
                job.reset();
            }
        }
    }

    std::mutex &SourceMutex() { return sourceMutex; }

    void InvalidateOverview() { generation++; }

    void ShutdownOverview()
    {
        if (job) job->cancel = true;
        job.reset();
        for (auto &w : pool)
        {
            w.job->cancel = true;
            if (w.thread.joinable())
                w.thread.join();
        }
        pool.clear();
    }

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
        Refresh(src);

        total = std::max<int64_t>(total, 1);
        viewLength = std::clamp<int64_t>(viewLength, 1, total);
        const int64_t before = start;
        const ImGuiID myId = ImGui::GetID(id);

        ImPlot::PushStyleVar(ImPlotStyleVar_PlotPadding, ImVec2(0, 0));
        if (ImPlot::BeginPlot(id, ImVec2(-1, StripHeight()), ImPlotFlags_CanvasOnly | ImPlotFlags_NoInputs | ImPlotFlags_NoFrame))
        {
            const ImPlotAxisFlags af = ImPlotAxisFlags_NoDecorations | ImPlotAxisFlags_Lock;
            ImPlot::SetupAxes(nullptr, nullptr, af, af);
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, static_cast<double>(total), ImPlotCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, shown.lo, shown.hi, ImPlotCond_Always);

            // Background so the strip reads as a control, then the envelope
            const ImVec2 pos = ImPlot::GetPlotPos(), size = ImPlot::GetPlotSize();
            const ImVec2 end(pos.x + size.x, pos.y + size.y);
            ImDrawList *dl = ImPlot::GetPlotDrawList();
            dl->AddRectFilled(pos, end, ImGui::GetColorU32(ImGuiCol_FrameBg));
            if (shown.ready)
            {
                const ImVec4 accent(0.409f, 0.510f, 0.835f, 1.0f);
                ImPlot::PlotShaded("##env", shown.x.data(), shown.ymin.data(), shown.ymax.data(),
                                   static_cast<int>(shown.x.size()),
                                   ImPlotSpec(ImPlotProp_FillColor, accent, ImPlotProp_FillAlpha, 0.75f));
                // Outline, so stretches where min == max (e.g. silence) still show
                const int n = static_cast<int>(shown.x.size());
                const ImPlotSpec line(ImPlotProp_LineColor, accent, ImPlotProp_LineWeight, 1.0f);
                ImPlot::PlotLine("##envmax", shown.x.data(), shown.ymax.data(), n, line);
                ImPlot::PlotLine("##envmin", shown.x.data(), shown.ymin.data(), n, line);
            }
            else if (job)
            {
                char text[64];
                const double frac = std::min(1.0, static_cast<double>(job->samplesRead) / static_cast<double>(job->expectedReads));
                snprintf(text, sizeof(text), "Building overview... %d%%", static_cast<int>(100.0 * frac));
                const ImVec2 ts = ImGui::CalcTextSize(text);
                dl->AddText(ImVec2(pos.x + 0.5f * (size.x - ts.x), pos.y + 0.5f * (size.y - ts.y)),
                            ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
            }

            // Grey box over the current view, at least a few pixels wide
            ImPlot::PushPlotClipRect();
            float x0 = ImPlot::PlotToPixels(static_cast<double>(start), 0.0).x;
            float x1 = ImPlot::PlotToPixels(static_cast<double>(start + viewLength), 0.0).x;
            if (x1 - x0 < 4.0f) { const float c = 0.5f * (x0 + x1); x0 = c - 2.0f; x1 = c + 2.0f; }
            dl->AddRectFilled(ImVec2(x0, pos.y), ImVec2(x1, end.y), IM_COL32(200, 200, 200, 70));
            dl->AddRect(ImVec2(x0, pos.y), ImVec2(x1, end.y), IM_COL32(220, 220, 220, 170));
            ImPlot::PopPlotClipRect();

            // Click or drag to centre the view at the mouse
            const bool hovered = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(pos, end);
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
                                  !shown.ready || shown.exact ? "" : " (sampled: short bursts may not show)");
            ImPlot::EndPlot();
        }
        ImPlot::PopStyleVar();
        return start != before;
    }
}
