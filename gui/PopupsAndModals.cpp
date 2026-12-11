#include <algorithm>

#include "PopupsAndModals.h"

using namespace std;
namespace gui
{
    void ShowError(bool &showError, string &errorMsg)
    {
        ImGui::OpenPopup("Error");
        ImGui::SetNextWindowPos({0.5f*ImGui::GetContentRegionAvail().x, 0.5f*ImGui::GetWindowHeight()});
        ImGui::SetNextWindowSize(ImVec2(static_cast<float>(200), static_cast<float>(100)),ImGuiCond_FirstUseEver);
        if(ImGui::BeginPopupModal("Error"))
        {
            ImGui::Text("%s", errorMsg.c_str());
            if (ImGui::Button("Close"))
            {
                showError = false;
                errorMsg = "";                
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }
    }

    void ShowFrequencyShiftMenu(double* shift, bool &show, bool &configured)
    {
        ImGui::OpenPopup("Frequency shift");      
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));    
        if(ImGui::BeginPopupModal("Frequency shift"))
        {
            ImGui::Text("Frequency shift signal");
            ImGui::Text("Shift in Hz:"); ImGui::SameLine();              
            ImGui::InputDouble("##shift", shift);          
            if (ImGui::Button("OK"))
            {                            
                show = false;
                configured = true;
                //cout << "Shift var: " << shift << endl;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {        
                //shift = 0.0f;
                configured = false;
                show = false;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }
    }

