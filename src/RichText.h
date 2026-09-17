#ifndef RBLUESKY_RICH_TEXT_H
#define RBLUESKY_RICH_TEXT_H

#include "Model.h"

#include <Font.h>
#include <GraphicsDefs.h>
#include <Point.h>

#include <string>
#include <vector>

class BView;

// Wraps post text into lines, keeping facet (link / mention / tag) ranges
// addressable so they can be colored and clicked.
class RichText {
public:
						RichText();

	void				SetText(const std::string& text,
							const std::vector<Facet>& facets = std::vector<Facet>());
	const std::string&	Text() const { return fText; }
	bool				IsEmpty() const { return fText.empty(); }

	// Returns the laid-out height. Cheap when nothing changed.
	float				Layout(const BFont& font, float width, float lineHeight,
							int maxLines = 0);
	float				Height() const { return fHeight; }

	void				Draw(BView* view, BPoint origin, rgb_color color,
							rgb_color linkColor, int hoverFacet = -1) const;
	// Facet index under `point` (relative to the layout origin), or -1.
	int					HitTest(BPoint point) const;
	const Facet*		FacetAt(int index) const;

private:
	struct Run {
		size_t			start;
		size_t			length;
		int				facet;
		float			x;
		float			width;
	};
	struct Line {
		std::vector<Run> runs;
		float			top;
	};

	int					_FacetForByte(size_t byte) const;

	std::string			fText;
	std::vector<Facet>	fFacets;
	std::vector<Line>	fLines;
	BFont				fFont;
	float				fWidth;
	float				fLineHeight;
	int					fMaxLines;
	float				fHeight;
	float				fAscent;
	bool				fTruncated;
};

#endif
