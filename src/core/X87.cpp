#include "X87.h"

#ifndef DELAYLAMA_NATIVE_X87  // Visual C++ 6 uses the x87 directly
#include <cmath>

// Double-double arithmetic (hi + lo, about 106 bits), enough to round the x87's 64-bit
// transcendental results exactly.

namespace DelayLama {
namespace X87 {

    namespace {
        struct DD {
            double hi;
            double lo;
        };

        inline DD twoSum(double a, double b) {
            double s = a + b;
            double bb = s - a;
            return DD{ s, (a - (s - bb)) + (b - bb) };
        }
        inline DD quickTwoSum(double a, double b) {
            double s = a + b;
            return DD{ s, b - (s - a) };
        }
        inline DD twoProd(double a, double b) {
            double p = a * b;
            return DD{ p, std::fma(a, b, -p) };
        }
        inline DD neg(DD a) { return DD{ -a.hi, -a.lo }; }
        DD add(DD a, DD b) {
            DD s = twoSum(a.hi, b.hi);
            DD t = twoSum(a.lo, b.lo);
            s.lo += t.hi;
            s = quickTwoSum(s.hi, s.lo);
            s.lo += t.lo;
            return quickTwoSum(s.hi, s.lo);
        }
        DD mul(DD a, DD b) {
            DD p = twoProd(a.hi, b.hi);
            p.lo += a.hi * b.lo + a.lo * b.hi;
            return quickTwoSum(p.hi, p.lo);
        }
        DD mulD(DD a, double b) {
            DD p = twoProd(a.hi, b);
            p.lo += a.lo * b;
            return quickTwoSum(p.hi, p.lo);
        }
        DD div(DD a, DD b) {
            double q1 = a.hi / b.hi;
            DD r = add(a, neg(mulD(b, q1)));
            double q2 = r.hi / b.hi;
            r = add(r, neg(mulD(b, q2)));
            double q3 = r.hi / b.hi;
            return add(quickTwoSum(q1, q2), DD{ q3, 0.0 });
        }
        DD divD(DD a, double b) { return div(a, DD{ b, 0.0 }); }

        // The x87's internal pi: 66 bits (0xC90FDAA22168C234C / 2^62), exact as a double-double.
        const DD kHalfPi66 = { 3.141592653589793 / 2, 1.2246063538223773e-16 / 2 };
        const DD kLn2 = { 0.6931471805599453, 2.3190468138462996e-17 };
        const double kLn2Tail = 5.707708438416212e-34;

        DD sinSeries(DD r) {  // |r| <= pi/4
            DD r2 = mul(r, r), term = r, sum = r;
            for (int n = 1; n < 40; n++) {
                term = divD(mul(term, r2), -(double)((2 * n) * (2 * n + 1)));
                sum = add(sum, term);
                if (std::fabs(term.hi) < 1e-40) break;
            }
            return sum;
        }
        DD cosSeries(DD r) {
            DD r2 = mul(r, r), term = DD{ 1.0, 0.0 }, sum = DD{ 1.0, 0.0 };
            for (int n = 1; n < 40; n++) {
                term = divD(mul(term, r2), -(double)((2 * n - 1) * (2 * n)));
                sum = add(sum, term);
                if (std::fabs(term.hi) < 1e-40) break;
            }
            return sum;
        }

        // Round to a 64-bit significand (ties to even).
        Ext round64(DD v) {
            if (v.hi == 0.0) return Ext{ 0.0, 0.0 };
            int e;
            std::frexp(v.hi, &e);                    // |hi| in [2^(e-1), 2^e)
            double q = std::ldexp(1.0, e - 64);      // the 64-bit quantum; hi is a multiple of it
            double lo = std::nearbyint(v.lo / q) * q;
            // Just below a power of two the quantum halves.
            if (std::fabs(v.hi) == std::ldexp(0.5, e) && lo * v.hi < 0.0)
                lo = std::nearbyint(v.lo / (q * 0.5)) * (q * 0.5);
            DD r = quickTwoSum(v.hi, lo);
            return Ext{ r.hi, r.lo };
        }

        Ext sinCos(double x, bool cosine) {
            double ax = std::fabs(x);
            // fsin/fcos reduce by multiples of pi/2 with their 66-bit pi.
            DD t = div(DD{ ax, 0.0 }, kHalfPi66);
            double q = std::floor(t.hi + 0.5);
            if (q - t.hi == 0.5 && t.lo < 0.0) q -= 1.0;  // the true quotient is below the .5
            DD r = add(DD{ ax, 0.0 }, neg(mulD(kHalfPi66, q)));
            int quadrant = (int)std::fmod(q, 4.0);
            DD v;
            if (!cosine) {
                switch (quadrant) {
                    case 0: v = sinSeries(r); break;
                    case 1: v = cosSeries(r); break;
                    case 2: v = neg(sinSeries(r)); break;
                    default: v = neg(cosSeries(r)); break;
                }
                if (x < 0.0) v = neg(v);
            } else {
                switch (quadrant) {
                    case 0: v = cosSeries(r); break;
                    case 1: v = neg(sinSeries(r)); break;
                    case 2: v = neg(cosSeries(r)); break;
                    default: v = sinSeries(r); break;
                }
            }
            return round64(v);
        }

        DD expDD(DD a) {
            double k = std::nearbyint(a.hi / kLn2.hi);
            DD r = add(a, neg(mulD(kLn2, k)));
            r = add(r, DD{ -kLn2Tail * k, 0.0 });
            DD sum = DD{ 1.0, 0.0 }, term = DD{ 1.0, 0.0 };
            for (int n = 1; n < 60; n++) {
                term = divD(mul(term, r), (double)n);
                sum = add(sum, term);
                if (std::fabs(term.hi) < 1e-40) break;
            }
            return DD{ std::ldexp(sum.hi, (int)k), std::ldexp(sum.lo, (int)k) };
        }

        DD logDD(double x) {
            DD l = DD{ std::log(x), 0.0 };
            for (int i = 0; i < 2; i++) {  // Newton steps on exp(l) = x
                DD e = expDD(l);
                l = add(l, div(add(DD{ x, 0.0 }, neg(e)), e));
            }
            return l;
        }
    }

    Ext fsin(double x) { return sinCos(x, false); }
    Ext fcos(double x) { return sinCos(x, true); }

    double pow(double x, double y) {
        if (y == 0.0) return 1.0;
        if (x == 0.0) return 0.0;
        DD r = expDD(mulD(logDD(x), y));
        return r.hi + r.lo;
    }

    float toFloat(Ext v) {
        float f = (float)v.hi;
        double diff = v.hi - (double)f;
        if (diff != 0.0 && v.lo != 0.0) {
            // hi exactly halfway between two floats: lo decides.
            float other = std::nextafter(f, diff > 0.0 ? HUGE_VALF : -HUGE_VALF);
            double mid = ((double)f + (double)other) * 0.5;
            if (v.hi == mid && (v.lo > 0.0) == (other > f)) f = other;
        }
        return f;
    }

    double mul(Ext v, double d) {
        return std::fma(v.hi, d, v.lo * d);
    }

    double rsub(double a, Ext v) {
        DD s = twoSum(a, -v.hi);
        DD t = twoSum(s.lo, -v.lo);
        DD h = quickTwoSum(s.hi, t.hi);
        return h.hi + (h.lo + t.lo);
    }

}
}

#endif
