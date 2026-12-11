#include "Scatterplot.h"
#include "Overview.h"

namespace gui
{

    Scatterplot::Scatterplot()
    {
        samplesPerRow = 8192;
    }

    Scatterplot::~Scatterplot()
    {
        
    }

    void Scatterplot::Update(std::shared_ptr<AbstractSampleSource> src, int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        overviewSrc = src;
        numSamples = static_cast<int64_t>(src->Count());
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);    
        isReal = src->RealSignal();    
        /*ShowControls(currentSampleIndex, markers, updatePlots);
        ImGui::SameLine();
        ImGui::BeginChild("ChildR", ImVec2(-1, -1));                                  
        */                        

        static ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;// | ImGuiTableFlags_RowBg;// | ImGuiTableFlags_NoBordersInBody;
        if (ImGui::BeginTable("##scatterlayout", 2, flags))
        {
            ImGui::TableSetupColumn("Control", ImGuiTableColumnFlags_WidthFixed, ImGui::GetContentRegionAvail().x* 0.2f);
            ImGui::TableSetupColumn("Plot", ImGuiTableColumnFlags_NoHide);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ShowControls(currentSampleIndex, markers, updatePlots);  
            //Update plot data
            if(updatePlots)
            {
                if(!isReal)         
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
                updateDecimation = true;
                if(!scale)
                    setAxisFit = true;
            }
            if(updateDecimation)
            {
                if(!isReal) UpdateDecimationComplex();
                else UpdateDecimationReal();
                updateDecimation = false;
            }              
            ImGui::TableNextColumn();
            PlotData(currentSampleIndex, markers, updatePlots);
            ImGui::EndTable();
        }
        
    }

    void Scatterplot::PlotData(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        // I and Q share one scale, so auto-size fits both axes. Fixed scaling
        // sets the limits itself every frame.
        const bool fitNow = setAxisFit && autoSize && !scale;
        //Plot scatterplot   
        ImGui::BeginChild("PlotData");
        if(ImPlot::BeginSubplots("##scatter", numRows, numCols, ImVec2(-1,PlotAreaHeight()), flags))
        { 
            for (size_t i = 0; i < numRows * numCols; i++)
            {
                //Set line style
                ImVec4 color = ImVec4(0.409f, 0.510f, 0.835f, 1.000f);
                const ImPlotSpec markerSpec = ImPlotSpec(ImPlotProp_Marker, ImPlotMarker_Circle, ImPlotProp_MarkerSize, static_cast<float>(pointSizeDouble), ImPlotProp_MarkerFillColor, color, ImPlotProp_MarkerLineColor, color);
                if(fitNow)
                    ImPlot::SetNextAxesToFit();   // per subplot: it only applies to the next BeginPlot
                if (ImPlot::BeginPlot(("##scatterplot" + std::to_string(i)).c_str())) {
                    if(scale) 
                        ImPlot::SetupAxesLimits(xMin,xMax,yMin,yMax, ImPlotCond_Always);                      
                    if(showSubplotIndex) ImPlot::PlotScatter(std::to_string(i).c_str(), samplesWindowMatrixReal[i].data(), samplesWindowMatrixImag[i].data(),samplesWindowMatrixReal[i].size(), markerSpec);
                    else ImPlot::PlotScatter("##scatter", samplesWindowMatrixReal[i].data(), samplesWindowMatrixImag[i].data(),samplesWindowMatrixReal[i].size(), markerSpec);
                    // Markers are in I (x) and Q (y); every subplot shows the
                    // same pair, and dragging one in any subplot moves them all.
                    if(markers.displayXMarkers)
                    {
                        ImPlot::DragLineX(markers.XmarkerTD0ID,&markers.XmarkerTD0,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                        ImPlot::TagX(markers.XmarkerTD0, ImVec4(1,0,0,1), "M1");
                        ImPlot::DragLineX(markers.XmarkerTD1ID,&markers.XmarkerTD1,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                        ImPlot::TagX(markers.XmarkerTD1, ImVec4(1,0,0,1), "M2");
                    }
                    if(markers.displayYMarkers)
                    {
                        ImPlot::DragLineY(markers.YmarkerTD0ID,&markers.YmarkerTD0,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                        ImPlot::TagY(markers.YmarkerTD0, ImVec4(1,0,0,1), "M1");
                        ImPlot::DragLineY(markers.YmarkerTD1ID,&markers.YmarkerTD1,ImVec4(1,0,0,0.5f),0.5f,ImPlotDragToolFlags_None);
                        ImPlot::TagY(markers.YmarkerTD1, ImVec4(1,0,0,1), "M2");
                    }
                    if(i == 0) axis = ImPlot::GetPlotLimits();
                    ImPlot::EndPlot();
                }
            }
            ImPlot::EndSubplots();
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

    void Scatterplot::UpdateDecimationReal()
    {
        samplesWindowMatrixReal.resize(decimation);
        samplesWindowMatrixImag.resize(decimation);
        for (size_t i = 0; i < decimation; i++)
        {
            samplesWindowMatrixReal[i].clear();
            samplesWindowMatrixImag[i].clear();
        }
        for (size_t i = 0; i < samplesPerRow/decimation; i++)
        {
            for (size_t j = 0; j < decimation; j++)
            {
                samplesWindowMatrixReal[j].push_back(samplesWindowReal[i*decimation+j]);
                samplesWindowMatrixImag[j].push_back(0);
            }                
        }
    }

    void Scatterplot::UpdateDecimationComplex()
    {
        samplesWindowMatrixReal.resize(decimation);
        samplesWindowMatrixImag.resize(decimation);
        for (size_t i = 0; i < decimation; i++)
        {
            samplesWindowMatrixReal[i].clear();
            samplesWindowMatrixImag[i].clear();
        }
        for (size_t i = 0; i < samplesPerRow/decimation; i++)
        {
            for (size_t j = 0; j < decimation; j++)
            {
                samplesWindowMatrixReal[j].push_back(samplesWindowComplex[i*decimation+j].real());
                samplesWindowMatrixImag[j].push_back(samplesWindowComplex[i*decimation+j].imag());
            }                
        }
    }

    void Scatterplot::UpdateData(std::shared_ptr<SampleSource<float>> src, int64_t &currentSampleIndex)
    {
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);                       
        //Need code below in case plot is initialized with SPR>numSamples and
        //the code in Helper is not called        
        if(currentSampleIndex+samplesPerRow >= numSamples)
            currentSampleIndex = numSamples-samplesPerRow;
        if(currentSampleIndex < 0)
        {
            currentSampleIndex = 0;
            samplesPerRow = numSamples;
        }
        auto samples = src->GetSamples(currentSampleIndex, samplesPerRow);
        if(!samples)
            return;
        samplesPerRow  = samples.get()->size();
        vf samplesWindowOrg(samples.get()->begin(), samples.get()->end());           
        samplingRate = src->Rate(); 
        float f = static_cast<float>(freqShift * piOver180 / samplingRate);
        float p = static_cast<float>(phaseAngle * M_PI/180.0f);
        processing::filter::FrequencyShiftTheta(samplesWindowOrg, samplesWindowReal, f, p);           
    } //End Update float


    void Scatterplot::UpdateData(std::shared_ptr<SampleSource<std::complex<float>>> src, int64_t &currentSampleIndex)
    {
        ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);
        //Need code below in case plot is initialized with SPR>numSamples and
        //the code in Helper is not called        
        if(currentSampleIndex+samplesPerRow >= numSamples)
            currentSampleIndex = numSamples-samplesPerRow;
        if(currentSampleIndex < 0)
        {
            currentSampleIndex = 0;
            samplesPerRow = numSamples;
        }
        auto samples = src->GetSamples(currentSampleIndex, samplesPerRow);
        if(!samples)
            return;
        samplesPerRow  = samples.get()->size();
        vcf samplesWindowOrg(samples.get()->begin(), samples.get()->end());           
        samplingRate = src->Rate(); 
        //float f = static_cast<float>(freqShift * piOver180 / samplingRate);
        float f = static_cast<float>(2*float(M_PI)*freqShift / samplingRate);
        float p = static_cast<float>(phaseAngle * M_PI/180.0f);
        processing::filter::FrequencyShiftTheta(samplesWindowOrg, samplesWindowComplex, f, p);
    } //End Update complex<float>

    void Scatterplot::ShowControls(int64_t &currentSampleIndex, Markers &markers, bool &updatePlots)
    {
        ImGui::BeginChild("ControlChild");//, ImVec2(ImGui::GetContentRegionAvail().x * 0.2f, -1));
        //ImGui::Text("Display parameters");
        ImGui::Text("Start sample");      
        ImGui::SetNextItemWidth(180);                           
        currentSampleIndexStr = std::to_string(currentSampleIndex);
        if(gui::InputStrAndEvaluateToInt("##scsampleIndexStr",currentSampleIndexStr))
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
        if(gui::InputStrAndEvaluateToInt("##scsamplesPerRowStr",samplesPerRowStr))
        {
            samplesPerRow = std::stoll(samplesPerRowStr);
            ClampView(currentSampleIndex, samplesPerRow, numSamples, kMaxViewSamples);
            if(samplesPerRow<1)
                samplesPerRow = 1; 
            
            updatePlots = true;                         
        }                           
        ImGui::Separator();
        ImGui::Text("Scatter view");
        ImGui::Text("Decimation");
        if(ImGui::InputInt("##decimation", &decimation))
        {
            if(decimation < 1)
                decimation = 1;
            //updatePlots = true;            
            updateDecimation = true;
        }
        ImGui::Text("Num rows");
        int prevNumRows = numRows;
        if(ImGui::InputInt("##rows", &numRows))
        {            
            if(numRows*numCols>decimation)
                numRows = prevNumRows;
            //updatePlots = true;
        }
        ImGui::Text("Num cols");
        int prevnumCols = numCols;
        if(ImGui::InputInt("##cols", &numCols))
        {            
            if(numRows*numCols>decimation)
                numCols = prevnumCols;
        }
        while(numCols*numRows > decimation)
        {
            numCols--;
            numRows--;
        }
        if(numCols<1)
            numCols = 1;
        if(numRows<1)
            numRows = 1;
        ImGui::BeginDisabled(scale);
        if(ImGui::Checkbox("Auto-size", &autoSize) && autoSize)
            setAxisFit = true;
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip(scale ? "Fixed scaling is on: the axes are set to +/- the scale."
                                    : "Refit I and Q whenever the data changes.\n"
                                      "Untick to keep a fixed (or zoomed) range while scrolling.");
        if(ImGui::Checkbox("Scaling", &scale) && !scale)
            setAxisFit = true;
        if(scale)
        {
            ImGui::SameLine();
            if(ImGui::InputDouble("##scale", &scaleDouble))
            {
                xMin = -scaleDouble;
                xMax = scaleDouble;
                yMin = -scaleDouble;
                yMax = scaleDouble;
            }
        }
        ImGui::Text("Point size");
        if(ImGui::InputInt("##point", &pointSizeInt))
        {
            if(pointSizeInt<1)
                pointSizeInt = 1;
            pointSizeDouble = static_cast<double>(pointSizeInt);
        }
        ImGui::Checkbox("Subplot index", &showSubplotIndex);
        ImGui::Separator();
        ImGui::Text("Frequency [Hz]");
        ImGui::SameLine();
        if(ImGui::InputDouble("##freqshift", &freqShift))
            updatePlots = true;
        ImGui::Text("Phase angle [deg]");
        ImGui::SameLine();
        if(ImGui::InputDouble("##phaseangle", &phaseAngle))
            updatePlots = true;
        ImGui::Separator();
        ImGui::Text("Markers");
        ImGui::Checkbox("X markers", &markers.displayXMarkers);
        if(ImGui::Button("Reset x markers"))
        {
            markers.XmarkerTD0 = axis.X.Min + 0.25*(axis.X.Max-axis.X.Min);
            markers.XmarkerTD1 = axis.X.Min + 0.75*(axis.X.Max-axis.X.Min);
        }
        ImGui::Checkbox("Y markers", &markers.displayYMarkers);                
        if(ImGui::Button("Reset y markers"))
        {
            markers.YmarkerTD0 = axis.Y.Min + 0.25*(axis.Y.Max-axis.Y.Min);
            markers.YmarkerTD1 = axis.Y.Min + 0.75*(axis.Y.Max-axis.Y.Min);
        }
        ImGui::EndChild();
    }

}