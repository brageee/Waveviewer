#include "Transformations.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <type_traits>

using namespace processing::windowing;
using namespace std;

namespace processing::transforms
{
    namespace
    {
        // Copy input into the FFTW buffer, zero-padding (or truncating) to fftSize.
        void LoadFFTInput(const std::vector<std::complex<float>> &input, fftwf_complex *fftIn, unsigned int fftSize)
        {
            const size_t n = std::min<size_t>(input.size(), fftSize);
            for (size_t i = 0; i < n; i++)
            {
                fftIn[i][0] = input[i].real();
                fftIn[i][1] = input[i].imag();
            }
            for (size_t i = n; i < fftSize; i++)
            {
                fftIn[i][0] = 0.0f;
                fftIn[i][1] = 0.0f;
            }
        }
    }

    /**
     * Performs complex 1d fft on complex float input and returns std::vector<float> of 
     * power spectrum 
    */
    void fftCFCF(std::vector<std::complex<float>> &input, std::vector<std::complex<float>> &output, unsigned int fftSize)
    {
        //Setup fftw3 plan
        fftwf_plan plan;
        fftwf_complex* fftIn = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* fftOut = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));        
        plan = fftwf_plan_dft_1d(fftSize, fftIn, fftOut, FFTW_FORWARD, FFTW_ESTIMATE);
        //Resize output             
        output.resize(fftSize);
        LoadFFTInput(input, fftIn, fftSize);
        //Execute fft
        fftwf_execute(plan);
        //Copy to output
        for (size_t i = 0; i < fftSize; i++)
        {                        
            output[i] = std::complex<float>(fftOut[i][0],fftOut[i][1]);        
        }
        fftwf_free(fftIn);
        fftwf_free(fftOut);
        fftwf_destroy_plan(plan);
    }

    void fftCFCF(std::vector<std::complex<float>> &input, std::vector<std::complex<float>> &output, unsigned int fftSize, fftwf_plan plan, fftwf_complex* fftIn, fftwf_complex* fftOut)
    {        
        //Resize output             
        output.resize(fftSize);
        LoadFFTInput(input, fftIn, fftSize);
        //Execute fft
        fftwf_execute(plan);
        //Copy to output
        for (size_t i = 0; i < fftSize; i++)
        {                        
            output[i] = std::complex<float>(fftOut[i][0],fftOut[i][1]);        
        }
        
    }

    /**
     * Performs complex 1d fft on complex float input and returns std::vector<float> of 
     * power spectrum 
    */
    void ifftCFCF(std::vector<std::complex<float>> &input, std::vector<std::complex<float>> &output, unsigned int fftSize)
    {
        //Setup fftw3 plan
        fftwf_plan plan;
        fftwf_complex* fftIn = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* fftOut = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));        
        plan = fftwf_plan_dft_1d(fftSize, fftIn, fftOut, FFTW_BACKWARD, FFTW_ESTIMATE);
        //Resize output             
        output.resize(fftSize);
        LoadFFTInput(input, fftIn, fftSize);
        //Execute fft
        fftwf_execute(plan);
        //Copy to output
        for (size_t i = 0; i < fftSize; i++)
        {                     
            //std::cout << "i " << i << std::endl;
            output[i] = std::complex<float>(fftOut[i][0]/fftSize,fftOut[i][1]/fftSize);     
        }
        fftwf_free(fftIn);
        fftwf_free(fftOut);
        fftwf_destroy_plan(plan);
    }

    void ifftCFCF(std::vector<std::complex<float>> &input, std::vector<std::complex<float>> &output, unsigned int fftSize, fftwf_plan plan, fftwf_complex* fftIn, fftwf_complex* fftOut)
    {
        //Resize output             
        output.resize(fftSize);
        LoadFFTInput(input, fftIn, fftSize);
        //Execute fft
        fftwf_execute(plan);
        //Copy to output
        for (size_t i = 0; i < fftSize; i++)
        {                     
            //std::cout << "i " << i << std::endl;
            output[i] = std::complex<float>(fftOut[i][0]/fftSize,fftOut[i][1]/fftSize);     
        }
              
    }

    /**
     * Performs MATLAB type fftshift of input vector
     */
    template <typename T1, typename T2>
    void FFTShift(T1 &input, T1 &output)
    {
        int size = input.size();
        output.resize(size);
        int halfSize = size/2;
        memcpy(&output[0], &input[halfSize], (size-halfSize)*sizeof(T2));
        memcpy(&output[(size-halfSize)], &input[0], halfSize*sizeof(T2));
    }

    /**
     * Normalize signal/vector power to 1
     */
    /*template <typename T1, typename T2>
    void Normalize(T1 &input)
    {
        int size = input.size();
        float sumPower = 0.0f;
        for (size_t i = 0; i < size; i++)
        {
            sumPower += input[i].real()*input[i].real()+input[i].imag()*input[i].imag();
        }
        sumPower = 1.0f*sumPower/size;
        for (size_t i = 0; i < size; i++)
        {
            input[i] = input[i]/sqrt(sumPower*size);
        }        
    }*/
    void Normalize(std::vector<float> &input)
    {
        int size = input.size();
        float sumPower = 0.0f;
        for (size_t i = 0; i < size; i++)
        {
            sumPower += input[i]*input[i];
        }
        sumPower = 1.0f*sumPower/size;
        for (size_t i = 0; i < size; i++)
        {
            input[i] = input[i]/sqrt(sumPower*size);
        }        
    }

    void Normalize(std::vector<float> &input, float power)
    {
        int size = input.size();
        float sumPower = 0.0f;
        for (size_t i = 0; i < size; i++)
        {
            sumPower += input[i]*input[i];
        }
        sumPower = sumPower/(static_cast<float>(size)*power);
        for (size_t i = 0; i < size; i++)
        {
            input[i] = input[i]/sqrt(sumPower*size);
        }        
    }

    void Normalize(std::vector<std::complex<float>> &input)
    {
        int size = input.size();
        float sumPower = 0.0f;
        for (size_t i = 0; i < size; i++)
        {
            sumPower += input[i].real()*input[i].real()+input[i].imag()*input[i].imag();
        }
        sumPower = 1.0f*sumPower/size;
        for (size_t i = 0; i < size; i++)
        {
            input[i] = input[i]/sqrt(sumPower*size);
        }        
    }

    void Normalize(std::vector<std::complex<float>> &input, float power)
    {
        int size = input.size();
        float sumPower = 0.0f;
        for (size_t i = 0; i < size; i++)
        {
            sumPower += input[i].real()*input[i].real()+input[i].imag()*input[i].imag();
        }
        sumPower = sumPower/(static_cast<float>(size)*power);
        for (size_t i = 0; i < size; i++)
        {
            input[i] = input[i]/sqrt(sumPower*size);
        }        
    }

    /**
     * Performs complex 1d fft on complex float input and returns std::vector<float> of 
     * power spectrum 
    */
    void PowerSpectrumCFF(std::vector<std::complex<float>> &input, std::vector<float> &fftMagSq, unsigned int fftSize)
    {
        //Setup fftw3 plan
        fftwf_plan plan;
        fftwf_complex* fftIn = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* fftOut = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        plan = fftwf_plan_dft_1d(fftSize, fftIn, fftOut, FFTW_FORWARD, FFTW_ESTIMATE);
        //Resize output
        std::vector<float> fftMagSqT;
        fftMagSqT.resize(fftSize);
        LoadFFTInput(input, fftIn, fftSize);
        //Execute fft
        fftwf_execute(plan);
        //Copy to output
        for (size_t i = 0; i < fftSize; i++)
        {                        
            fftMagSqT[i] = fftOut[i][0]*fftOut[i][0]/fftSize+fftOut[i][1]*fftOut[i][1]/fftSize;        
        }
        FFTShift<std::vector<float>, float>(fftMagSqT, fftMagSq);
        fftwf_free(fftIn);
        fftwf_free(fftOut);
        fftwf_destroy_plan(plan);
    }    

    void PowerSpectrumLogCFF(std::vector<std::complex<float>> &input, std::vector<float> &fftMagSq, unsigned int fftSize, int power)
    {
        //Setup fftw3 plan
        fftwf_plan plan;
        fftwf_complex* fftIn = (fftwf_complex*) fftwf_malloc(fftSize * power * sizeof(fftwf_complex));
        fftwf_complex* fftOut = (fftwf_complex*) fftwf_malloc(fftSize * power * sizeof(fftwf_complex));        
        plan = fftwf_plan_dft_1d(fftSize * power, fftIn, fftOut, FFTW_FORWARD, FFTW_ESTIMATE);
        
        vector<complex<float>> interpolated;
        if(power>1)
            processing::filter::Interpolate(input, interpolated, power);
        else
            interpolated = input;

        //Complex multiply upsamples array with itself "power" times
        int powerToGo = power;
        
        while(powerToGo > 1)
        {
            float realSum = 0.0;

            for(int i = 0; i < interpolated.size(); i++)
            {
                realSum += fabs(interpolated[i].real());
            }

            float realAvg = interpolated.empty() ? 0.0f : realSum / interpolated.size();
            float scalingFactor = (realAvg > 0.0f) ? 1.0f / realAvg : 1.0f;

            for(int i = 0; i < interpolated.size(); i++)
            {
                interpolated[i] = interpolated[i] * scalingFactor;
                interpolated[i] = interpolated[i] * interpolated[i];
            }
            powerToGo = (int)(powerToGo/2);
        }

        LoadFFTInput(interpolated, fftIn, fftSize * power);

        //Execute fft
        fftwf_execute(plan);
        //Copy to output
        //Resize output             
        std::vector<float> fftMagSqT;
        fftMagSqT.resize(fftSize * power);  
        for (size_t i = 0; i < fftSize * power; i++)
        {                        
            fftMagSqT[i] = 10*log10(fftOut[i][0]*fftOut[i][0]+fftOut[i][1]*fftOut[i][1]);        
        }
        fftMagSq = fftMagSqT;
        FFTShift<std::vector<float>, float>(fftMagSqT, fftMagSq);

        fftwf_free(fftIn);
        fftwf_free(fftOut);
        fftwf_destroy_plan(plan);
    }

    // -----------------------------------------------------------------------
    // Power spectra in dBFS
    //
    // 0 dBFS is a full-scale sinusoid: a complex tone of magnitude 1, or a
    // real sine of peak amplitude 1. |X[k]|^2 is divided by the window's
    // coherent gain squared, (sum w)^2, so a tone on a bin centre reads its
    // true level whatever the window or FFT size. Real input is shown one
    // sided, so the power of the mirrored negative-frequency half is added
    // to every bin except DC and Nyquist (x2), and a real sine of peak A has
    // power A^2/2 rather than A^2 (another x2).
    //
    // Noise is not a tone: its level per bin depends on the resolution
    // bandwidth, see EquivalentNoiseBandwidth().
    // -----------------------------------------------------------------------
    namespace
    {
        constexpr float kMinPower = 1e-30f; // -300 dBFS instead of -inf for empty bins

        inline std::complex<float> AsComplex(float v) { return {v, 0.0f}; }
        inline std::complex<float> AsComplex(const std::complex<float> &v) { return v; }

        float CoherentGain(const std::vector<float> &taps)
        {
            double sum = 0.0;
            for (float t : taps) sum += t;
            return static_cast<float>(sum);
        }

        // Linear |X|^2 -> dBFS, in place, natural FFT order (DC at index 0).
        void ToDbfs(std::vector<float> &magSq, float coherentGain, bool realInput)
        {
            const size_t n = magSq.size();
            const float base = coherentGain != 0.0f ? 1.0f / (coherentGain * coherentGain) : 1.0f;
            for (size_t k = 0; k < n; k++) {
                float scale = base;
                if (realInput && k != 0 && !(n % 2 == 0 && k == n / 2))
                    scale *= 4.0f;
                magSq[k] = 10.0f * log10f(std::max(magSq[k] * scale, kMinPower));
            }
        }

        // Welch's method: windowed segments with 50 % overlap, |X|^2 averaged.
        template <typename T>
        void WelchDbfs(const std::vector<T> &x, std::vector<float> &output, unsigned int windowLen,
                       unsigned int fftSize, WindowType window, bool realInput)
        {
            const size_t n = std::max(fftSize, 1u);
            // Segment length: the window, never longer than the FFT or the data
            size_t len = std::min<size_t>(std::max(windowLen, 1u), n);
            if (!x.empty())
                len = std::min(len, x.size());

            std::vector<float> taps(len);
            SetupWindow(window, static_cast<int>(len), taps);
            const size_t hop = std::max<size_t>(len / 2, 1);
            const size_t numSegments = x.size() >= len ? (x.size() - len) / hop + 1 : 0;

            fftwf_complex *in = (fftwf_complex *)fftwf_malloc(n * sizeof(fftwf_complex));
            fftwf_complex *out = (fftwf_complex *)fftwf_malloc(n * sizeof(fftwf_complex));
            fftwf_plan plan = fftwf_plan_dft_1d(static_cast<int>(n), in, out, FFTW_FORWARD, FFTW_ESTIMATE);

            std::vector<float> acc(n, 0.0f);
            for (size_t s = 0; s < numSegments; s++) {
                const T *seg = x.data() + s * hop;
                for (size_t i = 0; i < len; i++) {
                    const std::complex<float> v = AsComplex(seg[i]) * taps[i];
                    in[i][0] = v.real();
                    in[i][1] = v.imag();
                }
                for (size_t i = len; i < n; i++)
                    in[i][0] = in[i][1] = 0.0f;
                fftwf_execute(plan);
                for (size_t k = 0; k < n; k++)
                    acc[k] += out[k][0] * out[k][0] + out[k][1] * out[k][1];
            }
            fftwf_destroy_plan(plan);
            fftwf_free(in);
            fftwf_free(out);

            if (numSegments > 0)
                for (auto &v : acc) v /= static_cast<float>(numSegments);
            ToDbfs(acc, CoherentGain(taps), realInput);
            FFTShift<std::vector<float>, float>(acc, output);
        }

        template <typename T>
        void PowerSpectrumImpl(const std::vector<T> &input, std::vector<float> &output, unsigned int windowLen,
                               unsigned int fftSize, int upsample, int power, WindowType window)
        {
            const bool realInput = std::is_same<T, float>::value;
            upsample = std::max(upsample, 1);
            std::vector<T> x;
            if (upsample > 1)
                processing::filter::Interpolate(input, x, upsample);
            else
                x = input;
            // Raise to a power (2, 4, 8: repeated squaring) to expose carriers of
            // PSK/QAM signals. A full-scale signal stays full scale.
            // (The interpolator has unity gain, so no level correction is needed.)
            for (int p = power; p > 1; p /= 2)
                for (auto &v : x) v = v * v;
            WelchDbfs(x, output, windowLen * upsample, fftSize * upsample, window, realInput);
        }

        template <typename T>
        void SpectrogramImpl(const std::vector<T> &input, std::vector<float> &output, unsigned int windowLen,
                             unsigned int fftSize, fftwf_plan plan, fftwf_complex *fftIn, fftwf_complex *fftOut,
                             const std::vector<float> &windowTaps, bool realInput)
        {
            const size_t len = std::min<size_t>({windowLen, fftSize, input.size(), windowTaps.size()});
            for (size_t i = 0; i < len; i++) {
                const std::complex<float> v = AsComplex(input[i]) * windowTaps[i];
                fftIn[i][0] = v.real();
                fftIn[i][1] = v.imag();
            }
            for (size_t i = len; i < fftSize; i++)
                fftIn[i][0] = fftIn[i][1] = 0.0f;
            fftwf_execute(plan);
            std::vector<float> magSq(fftSize);
            for (size_t k = 0; k < fftSize; k++)
                magSq[k] = fftOut[k][0] * fftOut[k][0] + fftOut[k][1] * fftOut[k][1];
            double gain = 0.0;
            for (size_t i = 0; i < len; i++) gain += windowTaps[i];
            ToDbfs(magSq, static_cast<float>(gain), realInput);
            FFTShift<std::vector<float>, float>(magSq, output);
        }
    }

    float EquivalentNoiseBandwidth(const std::vector<float> &taps)
    {
        double s1 = 0.0, s2 = 0.0;
        for (float t : taps) { s1 += t; s2 += double(t) * t; }
        return s1 != 0.0 ? static_cast<float>(taps.size() * s2 / (s1 * s1)) : 1.0f;
    }

    void PowerSpectrumWindowLog(std::vector<float> &input, std::vector<float> &output, unsigned int windowLen, unsigned int fftSize, int upsample, int power, WindowType window)
    {
        PowerSpectrumImpl(input, output, windowLen, fftSize, upsample, power, window);
    }

    void PowerSpectrumWindowLog(std::vector<std::complex<float>> &input, std::vector<float> &output, unsigned int windowLen, unsigned int fftSize, int upsample, int power, WindowType window)
    {
        PowerSpectrumImpl(input, output, windowLen, fftSize, upsample, power, window);
    }

    void SpectrogramFFT(std::vector<float> &input, std::vector<float> &output, unsigned int windowLen, unsigned int fftSize, WindowType window, fftwf_plan plan, fftwf_complex* fftIn, fftwf_complex* fftOut, std::vector<float> &windowTaps)
    {
        SpectrogramImpl(input, output, windowLen, fftSize, plan, fftIn, fftOut, windowTaps, true);
    }

    void SpectrogramFFT(std::vector<std::complex<float>> &input, std::vector<float> &output, unsigned int windowLen, unsigned int fftSize, WindowType window, fftwf_plan plan, fftwf_complex* fftIn, fftwf_complex* fftOut, std::vector<float> &windowTaps, bool realInput)
    {
        SpectrogramImpl(input, output, windowLen, fftSize, plan, fftIn, fftOut, windowTaps, realInput);
    }


    void PowerSpectrumLogWithLiquid(std::vector<float> &input, std::vector<float> &output, unsigned int windowLen, unsigned int fftSize, int power, liquid_window_type window)
    {        
        vector<float> interpolated;
        if(power>1)
            processing::filter::Interpolate(input, interpolated, power);
        else
            interpolated = input;

        //Complex multiply upsamples array with itself "power" times
        int powerToGo = power;
        
        while(powerToGo > 1)
        {
            float realSum = 0.0;

            for(int i = 0; i < interpolated.size(); i++)
            {
                realSum += fabs(interpolated[i]);
            }

            float realAvg = interpolated.empty() ? 0.0f : realSum / interpolated.size();
            float scalingFactor = (realAvg > 0.0f) ? 1.0f / realAvg : 1.0f;

            for(int i = 0; i < interpolated.size(); i++)
            {
                interpolated[i] = interpolated[i] * scalingFactor;
                interpolated[i] = interpolated[i] * interpolated[i];
            }
            powerToGo = (int)(powerToGo/2);
        }

        //std::complex<float>* spinput = (std::complex<float>*) malloc(interpolated.size()*sizeof(complex<float>));
        //memcpy(&spinput[0], &interpolated[0],interpolated.size()*sizeof(complex<float>));        

        spgramf q = spgramf_create(fftSize*power, window, windowLen, windowLen);
        spgramf_write(q, interpolated.data(), interpolated.size());

        float * psd = (float *) malloc(fftSize*power*sizeof(float));
        
        spgramf_get_psd(q, psd);
        spgramf_destroy(q);

        output.resize(fftSize*power);
        for (int i = 0; i < fftSize*power; i++)
        {
            float t = psd[i];
            output[i] = t;//10*log10(psd[i]);
        }        
        //memcpy(&output[0], &psd[0], fftSize*sizeof(float));
        
        free(psd);
        //free(spinput);
    }

    void PowerSpectrumLogWithLiquid(std::vector<std::complex<float>> &input, std::vector<float> &output, unsigned int windowLen, unsigned int fftSize, int power, liquid_window_type window)
    {        
        vector<complex<float>> interpolated;
        if(power>1)
            processing::filter::Interpolate(input, interpolated, power);
        else
            interpolated = input;

        //Complex multiply upsamples array with itself "power" times
        int powerToGo = power;
        
        while(powerToGo > 1)
        {
            float realSum = 0.0;

            for(int i = 0; i < interpolated.size(); i++)
            {
                realSum += fabs(interpolated[i].real());
            }

            float realAvg = interpolated.empty() ? 0.0f : realSum / interpolated.size();
            float scalingFactor = (realAvg > 0.0f) ? 1.0f / realAvg : 1.0f;

            for(int i = 0; i < interpolated.size(); i++)
            {
                interpolated[i] = interpolated[i] * scalingFactor;
                interpolated[i] = interpolated[i] * interpolated[i];
            }
            powerToGo = (int)(powerToGo/2);
        }

        //std::complex<float>* spinput = (std::complex<float>*) malloc(interpolated.size()*sizeof(complex<float>));
        //memcpy(&spinput[0], &interpolated[0],interpolated.size()*sizeof(complex<float>));        

        spgramcf q = spgramcf_create(fftSize*power, window, windowLen, windowLen);
        spgramcf_write(q, interpolated.data(), interpolated.size());

        float * psd = (float *) malloc(fftSize*power*sizeof(float));
        
        spgramcf_get_psd(q, psd);
        spgramcf_destroy(q);

        output.resize(fftSize*power);
        for (int i = 0; i < fftSize*power; i++)
        {
            float t = psd[i];
            output[i] = t;//10*log10(psd[i]);
        }        
        //memcpy(&output[0], &psd[0], fftSize*sizeof(float));
        
        free(psd);
        //free(spinput);
    }

    void CalculateWaterfallLiquid(vcf input, vector<float> &output, unsigned int nfft, liquid_window_type window, unsigned int windowLength, unsigned int delay, unsigned int time)
    {
        spwaterfallcf periodogram = spwaterfallcf_create(nfft, window, windowLength, delay, time);
        unsigned int numSamples = input.size();
        spwaterfallcf_write(periodogram, input.data(), numSamples);
        const float * psd = spwaterfallcf_get_psd(periodogram); // owned by periodogram
        output.resize(nfft*2*time);
        for (unsigned int i = 0; i < nfft*2*time; i++)
        {
            output[i] = psd[i];
        }
        spwaterfallcf_destroy(periodogram);
    }

    /**
     * Performs autocorrelation through FFT and real vector
    */

    void autoCorrFFT(std::vector<float> input, std::vector<float> &output, unsigned int fftSize)
    {
        //Setup fftw3 plans (forward and backward)
        fftwf_plan planf, planb;        
        fftwf_complex* x = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* X = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));        
        planf = fftwf_plan_dft_1d(fftSize, x, X, FFTW_FORWARD, FFTW_ESTIMATE);
        fftwf_complex* Rx = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* rx = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        planb = fftwf_plan_dft_1d(fftSize, Rx, rx, FFTW_BACKWARD, FFTW_ESTIMATE);

        //Set up local variables
        unsigned int numSamples = input.size();        
        unsigned int numFFTs = ceil(double(numSamples)/double(fftSize));
        output.clear();
        output.resize(fftSize/2); 

        std::vector<float> windowTaps(fftSize);
        SetupWindow(WINDOW_HAMMING, fftSize, windowTaps);
        
        //For each block of data do autocorrelation
        for (int j = 0; j < numFFTs; j++)
        {
            //Copy data to fft input            
            unsigned int localWindowLen = (numSamples<fftSize) ? numSamples : fftSize;
            numSamples -= fftSize;            
            for (int i = 0; i < localWindowLen; i++)
            {                                
                x[i][0] = input[j*fftSize+i]*windowTaps[i];
                x[i][1] = 0;
            }
            for (int i = localWindowLen; i < fftSize; i++)
            {
                x[i][0] = 0;
                x[i][1] = 0;
            }
            
            //Execute fft
            fftwf_execute(planf);

            //Do autoCorr X(w)*conj(X(w))           
            for (size_t i = 0; i < fftSize; i++)
            {                        
                Rx[i][0] = X[i][0]*X[i][0]+X[i][1]*X[i][1];        
                Rx[i][1] = 0;        
            }
            fftwf_execute(planb);

            //Copy output of FFT into output vector
            for (size_t i = 0; i < fftSize/2; i++)
            {                       
                output[i] += (rx[i][0]*rx[i][0]+rx[i][1]*rx[i][1])/fftSize;//rx[i][0]*rx[i][0]+rx[i][1]*rx[i][1];
            }
        }
               
        for (size_t i = 0; i < fftSize/2; i++)
        {            
            output[i] = 10*log10(output[i]/numFFTs); //not sure if normalization is correct            
        }

        fftwf_free(x);
        fftwf_free(X);
        fftwf_free(Rx);
        fftwf_free(rx);
        fftwf_destroy_plan(planf);
        fftwf_destroy_plan(planb);
    }


    void autoCorrFFT(std::vector<std::complex<float>> input, std::vector<float> &output, unsigned int fftSize)
    {        
        //Setup fftw3 plans (forward and backward)
        fftwf_plan planf, planb;        
        fftwf_complex* x = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* X = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));        
        planf = fftwf_plan_dft_1d(fftSize, x, X, FFTW_FORWARD, FFTW_ESTIMATE);
        fftwf_complex* Rx = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        fftwf_complex* rx = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
        planb = fftwf_plan_dft_1d(fftSize, Rx, rx, FFTW_BACKWARD, FFTW_ESTIMATE);

        //Set up local variables
        unsigned int numSamples = input.size();        
        unsigned int numFFTs = ceil(double(numSamples)/double(fftSize));   
        output.clear();
        output.resize(fftSize/2);      

        std::vector<float> windowTaps(fftSize);
        SetupWindow(WINDOW_HAMMING, fftSize, windowTaps);
        
        //For each block of data do autocorrelation
        for (int j = 0; j < numFFTs; j++)
        {
             //Copy data to fft input            
            unsigned int localWindowLen = (numSamples<fftSize) ? numSamples : fftSize;
            numSamples -= fftSize;
            std::complex<float> temp;
            for (int i = 0; i < localWindowLen; i++)
            {                        
                temp = input[j*fftSize+i] * windowTaps[i];        
                x[i][0] = temp.real();
                x[i][1] = temp.imag();
            }
            for (int i = localWindowLen; i < fftSize; i++)
            {
                x[i][0] = 0;
                x[i][1] = 0;
            }
            
            //Execute fft
            fftwf_execute(planf);

            //Do autoCorr X(w)*conj(X(w))           
            for (size_t i = 0; i < fftSize; i++)
            {                        
                Rx[i][0] = X[i][0]*X[i][0]+X[i][1]*X[i][1];        
                Rx[i][1] = 0;        
            }
            fftwf_execute(planb);

            //Copy output of FFT into output vector
            for (size_t i = 0; i < fftSize/2; i++)
            {                       
                output[i] += (rx[i][0]*rx[i][0]+rx[i][1]*rx[i][1])/fftSize;//rx[i][0]*rx[i][0]+rx[i][1]*rx[i][1];
            }
        }
               
        for (size_t i = 0; i < fftSize/2; i++)
        {
            output[i] = 10*log10(output[i]/numFFTs); //not sure if normalization is correct
        }

        fftwf_free(x);
        fftwf_free(X);
        fftwf_free(Rx);
        fftwf_free(rx);
        fftwf_destroy_plan(planf);
        fftwf_destroy_plan(planb);
    }

    void autoCorrTD(std::vector<float> input, std::vector<float> &output, int delay)
    {
        int inputSize = input.size();
        output.resize(inputSize);
        int delayIndex;
        for (size_t i = 0; i < inputSize; i++)
        {
            // circular delay; any delay (negative or > size) wraps
            delayIndex = static_cast<int>((static_cast<int64_t>(i) + delay) % inputSize);
            if(delayIndex < 0)
                delayIndex += inputSize;
            output[i] = input[i]*input[delayIndex];
        }        
    }

    void autoCorrTD(std::vector<std::complex<float>> input, std::vector<std::complex<float>> &output, int delay)
    {
        int inputSize = input.size();
        output.resize(inputSize);
        int delayIndex;
        for (size_t i = 0; i < inputSize; i++)
        {
            // circular delay; any delay (negative or > size) wraps
            delayIndex = static_cast<int>((static_cast<int64_t>(i) + delay) % inputSize);
            if(delayIndex < 0)
                delayIndex += inputSize;
            output[i] = input[i]*conj(input[delayIndex]);
        }
        
    }

    /**
     * Integrate with filter
    */
   void Integrate(std::vector<float> input, std::vector<float> &output, int fftSize, int delay)
   {
    int symbolPeriod = fftSize + delay;
    int numBlocks = input.size()/symbolPeriod;
    if(numBlocks == 0) numBlocks = 1;
    vector<float> integratedBlock(symbolPeriod);
    int remainingSamples = input.size();
    for (size_t i = 0; i < numBlocks; i++)
    {
        size_t tempLen = min(remainingSamples, symbolPeriod);
        remainingSamples -= tempLen;
        for (size_t j = 0; j < tempLen; j++)
        {
            integratedBlock[j] += input[i*symbolPeriod + j];
        }        
    }
    vector<float> integratedBlockMag(symbolPeriod);
    for (size_t i = 0; i < symbolPeriod; i++)
    {        
        integratedBlockMag[i] = integratedBlock[i]*integratedBlock[i]/static_cast<float>(numBlocks);
    }
    vector<float> integratedBlockMagFiltered(symbolPeriod);
    int filterLen = delay;
    if(filterLen < 3)
        filterLen = 3;
    vector<float> lowpassFilter(filterLen);
    lowpassFilter.assign(filterLen, 1.0f/static_cast<float>(filterLen));
    for (size_t i = 0; i < symbolPeriod; i++)
    {
        for (size_t j = 0; j < filterLen; j++)
        {
            integratedBlockMagFiltered[i] += integratedBlockMag[(i+j)%symbolPeriod] * lowpassFilter[j];
        }
    }
    output = integratedBlockMagFiltered;    
   }

   void Integrate(std::vector<std::complex<float>> input, std::vector<float> &output, int fftSize, int delay)
   {
    int symbolPeriod = fftSize + delay;
    int numBlocks = input.size()/symbolPeriod;
    if(numBlocks == 0) numBlocks = 1;
    vcf integratedBlock(symbolPeriod);
    int remainingSamples = input.size();
    for (size_t i = 0; i < numBlocks; i++)
    {
        size_t tempLen = min(remainingSamples, symbolPeriod);
        remainingSamples -= tempLen;
        for (size_t j = 0; j < tempLen; j++)
        {
            integratedBlock[j] += input[i*symbolPeriod + j];
        }        
    }
    vector<float> integratedBlockMag(symbolPeriod);
    for (size_t i = 0; i < symbolPeriod; i++)
    {
        float re = integratedBlock[i].real()/static_cast<float>(numBlocks);
        float imag = integratedBlock[i].imag()/static_cast<float>(numBlocks);
        integratedBlockMag[i] = re*re + imag*imag;
    }
    vector<float> integratedBlockMagFiltered(symbolPeriod);
    int filterLen = delay;
    if(filterLen < 3)
        filterLen = 3;
    vector<float> lowpassFilter(filterLen);
    lowpassFilter.assign(filterLen, 1.0f/static_cast<float>(filterLen));
    for (size_t i = 0; i < symbolPeriod; i++)
    {
        for (size_t j = 0; j < filterLen; j++)
        {
            integratedBlockMagFiltered[i] += integratedBlockMag[(i+j)%symbolPeriod] * lowpassFilter[j];
        }
    }
    output = integratedBlockMagFiltered;    
   }

    /**
     * Returns real of complex
     * 
    */

    void RealDetect(std::vector<std::complex<float>> input, std::vector<float> &output)
    {
        output.resize(input.size());
        for (size_t i = 0; i < input.size(); i++)
        {
            output[i] = input[i].real();
        }        
    }

    /**
     * Returns real of complex
     * 
    */

    void ImagDetect(std::vector<std::complex<float>> input, std::vector<float> &output)
    {
        output.resize(input.size());
        for (size_t i = 0; i < input.size(); i++)
        {
            output[i] = input[i].imag();
        }        
    }

    /**
     * Performs AM detect on complex float input
     * 
    */

    void AMDetect(std::vector<float> input, std::vector<float> &output)
    {
        output.resize(input.size());
        for (size_t i = 0; i < input.size(); i++)
        {
            output[i] = input[i]*input[i];
        }        
    }

    void AMDetect(std::vector<std::complex<float>> input, std::vector<float> &output)
    {
        output.resize(input.size());
        for (size_t i = 0; i < input.size(); i++)
        {
            output[i] = input[i].real()*input[i].real()+input[i].imag()*input[i].imag();
        }        
    }

    /**
     * Performs AM detect on complex float input
     * 
    */

    void AMDetectLog(std::vector<float> input, std::vector<float> &output)
    {
        output.resize(input.size());
        for (size_t i = 0; i < input.size(); i++)
        {
            output[i] = 10*log10(input[i]*input[i]);
        }        
    }

    void AMDetectLog(std::vector<std::complex<float>> input, std::vector<float> &output)
    {
        output.resize(input.size());
        for (size_t i = 0; i < input.size(); i++)
        {
            output[i] = 10*log10(input[i].real()*input[i].real()+input[i].imag()*input[i].imag());
        }        
    }

    /**
     * Performs FM detect on complex float input
     * 
    */ 
    void FMDetect(std::vector<float> input, std::vector<float> &output, float scale)
    {
        output.resize(input.size());
        float prev, current;           
        for (size_t i = 1; i < input.size(); i++)
        {            
            prev = input[i-1];
            current = input[i];
            std::complex<float> t = std::complex(prev*current,0.0f);
            output[i] = arg(t) * scale/(2*M_PI);            
        } 
    }

    void FMDetect(std::vector<std::complex<float>> &input, std::vector<float> &output, float scale)
    {
        output.resize(input.size());           
        for (size_t i = 1; i < input.size(); i++)
        {            
            std::complex<float> prev;
            std::complex<float> current;
            prev = input[i-1];
            current = input[i];
            output[i] = arg(conj(prev)*current) * scale/(2*M_PI);            
        }               
    }

    /**
     * Performs phase detect on complex float input
     * Counter-clockwise is positive phase trajectory
     * 
    */     

    void PhaseDetect(std::vector<float> input, std::vector<float> &output, bool deg)
    {
        float scale = 1.0f;
        if(deg)
            scale = 180.0f/M_PI;
        output.resize(input.size());           
        for (size_t i = 0; i < input.size(); i++)
        {                        
            output[i] = -arg(input[i])*scale;// * scale/(2*M_PI);            
        }               
    }

    void PhaseDetect(std::vector<std::complex<float>> input, std::vector<float> &output, bool deg)
    {
        float scale = 1.0f;
        if(deg)
            scale = 180.0f/M_PI;
        output.resize(input.size());           
        for (size_t i = 0; i < input.size(); i++)
        {                        
            output[i] = -arg(input[i])*scale;// * scale/(2*M_PI);            
        }               
    }
}