#pragma once

#include "SampleProc.h"
#include <iostream>
#include <complex>
#include "Structs.h"

/**
 * Applies a periodic take/skip/insert pattern to the source.
 *
 * The pattern is anchored at `sampleReference` in the source and repeats in
 * both directions. Pattern codes: 0 = skip a sample, 1 = take a sample,
 * 2 = insert a zero. Output index n maps to pattern period
 * q = q0 + n / samplesProduced, where q0 is the first period that touches
 * source sample 0; source samples outside the file read as zeros.
 */
template<typename T>
class TakeSkip : public SampleProc<T, T>
{
public:
    TakeSkip(std::shared_ptr<SampleSource<T>> src, TakeSkipVars vars);
    ~TakeSkip();
    std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override;
    void Reconfigure(TakeSkipVars vars);
    void Work(void *input, void *output, size_t count, int64_t sampleid) override;
    size_t Count() override;
    double Rate() override { return this->src->Rate() * resampleRate; }
    /** A usable pattern consumes and produces at least one sample per period. */
    static bool IsValidPattern(const std::vector<int> &pattern);
    bool Valid() const { return valid; }
private:
    void AnalyzePattern();
    double resampleRate = 0.0;
    int64_t sampleReference = 0;
    std::vector<int> takeSkipPattern;
    // For each output position within a period: source offset within the
    // period, or -1 for an inserted zero.
    std::vector<int64_t> outputMap;
    int64_t samplesReqFromSrc = 0;
    int64_t samplesProduced = 0;
    bool valid = false;
};
