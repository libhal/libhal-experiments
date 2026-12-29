extern "C" int __aeabi_atexit(void*, void (*)(void*), void*) { return 0; } extern "C" void __cxa_pure_virtual() { for (;;) {} } void operator delete(void*, unsigned) noexcept {} void operator delete(void*) noexcept {} void* __dso_handle; extern "C" int __cxa_guard_acquire(int* g) { return !*g; } extern "C" void __cxa_guard_release(int* g) { *g = 1; }
// Stand-ins for compiler support functions: only their call sites matter here
extern "C" { [[gnu::used,gnu::noinline]] long long __aeabi_ldivmod(long long a, long long b) { asm volatile("" : : "r"(&a), "r"(&b) : "memory"); return a; }
[[gnu::used]] long long __aeabi_uldivmod(long long a, long long b) { return __aeabi_ldivmod(a, b); }
[[gnu::used,gnu::noinline]] void __aeabi_memcpy(void* d, void const* s, unsigned n) { auto a = (char volatile*)d; auto b = (char const*)s; while (n--) *a++ = *b++; }
[[gnu::used]] void __aeabi_memcpy4(void* d, void const* s, unsigned n) { __aeabi_memcpy(d, s, n); }
[[gnu::used]] void __aeabi_memcpy8(void* d, void const* s, unsigned n) { __aeabi_memcpy(d, s, n); }
[[gnu::used,gnu::noinline]] void __aeabi_memclr(void* d, unsigned n) { auto a = (char volatile*)d; while (n--) *a++ = 0; }
[[gnu::used]] void __aeabi_memclr4(void* d, unsigned n) { __aeabi_memclr(d, n); }
[[gnu::used]] void __aeabi_memclr8(void* d, unsigned n) { __aeabi_memclr(d, n); } }
