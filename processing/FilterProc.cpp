#include "FilterProc.h"

template <typename T>
FilterProc<T>::FilterProc(std::shared_ptr<SampleSource<T>> src, FilterVars vars)
{
    
}

template <>
FilterProc<float>::FilterProc(std::shared_ptr<SampleSource<float>> src, FilterVars vars) : SampleProc(src)
{
    sampleRate = static_cast<float>(this->src->Rate());
    if (sampleRate <= 0.0f) sampleRate = 1.0f;
    centerFreq = vars.centerFreq;
    cutoff = static_cast<float>(vars.cutoff / 2.0); // vars.cutoff is the two-sided pass bandwidth
    As = vars.attenuation;
    if(vars.filterType == 0)
        InitRealFilterFromBw();
    else
        InitRealFilterFromTaps(vars.realTaps);
}


template <>
FilterProc<std::complex<float>>::FilterProc(std::shared_ptr<SampleSource<std::complex<float>>> src,  FilterVars vars) : SampleProc(src)
{
    sampleRate = static_cast<float>(this->src->Rate());
    if (sampleRate <= 0.0f) sampleRate = 1.0f;
    centerFreq = vars.centerFreq;
    cutoff = static_cast<float>(vars.cutoff / 2.0); // vars.cutoff is the two-sided pass bandwidth
    As = vars.attenuation;
    if(vars.filterType == 0)
        InitComplexFilterFromBw();
    else if(vars.filterType == 1)
        InitComplexFilterFromTaps(vars.realTaps);
    else
        InitComplexFilterFromTaps(vars.complexTaps);   
}

template <typename T>
void FilterProc<T>::InitRealFilterFromBw() 
{
    unsigned int h_len = estimate_req_filter_len(0.05f, As);
    std::vector<float> h(h_len);
    liquid_firdes_kaiser(h_len, cutoff/sampleRate, As, 0.0f, h.data());
    for (size_t i = 0; i < h_len; i++)
    {
        float argument  = ((float)i - 0.5f*(float)h_len) * centerFreq / sampleRate;
        h[i] *= cosf(2*M_PI*argument);
    }
    realFilter = firfilt_rrrf_create(h.data(), h_len);
    this->SetHistory(h_len);   
}

template <typename T>
void FilterProc<T>::InitRealFilterFromTaps(std::vector<float> taps) 
{
    if (taps.empty()) taps = {1.0f}; // pass-through rather than a NULL filter            
    realFilter = firfilt_rrrf_create(taps.data(), taps.size());
    this->SetHistory(taps.size());   
}

template <typename T>
void FilterProc<T>::InitComplexFilterFromBw() 
{
    unsigned int h_len = estimate_req_filter_len(0.05f, As);
    std::vector<float> h(h_len);
    liquid_firdes_kaiser(h_len, cutoff/sampleRate, As, 0.0f, h.data());
    std::vector<std::complex<float>> hc(h_len);
    for (size_t i = 0; i < h_len; i++)
    {
        float argument  = ((float)i - 0.5f*(float)h_len) * centerFreq / sampleRate;
        hc[i] = h[i] * std::polar(1.0f, static_cast<float>(2*M_PI*argument));
        //h[i] *= cosf(2*M_PI*argument);        
    }    
    complexFilter = firfilt_cccf_create(hc.data(), h_len); 
    complexTaps = true;
    this->SetHistory(h_len);   
}


template <typename T>
void FilterProc<T>::InitComplexFilterFromTaps(std::vector<float> taps) 
{
    if (taps.empty()) taps = {1.0f};            
    complexFilterRealTaps = firfilt_crcf_create(taps.data(), taps.size());
    complexTaps = false;
    this->SetHistory(taps.size());   
}

template <typename T>
void FilterProc<T>::InitComplexFilterFromTaps(std::vector<std::complex<float>> taps) 
{
    if (taps.empty()) taps = {std::complex<float>(1.0f, 0.0f)};            
    complexFilter = firfilt_cccf_create(taps.data(), taps.size());   
    complexTaps = true; 
    this->SetHistory(taps.size());   
}

template <typename T>
void FilterProc<T>::DestroyFilters()
{
    if (realFilter)            { firfilt_rrrf_destroy(realFilter);            realFilter = nullptr; }
    if (complexFilter)         { firfilt_cccf_destroy(complexFilter);         complexFilter = nullptr; }
    if (complexFilterRealTaps) { firfilt_crcf_destroy(complexFilterRealTaps); complexFilterRealTaps = nullptr; }
}

template <typename T>
FilterProc<T>::~FilterProc()
{
    DestroyFilters();
}

template <typename T>
void FilterProc<T>::Reconfigure(FilterVars vars)
{
}

template <>
void FilterProc<float>::Reconfigure(FilterVars vars)
{
    centerFreq = vars.centerFreq;
    cutoff = static_cast<float>(vars.cutoff / 2.0); // vars.cutoff is the two-sided pass bandwidth
    As = vars.attenuation;
    DestroyFilters();
    if(vars.filterType == 0)
        InitRealFilterFromBw();
    else
        InitRealFilterFromTaps(vars.realTaps);
}

template <>
void FilterProc<std::complex<float>>::Reconfigure(FilterVars vars)
{
    centerFreq = vars.centerFreq;
    cutoff = static_cast<float>(vars.cutoff / 2.0); // vars.cutoff is the two-sided pass bandwidth
    As = vars.attenuation;
    DestroyFilters();
    if(vars.filterType == 0)
        InitComplexFilterFromBw();
    else if(vars.filterType == 1)
        InitComplexFilterFromTaps(vars.realTaps);
    else
        InitComplexFilterFromTaps(vars.complexTaps);
}

template <typename T>
void FilterProc<T>::Work(void* input, void* output, size_t count, int64_t sampleid)
{ 
}

template <>
void FilterProc<float>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    auto in = static_cast<std::vector<float>*>(input);
    auto out = static_cast<std::vector<float>*>(output);    
    out->resize(count);
    // Start from a clean state: the `history` samples SampleProc prepends
    // prime the filter, so the output does not depend on previous requests.
    firfilt_rrrf_reset(realFilter);
    firfilt_rrrf_execute_block(realFilter, in->data(), count, out->data());
}

template <>
void FilterProc<std::complex<float>>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    auto in = static_cast<std::vector<std::complex<float>>*>(input);
    auto out = static_cast<std::vector<std::complex<float>>*>(output);
    out->resize(count);
    if(complexTaps)
    {
        firfilt_cccf_reset(complexFilter);
        firfilt_cccf_execute_block(complexFilter, in->data(), count, out->data());
    }
    else
    {
        firfilt_crcf_reset(complexFilterRealTaps);
        firfilt_crcf_execute_block(complexFilterRealTaps, in->data(), count, out->data());
    }
}

template class FilterProc<std::complex<float>>;
template class FilterProc<float>;