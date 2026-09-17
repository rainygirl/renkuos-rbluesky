#include "../src/Icons.h"
#include "../src/SvgPath.h"
#include "../src/Theme.h"
#include <Application.h>
#include <Shape.h>
#include <View.h>
#include <Window.h>

static const char* kAll[] = { kIconHome, kIconHomeFilled, kIconSearch, kIconSearchFilled, kIconBell,
	kIconBellFilled, kIconProfile, kIconProfileFilled, kIconSettings, kIconSettingsFilled, kIconEditBig,
	kIconReply, kIconRepost, kIconRepostSmall, kIconHeart, kIconHeartFilled, kIconDots, kIconArrowLeft,
	kIconPersonPlus, kIconPersonFilled, kIconImage, kIconQuote, kIconPin, kIconClose, kIconInfo, kIconGlobe };

class V : public BView {
public:
	V(BRect r) : BView(r, "v", B_FOLLOW_ALL, B_WILL_DRAW) { SetViewColor(255,255,255); }
	void Draw(BRect) {
		int n = sizeof(kAll)/sizeof(kAll[0]);
		for (int i = 0; i < n; i++)
			DrawIcon(this, kAll[i], BPoint(10 + (i % 13) * 60, 10 + (i / 13) * 60), 48, Theme::P().contrast[C1000]);
		BShape* s = SvgPathToShape(kLogomark, 61, 54, BPoint(10, 140), 122, 108);
		SetHighColor(0x11, 0x85, 0xFE); MovePenTo(B_ORIGIN); FillShape(s); delete s;
		SetFont(&(BFont&)*new BFont(Theme::Font(kTextMd, WEIGHT_SEMIBOLD)));
		SetHighColor(0,0,0); DrawString("Inter SemiBold 15 - Bluesky 한글", BPoint(150, 170));
		BFont f = Theme::Font(kTextMd); SetFont(&f); DrawString("Regular 15 - @bsky.app · 3h", BPoint(150, 200));
	}
};
int main() {
	BApplication app("application/x-vnd.rbluesky-icontest");
	Theme::Init();
	BWindow* w = new BWindow(BRect(50, 50, 850, 330), "icons", B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE);
	w->AddChild(new V(w->Bounds()));
	w->Show();
	app.Run();
}
