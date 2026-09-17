#ifndef RBLUESKY_SVG_PATH_H
#define RBLUESKY_SVG_PATH_H

#include <GraphicsDefs.h>
#include <Point.h>

class BShape;
class BView;

// Builds a BShape from SVG path data, mapping a viewBox of the given size
// into a square (or rectangle) of `width` x `height` pixels at `origin`.
// Supports M L H V C S Q T A Z, absolute and relative.
BShape* SvgPathToShape(const char* path, float viewWidth, float viewHeight,
	BPoint origin, float width, float height);

// Fills one of the 24x24 icons from Icons.h, evenodd like the web app.
void DrawIcon(BView* view, const char* path, BPoint origin, float size,
	rgb_color color);

#endif
