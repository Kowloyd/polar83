// The only file in the core that contains CPU-specific code.
#pragma once
#include <cstdint>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
  #include <xmmintrin.h>
  #define PH830_HAS_SSE 1
#endif

namespace ph830 {

/** Enables flush-to-zero for the lifetime of the object (RAII). No-op on unknown CPUs. */
class ScopedFlushDenormals {
public:
    ScopedFlushDenormals() noexcept {
#if defined(PH830_HAS_SSE)
        old_ = _mm_getcsr();
        _mm_setcsr(static_cast<unsigned int>(old_) | 0x8040u); // FTZ | DAZ
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
        std::uint64_t v = 0;
        __asm__ __volatile__("mrs %0, fpcr" : "=r"(v));
        old_ = v;
        v |= (std::uint64_t{1} << 24);                         // FZ
        __asm__ __volatile__("msr fpcr, %0" : : "r"(v));
#endif
    }
    ~ScopedFlushDenormals() {
#if defined(PH830_HAS_SSE)
        _mm_setcsr(static_cast<unsigned int>(old_));
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
        std::uint64_t v = old_;
        __asm__ __volatile__("msr fpcr, %0" : : "r"(v));
#endif
    }
    ScopedFlushDenormals(const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator=(const ScopedFlushDenormals&) = delete;
private:
    std::uint64_t old_ = 0;
};

} // namespace ph830
