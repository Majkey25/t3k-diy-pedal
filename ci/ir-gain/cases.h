#pragma once
// Synthetic inputs and the base/candidate comparison, shared by the host and Cortex-M7 programs.
#include "shim.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
#include <cstring>

float BaseIrGain(const float*, uint32_t, float);
float CandIrGain(const float*, uint32_t, float);

static constexpr uint32_t kMaxTaps = 4096; // kMaxIrLen in the firmware
static constexpr uint32_t kGuard   = 8;
static float              store[kGuard + kMaxTaps + kGuard];
static double             work[kMaxTaps];

static uint32_t rng = 1;
static double   Rand() // [0, 1)
{
    rng = rng * 1664525u + 1013904223u;
    return (rng >> 8) * (1.0 / 16777216.0);
}

// Huge values around the taps: one read outside them changes the result.
static float* Guarded(uint32_t shift = 0)
{
    for(float& v : store)
        v = 1e30f;
    return store + kGuard - shift; // shift 0..3 varies the alignment
}

// Damped resonances plus a short noise burst, unit energy: the in-band gain of a real cabinet
// stays inside the 24 dB limits, so the result shows every difference.
static void Cabinet(float* out, uint32_t n)
{
    memset(work, 0, sizeof(work));
    for(int m = 0; m < 14; m++)
    {
        const double f = 80.0 * pow(75.0, Rand()), tau = 48.0 * (1.0 + 19.0 * Rand());
        const double amp = Rand() - 0.5, phase = 6.283185307 * Rand();
        for(uint32_t i = 0; i < n; i++)
            work[i] += amp * exp(-(double)i / tau) * sin(6.283185307179586 * f * i / 48000.0 + phase);
    }
    double lp = 0.0, energy = 1e-18;
    for(uint32_t i = 0; i < n; i++)
    {
        lp += 0.3 * ((Rand() - 0.5) * exp(-(double)i / 150.0) - lp);
        work[i] += lp;
        energy += work[i] * work[i];
    }
    for(uint32_t i = 0; i < n; i++)
        out[i] = (float)(work[i] / sqrt(energy));
}

enum Kind { kCabinet, kNoise, kSparse, kDc, kUltrasonic, kBandTone, kSilence, kImpulse, kKinds };
static const char* const kKindName[kKinds]
    = {"cabinet", "noise", "sparse", "dc", "ultrasonic", "band_tone", "silence", "impulse"};

static void Fill(Kind kind, float* t, uint32_t n)
{
    if(kind == kCabinet)
        return Cabinet(t, n);
    const double w     = 2.0 * M_PI * 100.0 * pow(50.0, (int)(Rand() * 64) / 63.0) / 48000.0;
    const double level = kind == kBandTone ? 2.0 / n : kind == kDc ? 0.02 : 1.0 / sqrt((double)n);
    for(uint32_t i = 0; i < n; i++)
    {
        double v = 0.0;
        switch(kind)
        {
            case kNoise: v = 2.0 * Rand() - 1.0; break;
            case kSparse: v = Rand() < 0.01 ? 10.0 * (Rand() - 0.5) : 0.0; break;
            case kDc: v = 1.0 + 0.01 * Rand(); break;
            case kUltrasonic: v = (i & 1 ? -1.0 : 1.0) * (1.0 + 0.1 * Rand()); break;
            case kBandTone: v = sin(w * i); break;
            default: break;
        }
        t[i] = (float)(v * level);
    }
    if(kind == kImpulse)
        t[(uint32_t)(Rand() * n)] = 1.0f;
}

static int  failures = 0;
static void Check(bool ok, const char* what)
{
    if(!ok)
    {
        printf("FAIL %s\n", what);
        failures++;
    }
}

static int32_t Ulps(float a, float b)
{
    int32_t x, y;
    memcpy(&x, &a, 4);
    memcpy(&y, &b, 4);
    return x > y ? x - y : y - x;
}

struct Tally
{
    int     cases = 0, identical = 0, limited = 0;
    int32_t ulps = 0;
    float   lo = 1e9f, hi = 0.0f;

    void Add(const float* t, uint32_t n, float rate)
    {
        const float b = BaseIrGain(t, n, rate), c = CandIrGain(t, n, rate);
        const int32_t u = Ulps(b, c);
        cases++;
        identical += u == 0;
        limited += b > 15.8f || b < 0.0631f; // at the +-24 dB limit, which hides differences
        if(u > ulps)
            ulps = u;
        if(b < lo)
            lo = b;
        if(b > hi)
            hi = b;
    }
    void Report(const char* name) const
    {
        printf("MATCH %-12s cases=%d identical=%d max_ulps=%ld at_limit=%d gain=%.4f..%.4f\n", name, cases,
               identical, (long)ulps, limited, (double)lo, (double)hi);
        // Two float steps are 0.000002 dB. Anything more is a different measurement.
        Check(ulps <= 2, name);
    }
};

// Every kind of input at random lengths, rates, alignments and levels.
static void Stress(int per_kind)
{
    static const float rates[] = {48000.0f, 48000.0f, 44100.0f, 96000.0f}; // the pedal runs at 48 kHz
    for(int kind = 0; kind < kKinds; kind++)
    {
        Tally tally;
        rng = 1000u + (uint32_t)kind;
        for(int i = 0; i < per_kind; i++)
        {
            const uint32_t n = i < 8 ? 1u + (uint32_t)i : i % 4 == 0 ? kMaxTaps - (uint32_t)(i % 8 == 0)
                                                                     : 1u + (uint32_t)(Rand() * kMaxTaps);
            float*      t     = Guarded((uint32_t)i & 3u);
            const float scale = i % 5 == 4 ? (float)pow(10.0, 9.0 * Rand() - 6.0) : 1.0f;
            Fill((Kind)kind, t, n);
            for(uint32_t j = 0; j < n; j++)
                t[j] *= scale;
            tally.Add(t, n, rates[i & 3]);
        }
        tally.Report(kKindName[kind]);
        if(kind == kCabinet)
            Check(tally.limited < tally.cases / 2, "most cabinets sit at the limit and hide differences");
        if(kind == kSilence)
            Check(tally.identical == tally.cases && tally.lo == 1.0f && tally.hi == 1.0f, "silent IR is not unity");
    }
    // A, B, A: nothing may survive from the previous preset.
    float* t = Guarded();
    rng      = 3;
    Cabinet(t, kMaxTaps);
    const float first = CandIrGain(t, kMaxTaps, 48000.0f);
    CandIrGain(t, 777, 48000.0f);
    Check(first == CandIrGain(t, kMaxTaps, 48000.0f), "result depends on the previous call");
}
