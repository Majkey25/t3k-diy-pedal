// Bare-metal Cortex-M7 check for QEMU's mps2-an500: same float, instructions executed, stack used.
// QEMU counts instructions. It does not model cycles, caches or flash, so this is not a timing.
#include "cases.h"

extern "C" {
extern uint32_t __bss_start__, __bss_end__, __stack;
void initialise_monitor_handles(void);
void __libc_init_array(void);
void _init(void) {}
int  main(void);

void Reset_Handler(void)
{
    *(volatile uint32_t*)0xE000ED88 |= 0xFu << 20; // CPACR: FPU on
    __asm volatile("dsb\n isb\n vmsr fpscr, %0" ::"r"(3u << 24)); // FZ and DN, as t3k_pedal.cpp sets them
    for(volatile uint32_t* p = &__bss_start__; p < &__bss_end__; p++)
        *p = 0;
    initialise_monitor_handles();
    __libc_init_array();
    exit(main());
}
void Fault_Handler(void)
{
    static const char msg[] = "FAIL fault\n";
    register int         r0 __asm("r0") = 4; // SYS_WRITE0
    register const char* r1 __asm("r1") = msg;
    __asm volatile("bkpt 0xAB" ::"r"(r0), "r"(r1) : "memory");
    exit(1);
}
__attribute__((section(".isr_vector"), used)) void* const vectors[16]
    = {&__stack, (void*)Reset_Handler, (void*)Fault_Handler, (void*)Fault_Handler, (void*)Fault_Handler,
       (void*)Fault_Handler, (void*)Fault_Handler};
}

#define SYST_CSR (*(volatile uint32_t*)0xE000E010)
#define SYST_RVR (*(volatile uint32_t*)0xE000E014)
#define SYST_CVR (*(volatile uint32_t*)0xE000E018)

template <typename F>
static uint32_t Ticks(F&& f)
{
    SYST_RVR = 0xFFFFFF;
    SYST_CVR = 0;
    SYST_CSR = 5;
    __asm volatile("dsb\n isb");
    const uint32_t start = SYST_CVR;
    f();
    const uint32_t end = SYST_CVR;
    return (start - end) & 0xFFFFFF;
}

static volatile float sink;

// Bytes of stack the call touches, library calls included.
__attribute__((noinline)) static uint32_t StackUsed(float (*fn)(const float*, uint32_t, float), const float* t)
{
    constexpr uint32_t kWords = 1024;
    uint32_t*          sp;
    __asm volatile("mov %0, sp" : "=r"(sp));
    volatile uint32_t* low = sp - kWords;
    for(uint32_t i = 0; i < kWords; i++)
        low[i] = 0xA5C3F00Du;
    sink = fn(t, 512, 48000.0f);
    uint32_t clean = 0;
    while(clean < kWords && low[clean] == 0xA5C3F00Du)
        clean++;
    return (kWords - clean) * 4;
}

int main()
{
    Stress(24);

    // Instructions per SysTick tick, from a loop of known length.
    constexpr uint32_t kLoops = 2000000;
    const uint32_t     cal    = Ticks([] {
        uint32_t left = kLoops;
        __asm volatile("1: subs %0, #1\n bne 1b" : "+r"(left)::"cc");
    });
    const double per_tick = 2.0 * kLoops / cal;
    printf("CALIBRATION instructions_per_tick=%.3f\n", per_tick);

    for(uint32_t n : {512u, 2048u, 4096u})
    {
        float* t = Guarded();
        rng      = 11;
        Cabinet(t, n);
        const double base = per_tick * Ticks([&] { sink = BaseIrGain(t, n, 48000.0f); });
        const double cand = per_tick * Ticks([&] { sink = CandIrGain(t, n, 48000.0f); });
        printf("INSTRUCTIONS taps=%lu base=%.0f cand=%.0f ratio=%.2f\n", (unsigned long)n, base, cand, base / cand);
    }
    const uint32_t base = StackUsed(BaseIrGain, store + kGuard), cand = StackUsed(CandIrGain, store + kGuard);
    printf("STACK bytes base=%lu cand=%lu\n", (unsigned long)base, (unsigned long)cand);
    printf("RESULT %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
