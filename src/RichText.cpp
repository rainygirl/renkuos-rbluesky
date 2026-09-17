#include "RichText.h"

#include <View.h>

#include <algorithm>
#include <cmath>


static size_t
Utf8CharLength(unsigned char lead)
{
	if (lead < 0x80)
		return 1;
	if ((lead & 0xE0) == 0xC0)
		return 2;
	if ((lead & 0xF0) == 0xE0)
		return 3;
	if ((lead & 0xF8) == 0xF0)
		return 4;
	return 1;
}


RichText::RichText()
	:
	fWidth(-1),
	fLineHeight(0),
	fMaxLines(0),
	fHeight(0),
	fAscent(0),
	fTruncated(false)
{
}


void
RichText::SetText(const std::string& text, const std::vector<Facet>& facets)
{
	fText = text;
	fFacets = facets;
	// Drop facets that do not fall on the text (bad offsets from clients).
	for (size_t i = 0; i < fFacets.size();) {
		if (fFacets[i].byteEnd > (int)fText.size() || fFacets[i].byteStart < 0)
			fFacets.erase(fFacets.begin() + i);
		else
			i++;
	}
	fWidth = -1;
	fLines.clear();
	fHeight = 0;
}


int
RichText::_FacetForByte(size_t byte) const
{
	for (size_t i = 0; i < fFacets.size(); i++) {
		if ((int)byte >= fFacets[i].byteStart && (int)byte < fFacets[i].byteEnd)
			return i;
	}
	return -1;
}


const Facet*
RichText::FacetAt(int index) const
{
	if (index < 0 || index >= (int)fFacets.size())
		return nullptr;
	return &fFacets[index];
}


float
RichText::Layout(const BFont& font, float width, float lineHeight, int maxLines)
{
	if (width == fWidth && lineHeight == fLineHeight && maxLines == fMaxLines
		&& font.Size() == fFont.Size() && font.Face() == fFont.Face())
		return fHeight;

	fFont = font;
	fWidth = width;
	fLineHeight = lineHeight;
	fMaxLines = maxLines;
	fLines.clear();
	fTruncated = false;

	font_height fh;
	fFont.GetHeight(&fh);
	fAscent = fh.ascent;

	if (fText.empty()) {
		fHeight = 0;
		return 0;
	}

	// Widths come from one GetEscapements() round trip for the whole text:
	// StringWidth() per word would be an app_server call each.
	std::vector<float> prefix(fText.size() + 1, 0);
	{
		int32 chars = 0;
		for (size_t i = 0; i < fText.size(); i += Utf8CharLength(fText[i]))
			chars++;
		std::vector<float> escapements(chars);
		fFont.GetEscapements(fText.c_str(), chars, escapements.data());
		float size = fFont.Size();
		size_t byte = 0;
		for (int32 c = 0; c < chars && byte < fText.size(); c++) {
			size_t len = Utf8CharLength(fText[byte]);
			float advance = fText[byte] == '\n' ? 0 : escapements[c] * size;
			for (size_t k = 1; k <= len && byte + k <= fText.size(); k++)
				prefix[byte + k] = prefix[byte] + (k == len ? advance : 0);
			byte += len;
		}
	}
	auto widthOf = [&](size_t start, size_t length) {
		size_t end = std::min(start + length, fText.size());
		return prefix[end] - prefix[start];
	};

	// Tokens: a word plus the spaces after it; newlines end a line. A token
	// is split into runs wherever the facet changes.
	Line line;
	line.top = 0;
	float x = 0;

	auto flushLine = [&]() {
		fLines.push_back(line);
		line.runs.clear();
		line.top = fLines.size() * fLineHeight;
		x = 0;
	};

	auto addPiece = [&](size_t start, size_t length) {
		// Split by facet boundaries.
		size_t pos = start;
		while (pos < start + length) {
			int facet = _FacetForByte(pos);
			size_t end = pos;
			while (end < start + length && _FacetForByte(end) == facet)
				end += Utf8CharLength(fText[end]);
			if (end > start + length)
				end = start + length;
			Run run;
			run.start = pos;
			run.length = end - pos;
			run.facet = facet;
			run.x = x;
			run.width = widthOf(pos, run.length);
			line.runs.push_back(run);
			x += run.width;
			pos = end;
		}
	};

	size_t pos = 0;
	while (pos < fText.size()) {
		if (fText[pos] == '\n') {
			flushLine();
			pos++;
			continue;
		}
		size_t wordEnd = pos;
		while (wordEnd < fText.size() && fText[wordEnd] != ' '
			&& fText[wordEnd] != '\n')
			wordEnd += Utf8CharLength(fText[wordEnd]);
		if (wordEnd > fText.size())
			wordEnd = fText.size();
		size_t tokenEnd = wordEnd;
		while (tokenEnd < fText.size() && fText[tokenEnd] == ' ')
			tokenEnd++;

		float wordWidth = widthOf(pos, wordEnd - pos);
		if (x > 0 && x + wordWidth > fWidth)
			flushLine();

		if (wordWidth > fWidth) {
			// A word longer than the line (long URLs): break by character.
			size_t charPos = pos;
			while (charPos < wordEnd) {
				size_t len = Utf8CharLength(fText[charPos]);
				float cw = widthOf(charPos, len);
				if (x > 0 && x + cw > fWidth)
					flushLine();
				addPiece(charPos, len);
				charPos += len;
			}
			if (tokenEnd > wordEnd)
				addPiece(wordEnd, tokenEnd - wordEnd);
		} else
			addPiece(pos, tokenEnd - pos);
		pos = tokenEnd;
	}
	if (!line.runs.empty() || fLines.empty()
		|| (!fText.empty() && fText.back() == '\n'))
		flushLine();

	// Merge adjacent runs with the same facet so drawing is fewer calls.
	for (Line& l : fLines) {
		std::vector<Run> merged;
		for (const Run& run : l.runs) {
			if (!merged.empty() && merged.back().facet == run.facet
				&& merged.back().start + merged.back().length == run.start) {
				merged.back().length += run.length;
				merged.back().width = run.x + run.width - merged.back().x;
			} else
				merged.push_back(run);
		}
		l.runs.swap(merged);
	}

	if (fMaxLines > 0 && (int)fLines.size() > fMaxLines) {
		fLines.resize(fMaxLines);
		fTruncated = true;
	}
	fHeight = fLines.size() * fLineHeight;
	return fHeight;
}


