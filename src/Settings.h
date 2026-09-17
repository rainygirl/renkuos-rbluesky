#ifndef RBLUESKY_SETTINGS_H
#define RBLUESKY_SETTINGS_H

#include <Rect.h>

// ~/config/settings/RBluesky/settings
struct Settings {
	int		colorMode = 0;		// ColorMode
	int		darkTheme = 1;		// ThemeName
	BRect	windowFrame;

	static Settings& Get();
	void	Load();
	void	Save() const;
};

#endif
