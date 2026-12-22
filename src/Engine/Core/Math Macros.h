#ifndef MATHMACROS_H
#define MATHMACROS_H

// Shared float macros reconstructed from DOUBLE-PAREN / PAREN-KEEP sites.
// Standard defensive parenthesization of arguments and result emits one VC6 c1
// op_59 per float paren layer, producing c2 0x162 fp-pseudo scheduling entries
// on computed x87 values (state_of_the_art.md [ID: PAREN-KEEP], [ID: FLOAT-MACROS]).

#define FCAST(x) ((float) (x))
#define FSIN(x) ((float) sin(x))
#define FCOS(x) ((float) cos(x))
#define FSQRT(x) ((float) sqrt(x))

#define FADD(a, b) ((a) + (b))
// Two layers, no argument layers: the `return ((a + b));` body of an original inline helper,
// seen at the DOUBLE-PAREN sites (racemanager 0x40bb20, shootingstars 0x479540, uniquebrickmodels 0x404a40).
#define FSUM(a, b) ((a + b))
#define FDIFF(a, b) ((a - b))
// The product of the same family (cSlider::Begin's arrow half width, cClouds::InitialiseObject's layer velocity).
// UNSURE-FORM: each layer is one scheduling entry on the product; a float-returning inline does not supply one.
#define FPROD(a, b) ((a * b))
#define TWO_PI (g_pi * 2.0f)
#define FSUB(a, b) ((a) - (b))
#define FMUL(a, b) ((a) * (b))
#define FDIV(a, b) ((a) / (b))
#define FNEG(x) (-(x))
#define RECIP(x) (1.0f / (x))
#define MADD(a, b, c) ((a) * (b) + (c))
#define FSCALE_ASSIGN(x, k) ((x) *= (k))
#define HALF(x) ((x) * 0.5f)
// A cosmetic-stream value in [0, x) through the out-of-line rand(): the wrapper is fetched first, then the scale.
// One result layer: UNSURE-FORM, the one definition that reproduces cGoldenBrick::UpdateObject and
// cClouds::InitialiseObject (no layer, two layers or a layer on the argument each miss at clouds).
#define RAND_SCALED(x) (gRandom()->Scaled(x))
#define RAND_RANGE(lo, hi) ((cRandom::GetRandomWrapper()->m_Float1.Range(lo, hi)))

#define SQR(a) ((a) * (a))
#define LEN2(x, y, z) (SQR(x) + SQR(y) + SQR(z))
#define LEN(x, y, z) FSQRT(LEN2(x, y, z))
#define DOT3(ax, ay, az, bx, by, bz) (((ax) * (bx) + (ay) * (by)) + (az) * (bz))

#define FMIN(a, b) ((a) < (b) ? (a) : (b))
#define FMAX(a, b) ((a) > (b) ? (a) : (b))
#define LERP(a, b, t) ((a) + ((b) - (a)) * (t))

#endif
