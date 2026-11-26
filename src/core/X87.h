#pragma once
// Exact results of the original's x87 math, for compilers that don't generate x87 code.
//
// The original (Visual C++ 6) builds its synthesis tables with fsin/fcos and the CRT's _CIpow,
// keeping the transcendental results at 80 bits (64-bit significand) before rounding them.
// Its other arithmetic rounds to 53 bits (it renders the same at 53 and 64-bit precision
// control), which is plain double arithmetic. These helpers give the transcendental results
// exactly, computed with double-double arithmetic (about 106 bits), so that a modern build
// (SSE2, 32 or 64-bit) produces the original's tables bit for bit.
//
// fsin and fcos reduce their argument with the x87's 66-bit pi, as the hardware does.

// Visual C++ 6 compiles the original's x87 code itself (sin/cos as fsin/fcos, pow as _CIpow);
// other compilers use these helpers.
#if defined(_MSC_VER) && _MSC_VER < 1300
#define DELAYLAMA_NATIVE_X87 1
#endif

namespace DelayLama {
namespace X87 {

    // A value with a 64-bit significand (an x87 register), held exactly as hi + lo.
    struct Ext {
        double hi;
        double lo;
    };

    Ext fsin(double x);
    Ext fcos(double x);

    // _CIpow: x^y, correctly rounded to a double.
    double pow(double x, double y);

    // fstp to a float.
    float toFloat(Ext v);
    // v * d (d a float or double), rounded to a double (fmul at 53-bit precision).
    double mul(Ext v, double d);
    // a - v, rounded to a double (fsubr at 53-bit precision).
    double rsub(double a, Ext v);

}
}
