#include "PowerSpectrum.h"
#include "Overview.h"
#include <algorithm>
#include <cmath>

namespace gui
{

    PowerSpectrum::PowerSpectrum()
    {
        samplesPerRow = 8192;   
    }

    PowerSpectrum::~PowerSpectrum()
    {
        
    }

    void PowerSpectrum::Update(std::shared_ptr<AbstractSampleSource> src, int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        overviewSrc = src;
        numSamples = static_cast<int64_t>(src->Count());
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);

        //ImGui::SameLine();
        //ImGui::BeginChild("ChildR", ImVec2(-1, -1));                                  
        /*
        if(currentSampleIndex+samplesPerRow>numSamples)             
        {
            currentSampleIndex = numSamples-samplesPerRow;                                                            
        }
        */        
        static ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;// | ImGuiTableFlags_RowBg;// | ImGuiTableFlags_NoBordersInBody;
        if (ImGui::BeginTable("##psdlayout", 2, flags))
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
                    std::shared_ptr<SampleSource<std::complex<float>>> concrete = std::dynamic_pointer_cast<SampleSource<std::complex<float>>>(src);
                    UpdateData(concrete, currentSampleIndex);
                    updatePlots = false;
                } else
                {
                    std::shared_ptr<SampleSource<float>> concrete = std::dynamic_pointer_cast<SampleSource<float>>(src);
                    UpdateData(concrete, currentSampleIndex);
                    updatePlots = false;
                }
                if(markers.xPeriodic) updatePeriodicXVals = true;
            }
            if(updatePeriodicXVals)
            {
                if(binIndices.empty() || !(markers.xPeriod > 0))
                {
                    numPeriodicXVals = 0;
                    periodicXVals.clear();
                    updatePeriodicXVals = false;
                }
            }
            if(updatePeriodicXVals)
            {
                //Cap the number of lines so a tiny period cannot allocate millions of them
                double span = binIndices.back()-binIndices.front();
                numPeriodicXVals = static_cast<int>(std::min(span/markers.xPeriod + 1.0, 10000.0));
                periodicXVals.resize(numPeriodicXVals);
                //First line at or after the left edge, on the reference grid
                double initVal = markers.xPeriodicReference
                    + std::ceil((binIndices[0]-markers.xPeriodicReference)/markers.xPeriod)*markers.xPeriod;
                for (size_t i = 0; i < numPeriodicXVals; i++)
                {
                    periodicXVals[i] = initVal+i*markers.xPeriod;
                }
                updatePeriodicXVals = false;
            }             
            ImGui::TableNextColumn();
            PlotData(currentSampleIndex, markers, updatePlots);
            ImGui::EndTable();
        }
    }

    void PowerSpectrum::PlotData(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        if(setAxisFit)
        {
            ImPlot::SetNextAxisToFit(ImAxis_X1);
            if(autoSizeY || forceYFit)
                ImPlot::SetNextAxisToFit(ImAxis_Y1);
            forceYFit = false;
        }
        ImGui::BeginChild("PlotData");                 
        if(ImPlot::BeginPlot("##psdplot", ImVec2(-1,PlotAreaHeight())))
        { 

            /*if(setAxisFit)
            {
                ImPlot::SetupAxisLimits(ImAxis_X1, binIndices[0], binIndices[binIndices.size()-1], ImPlotCond_Always);//, ImPlotCond_Once);                                
              
            } */     
            if(transformationPower>-3)                                          
                ImPlot::SetupAxes("Frequency [Hz]", transformationPower > 0 ? "Power [dBFS]" : "Power [dB]"); 
            else    
                ImPlot::SetupAxes("Samples","Power"); 
            //ImPlot::SetupAxisFormat(ImAxis_X1, "%.0f");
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
            ImPlot::PlotLine("##psd", binIndices.data(), powerWindow.data(), static_cast<int>(std::min(binIndices.size(), powerWindow.size())), ImPlotSpec(ImPlotProp_LineColor, ImVec4(0.409f, 0.510f, 0.835f, 1.000f), ImPlotProp_LineWeight, 1.0f));//,ImPlotLineFlags_None, 0, sizeof(float));                                                
            axis = ImPlot::GetPlotLimits();                                
            ImPlot::EndPlot();
        }         
        setAxisFit = false;
        if(numSamples>0)
        {
            if(gui::OverviewStrip("##overview", overviewSrc, currentSampleIndex, samplesPerRow, numSamples))
            {
                setAxisFit = true;
                updatePlots = true;
            }
            ImGui::SetNextItemWidth(-1);
            if(gui::ViewScrollbar("##sampleScroll", currentSampleIndex, samplesPerRow, numSamples))
            {
                setAxisFit = true;
                updatePlots = true;
            }
                
        }                                          
        ImGui::EndChild();
    }

    void PowerSpectrum::UpdateData(std::shared_ptr<SampleSource<float>> src, int64_t &currentSampleIndex)
    {
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);    
        //Need code below in case plot is initialized with SPR>numSamples and
        //the code in Helper is not called        
        if(currentSampleIndex+samplesPerRow > numSamples)
            currentSampleIndex = numSamples-samplesPerRow;
        if(currentSampleIndex < 0)
        {
            currentSampleIndex = 0;
            samplesPerRow = numSamples;
        } 
        
        //Update plots
        auto samples = src->GetSamples(currentSampleIndex, samplesPerRow);
        if(!samples)
            return;
        samplesPerRow = samples.get()->size();
        samplingRate = src->Rate();
        vf samplesWindow(samples.get()->begin(), samples.get()->end());            
        if(transformationPower>0)
        {
            processing::transforms::PowerSpectrumWindowLog(samplesWindow, powerWindow, windowLength, fftSize, upsampleInt, transformationPower, windowType);
            binIndices.resize(powerWindow.size());   
            float hzPerBin = upsampleInt*samplingRate/powerWindow.size();                    
            for (int i = 0; i < powerWindow.size()/2; i++)
            {
                binIndices[i] = i*hzPerBin;
            }
            vf powerWindowTemp(powerWindow.begin()+powerWindow.size()/2, powerWindow.end());
            powerWindow = powerWindowTemp;
            binIndices.resize(powerWindow.size());
        } else if (transformationPower == -1 || transformationPower == -2)
        {
            vf transformedData;
            if(transformationPower == -1)
                processing::transforms::AMDetect(samplesWindow, transformedData);
            else if(transformationPower == -2)
                processing::transforms::FMDetect(samplesWindow, transformedData);                                                                        
            processing::transforms::PowerSpectrumWindowLog(transformedData, powerWindow, windowLength, fftSize, upsampleInt, 1, windowType);                
            binIndices.resize(powerWindow.size()/2);   
            float hzPerBin = upsampleInt*samplingRate/powerWindow.size();                                
            for (int i = 0; i < powerWindow.size()/2; i++)
            {
                binIndices[i] = i*hzPerBin;
            }                
            vf powerWindowTemp(powerWindow.begin()+powerWindow.size()/2, powerWindow.end());
            powerWindow = powerWindowTemp;
        } else if(transformationPower == -3)
        {
            processing::transforms::autoCorrFFT(samplesWindow, powerWindow, fftSize);
            binIndices.resize(powerWindow.size());                   
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = i;
            }
        }else if (transformationPower == -4)
        {
            vf transformedData, powerWindowTemp;
            processing::transforms::autoCorrTD(samplesWindow, transformedData, delay);
            processing::transforms::autoCorrFFT(transformedData, powerWindowTemp, fftSize);
            binIndices.resize(powerWindowTemp.size());  
            powerWindow.resize(powerWindowTemp.size());
            //Perform moving average
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = i;
                powerWindow[i] = powerWindowTemp[i];
                if(i>2 && i < powerWindow.size()-2)
                {
                    float acc = 0.0f;
                    for (size_t j = 0; j < 4; j++)
                    {
                        acc += powerWindowTemp[i-2+j];
                    }
                    powerWindow[i] = acc/4.0f;
                }
            }
        }else if (transformationPower == -5)
        {
            vf transformedData;
            processing::transforms::autoCorrTD(samplesWindow, transformedData, fftSize);
            processing::transforms::Integrate(transformedData, powerWindow, fftSize, delay);
            binIndices.resize(powerWindow.size());                   
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = i;
            }
        }
        UpdateResolution();
        if(setAxisFitAfterUpdate) setAxisFit = true;
    } //End UpdateData float


    void PowerSpectrum::UpdateData(std::shared_ptr<SampleSource<std::complex<float>>> src, int64_t &currentSampleIndex)
    {
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);          
        //Need code below in case plot is initialized with SPR>numSamples and
        //the code in Helper is not called        
        if(currentSampleIndex+samplesPerRow > numSamples)
            currentSampleIndex = numSamples-samplesPerRow;
        if(currentSampleIndex < 0)
        {
            currentSampleIndex = 0;
            samplesPerRow = numSamples;
        }             
        auto samples = src->GetSamples(currentSampleIndex, samplesPerRow);
        if(!samples)
            return;
        samplesPerRow = samples.get()->size();
        vcf samplesWindow(samples.get()->begin(), samples.get()->end());           
        samplingRate = src->Rate(); 
        if(transformationPower>0)
        {
            processing::transforms::PowerSpectrumWindowLog(samplesWindow, powerWindow, windowLength, fftSize, upsampleInt, transformationPower, windowType);
            binIndices.resize(powerWindow.size());   
            float hzPerBin = upsampleInt*samplingRate/powerWindow.size();                    
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = -upsampleInt*samplingRate/2+i*hzPerBin;
            }
        } else if(transformationPower == -1 || transformationPower == -2)
        {
            vf transformedData;
            if(transformationPower == -1)
                processing::transforms::AMDetect(samplesWindow, transformedData);
            else if(transformationPower == -2)
                processing::transforms::FMDetect(samplesWindow, transformedData);                                                     
            processing::transforms::PowerSpectrumWindowLog(transformedData, powerWindow, windowLength, fftSize, upsampleInt, 1, windowType);                
            binIndices.resize(powerWindow.size()/2);   
            float hzPerBin = upsampleInt*samplingRate/powerWindow.size();                                
            for (int i = 0; i < powerWindow.size()/2; i++)
            {
                binIndices[i] = i*hzPerBin;
            }
            vf powerWindowTemp(powerWindow.begin()+powerWindow.size()/2, powerWindow.end());
            powerWindow = powerWindowTemp;
        } else if (transformationPower == -3)
        {
            processing::transforms::autoCorrFFT(samplesWindow, powerWindow, fftSize);
            binIndices.resize(powerWindow.size());                   
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = i;
            }
        } else if (transformationPower == -4)
        {
            vcf transformedData;
            vf powerWindowTemp;
            processing::transforms::autoCorrTD(samplesWindow, transformedData, delay);
            processing::transforms::autoCorrFFT(transformedData, powerWindowTemp, fftSize);
            binIndices.resize(powerWindowTemp.size());  
            powerWindow.resize(powerWindowTemp.size());
            //Perform moving average
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = i;
                powerWindow[i] = powerWindowTemp[i];
                if(i>2 && i < powerWindow.size()-2)
                {
                    float acc = 0.0f;
                    for (size_t j = 0; j < 4; j++)
                    {
                        acc += powerWindowTemp[i-2+j];
                    }
                    powerWindow[i] = acc/4.0f;
                }
            }
        } else if (transformationPower == -5)
        {
            vcf transformedData;
            processing::transforms::autoCorrTD(samplesWindow, transformedData, fftSize);
            processing::transforms::Integrate(transformedData, powerWindow, fftSize, delay);
            processing::transforms::Normalize(powerWindow);
            binIndices.resize(powerWindow.size());                   
            for (int i = 0; i < powerWindow.size(); i++)
            {
                binIndices[i] = i;
            }
        }
        UpdateResolution();
        if(setAxisFitAfterUpdate) setAxisFit = true;
    } //End UpdateData complex<float>

    void PowerSpectrum::ShowControls(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        ImGui::BeginChild("ControlChild");//, ImVec2(ImGui::GetContentRegionAvail().x * 0.2f, -1));
        //ImGui::Text("Display parameters");
        ImGui::Text("Start sample");   
        ImGui::SetNextItemWidth(180);                              
        currentSampleIndexStr = std::to_string(currentSampleIndex);
        if(gui::InputStrAndEvaluateToInt("##psdsampleIndexStr",currentSampleIndexStr))
        {         
            currentSampleIndex = std::stoll(currentSampleIndexStr);
            ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);
            //Check if we went out-of-bounds with out expression
            if(currentSampleIndex < 0)
                currentSampleIndex = 0;       
            updatePlots = true;     
        }
        ImGui::Text("Samples per row"); 
        ImGui::SetNextItemWidth(180);                                
        samplesPerRowStr = std::to_string(samplesPerRow);
        if(gui::InputStrAndEvaluateToInt("##psdsamplesPerRowStr",samplesPerRowStr))
        {
            samplesPerRow = std::stoll(samplesPerRowStr);
            ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);
            if(samplesPerRow<1)
                samplesPerRow = 1; 
            
            updatePlots = true;                         
        }  
        ImGui::Separator();
        ImGui::Text("Spectral parameters");
        if(transformationPower > -3 && rbwHz > 0)
        {
            ImGui::TextDisabled("RBW %sHz, %d average%s", formatSIValue(rbwHz, 2).c_str(), numAverages, numAverages == 1 ? "" : "s");
            if(ImGui::IsItemHovered())
                ImGui::SetTooltip("Resolution (noise) bandwidth of the window, and the number of\n"
                                  "50%%-overlapping segments averaged (Welch's method).\n"
                                  "0 dBFS = full-scale sinusoid. Noise reads 10*log10(RBW) dB\n"
                                  "below its density in dBFS/Hz.");
        }
        ImGui::Text("FFT length");
        if (ImGui::Combo("##fftsize", &fftSizeIndex, "64\0""128\0""256\0""512\0""1024\0""2048\0""4096\0""8192\0""16384\0")) {                    
            fftSize = fftSizesList[fftSizeIndex];    
            windowLength = fftSize;                
            setAxisFitAfterUpdate = true;
            updatePlots = true;
        }
        ImGui::Text("Window type");
        if (ImGui::Combo("##windowtypePSD", &windowTypeIndex, "Hamming\0""Hann\0""BlackmanHarris4\0""BlackmanHarris7\0""Kaiser\0""Flattop\0""Triangular\0""RCosTaper\0")) {                    
            windowType = windowTypeList[windowTypeIndex];                    
            setAxisFitAfterUpdate = true;
            updatePlots = true;
        }        
        ImGui::Text("Transformation parameters");
        ImGui::Text("Type");
        if (ImGui::Combo("##power", &powerTransformIndex, "1\0""2\0""4\0""8\0""AM\0""FM\0""AutoCorr\0""DelayAndCorr\0""DelayAndIntegrate\0")) {                    
            transformationPower = powerTransformList[powerTransformIndex];
            setAxisFitAfterUpdate = true;
            forceYFit = true;   // the y units change (dB, AM, autocorrelation...)
            updatePlots = true;
            if(transformationPower > 0)
            {
                upsampleInt = transformationPower;
                windowLength = fftSize;
            }
            else if(transformationPower == -1 || transformationPower == -2)
            {
                windowLength = fftSize;
                upsampleInt = 2;
            }
        }
        ImGui::Checkbox("Upsample", &upsampleBool);
        ImGui::SameLine();
        ImGui::BeginDisabled(!upsampleBool);
        int prevUpsampleInt = upsampleInt;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*0.4f);        
        ImGui::InputInt("##upsampleInt", &upsampleInt);
        if(prevUpsampleInt != upsampleInt)
        {
            setAxisFitAfterUpdate = true;
            updatePlots = true;
        }            
        if(upsampleInt<1)
            upsampleInt = 1;
        ImGui::EndDisabled();
        ImGui::Checkbox("Win len", &windowBool);
        ImGui::SameLine();
        ImGui::BeginDisabled(!windowBool);
        int prevWindowLength = windowLength;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*0.4f);
        ImGui::InputInt("##winlen", &windowLength);
        if(prevWindowLength != windowLength)
            updatePlots = true;
        ImGui::EndDisabled();
        if(windowLength > fftSize)
            windowLength = fftSize;
        if(windowLength<=0)
            windowLength = fftSize;
        if(transformationPower < -3)
        {            
            ImGui::Text("Delay");
            if(ImGui::InputInt("##delay", &delay))
            {
                updatePlots = true;
                setAxisFitAfterUpdate = true;
            }
        }
        if(delay < 0)
            delay = 0;
        //if(delay > fftSize)
        //    delay = fftSize;
        if(ImGui::Checkbox("Auto-size Y", &autoSizeY) && autoSizeY)
            setAxisFit = true;
        if(ImGui::IsItemHovered())
            ImGui::SetTooltip("Refit the power axis whenever the spectrum is recomputed.\n"
                              "Untick to keep a fixed (or zoomed) y range while scrolling.");
        ImGui::Separator();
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
            markers.XmarkerTD1 = axis.X.Max-20;                    
        }
        ImGui::Checkbox("Y markers", &markers.displayYMarkers);                
        if(ImGui::Button("Reset y markers"))
        {
            markers.YmarkerTD0 = axis.Y.Min+10;
            markers.YmarkerTD1 = axis.Y.Max-10;                    
        }
        ImGui::EndChild();
    }


    // Resolution bandwidth and number of averaged segments of the current spectrum
    void PowerSpectrum::UpdateResolution()
    {
        const int64_t len = std::min<int64_t>({static_cast<int64_t>(windowLength), static_cast<int64_t>(fftSize), samplesPerRow});
        if (len < 1 || samplingRate <= 0) {
            rbwHz = 0;
            numAverages = 0;
            return;
        }
        std::vector<float> taps(static_cast<size_t>(len));
        SetupWindow(windowType, static_cast<int>(len), taps);
        rbwHz = processing::transforms::EquivalentNoiseBandwidth(taps) * samplingRate / static_cast<double>(len);
        const int64_t hop = std::max<int64_t>(len / 2, 1);
        numAverages = static_cast<int>(std::min<int64_t>((samplesPerRow - len) / hop + 1, 1 << 30));
    }
}