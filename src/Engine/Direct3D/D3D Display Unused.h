#ifndef D3D_DISPLAY_UNUSED_H
#define D3D_DISPLAY_UNUSED_H

// STAND-IN: twelve units that work with the Direct3D display (Window Setup, Screen Shot, Movie Player, DirectShow Renderer
// and the D3D units except D3D Render States) have 4 zero bytes nothing refers to at the start of their `= 0` variables:
// a header variable with an explicit 0, which VC6 emits into each includer. D3D Render States.cpp does not have them
// although it defines cDisplay methods, so the variable is not in the header of cDisplay. Name and type cannot be
// recovered.
// UNSURE-NAME, UNSURE-TYPE
static int g_displayHeaderUnused = 0;

#endif // D3D_DISPLAY_UNUSED_H
