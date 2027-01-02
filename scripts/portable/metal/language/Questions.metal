/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// One question of Metal's language after each line that starts with "// ask". metal.sh cuts the file
// there, and compiles each part alone in every version of the language, with metal_stdlib included.

// ask a reference with no address space, to a thread value
float twice(const float & x) { return x * 2.0f; }
float use() { float x = 1.0f; return twice(x); }

// ask a reference with no address space, to a device value
float twice(const float & x) { return x * 2.0f; }
float use(device float * x) { return twice(x[0]); }

// ask a reference with no address space, to a constant value
float twice(const float & x) { return x * 2.0f; }
float use(constant float * x) { return twice(x[0]); }

// ask a reference marked thread, to a thread value
float twice(const thread float & x) { return x * 2.0f; }
float use() { float x = 1.0f; return twice(x); }

// ask a member function of a thread object
struct S { float x; float get() const { return x; } };
float use() { S s; s.x = 1.0f; return s.get(); }

// ask a member function of a device object
struct S { float x; float get() const { return x; } };
float use(device S * s) { return s->get(); }

// ask a member function of a constant object
struct S { float x; float get() const { return x; } };
float use(constant S * s) { return s->get(); }

// ask a pointer with no address space in a structure, to device values
struct S { const float * x; };
float use(device float * x) { S s; s.x = x; return s.x[1]; }

// ask a pointer with no address space in a structure, to constant values
struct S { const float * x; };
float use(constant float * x) { S s; s.x = x; return s.x[1]; }

// ask a pointer marked device in a structure
struct S { const device float * x; };
float use(device float * x) { S s; s.x = x; return s.x[1]; }

// ask a template that deduces a pointer to device values
template <typename T> float first(T thread & x) { return x[0]; }
float use(device float * x) { return first(x); }

// ask a template whose parameter is a plain reference, to a device value
template <typename T> float value(const T & x) { return x; }
float use(device float * x) { return value(x[0]); }

// ask a template that deduces a reference's address space, from a device value
template <typename T> float value(T && x) { return x; }
float use(device float * x) { return value(x[0]); }

// ask a template whose parameter is a plain reference, to a constant value
template <typename T> float value(const T & x) { return x; }
float use(constant float * x) { return value(x[0]); }

// ask one template parameter deduced from a device value and a thread value
template <typename T> T larger(const T & x, const T & y) { return x.v > y.v ? x : y; }
struct S { float v; };
float use(device S * s) { S other; other.v = 1.0f; return larger(s[0], other).v; }

// ask a function overloaded by the address space of a reference
float value(const thread float & x) { return x; }
float value(const device float & x) { return x; }
float use(device float * x) { float y = 1.0f; return value(x[0]) + value(y); }

// ask a member function marked device, of a device object
struct S { float x; float get() const device { return x; } };
float use(device S * s) { return s->get(); }

// ask a derived structure
struct A { float x; };
struct B : A { float y; };
float use() { B b; b.x = 1.0f; b.y = 2.0f; return b.x + b.y; }

// ask a lambda given to a template
template <typename F> float apply(F f) { return f(2.0f); }
float use(float y) { return apply([&](float x) { return x * y; }); }

// ask a lambda that captures by value
template <typename F> float apply(F f) { return f(2.0f); }
float use(float y) { return apply([=](float x) { return x * y; }); }

// ask a designated initializer
struct S { float x; float y; };
float use() { S s { .x = 1.0f, .y = 2.0f }; return s.x + s.y; }

// ask a concept
template <typename T> concept Has = requires(T t) { t.x; };
struct S { float x; };
template <Has T> float get(T t) { return t.x; }
float use() { S s; s.x = 1.0f; return get(s); }

// ask if constexpr
template <typename T> float size() { if constexpr (sizeof(T) == 4) { return 4.0f; } else { return 0.0f; } }
float use() { return size<float>(); }

// ask an inline constexpr value at namespace scope, unmarked
inline constexpr float kValue = 2.0f;
float use() { return kValue; }

// ask a constexpr table at namespace scope, unmarked
constexpr float kTable[3] = { 1.0f, 2.0f, 3.0f };
float use(int i) { return kTable[i]; }

// ask a constexpr table at namespace scope, marked constant
constexpr constant float kTable[3] = { 1.0f, 2.0f, 3.0f };
float use(int i) { return kTable[i]; }

// ask a static constexpr member, unmarked
struct S { static constexpr float kValue = 2.0f; };
float use() { return S::kValue; }

// ask an enum class of eight bits
enum class E : uint8_t { kA, kB };
float use(E e) { return e == E::kA ? 1.0f : 2.0f; }

// ask an aggregate made in one arm of a conditional
struct S { float x; float y; };
S other() { return S { 3.0f, 4.0f }; }
float use(bool b) { const S s = b ? other() : S { 1.0f, 2.0f }; return s.x; }

// ask a pointer to a function as a parameter
float once(float (*f)(float), float x) { return f(x); }

// ask long long
float use(long long x) { return float(x); }

// ask double
float use() { double x = 1.0; return float(x); }

// ask an integer literal that ends in ULL
ulong use() { return 1ULL; }

// ask vertex as a variable's name
float use(float x) { float vertex = x; return vertex; }

// ask whether the limits of float say that it follows IEC 559
static_assert(numeric_limits<float>::is_iec559, "no");

// ask reinterpreting a float's bits through as_type
uint use(float x) { return as_type<uint>(x); }

// ask an atomic addition to 64 bits
void use(device atomic_ulong * x) { atomic_fetch_add_explicit(x, 1ul, memory_order_relaxed); }

// ask an atomic maximum of 64 bits
void use(device atomic_ulong * x) { atomic_max_explicit(x, 1ul, memory_order_relaxed); }
