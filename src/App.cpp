#include "ImageCache.h"
#include "MainWindow.h"
#include "Settings.h"
#include "Theme.h"

#include <Application.h>
#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Screen.h>

#include <algorithm>
#include <cstdlib>
#include <string>


static BPath
SettingsPath()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	path.Append("RBluesky");
	create_directory(path.Path(), 0700);
	path.Append("settings");
	return path;
}


Settings&
Settings::Get()
{
	static Settings sSettings;
	return sSettings;
}


void
Settings::Load()
{
	BFile file(SettingsPath().Path(), B_READ_ONLY);
	BMessage archive;
	if (file.InitCheck() != B_OK || archive.Unflatten(&file) != B_OK)
		return;
	colorMode = archive.GetInt32("colorMode", colorMode);
	darkTheme = archive.GetInt32("darkTheme", darkTheme);
	windowFrame = archive.GetRect("frame", windowFrame);
}


void
Settings::Save() const
{
	BMessage archive;
	archive.AddInt32("colorMode", colorMode);
	archive.AddInt32("darkTheme", darkTheme);
	archive.AddRect("frame", windowFrame);
	BFile file(SettingsPath().Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		archive.Flatten(&file);
}


class App : public BApplication {
public:
	App()
		:
		BApplication("application/x-vnd.rainygirl-RBluesky")
	{
	}

	void ReadyToRun() override
	{
		Settings& settings = Settings::Get();
		settings.Load();
		Theme::Init();
		// RBLUESKY_THEME=light|dim|dark overrides the saved mode for a run.
		ColorMode mode = (ColorMode)settings.colorMode;
		ThemeName dark = (ThemeName)settings.darkTheme;
		const char* forced = getenv("RBLUESKY_THEME");
		if (forced != nullptr) {
			std::string name = forced;
			mode = name == "light" ? MODE_LIGHT : MODE_DARK;
			dark = name == "dark" ? THEME_DARK : THEME_DIM;
		}
		Theme::SetMode(mode, dark);

		BRect screen = BScreen().Frame();
		BRect frame = settings.windowFrame;
		if (!frame.IsValid() || !screen.Intersects(frame)) {
			// Wide enough for the three columns when the screen allows it.
			float width = std::min(screen.Width() - 40, Theme::Px(1240));
			float height = screen.Height() - 60;
			frame = BRect(0, 0, width, height);
			frame.OffsetTo(floor((screen.Width() - width) / 2), 30);
		}
		MainWindow* window = new MainWindow(frame);
		window->Show();
	}

	bool QuitRequested() override
	{
		ImageCache::Get().Shutdown();
		return true;
	}
};


int
main()
{
	App app;
	app.Run();
	return 0;
}