    void ShowResampleMenu(double* outputRate, bool &show, bool &configured)
    {
        ImGui::OpenPopup("Resample");      
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));    
        if(ImGui::BeginPopupModal("Resample"))
        {
            ImGui::Text("Resample signal");
            ImGui::Text("New rate:"); ImGui::SameLine();              
            ImGui::InputDouble("##shift", outputRate);          
            if (ImGui::Button("OK"))
            {                            
                show = false;
                configured = true;
                //cout << "Shift var: " << shift << endl;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {        
                //shift = 0.0f;
                configured = false;
                show = false;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }
    }

    void ShowFilterMenu(FilterVars &vars, bool &show, bool &configured)
    {
        // Last tap-parsing error, shown inline until the dialog is closed
        static std::string parseError;
        ImGui::OpenPopup("Filter");
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if(ImGui::BeginPopupModal("Filter"))
        {
            ImGui::Text("Filter signal");
            ImGui::RadioButton("BW range", &vars.filterType, 0);
            if(vars.filterType != 0)    ImGui::BeginDisabled();
            ImGui::Text("Center freq:"); ImGui::SameLine();
            ImGui::InputDouble("##center", &vars.centerFreq);
            ImGui::Text("Pass bandwidth"); ImGui::SameLine();
            ImGui::InputDouble("##cutoff", &vars.cutoff);
            ImGui::Text("Stop-band attenuation [dB]"); ImGui::SameLine();
            ImGui::InputDouble("##att", &vars.attenuation);
            if(vars.filterType != 0)    ImGui::EndDisabled();

            ImGui::RadioButton("Real taps", &vars.filterType, 1);
            if(vars.filterType != 1)    ImGui::BeginDisabled();
            ImGui::Checkbox("Flip taps##real", &vars.flipTapsReal);
            ImGui::Text("Taps:");
            ImGui::SameLine();
            ImGui::InputText("##realtaps", vars.realTapsChar, sizeof(vars.realTapsChar));
            if(vars.filterType != 1)    ImGui::EndDisabled();

            ImGui::RadioButton("Complex taps", &vars.filterType, 2);
            if(vars.filterType != 2)    ImGui::BeginDisabled();
            ImGui::Checkbox("Flip taps##complex", &vars.flipTapsImag);
            ImGui::Text("Taps (e.g. 0.5+0.1j, -0.2j):");
            ImGui::SameLine();
            ImGui::InputText("##complextaps", vars.complexTapsChar, sizeof(vars.complexTapsChar));
            if(vars.filterType != 2)    ImGui::EndDisabled();

            if(!parseError.empty())
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", parseError.c_str());

            if (ImGui::Button("OK"))
            {
                // vars.cutoff stays the pass bandwidth the user typed; FilterProc
                // converts it. (It used to be halved here, again on every reopen.)
                bool ok = true;
                if(vars.filterType == 1)
                    ok = ParseRealList(vars.realTapsChar, vars.realTaps, parseError);
                else if(vars.filterType == 2)
                    ok = ParseComplexList(vars.complexTapsChar, vars.complexTaps, parseError);
                if(ok)
                {
                    if(vars.filterType == 1 && vars.flipTapsReal)
                        std::reverse(vars.realTaps.begin(), vars.realTaps.end());
                    if(vars.filterType == 2 && vars.flipTapsImag)
                        std::reverse(vars.complexTaps.begin(), vars.complexTaps.end());
                    parseError.clear();
                    show = false;
                    configured = true;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                parseError.clear();
                configured = false;
                show = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    void ShowDDCMenu(double* centerFreq, double* outputRate, double* cutoff, double* attenuation, bool &show, bool &configured)
    {
        ImGui::OpenPopup("DDC");      
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));    
        if(ImGui::BeginPopupModal("DDC"))
        {
            ImGui::Text("DDC signal");
            ImGui::Text("Center freq:"); ImGui::SameLine();
            ImGui::InputDouble("##center", centerFreq);       
            ImGui::Text("New rate:"); ImGui::SameLine();              
            ImGui::InputDouble("##shift", outputRate);       
            ImGui::Text("Cutoff"); ImGui::SameLine();              
            ImGui::InputDouble("##cutoff", cutoff);  
            ImGui::Text("Stop-band attenuation [dB]"); ImGui::SameLine();              
            ImGui::InputDouble("##att", attenuation);  
            //ImGui::Text("Output rate"); ImGui::SameLine();              
            //ImGui::InputDouble("##rate", outputRate);          
            if (ImGui::Button("OK"))
            {                            
                show = false;
                configured = true;
                //cout << "Shift var: " << shift << endl;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {        
                //shift = 0.0f;
                configured = false;
                show = false;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }
    }

    void ShowOFDMDemodMenu(OFDMDemodVars &vars, bool &ofdmEnableCustomSampleReference, bool &show, bool &configured)
    {
        ImGui::OpenPopup("OFDM demod");      
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));    
        if(ImGui::BeginPopupModal("OFDM demod"))
        {            
            ImGui::Text("FFT size:"); ImGui::SameLine();
            ImGui::InputInt("##fftsize", &vars.fftSize);          
            ImGui::Text("CP size"); ImGui::SameLine();              
            ImGui::InputInt("##cplen", &vars.cpLen);  
            ImGui::Text("Symbol start"); ImGui::SameLine();              
            ImGui::InputInt("##symstart", &vars.symStart);  
            ImGui::Checkbox("Custom sample ref", &ofdmEnableCustomSampleReference);
            if(!ofdmEnableCustomSampleReference)
                ImGui::BeginDisabled();            
            ImGui::Text("Sample index reference"); ImGui::SameLine();              
            gui::InputInt64("##sampleref", &vars.sampleReference);          
            if(!ofdmEnableCustomSampleReference)
                ImGui::EndDisabled();   
            ImGui::Checkbox("Init with freq shift", &vars.initFreqShift);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("We find the a CFO estimate by averaging the angle of the OFDM symbol start sample."); 
            if(vars.initFreqShift)
            {
                ImGui::SameLine();
                ImGui::InputInt("##numsyms", &vars.numSymsToEstimateOffset);
            }
            ImGui::Checkbox("Calc freq shift/symbol", &vars.cpBasedShift);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("We use the cyclic prefix in each OFDM symbol to estimate the carrier offset for that symbol."); 
            ImGui::Checkbox("CFO est w/ pilot carriers", &vars.pilotCarrierEq);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The pilot carriers are assumed to be BPSK. By using pilots we try to make all carriers \n coherent so that constalletionss with absolute mapping are mapped correctly."); 
            if(!vars.pilotCarrierEq) ImGui::BeginDisabled();
            ImGui::Text("Pilot carriers:");    
            ImGui::SameLine();
            ImGui::InputText("##pilots", vars.pilotsChar, 1000);            
            ImGui::Text("Symbols per estimate:");
            ImGui::SameLine();
            ImGui::InputInt("##pilotblock", &vars.pilotEqBlockSymbols);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The pilot phase is averaged over fixed blocks of this many symbols,\ncounted from the symbol reference, so it does not change when you scroll.");
            if (vars.pilotEqBlockSymbols < 1) vars.pilotEqBlockSymbols = 1;
            if(!vars.pilotCarrierEq) ImGui::EndDisabled();
            if (ImGui::Button("OK"))
            {                            
                show = false;
                configured = true;
                std::string err;
                if(!ParseIntList(vars.pilotsChar, vars.pilotCarrierIndices, err))
                {
                    std::cerr << "Pilot carriers: " << err << std::endl;
                    vars.pilotCarrierIndices.clear();
                }
                //cout << "Shift var: " << shift << endl;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {                        
                show = false;
                configured = false;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }
    }

    void ShowTakeSkipMenu(TakeSkipVars &vars, bool &show, bool &configured, bool &showError, std::string &errorMsg)
    {
        ImGui::OpenPopup("Take/skip");      
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));    
        if(ImGui::BeginPopupModal("Take/skip"))
        {
            ImGui::InputText("##takeskip", vars.chr, 1000);
            ImGui::Checkbox("Custom sample ref", &vars.specifySampleReference);
            if(!vars.specifySampleReference)
                ImGui::BeginDisabled();            
            ImGui::Text("Sample index reference"); ImGui::SameLine();              
            gui::InputInt64("##sampleref", &vars.sampleReference);          
            if(!vars.specifySampleReference)
                ImGui::EndDisabled();                   
            if (ImGui::Button("OK"))
            {                 
                vars.str = vars.chr;
                std::string err;
                if(!ParseTakeSkipPattern(vars.str, vars.pattern, err))
                {
                    showError = true;
                    errorMsg = "Error parsing take/skip command: " + err;
                    configured = false;
                } else
                    configured = true;
                show = false;
                ImGui::CloseCurrentPopup();      
            }
            if (ImGui::Button("Cancel"))
            {                        
                show = false;
                configured = false;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }            
    }
    

    void ShowReconfigureWarning(bool &parse)
    {
        ImGui::OpenPopup("Reconfig warning");
        ImGui::SetNextWindowPos({0.5f*ImGui::GetContentRegionAvail().x, 0.5f*ImGui::GetWindowHeight()});
        ImGui::SetNextWindowSize(ImVec2(static_cast<float>(200), static_cast<float>(100)),ImGuiCond_FirstUseEver);
        if(ImGui::BeginPopupModal("Reconfig warning"))
        {
            ImGui::Text("%s", "Reconfiguring input will delete all derived plots! Continue ?");
            if (ImGui::Button("OK"))
            {                            
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                parse = false;
                ImGui::CloseCurrentPopup();                                
            }
            ImGui::EndPopup();   
        }
    }
}
/*
void ShowFrequencyShiftMeny(FrequencyShiftStruct &s)
{
    ImGui::OpenPopup("Frequency shift");
    ImGui::SetNextWindowPos({0.5f*ImGui::GetContentRegionAvail().x, 0.5f*ImGui::GetWindowHeight()});
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(200), static_cast<float>(100)));
    if(ImGui::BeginPopupModal("Frequency shift"))
    {
        ImGui::Text("%s", "Frequency shift signal");
        if (ImGui::Button("OK"))
        {                            
            ImGui::CloseCurrentPopup();                                
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {        
            ImGui::CloseCurrentPopup();                                
        }
        ImGui::EndPopup();   
    }
}

void ShowDerivedPlotMenu(DerivedPlot plot)
{
    ImGui::Text("Add derived plots for %s", plot.name.c_str());
    FrequencyShiftStruct s;
    if(ImGui::MenuItem("Frequency shift"))
    {
        cout << "Frequency shift meny " << endl;
        ShowFrequencyShiftMeny(s);
    }
        
    if (ImGui::Button("Close"))
        ImGui::CloseCurrentPopup();
}

*/