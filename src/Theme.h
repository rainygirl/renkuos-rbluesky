#ifndef RBLUESKY_THEME_H
#define RBLUESKY_THEME_H

#include <Font.h>
#include <GraphicsDefs.h>

// Bluesky's ALF palette (@bsky.app/alf 0.1.15, palette.js). Light uses
// DEFAULT_PALETTE, Dark is that palette inverted, Dim is the subdued palette
// inverted -- the same construction as createThemes() there.
struct Palette {
	rgb_color contrast[14];		// 0 25 50 100 200 ... 900 950 975 1000
	rgb_color primary500;
	rgb_color primary600;
	rgb_color positive500;
	rgb_color negative500;
	rgb_color like;
	bool dark;
};

enum ContrastStep {
	C0 = 0, C25, C50, C100, C200, C300, C400, C500, C600, C700, C800, C900,
	C950, C975, C1000 = 13
};

enum ThemeName { THEME_LIGHT = 0, THEME_DIM = 1, THEME_DARK = 2 };
enum ColorMode { MODE_SYSTEM = 0, MODE_LIGHT = 1, MODE_DARK = 2 };

enum FontWeight { WEIGHT_NORMAL, WEIGHT_MEDIUM, WEIGHT_SEMIBOLD, WEIGHT_BOLD };

class Theme {
public:
	static void			Init();
	static void			SetMode(ColorMode mode, ThemeName darkTheme);
	static ColorMode	Mode() { return sMode; }
	static ThemeName	DarkTheme() { return sDarkTheme; }
	static const Palette& P() { return sPalette; }

	static rgb_color	Bg() { return sPalette.contrast[C0]; }
	static rgb_color	Text() { return sPalette.contrast[C1000]; }
	static rgb_color	TextMedium() { return sPalette.contrast[C700]; }
	static rgb_color	TextLow() { return sPalette.contrast[C400]; }
	static rgb_color	Border() { return sPalette.contrast[C100]; }
	static rgb_color	Link()
							{ return sPalette.dark ? sPalette.primary600
								: sPalette.primary500; }
	static rgb_color	Primary() { return sPalette.primary500; }
	static rgb_color	C(int step) { return sPalette.contrast[step]; }
	// Hover backgrounds: SubtleHover uses contrast_25 on light and
	// contrast_50 on the dark themes.
	static rgb_color	Hover()
							{ return sPalette.dark ? sPalette.contrast[C50]
								: sPalette.contrast[C25]; }

	// Scale factor applied to every CSS pixel value, from the system font
	// size (12 pt is 1:1).
	static float		S() { return sScale; }
	static float		Px(float cssPixels) { return cssPixels * sScale; }

	// Inter when installed (install.sh puts it in the user font folder),
	// otherwise Noto Sans -- Bluesky's web client uses InterVariable.
	static BFont		Font(float cssSize, FontWeight weight = WEIGHT_NORMAL);

private:
	static Palette		sPalette;
	static ColorMode	sMode;
	static ThemeName	sDarkTheme;
	static float		sScale;
	static const char*	sFamily;
};

// ALF font sizes.
static const float kTextXs = 11.3f;
static const float kTextSm = 13.1f;
static const float kTextMd = 15.0f;
static const float kTextLg = 16.9f;
static const float kTextXl = 18.8f;
static const float kText2xl = 20.6f;
static const float kText3xl = 24.3f;
static const float kText4xl = 30.0f;

#endif
