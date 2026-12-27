"""Cut IrGain out of two t3k_pedal.cpp files, so that the checks run the real code.

usage: extract.py <base t3k_pedal.cpp> <candidate t3k_pedal.cpp> <out dir> [mutation]

Writes base.cpp and cand.cpp, each with one external function, and ab_firmware.cpp: the
candidate firmware with both versions inside, timed with the cycle counter on a real pedal.
A mutation breaks the candidate on purpose. The checks must then fail.
"""
import pathlib
import sys

FIRST, LAST = "static constexpr float kIrBandLoHz", "// ── Model loading"
CALL = "g_ir_gain = IrGain(ir_src, taps, hw.AudioSampleRate());"
MUTATIONS = {
    "odd": ("const uint32_t odd   = n & 1;", "const uint32_t odd   = 0;"),
    "lane": ("p3(k + 3, ", "p3(k + 2, "),
    "power": ("- coef * a * b;", "+ coef * a * b;"),
}
AB_BENCH = """
// Both versions on the IR in flash, with the caches cleared (cold) and then warm.
static void IrGainAb(const float* taps, uint32_t n, float rate)
{
    using Fn = float (*)(const float*, uint32_t, float);
    static Fn volatile fns[2] = {ab_base::IrGain, ab_cand::IrGain};
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    uint32_t cold[2], warm[2] = {UINT32_MAX, UINT32_MAX}, bits[2];
    for(int run = 0; run < 10; run++)
        for(int j = 0; j < 2; j++)
        {
            const int v = (run + j) & 1;
            if(run == 0)
            {
                SCB_CleanInvalidateDCache();
                SCB_InvalidateICache();
            }
            const Fn       fn = fns[v];
            const uint32_t t0 = DWT->CYCCNT;
            const float    g  = fn(taps, n, rate);
            const uint32_t cy = DWT->CYCCNT - t0;
            memcpy(&bits[v], &g, sizeof(g));
            if(run == 0)
                cold[v] = cy;
            else if(cy < warm[v])
                warm[v] = cy;
        }
    hw.PrintLine("IR-AB taps=%lu cold: base=%lu cand=%lu warm: base=%lu cand=%lu bits: %08lX %08lX",
                 (unsigned long)n, (unsigned long)cold[0], (unsigned long)cold[1],
                 (unsigned long)warm[0], (unsigned long)warm[1],
                 (unsigned long)bits[0], (unsigned long)bits[1]);
}

"""


def between(text, first, last):
    start = text.index(first)
    return text[start:text.index(last, start)]


def main():
    base, cand = (pathlib.Path(p).read_text(encoding="utf-8") for p in sys.argv[1:3])
    out = pathlib.Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)
    if len(sys.argv) > 4:
        old, new = MUTATIONS[sys.argv[4]]
        assert cand.count(old) == 1, f"mutation {sys.argv[4]} does not match the candidate"
        cand = cand.replace(old, new)

    code = {}
    for name, text in (("base", base), ("cand", cand)):
        code[name] = between(text, FIRST, LAST)
        body = between(text, "static inline float DbToGain(float db)", "// Input calibration:") + code[name]
        (out / f"{name}.cpp").write_text(
            '#include "shim.h"\n' + body
            + f"float {name.capitalize()}IrGain(const float* t, uint32_t n, float r) {{ return IrGain(t, n, r); }}\n",
            encoding="utf-8", newline="\n")
    assert code["base"] != code["cand"], "both sources contain the same IrGain"

    # LOG prints over USB, which must stay out of the timing.
    parts = "".join(f"namespace ab_{n} {{\n{c}}}\n" for n, c in code.items())
    ab = '#pragma push_macro("LOG")\n#undef LOG\n#define LOG(...) do { } while(0)\n' \
        + parts + '#pragma pop_macro("LOG")\n' + AB_BENCH
    assert cand.count(CALL) == 1, "LoadIr no longer calls IrGain the way this script expects"
    at = cand.index(LAST)
    (out / "ab_firmware.cpp").write_text(
        cand[:at] + ab + cand[at:].replace(CALL, CALL + "\n    IrGainAb(ir_src, taps, hw.AudioSampleRate());"),
        encoding="utf-8", newline="\n")


main()
