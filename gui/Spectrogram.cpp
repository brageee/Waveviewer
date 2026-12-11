#include "Spectrogram.h"
#include "Overview.h"
#include <algorithm>
#include <cmath>

namespace gui
{

    Spectrogram::Spectrogram()
    {
        /*
        std::string filename = "/home/user/wisdom_fftwf.cfg";
        int res = fftwf_import_wisdom_from_filename(filename.c_str());
        if(res)
            std::cout << "Read wisdom succesfully" << std::endl;
        else
            std::cout << "Could not read wisdom file "  << std::endl;
        */
        fftSizesList = {64,128,256,512,1024,2048,4096,8192,16384};
        for (size_t i = 0; i < fftSizesList.size(); i++)
        {            
            fftwf_plan plan = fftwf_plan_dft_1d(fftSizesList[i], fftForwardIn, fftForwardOut, FFTW_FORWARD, FFTW_ESTIMATE);
            fftwForwardPlans.push_back(plan);
        }
        samplesPerRow = 8192;
    }

    Spectrogram::~Spectrogram()
    {
        for (auto plan : fftwForwardPlans)
        {
             fftwf_destroy_plan(plan);
        }
        fftwf_free(fftForwardIn);
        fftwf_free(fftForwardOut);
        if(texture)
            glDeleteTextures(1, &texture);
    }

    void Spectrogram::Update(std::shared_ptr<AbstractSampleSource> src, int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        overviewSrc = src;
        numSamples = static_cast<int64_t>(src->Count());
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples, windowLength);                

