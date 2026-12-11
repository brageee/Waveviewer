#include <cstdint>

#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <complex>
#include <vector>
#include <iostream>
#include <fstream>
#include <string>
#include <utility>
#include "DataTypes.h"

struct FileInfo {
    std::string filename;
    std::string detectedFileType = "";
    int realOrComplex = 0;
    int sampleType = 2;
    int endianness = 0;
    bool supportedFormat = false;
    DataType datatype = UNKNOWN;
    double sampleRate = 1000.0;
    double frequency = 0.0;
    double timestampStart = 0.0;
    // Where the samples are in the file (container formats with a header)
    uint64_t dataOffset = 0;          // bytes to skip before the first sample
    uint64_t dataLength = 0;          // bytes of sample data; 0 = up to end of file
    std::vector<std::pair<std::string, std::string>> metadata; // shown in the open dialog
    std::string headerError;          // container recognised but not readable
};

struct Settings {
    std::string defaultPath = "";
    bool updatePath = true;
    std::string spectrogramColormap = "Viridis"; // ImPlot colormap name
};

enum DerivationType {
        INPUT_SOURCE, // not INPUT: clashes with the Win32 INPUT struct
        REAL,
        IMAG,
        AM,
        FM,
        PHASE,
        FREQSHIFT,
        RESAMPLE,
        FILTER,
        DDC,
        OFDMDEMOD,
        TAKESKIP
};


struct DerivedPlot {    
    DataType datatype;
    std::vector<float> dataFloat;
    std::vector<std::complex<float>> dataComplexFloat;
    std::vector<float> dataReal;
    std::vector<float> dataImag;
    int64_t numSamples = 0;
    std::vector<int> indices;
    std::string name;
    double sampleRate;
    double resamplingRatio = 1.0f;
    bool hasChildren = false;
    //std::ifstream fileHandler;
    //unique_ptr<DerivedPlot> parent = nullptr;
    //vector<unique_ptr<DerivedPlot>> children;
};

struct Markers {
    bool displayXMarkers = false;
    bool displayYMarkers = false;
    bool xPeriodic = false;
    bool yPeriodic = false;
    float xPeriod = 100;
    float yPeriod = 100;
    double xPeriodicReference = 0.0;
    double yPeriodicReference = 0.0;
    int XmarkerTD0ID = 1000;
    int XmarkerTD1ID = 1001;
    int YmarkerTD0ID = 1002;
    int YmarkerTD1ID = 1003;
    double XmarkerTD0 = 0;
    double XmarkerTD1 = 1;
    double YmarkerTD0 = 0;
    double YmarkerTD1 = 1;
    int controlTrace = 0;   //which TD trace to control with y markers and derive trace
    double yMarkerRangeMin = 0;
    double yMarkerRangeMax = 0;
};

struct FrequencyShiftStruct{
    double shift;    
};

struct FilterVars{
    double centerFreq = 0.0f;
    double cutoff = 100.0f; // pass bandwidth (Hz), two-sided
    double attenuation = 60;
    std::vector<float> realTaps;
    char realTapsChar[10000] = {};
    std::vector<std::complex<float>> complexTaps;
    char complexTapsChar[10000] = {};
    bool flipTapsReal = false;
    bool flipTapsImag = false;
    int filterType = 0; //0 = taps are derived based on cf, cutoff, att, 1 = real taps provided, 2 = complex taps provided
};

struct OFDMDemodVars{
    int fftSize = 64;
    int cpLen = 16;
    int ofdmSymLen = 80;
    int64_t sampleReference = 0;
    int symStart = 0;    
    bool cpBasedShift = false;
    bool initFreqShift = true;
    std::vector<int> pilotCarrierIndices;   
    char pilotsChar[1000] = {};
    bool pilotCarrierEq = false;
    /** Pilot phase is estimated over fixed blocks of this many symbols, counted
     *  from the symbol reference, so the result does not depend on the view. */
    int pilotEqBlockSymbols = 32;
    int numSymsToEstimateOffset = 100;
};

struct TakeSkipVars {
    std::string str;
    char chr[1000] = {};
    std::vector<int> pattern;
    int64_t sampleReference = 0;
    bool specifySampleReference = false;
};