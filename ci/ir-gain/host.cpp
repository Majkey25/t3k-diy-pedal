// Host regression check, then paired timing. usage: host [cases per kind] [timing rounds]
#include "cases.h"
#include <algorithm>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
static double Now() // cycles of this thread
{
    ULONG64 c;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return (double)c;
}
static const char* const kUnit = "kcycles";
#else
#include <ctime>
static double Now() // CPU nanoseconds of this thread
{
    timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
static const char* const kUnit = "us";
#endif

// Direct sum with cos and sin evaluated for every tap: the accuracy reference.
static double ReferenceDb(const float* t, uint32_t n, float rate)
{
    double acc = 0.0;
    for(int k = 0; k < 64; k++)
    {
        const double w  = 2.0 * M_PI * 100.0 * pow(50.0, k / 63.0) / rate;
        double       re = 0.0, im = 0.0;
        for(uint32_t i = 0; i < n; i++)
        {
            re += t[i] * cos(w * i);
            im += t[i] * sin(w * i);
        }
        acc += re * re + im * im;
    }
    return std::max(-24.0, std::min(24.0, -10.0 * log10(acc / 64)));
}

static void Accuracy()
{
    double base = 0.0, cand = 0.0;
    for(uint32_t seed = 1; seed <= 24; seed++)
    {
        const uint32_t n = seed % 3 ? kMaxTaps - seed : 512 + seed;
        float*         t = Guarded();
        rng              = seed;
        Cabinet(t, n);
        const double ref = ReferenceDb(t, n, 48000.0f);
        base = std::max(base, fabs(20.0 * log10((double)BaseIrGain(t, n, 48000.0f)) - ref));
        cand = std::max(cand, fabs(20.0 * log10((double)CandIrGain(t, n, 48000.0f)) - ref));
    }
    printf("ACCURACY max dB from a direct DFT: base=%.2e cand=%.2e\n", base, cand);
    Check(cand <= 2e-6, "candidate is off the direct DFT");
}

static double Median(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

static void Time(uint32_t n, int rounds)
{
    using Fn = float (*)(const float*, uint32_t, float);
    static const Fn          fns[]  = {BaseIrGain, BaseIrGain, CandIrGain}; // base twice: the noise floor
    static const char* const name[] = {"base", "base_again", "cand"};
    static volatile float    sink;
    float*                   t = Guarded();
    rng                        = 11;
    Cabinet(t, n);
    std::vector<double> time[3], ratio[3];
    for(int r = -3; r < rounds; r++)
    {
        double now[3];
        for(int i = 0; i < 3; i++)
        {
            const int    v     = (i + r + 3) % 3; // rotate the order
            const double start = Now();
            for(int rep = 0; rep < 4; rep++)
                sink = fns[v](t, n, 48000.0f);
            now[v] = (Now() - start) / 4;
        }
        for(int v = 0; v < 3 && r >= 0; v++)
        {
            time[v].push_back(now[v]);
            ratio[v].push_back(now[0] / now[v]);
        }
    }
    for(int v = 0; v < 3; v++)
        printf("TIME taps=%u %-10s median=%.1f %s  speedup: median of pairs=%.2f best=%.2f\n", (unsigned)n, name[v],
               Median(time[v]) / 1e3, kUnit, Median(ratio[v]),
               *std::min_element(time[0].begin(), time[0].end()) / *std::min_element(time[v].begin(), time[v].end()));
    (void)sink;
}

int main(int argc, char** argv)
{
    Stress(argc > 1 ? atoi(argv[1]) : 400);
    Accuracy();
    const int rounds = argc > 2 ? atoi(argv[2]) : 150; // 0: check only
    for(uint32_t n : {512u, 2048u, 4096u})
        if(!failures && rounds > 0)
            Time(n, rounds);
    printf("RESULT %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