        static ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;// | ImGuiTableFlags_RowBg;// | ImGuiTableFlags_NoBordersInBody;
        if (ImGui::BeginTable("##spectrogramlayout", 2, flags))
        {
            ImGui::TableSetupColumn("Control", ImGuiTableColumnFlags_WidthFixed, ImGui::GetContentRegionAvail().x* 0.2f);
            ImGui::TableSetupColumn("Plot", ImGuiTableColumnFlags_NoHide);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ShowControls(currentSampleIndex, markers, updatePlots); 
            //Update plot data
            if(updatePlots)
            {
                if(!src->RealSignal())         
                {
                    realFactor = 1;
                    std::shared_ptr<SampleSource<std::complex<float>>> concrete = std::dynamic_pointer_cast<SampleSource<std::complex<float>>>(src);
                    UpdateData(concrete, currentSampleIndex);
                    updatePlots = false;
                } else
                {
                    realFactor = 0.5;
                    std::shared_ptr<SampleSource<float>> concrete = std::dynamic_pointer_cast<SampleSource<float>>(src);
                    UpdateData(concrete, currentSampleIndex);
                    updatePlots = false;
                }
                if(markers.xPeriodic) updatePeriodicXVals = true;
            }
            if(updateDownsampling)
            {
                DownsampleColumns();
                updateDownsampling = false;
            }
            if(updatePeriodicXVals)
            {
                if(!(markers.xPeriod > 0))
                    numPeriodicXVals = 0;
                else
                    numPeriodicXVals = static_cast<int>(std::min(samplesPerRow/markers.xPeriod + 1.0, 10000.0));
                periodicXVals.resize(numPeriodicXVals);
                //First line at or after the left edge (and >= 0), on the reference grid
                double left = static_cast<double>(std::max<int64_t>(0, currentSampleIndex));
                double initVal = numPeriodicXVals == 0 ? 0.0 : markers.xPeriodicReference
                    + std::ceil((left-markers.xPeriodicReference)/markers.xPeriod)*markers.xPeriod;
                for (size_t i = 0; i < numPeriodicXVals; i++)
                {
                    periodicXVals[i] = initVal+i*markers.xPeriod;
                }
                updatePeriodicXVals = false;
            }

            xAxisMin = currentSampleIndex;
            xAxisMax = currentSampleIndex+samplesPerRow;                
            ImGui::TableNextColumn();
            PlotData(currentSampleIndex, markers, updatePlots);
            ImGui::EndTable();
        }
        
    }

    void Spectrogram::PlotData(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        ImPlot::PushColormap(map);                   
        ImGui::BeginChild("PlotData");
        const float plotHeight = PlotAreaHeight();
        const float scaleWidth = 6.0f*ImGui::GetFontSize();
        if(ImPlot::BeginPlot("##Heatmap1", ImVec2(-scaleWidth - ImGui::GetStyle().ItemSpacing.x, plotHeight)))
        {
            ImPlot::SetupAxes("Samples", "Frequency [Hz]");                            
            if(setXAxis) 
            {
               ImPlot::SetupAxisLimits(ImAxis_X1,axis.X.Min,axis.X.Max,ImPlotCond_Always);
               setXAxis = false;
            }
            if(setYAxis)
            {
                ImPlot::SetupAxisLimits(ImAxis_Y1,axis.Y.Min,axis.Y.Max,ImPlotCond_Always);
                setYAxis = false;
            }           
            ImPlot::SetupAxisFormat(ImAxis_X1, "%.0f");
                
            ImPlotPoint p1 {static_cast<double>(xAxisMin),yMin};
            ImPlotPoint p2 {static_cast<double>(xAxisMax),yMax};
            UpdateTexture();
            if(texture)
                ImPlot::PlotImage("##spectrogram", (ImTextureID)(intptr_t)texture, p1, p2);
            if(markers.displayXMarkers)
            {                            
                ImPlot::DragLineX(markers.XmarkerTD0ID,&markers.XmarkerTD0,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                ImPlot::TagX(markers.XmarkerTD0, ImVec4(1,0,0,1), "M1");
                ImPlot::DragLineX(markers.XmarkerTD1ID,&markers.XmarkerTD1,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                ImPlot::TagX(markers.XmarkerTD1, ImVec4(1,0,0,1), "M2");
            }   
            if(markers.xPeriodic)
            {
                ImPlot::PlotInfLines("##rv", periodicXVals.data(), numPeriodicXVals, ImPlotSpec(ImPlotProp_LineColor, ImVec4(0.3f, 0.7f, 0.2f, 0.700f), ImPlotProp_LineWeight, 1.0f));
            }
            if(markers.displayYMarkers)
            {
                ImPlot::DragLineY(markers.YmarkerTD0ID,&markers.YmarkerTD0,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                ImPlot::TagY(markers.YmarkerTD0, ImVec4(1,0,0,1), "M1");
                ImPlot::DragLineY(markers.YmarkerTD1ID,&markers.YmarkerTD1,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                ImPlot::TagY(markers.YmarkerTD1, ImVec4(1,0,0,1), "M2");
            }                                                 
            axis = ImPlot::GetPlotLimits();                     
            if(axis.X.Min<currentSampleIndex || axis.X.Max > currentSampleIndex+samplesPerRow)
            {
                updatePlots = true;
                currentSampleIndex = AxisToSample(axis.X.Min);
                if(axis.X.Min<0)
                {
                    currentSampleIndex = 0;
                    axis.X.Min = 0;
                    setXAxis = true;
                }                   
            }                        
            if(axis.X.Max>=numSamples-windowLength)
            {
                axis.X.Max = numSamples-1-windowLength; 
                setXAxis = true;
            } 
            if(axis.Y.Min<yMin)
            {
                axis.Y.Min = yMin;
                setYAxis = true;
            }
            if(axis.Y.Max>yMax)
            {
                axis.Y.Max = yMax;
                setYAxis = true;
            }
            if(std::abs((axis.X.Max-axis.X.Min) - samplesPerRow) > 1.0)
                updatePlots = true;
            samplesPerRow = std::max<int64_t>(AxisToSample(axis.X.Max-axis.X.Min), 1);             
            ImPlot::EndPlot();
        }
        ImGui::SameLine();
        ImPlot::ColormapScale("Power [dBFS]", yMinPSD, yMaxPSD, ImVec2(scaleWidth, plotHeight), "%.0f", 0, map);           
                
        if(gui::OverviewStrip("##overview", overviewSrc, currentSampleIndex, samplesPerRow + windowLength, numSamples))
        {
            setXAxis = true;                       
            setYAxis = true;
            updatePlots = true;            
        }
        ImGui::SetNextItemWidth(-1);
        if(gui::ViewScrollbar("##sampleScroll", currentSampleIndex, samplesPerRow + windowLength, numSamples))
        {
            setXAxis = true;                       
            setYAxis = true;
            updatePlots = true;            
        }
        ImGui::EndChild();
        //usleep(1000);
    }

    void Spectrogram::UpdateData(std::shared_ptr<SampleSource<float>> src, int64_t &currentSampleIndex)
    {
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples, windowLength);
        int miniPSDFFTSize = 256;    
        auto samples = GetSamplesPadded(*src, currentSampleIndex, miniPSDFFTSize);
        samplingRate = src->Rate();
        vf samplesWindow(samples.get()->begin(), samples.get()->end());            
        processing::transforms::PowerSpectrumWindowLog(samplesWindow, miniPowerWindow, miniPSDFFTSize, miniPSDFFTSize, 1, 1, WINDOW_HAMMING);
        miniBinIndices.resize(miniPSDFFTSize/2);   
        float hzPerBin = samplingRate/miniPSDFFTSize;                    
        for (int i = 0; i < miniPSDFFTSize/2; i++)
        {
            miniBinIndices[i] = i*hzPerBin;
            if(initYMinMax)
            {
                if(miniPowerWindow[miniPSDFFTSize/2+i] > yMaxPSD)
                    yMaxPSD = miniPowerWindow[miniPSDFFTSize/2+i];
                if(miniPowerWindow[miniPSDFFTSize/2+i] < yMinPSD)
                    yMinPSD = miniPowerWindow[miniPSDFFTSize/2+i];
            }
        }    
        initYMinMax = false;               
        vf miniTemp(miniPowerWindow.begin()+miniPSDFFTSize/2,miniPowerWindow.end());
        miniPowerWindow = miniTemp;
        int64_t shift = windowShift;
        const int numFFTs = NumFFTs(fftSize/2, shift);
        spectrogramFull.assign(static_cast<size_t>(numFFTs)*(fftSize/2), 0.0f);
        numFFTsFull = numFFTs;
        //Setup windowing taps
        std::vector<float> windowTaps(windowLength);
        SetupWindow(windowType, windowLength, windowTaps);
        for (int i = 0; i < numFFTs; i++)
        {
            auto samples = GetSamplesPadded(*src, static_cast<int64_t>(currentSampleIndex)+static_cast<int64_t>(i)*shift, windowLength);
            vcf samplesWindow(samples.get()->begin(), samples.get()->end());
            processing::transforms::SpectrogramFFT(samplesWindow, powerWindow, windowLength, fftSize, windowType, fftwForwardPlans[fftSizeIndex], fftForwardIn, fftForwardOut, windowTaps, true);
            size_t idx = 0;
            for (int j = 0; j < fftSize/2; j++)
            {
                idx = static_cast<size_t>(fftSize/2-1-j)*numFFTs+i;
                spectrogramFull[idx] = powerWindow[fftSize/2+j];                    
            }            
        }
                    
        updateDownsampling = true;

        //Setup y axis limits                                
        hzPerBin = samplingRate/fftSize;                    
        // Image rows are bins 0 .. N/2-1, each cell centred on k*fs/N
        yMin = -hzPerBin/2;
        yMax = (fftSize/2)*hzPerBin - hzPerBin/2;        
        if(setYAxis)
        {
            axis.Y.Min = yMin;
            axis.Y.Max = yMax;
        }                                                                                                                         
    } //End UpdateData float

    void Spectrogram::UpdateData(std::shared_ptr<SampleSource<std::complex<float>>> src, int64_t &currentSampleIndex)
    {
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples, windowLength);        
        //Mini power spectrum window 
        int miniPSDFFTSize = 256;                
        auto miniSamples = GetSamplesPadded(*src, currentSampleIndex, miniPSDFFTSize);
        samplingRate = src->Rate();
        vcf miniSamplesWindow(miniSamples.get()->begin(), miniSamples.get()->end());            
        processing::transforms::PowerSpectrumWindowLog(miniSamplesWindow, miniPowerWindow, miniPSDFFTSize, miniPSDFFTSize, 1, 1, WINDOW_HAMMING);
        miniBinIndices.resize(miniPowerWindow.size());   
        float hzPerBin = samplingRate/miniPowerWindow.size();                    
        for (int i = 0; i < miniPowerWindow.size(); i++)
        {
            miniBinIndices[i] = -samplingRate/2+i*hzPerBin;
            if(initYMinMax)
            {
                if(miniPowerWindow[i] > yMaxPSD)
                    yMaxPSD = miniPowerWindow[i];
                if(miniPowerWindow[i] < yMinPSD)
                    yMinPSD = miniPowerWindow[i];   
            }
        } 
        initYMinMax = false;
        //Spectrogram
        int64_t shift = windowShift;
        const int numFFTs = NumFFTs(fftSize, shift);
        spectrogramFull.assign(static_cast<size_t>(numFFTs)*fftSize, 0.0f);
        numFFTsFull = numFFTs;
        //Setup windowing taps        
        std::vector<float> windowTaps(windowLength);
        SetupWindow(windowType, windowLength, windowTaps); 
        vf powerWindow(fftSize,0);
        //auto t1 = high_resolution_clock::now();
        for (int i = 0; i < numFFTs; i++)
        {            
            auto samples = GetSamplesPadded(*src, static_cast<int64_t>(currentSampleIndex)+static_cast<int64_t>(i)*shift, windowLength);
            vcf samplesWindow(samples.get()->begin(), samples.get()->end());
            processing::transforms::SpectrogramFFT(samplesWindow, powerWindow, windowLength, fftSize, windowType, fftwForwardPlans[fftSizeIndex], fftForwardIn, fftForwardOut, windowTaps);
            size_t idx = 0;
            for (int j = 0; j < fftSize; j++)
            {
                idx = static_cast<size_t>(fftSize-1-j)*numFFTs+i;
                spectrogramFull[idx] = powerWindow[j];                    
            }            
        }
        //auto t2 = high_resolution_clock::now();
        //auto ms_int = duration_cast<milliseconds>(t2 - t1);
        //std::cout << "FFTs took " <<  ms_int.count() << " milliseconds" << std::endl;
        //Downsample            
        updateDownsampling = true;

        //Setup y axis limits                                
        hzPerBin = samplingRate/fftSize;                    
        // Image rows are bins -N/2 .. N/2-1, each cell centred on k*fs/N
        yMin = -samplingRate/2 - hzPerBin/2;
        yMax = samplingRate/2 - hzPerBin/2;        
        if(setYAxis)
        {
            axis.Y.Min = yMin;
            axis.Y.Max = yMax;
        }                                                                                                                           
    } //End UpdateData complex<float>

    void Spectrogram::ShowControls(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {        
        ImGui::BeginChild("ControlChild");//, ImVec2(ImGui::GetContentRegionAvail().x * 0.2f, -1));
        //ImGui::Text("Display parameters");
        ImGui::Text("Start sample");        
        ImGui::SetNextItemWidth(180);                 
        //if(ImGui::InputInt("##currentsampleindex", &currentSampleIndex))
        currentSampleIndexStr = std::to_string(currentSampleIndex);
        if(gui::InputStrAndEvaluateToInt("##spsampleIndexStr",currentSampleIndexStr))
        {         
            currentSampleIndex = std::stoll(currentSampleIndexStr);
            ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples, windowLength);
            //Check if we went out-of-bounds with out expression
            if(currentSampleIndex < 0)
                    currentSampleIndex = 0;            
            axis.X.Min = currentSampleIndex;
            axis.X.Max = axis.X.Min+samplesPerRow;   
            updatePlots = true;        
            setXAxis = true;
        }            
        ImGui::Text("Samples per row");   
        ImGui::SetNextItemWidth(180);                      
        //if(ImGui::InputInt("##numsamplesperrow", &samplesPerRow))
        samplesPerRowStr = std::to_string(samplesPerRow);
        if(gui::InputStrAndEvaluateToInt("##spsamplesPerRowStr",samplesPerRowStr))
        {
            samplesPerRow = std::stoll(samplesPerRowStr);
            ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples, windowLength);
            if(samplesPerRow<1)
                samplesPerRow = 1; 
            
            updatePlots = true;                         
            axis.X.Max = axis.X.Min+samplesPerRow;
            setXAxis = true;
            //windowShift = samplesPerRow/(2*fftSize*10);                           
        }  
        //Need code below in case plot is initialized with SPR>numSamples and
        //the code in Helper is not called        
        if(currentSampleIndex+samplesPerRow+windowLength >= numSamples)
            currentSampleIndex = numSamples-samplesPerRow-windowLength;
        if(currentSampleIndex < 0)
        {
            currentSampleIndex = 0;
            samplesPerRow = numSamples-windowLength-1;
            if(samplesPerRow < 1)
                samplesPerRow = 1;
        } 
        axis.X.Min = currentSampleIndex;
        axis.X.Max = axis.X.Min+samplesPerRow;   
        ImGui::Separator();
        ImGui::Text("Samples after downsampling");  
        if(ImGui::InputInt("##numsamplesafterdown", &samplesPerRowPlotMax))
        {
            if(samplesPerRowPlotMax<10)
                samplesPerRowPlotMax = 10;
            if(samplesPerRowPlotMax>8192)
                samplesPerRowPlotMax = 8192;
            updateDownsampling = true;
        }
        ImGui::Text("Spectral parameters");
        ImGui::Text("FFT length");
        if (ImGui::Combo("##fftsize", &fftSizeIndex, "64\0""128\0""256\0""512\0""1024\0""2048\0""4096\0""8192\0""16384\0")) {                    
            fftSize = fftSizesList[fftSizeIndex];                    
            setXAxis = true;
            setYAxis = true;
            updatePlots = true;
            windowShift = fftSize;
            windowLength = fftSize;
        } 
        ImGui::Text("Window type");
        if (ImGui::Combo("##windowtypeSP", &windowTypeIndex, "Hamming\0""Hann\0""BlackmanHarris4\0""BlackmanHarris7\0""Kaiser\0""Flattop\0""Triangular\0""RCosTaper\0")) {                    
            windowType = windowTypeList[windowTypeIndex];                    
            setXAxis = true;
            setYAxis = true;
            updatePlots = true;
        }            
        ImGui::Text("Window length");
        if(ImGui::InputInt("##windowlength", &windowLength))
            updatePlots = true;
        if(windowLength>fftSize)
            windowLength = fftSize;
        if(windowLength < 1)
            windowLength = 1;
        ImGui::Text("Window shift");
        if(ImGui::InputInt("##windowshift", &windowShift))
            updatePlots = true;
        if(windowShift < 1)
            windowShift = 1;
        //if(strideLength > fftSize)
        //    strideLength = fftSize;
        if(ImGui::Button("Resize Y"))
        {
            setYAxis = true;
            axis.Y.Min = yMin;
            axis.Y.Max = yMax;
        }
        ImGui::Text("Markers");
        ImGui::Checkbox("X markers", &markers.displayXMarkers);
        if(ImGui::Checkbox("Periodic", &markers.xPeriodic))
            updatePeriodicXVals = true;
        if(!markers.xPeriodic)
            ImGui::BeginDisabled();
        ImGui::Text("Period       "); ImGui::SameLine();        
        xPeriodStr = std::to_string(markers.xPeriod);
        if(gui::InputStrAndEvaluateToDouble("##xperiod", xPeriodStr))
        {
            markers.xPeriod = std::stof(xPeriodStr);
            if(markers.xPeriod <= 0)
                markers.xPeriod = 1;
            updatePeriodicXVals = true;
        }
            
        ImGui::Text("Reference"); ImGui::SameLine();        
        xReferenceStr = std::to_string(markers.xPeriodicReference);
        if(gui::InputStrAndEvaluateToDouble("##xPeriodRef", xReferenceStr))
        {
            markers.xPeriodicReference = std::stod(xReferenceStr);
            if(markers.xPeriodicReference < 0)
                markers.xPeriodicReference = 0;
            updatePeriodicXVals = true;
        }
        if(!markers.xPeriodic)
            ImGui::EndDisabled();  
        if(ImGui::Button("Reset x markers"))
        {
            markers.XmarkerTD0 = axis.X.Min+10;
            markers.XmarkerTD1 = markers.XmarkerTD0+samplesPerRow/4;    
            markers.xPeriodicReference = currentSampleIndex;
            updatePeriodicXVals = true;                
        }
        ImGui::Checkbox("Y markers", &markers.displayYMarkers);                
        if(ImGui::Button("Reset y markers"))
        {
            markers.YmarkerTD0 = axis.Y.Min+10;
            markers.YmarkerTD1 = axis.Y.Max-10;                    
        }
        //map = ImPlotColormap_Greys;
        if (ImPlot::ColormapButton(ImPlot::GetColormapName(map),ImVec2(225,0),map)) {
            map = (map + 1) % ImPlot::GetColormapCount();
            colormapChanged = true; // MainGui stores the choice in the ini
            // We bust the color cache of our plots so that item colors will
            // resample the new colormap in the event that they have already
            // been created. See documentation in implot.h.
            ImPlot::BustColorCache("##Heatmap1");
            //BustColorCache("##Heatmap2");
        }

        ImPlot::SetNextAxesToFit();
        //Do plotting
         //Mini power spectrum window          
        if(ImPlot::BeginPlot("##minipsd"))
        {                                                                
            ImPlot::SetupAxes(NULL, NULL, ImPlotAxisFlags_NoDecorations, ImPlotAxisFlags_NoDecorations);   
            ImPlot::DragLineY(0,&yMinPSD,ImVec4(1,1,1,1),1,ImPlotDragToolFlags_None);
            ImPlot::DragLineY(1,&yMaxPSD,ImVec4(1,1,1,1),1,ImPlotDragToolFlags_None);                                                       
            ImPlot::PlotLine("##minipsd", miniBinIndices.data(), miniPowerWindow.data(), static_cast<int>(std::min(miniBinIndices.size(), miniPowerWindow.size())));//,ImPlotLineFlags_None, 0, sizeof(float));                                                
            ImPlot::EndPlot();
        } 
        ImGui::EndChild();
    }


    // Number of FFT columns for the current view. The full-resolution image is
    // capped at kMaxSpectrogramCells floats: when the view is zoomed far out,
    // the hop between FFTs (`shift`, in/out) is widened so the columns still
    // span the whole view instead of allocating gigabytes.
    int Spectrogram::NumFFTs(int rows, int64_t &shift) const
    {
        constexpr int64_t kMaxSpectrogramCells = int64_t(1) << 25; // 128 MiB of float
        const int64_t maxFFTs = std::max<int64_t>(kMaxSpectrogramCells / std::max(rows, 1), 1);
        shift = std::max<int64_t>(shift, 1);
        int64_t n = samplesPerRow / shift;
        if (n > maxFFTs) {
            shift = (samplesPerRow + maxFFTs - 1) / maxFFTs;
            n = samplesPerRow / shift;
        }
        return static_cast<int>(std::clamp<int64_t>(n, 1, maxFFTs));
    }

    // Reduce the full-resolution image to at most samplesPerRowPlotMax
    // columns, keeping the strongest value of each bin of columns within
    // its own frequency row (so short bursts stay visible).
    void Spectrogram::DownsampleColumns()
    {
        const int rows = numFFTsFull > 0 ? static_cast<int>(spectrogramFull.size() / numFFTsFull) : 0;
        const int cols = std::min(numFFTsFull, samplesPerRowPlotMax);
        samplesPerRowPlot = std::max(cols, 1);
        if (rows == 0 || cols == 0) {
            spectrogram.assign(static_cast<size_t>(samplesPerRowPlot) * std::max(rows, 1), 0.0f);
            textureDirty = true;
            return;
        }
        if (cols == numFFTsFull) {
            spectrogram = spectrogramFull;
            textureDirty = true;
            return;
        }
        spectrogram.assign(static_cast<size_t>(rows) * cols, 0.0f);
        for (int r = 0; r < rows; r++) {
            const float *in = spectrogramFull.data() + static_cast<size_t>(r) * numFFTsFull;
            float *out = spectrogram.data() + static_cast<size_t>(r) * cols;
            for (int c = 0; c < cols; c++) {
                const int64_t b0 = static_cast<int64_t>(c) * numFFTsFull / cols;
                const int64_t b1 = std::max<int64_t>(b0 + 1, static_cast<int64_t>(c + 1) * numFFTsFull / cols);
                out[c] = *std::max_element(in + b0, in + b1);
            }
        }
        textureDirty = true;
    }

    // Colour-map the image and upload it, only when the data, colormap or
    // scale changed.
    void Spectrogram::UpdateTexture()
    {
        const int cols = samplesPerRowPlot;
        const int rows = cols > 0 ? static_cast<int>(spectrogram.size() / cols) : 0;
        if (rows == 0 || cols == 0)
            return;
        if (!textureDirty && map == textureMap && yMinPSD == textureMin && yMaxPSD == textureMax)
            return;

        constexpr int kLut = 256;
        ImU32 lut[kLut];
        for (int i = 0; i < kLut; i++)
            lut[i] = ImGui::ColorConvertFloat4ToU32(ImPlot::SampleColormap(i / float(kLut - 1), map));
        const double range = yMaxPSD - yMinPSD;
        const double scale = range != 0.0 ? (kLut - 1) / range : 0.0;
        std::vector<ImU32> pixels(spectrogram.size());
        for (size_t i = 0; i < spectrogram.size(); i++) {
            double t = (spectrogram[i] - yMinPSD) * scale;
            int k = std::isfinite(t) ? static_cast<int>(std::clamp(t, 0.0, double(kLut - 1))) : 0;
            pixels[i] = lut[k];
        }

        if (!texture) {
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        } else {
            glBindTexture(GL_TEXTURE_2D, texture);
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        if (rows != textureRows || cols != textureCols) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            textureRows = rows;
            textureCols = cols;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cols, rows, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        }
        glBindTexture(GL_TEXTURE_2D, 0);

        textureDirty = false;
        textureMap = map;
        textureMin = yMinPSD;
        textureMax = yMaxPSD;
    }
}