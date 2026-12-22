#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/maths.h"
#include "Game Code/Character Builder/Builder Common.h"
#include "Game Code/Car Builder/Car Builder Overlays.h"

// Unit 0x4658c0 - 0x4663c0: the icon table of the car builder screen, whose last 18 entries are the nine-patch
// frame pieces of the character builder ("TopDown0-8" and "ThreeD0-8"). The only code is the dynamic
// initialiser of the table: 0x4658d0 is the maths.h 2 pi initialiser, 0x4658f0 (2759 bytes, no caller: run by
// the C runtime) stores every member of the table from the first non-constant one on. It has no FUNCTION
// annotation (compiler-generated).

// GLOBAL: LEGORACERS2 0x53277c
static const float k_topDownFrameX = 0.015f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532780
static const float k_topDownFrameY = 0.315f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532784
static const float k_topDownFrameWidth = 0.585f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532788
static const float k_topDownFrameHeight = 0.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53278c
static const float k_threeDFrameX = 0.615f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532790
static const float k_threeDFrameY = 0.36f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532794
static const float k_threeDFrameWidth = 0.365f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532798
static const float k_threeDFrameHeight = 0.455f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53279c
static const float k_threeDFrameBorder = 0.07f; // UNSURE-NAME

#define k_texTL "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga"
#define k_texTM "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga"
#define k_texTR "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga"
#define k_texL "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga"
#define k_texM "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga"
#define k_texR "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga"
#define k_texBL "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga"
#define k_texBM "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga"
#define k_texBR "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga"

// One nine-patch piece: rectangle (x0, y0) - (x1, y1), white, the texture, drawn in layer 7.
#define CH_PIECE(name, x0, y0, x1, y1, tex) \
	{ name, x0, y0, x1, y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff, tex, 0.0f, 1.0f, 1.0f, 0.0f, 0, 7, 0, 5 }

// PORT: the static initialiser computes the edges at 53 bits and rounds the result once, except that most of them take
// the border width already rounded to float (0x4658f0); clang would round every step to float.
#define ADD(a, b) ((float) ((double) (a) + (b)))
#define SUB(a, b, c) ((float) ((double) (a) + (b) - (float) (c))) // a + b - the rounded border width

// Top-down frame: column and row edges (border width 5% of the width).
#define TD_X0 k_topDownFrameX
#define TD_X1 ADD((double) k_topDownFrameWidth * 0.05f, k_topDownFrameX)
#define TD_X2 SUB(k_topDownFrameWidth, k_topDownFrameX, k_topDownFrameWidth * 0.05f)
#define TD_X3 (k_topDownFrameWidth + k_topDownFrameX)
#define TD_Y0 k_topDownFrameY
#define TD_Y1 ADD((float) (k_topDownFrameWidth * 0.05f), k_topDownFrameY)
#define TD_Y2 SUB(k_topDownFrameHeight, k_topDownFrameY, k_topDownFrameWidth * 0.05f)
#define TD_Y3 (k_topDownFrameHeight + k_topDownFrameY)

// 3D frame.
#define TH_X0 k_threeDFrameX
#define TH_X1 ADD(k_threeDFrameX, (float) (k_threeDFrameBorder * k_threeDFrameWidth))
#define TH_X2 SUB(k_threeDFrameWidth, k_threeDFrameX, k_threeDFrameBorder * k_threeDFrameWidth)
#define TH_X3 (k_threeDFrameWidth + k_threeDFrameX)
#define TH_Y0 k_threeDFrameY
#define TH_Y1 ADD(k_threeDFrameY, (float) (k_threeDFrameHeight * k_threeDFrameBorder))
#define TH_Y2 SUB(k_threeDFrameHeight, k_threeDFrameY, k_threeDFrameHeight * k_threeDFrameBorder)
#define TH_Y3 (k_threeDFrameHeight + k_threeDFrameY)

// The icons of the car builder screen: entries 0-7 and the name of entry 8 are constant (static data in the
// image); the compiler emits the rest as the dynamic initialiser 0x4658f0 (run by the C runtime).
// GLOBAL: LEGORACERS2 0x5461b8
sInitOverlayProps CarBuilderProps[26] = {
	{ "BackBottom", 0.0f, 0.25f, 1.0f, 1.0f, 0.1f, 0.125f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 2, 4 },
	{ "BackTop", 0.0f, 0.0f, 1.0f, 0.13f, 0.1f, 0.13f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 2, 4 },
	{ "RacersLogo1", 0.0f, 0.0f, 0.1f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 01.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 0, 6 },
	{ "RacersLogo2", 0.1f, 0.0f, 0.2f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 02.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 0, 6 },
	{ "RacersLogo3", 0.2f, 0.0f, 0.3f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 03.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 0, 6 },
	{ "RacersLogo4", 0.3f, 0.0f, 0.4f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 04.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 0, 6 },
	{ "RacersLogo5", 0.4f, 0.0f, 0.5f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car builder logo 05.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 0, 6 },
	{ "BricksLeft", 0.03f, 0.82f, 0.08f, 0.887f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
	  "Game Data\\Frontend\\Car Builder Bits\\square brick logo.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 0, 6 },
	CH_PIECE("TopDown0", TD_X0, TD_Y0, TD_X1, TD_Y1, k_texTL),
	CH_PIECE("TopDown1", TD_X1, TD_Y0, TD_X2, TD_Y1, k_texTM),
	CH_PIECE("TopDown2", TD_X2, TD_Y0, TD_X3, TD_Y1, k_texTR),
	CH_PIECE("TopDown3", TD_X0, TD_Y1, TD_X1, TD_Y2, k_texL),
	CH_PIECE("TopDown4", TD_X1, TD_Y1, TD_X2, TD_Y2, k_texM),
	CH_PIECE("TopDown5", TD_X2, TD_Y1, TD_X3, TD_Y2, k_texR),
	CH_PIECE("TopDown6", TD_X0, TD_Y2, TD_X1, TD_Y3, k_texBL),
	CH_PIECE("TopDown7", TD_X1, TD_Y2, TD_X2, TD_Y3, k_texBM),
	CH_PIECE("TopDown8", TD_X2, TD_Y2, TD_X3, TD_Y3, k_texBR),
	CH_PIECE("ThreeD0", TH_X0, TH_Y0, TH_X1, TH_Y1, k_texTL),
	CH_PIECE("ThreeD1", TH_X1, TH_Y0, TH_X2, TH_Y1, k_texTM),
	CH_PIECE("ThreeD2", TH_X2, TH_Y0, TH_X3, TH_Y1, k_texTR),
	CH_PIECE("ThreeD3", TH_X0, TH_Y1, TH_X1, TH_Y2, k_texL),
	CH_PIECE("ThreeD4", TH_X1, TH_Y1, TH_X2, TH_Y2, k_texM),
	CH_PIECE("ThreeD5", TH_X2, TH_Y1, TH_X3, TH_Y2, k_texR),
	CH_PIECE("ThreeD6", TH_X0, TH_Y2, TH_X1, TH_Y3, k_texBL),
	CH_PIECE("ThreeD7", TH_X1, TH_Y2, TH_X2, TH_Y3, k_texBM),
	CH_PIECE("ThreeD8", TH_X2, TH_Y2, TH_X3, TH_Y3, k_texBR),
};

// GLOBAL: LEGORACERS2 0x5468a0
int NumCarBuilderProps = 26;