void
RichText::Draw(BView* view, BPoint origin, rgb_color color, rgb_color linkColor,
	int hoverFacet) const
{
	view->SetFont(&fFont);
	view->SetDrawingMode(B_OP_OVER);
	font_height fh;
	fFont.GetHeight(&fh);
	float baselineOffset = floor((fLineHeight - (fh.ascent + fh.descent)) / 2
		+ fh.ascent + 0.5f);

	for (size_t i = 0; i < fLines.size(); i++) {
		const Line& line = fLines[i];
		float baseline = origin.y + line.top + baselineOffset;
		for (size_t r = 0; r < line.runs.size(); r++) {
			const Run& run = line.runs[r];
			std::string piece = fText.substr(run.start, run.length);
			if (fTruncated && i == fLines.size() - 1 && r == line.runs.size() - 1) {
				while (!piece.empty() && piece.back() == ' ')
					piece.pop_back();
				piece += "\xe2\x80\xa6";
			}
			view->SetHighColor(run.facet >= 0 ? linkColor : color);
			view->DrawString(piece.c_str(), BPoint(origin.x + run.x, baseline));
			if (run.facet >= 0 && run.facet == hoverFacet) {
				view->StrokeLine(BPoint(origin.x + run.x, baseline + 2),
					BPoint(origin.x + run.x + run.width, baseline + 2));
			}
		}
	}
}


int
RichText::HitTest(BPoint point) const
{
	if (point.y < 0)
		return -1;
	int lineIndex = (int)(point.y / fLineHeight);
	if (lineIndex < 0 || lineIndex >= (int)fLines.size())
		return -1;
	for (const Run& run : fLines[lineIndex].runs) {
		if (run.facet >= 0 && point.x >= run.x && point.x < run.x + run.width)
			return run.facet;
	}
	return -1;
}
