#include "SvgPath.h"

#include <Shape.h>
#include <View.h>

#include <cctype>
#include <cmath>
#include <cstdlib>

namespace {

class PathReader {
public:
	PathReader(const char* path) : fPos(path) {}

	void SkipSeparators()
	{
		while (*fPos != '\0' && (isspace((unsigned char)*fPos) || *fPos == ','))
			fPos++;
	}

	bool AtCommand()
	{
		SkipSeparators();
		return isalpha((unsigned char)*fPos);
	}

	bool AtEnd()
	{
		SkipSeparators();
		return *fPos == '\0';
	}

	char Command() { return *fPos++; }

	bool Number(float& value)
	{
		SkipSeparators();
		char* end;
		value = strtof(fPos, &end);
		if (end == fPos)
			return false;
		fPos = end;
		return true;
	}

	// Arc flags may be written without separators ("a1 1 0 0 1.5 2").
	bool Flag(bool& value)
	{
		SkipSeparators();
		if (*fPos != '0' && *fPos != '1')
			return false;
		value = *fPos == '1';
		fPos++;
		return true;
	}

private:
	const char* fPos;
};

} // namespace


BShape*
SvgPathToShape(const char* path, float viewWidth, float viewHeight,
	BPoint origin, float width, float height)
{
	float sx = width / viewWidth;
	float sy = height / viewHeight;
	BShape* shape = new BShape;
	PathReader reader(path);

	BPoint current(0, 0), start(0, 0), lastControl(0, 0);
	char command = 0, previous = 0;

	auto map = [&](BPoint p) {
		return BPoint(origin.x + p.x * sx, origin.y + p.y * sy);
	};

	while (!reader.AtEnd()) {
		if (reader.AtCommand())
			command = reader.Command();
		else if (command == 'M')
			command = 'L';
		else if (command == 'm')
			command = 'l';
		else if (command == 0)
			break;

		bool relative = islower((unsigned char)command);
		char upper = toupper((unsigned char)command);
		BPoint base = relative ? current : BPoint(0, 0);
		bool ok = true;

		switch (upper) {
			case 'M':
			{
				float x, y;
				ok = reader.Number(x) && reader.Number(y);
				if (!ok)
					break;
				current = BPoint(base.x + x, base.y + y);
				start = current;
				shape->MoveTo(map(current));
				break;
			}
			case 'L':
			{
				float x, y;
				ok = reader.Number(x) && reader.Number(y);
				if (!ok)
					break;
				current = BPoint(base.x + x, base.y + y);
				shape->LineTo(map(current));
				break;
			}
			case 'H':
			{
				float x;
				ok = reader.Number(x);
				if (!ok)
					break;
				current.x = (relative ? current.x : 0) + x;
				shape->LineTo(map(current));
				break;
			}
			case 'V':
			{
				float y;
				ok = reader.Number(y);
				if (!ok)
					break;
				current.y = (relative ? current.y : 0) + y;
				shape->LineTo(map(current));
				break;
			}
			case 'C':
			case 'S':
			{
				float x1, y1, x2, y2, x, y;
				if (upper == 'C') {
					ok = reader.Number(x1) && reader.Number(y1);
					x1 += base.x;
					y1 += base.y;
				} else {
					char prev = toupper((unsigned char)previous);
					if (prev == 'C' || prev == 'S') {
						x1 = 2 * current.x - lastControl.x;
						y1 = 2 * current.y - lastControl.y;
					} else {
						x1 = current.x;
						y1 = current.y;
					}
				}
				ok = ok && reader.Number(x2) && reader.Number(y2)
					&& reader.Number(x) && reader.Number(y);
				if (!ok)
					break;
				BPoint c2(base.x + x2, base.y + y2);
				BPoint end(base.x + x, base.y + y);
				shape->BezierTo(map(BPoint(x1, y1)), map(c2), map(end));
				lastControl = c2;
				current = end;
				break;
			}
			case 'Q':
			case 'T':
			{
				BPoint control;
				if (upper == 'Q') {
					float qx, qy;
					ok = reader.Number(qx) && reader.Number(qy);
					control = BPoint(base.x + qx, base.y + qy);
				} else {
					char prev = toupper((unsigned char)previous);
					control = (prev == 'Q' || prev == 'T')
						? BPoint(2 * current.x - lastControl.x,
							2 * current.y - lastControl.y)
						: current;
				}
				float x, y;
				ok = ok && reader.Number(x) && reader.Number(y);
				if (!ok)
					break;
				BPoint end(base.x + x, base.y + y);
				BPoint c1(current.x + 2.0f / 3 * (control.x - current.x),
					current.y + 2.0f / 3 * (control.y - current.y));
				BPoint c2(end.x + 2.0f / 3 * (control.x - end.x),
					end.y + 2.0f / 3 * (control.y - end.y));
				shape->BezierTo(map(c1), map(c2), map(end));
				lastControl = control;
				current = end;
				break;
			}
			case 'A':
			{
				float rx, ry, rotation, x, y;
				bool large, sweep;
				ok = reader.Number(rx) && reader.Number(ry)
					&& reader.Number(rotation) && reader.Flag(large)
					&& reader.Flag(sweep) && reader.Number(x) && reader.Number(y);
				if (!ok)
					break;
				current = BPoint(base.x + x, base.y + y);
				// SVG's sweep-flag 1 is clockwise in y-down coordinates, which
				// is what BShape calls clockwise too.
				shape->ArcTo(fabs(rx) * sx, fabs(ry) * sy, rotation, large,
					!sweep, map(current));
				break;
			}
			case 'Z':
				shape->Close();
				current = start;
				break;
			default:
				ok = false;
		}
		if (!ok)
			break;
		previous = command;
	}
	return shape;
}


void
DrawIcon(BView* view, const char* path, BPoint origin, float size,
	rgb_color color)
{
	BShape* shape = SvgPathToShape(path, 24, 24, origin, size, size);
	view->PushState();
	view->SetHighColor(color);
	view->SetDrawingMode(B_OP_OVER);
	view->SetFillRule(B_EVEN_ODD);
	view->MovePenTo(B_ORIGIN);
	view->FillShape(shape);
	view->PopState();
	delete shape;
}
