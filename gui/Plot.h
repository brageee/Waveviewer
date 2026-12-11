
#include <complex>
#include <cstdint>
#include <algorithm>
#include "AbstractSampleSource.h"
#include "SampleSource.h"
#include "Structs.h"

#pragma once

namespace gui
{
    class Plot
    {
        public:
            Plot() {};
            virtual ~Plot() {};
            // Largest view a plot will read at once (512 MiB of complex float):
            // zooming out on a huge file stops here instead of reading it all.
            static constexpr int64_t kMaxViewSamples = int64_t(1) << 26;
            virtual void Update(std::shared_ptr<AbstractSampleSource> src, int64_t &currentSampleIndex, Markers &markers, bool &updatePlots) = 0;
            virtual int64_t GetSamplesPerRow() { return samplesPerRow; }

        protected:
            virtual void UpdateData(std::shared_ptr<SampleSource<std::complex<float>>> src, int64_t &currentSampleIndex) = 0;
            virtual void UpdateData(std::shared_ptr<SampleSource<float>> src, int64_t &currentSampleIndex) = 0;
            virtual void ShowControls(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots) = 0;
            virtual void PlotData(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots) = 0;
            int64_t samplesPerRow;
            // The signal shown, for the whole-signal overview strip.
            std::shared_ptr<AbstractSampleSource> overviewSrc;
    };
}