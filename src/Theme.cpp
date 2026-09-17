#include "Theme.h"

#include <InterfaceDefs.h>

#include <cstdlib>
#include <cstring>

Palette Theme::sPalette;
ColorMode Theme::sMode = MODE_SYSTEM;
ThemeName Theme::sDarkTheme = THEME_DIM;
float Theme::sScale = 1.0f;
const char* Theme::sFamily = "Noto Sans";

namespace {

rgb_color
Hex(const char* hex)
{
	unsigned long value = strtoul(hex + 1, nullptr, 16);
	rgb_color color = { (uint8)(value >> 16), (uint8)(value >> 8),
		(uint8)value, 255 };
	return color;
}

const char* kDefaultContrast[14] = {
	"#FFFFFF", "#F9FAFB", "#EFF2F6", "#DCE2EA", "#C0CAD8", "#A5B2C5",
	"#8798B0", "#667B99", "#526580", "#405168", "#313F54", "#232E3E",
	"#19222E", "#000000"
};
// contrast_975 is missing from the table above on purpose: see Build().
const char* kDefault975 = "#111822";

const char* kSubduedContrast[14] = {
	"#FFFFFF", "#F9FAFB", "#F2F4F8", "#E2E7EE", "#C3CDDA", "#ABB8C9",
	"#8D9DB4", "#6F839F", "#586C89", "#485B75", "#394960", "#2C3A4E",
	"#222E3F", "#151D28"
};
const char* kSubdued975 = "#1C2736";

void
Build(Palette& palette, bool subdued, bool invert)
{
	// 15 steps: 0 25 50 100 200 300 400 500 600 700 800 900 950 975 1000.
	rgb_color steps[15];
	const char** table = subdued ? kSubduedContrast : kDefaultContrast;
	for (int i = 0; i < 13; i++)
		steps[i] = Hex(table[i]);
	steps[13] = Hex(subdued ? kSubdued975 : kDefault975);
	steps[14] = Hex(table[13]);

	// ContrastStep has 14 slots: 0 25 50 100 200 300 400 500 600 700 800 900
	// 950 1000. contrast_975 is only used for inverted 25, so fold it in.
	rgb_color ordered[15];
	for (int i = 0; i < 15; i++)
		ordered[i] = invert ? steps[14 - i] : steps[i];

	// Map 15 ALF steps to our 14 slots, dropping 975 (index 13).
	for (int i = 0; i < 13; i++)
		palette.contrast[i] = ordered[i];
	palette.contrast[13] = ordered[14];

	palette.primary500 = Hex(subdued ? "#0F73FF" : "#006AFF");
	palette.primary600 = Hex(subdued ? "#0661E0" : "#0059D6");
	palette.positive500 = Hex(subdued ? "#0AC266" : "#09B35E");
	palette.negative500 = Hex(subdued ? "#EB2452" : "#E91646");
	palette.like = Hex("#EC4899");
	palette.dark = invert;
	if (invert) {
		// invertPalette() maps primary_500 -> primary_500 and 600 -> 400.
		palette.primary600 = Hex(subdued ? "#4D97FF" : "#4291FF");
	}
}

bool
FontExists(const char* family)
{
	int32 count = count_font_families();
	for (int32 i = 0; i < count; i++) {
		font_family name;
		uint32 flags;
		if (get_font_family(i, &name, &flags) == B_OK
			&& strcmp(name, family) == 0)
			return true;
	}
	return false;
}

} // namespace


void
Theme::Init()
{
	sScale = be_plain_font->Size() / 12.0f;
	if (sScale < 1.0f)
		sScale = 1.0f;
	if (FontExists("Inter"))
		sFamily = "Inter";
	SetMode(sMode, sDarkTheme);
}


void
Theme::SetMode(ColorMode mode, ThemeName darkTheme)
{
	sMode = mode;
	sDarkTheme = darkTheme;
	bool dark = mode == MODE_DARK;
	if (mode == MODE_SYSTEM) {
		rgb_color panel = ui_color(B_PANEL_BACKGROUND_COLOR);
		dark = (panel.red * 299 + panel.green * 587 + panel.blue * 114) / 1000
			< 128;
	}
	if (!dark)
		Build(sPalette, false, false);
	else
		Build(sPalette, darkTheme == THEME_DIM, true);
}


BFont
Theme::Font(float cssSize, FontWeight weight)
{
	BFont font;
	const char* style = "Regular";
	switch (weight) {
		case WEIGHT_MEDIUM: style = "Medium"; break;
		case WEIGHT_SEMIBOLD: style = "SemiBold"; break;
		case WEIGHT_BOLD: style = "Bold"; break;
		default: break;
	}
	if (font.SetFamilyAndStyle(sFamily, style) != B_OK) {
		font.SetFamilyAndStyle(sFamily,
			weight >= WEIGHT_SEMIBOLD ? "Bold" : "Regular");
	}
	font.SetSize(cssSize * sScale);
	return font;
}
