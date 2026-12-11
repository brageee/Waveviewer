#pragma once

#include <vector>
#include <complex>
#include <memory>
#include <string.h>

#include "Plot.h"
#include "imgui.h"
#include "implot.h"

#include "Structs.h"
#include "Transformations.h"
#include "SampleSource.h"
#include "AbstractSampleSource.h"
#include "SampleProc.h"
#include "Filter.h"


typedef std::vector<std::complex<float>> vcf;
typedef std::vector<float> vf;
typedef std::vector<double> vd;

namespace gui
{

    class TimeDomain : Plot
    {
        public:
            TimeDomain();
            // Destructor.
            ~TimeDomain();  
            void Update(std::shared_ptr<AbstractSampleSource> src, int64_t &currentSampleIndex, Markers &markers, bool &updatePlots);
            int64_t GetSamplesPerRow() { return samplesPerRow; }

        private:
            void PlotData(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots);
            void ShowControls(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots);
            virtual void UpdateData(std::shared_ptr<SampleSource<std::complex<float>>> src, int64_t &currentSampleIndex) ;
            virtual void UpdateData(std::shared_ptr<SampleSource<float>> src, int64_t &currentSampleIndex);

            //Time Domain variables and parameters
            std::string currentSampleIndexStr = ""; // to facility math expressions
            std::string samplesPerRowStr = ""; // to facility math expressions
            std::string xPeriodStr = ""; // to facility math expressions
            std::string xReferenceStr = ""; // to facility math expressions
            vf signalReal;
            vf signalImag;
            bool displayReal = true;
            bool deriveReal = false;
            bool displayImag = true;
            bool displayAM = false;
            bool displayFM = false;
            bool displayPhase = false;
            int64_t numSamples = 0;
            bool isReal;
            ImPlotRect axis;
            vector<bool> updateXAxis {false, false, false, false, false};
            vector<bool> resizeY {true, true, true, true, true};            

            // I keeps the theme accent blue; Q is a warm amber that contrasts with
            // it (and stays distinct for red/green colour blindness) without
            // clashing with the red markers or green periodic lines.
            static constexpr ImVec4 kColorI {0.409f, 0.510f, 0.835f, 1.0f}; // #6882D5
            static constexpr ImVec4 kColorQ {0.929f, 0.655f, 0.290f, 1.0f}; // #EDA74A
            int traceController = 0; //0 real, 1 imag, 2 am, 3 fm, 4 phase
            bool traceResize = true;
            vector<complex<float>> dataWindowCF;         
            vector<float> dataWindowF;     
            // The time domain keeps ~64 bytes per sample (input plus six double
            // traces), so its view is capped lower than the other plots: ~1 GiB.
            static constexpr int64_t kMaxTimeDomainSamples = int64_t(1) << 24;
            void DecimateForDisplay();
            vd displayIndices;   
            vd dataReal;
            vd dataImag;
            vd dataAM;
            vd dataFM;
            vd dataPhase;
            vd periodicXVals;
            vd periodicYVals;            
            int numPeriodicXVals = 0;
            int numPeriodicYVals = 0;
            bool updatePeriodicXVals = false;
            bool updatePeriodicYVals = false;
            float degScale = 1.0f;
            float yRealMin = 0.0f;
            float yRealMax = 0.0f;            
            float yImagMin = 0.0f;
            float yImagMax = 0.0f;
            float yAMMin = 0.0f;
            float yAMMax = 0.0f;
            float yFMMin = 0.0f;
            float yFMMax = 0.0f;
            float yPhaseMin = 0.0f;
            float yPhaseMax = 0.0f;            
            vector<int> filterLenMA {1, 1, 1, 1, 1};
            vector<int> filterLenMedian {1, 1, 1, 1, 1};
            int filterLenTemp = 1;

            processing::filter::MovingAverage<float> realMA{1};
            processing::filter::MovingAverage<float> imagMA{1};
            processing::filter::MovingAverage<float> amMA{1};
            processing::filter::MovingAverage<float> fmMA{1};
            processing::filter::MovingAverage<float> phaseMA{1};

            processing::filter::Median<float> realMedian{1};
            processing::filter::Median<float> imagMedian{1};
            processing::filter::Median<float> amMedian{1};
            processing::filter::Median<float> fmMedian{1};
            processing::filter::Median<float> phaseMedian{1};
            
    };
}

