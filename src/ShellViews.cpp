#include "ShellViews.h"

#include "Icons.h"
#include "ImageCache.h"
#include "SvgPath.h"
#include "Theme.h"

#include <Cursor.h>
#include <TextView.h>
#include <Window.h>

#include <algorithm>
#include <cmath>

namespace {

float P(float css) { return Theme::Px(css); }

float LineHeight(float cssSize, float leading)
{
	return ceil(cssSize * leading * Theme::S());
}

struct NavInfo {
	const char*	label;
	const char*	icon;
	const char*	iconActive;
};

NavInfo NavInfoFor(int index)
{
	switch (index) {
		case NAV_HOME: return { "Home", kIconHome, kIconHomeFilled };
		case NAV_EXPLORE: return { "Explore", kIconSearch, kIconSearchFilled };
		case NAV_NOTIFICATIONS:
			return { "Notifications", kIconBell, kIconBellFilled };
		case NAV_CHAT: return { "Chat", kIconMessage, kIconMessageFilled };
		case NAV_FEEDS: return { "Feeds", kIconHashtag, kIconHashtagFilled };
		case NAV_LISTS: return { "Lists", kIconList, kIconListFilled };
		case NAV_SAVED: return { "Saved", kIconBookmark, kIconBookmarkFilled };
		case NAV_PROFILE: return { "Profile", kIconProfile, kIconProfileFilled };
		default: return { "Settings", kIconSettings, kIconSettingsFilled };
	}
}

const uint32 kMsgSearchEnter = 'srch';

BCursor* LinkCursor()
{
	static BCursor sCursor(B_CURSOR_ID_FOLLOW_LINK);
	return &sCursor;
}

} // namespace


// ---- LeftNavView -------------------------------------------------------------

LeftNavView::LeftNavView()
	:
	BView(BRect(0, 0, 10, 10), "leftnav", B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fMinimal(false),
	fCurrent(NAV_HOME),
	fHover(NAV_NONE),
	fUnread(0)
{
	SetViewColor(B_TRANSPARENT_COLOR);
}


void
LeftNavView::SetMinimal(bool minimal)
{
	if (minimal != fMinimal) {
		fMinimal = minimal;
		Invalidate();
	}
}


void
LeftNavView::SetCurrent(NavItem item)
{
	if (item != fCurrent) {
		fCurrent = item;
		Invalidate();
	}
}


void
LeftNavView::SetUnread(int count)
{
	if (count != fUnread) {
		fUnread = count;
		Invalidate();
	}
}


void
LeftNavView::SetSelf(const Author& self)
{
	fSelf = self;
	Invalidate();
}


BRect
LeftNavView::_AvatarFrame() const
{
	float size = P(48);
	float x = fMinimal ? floor((Bounds().Width() - size) / 2) : P(16) + P(12);
	return BRect(x, P(16) + P(12), x + size - 1, P(16) + P(12) + size - 1);
}


BRect
LeftNavView::_ItemFrame(int index) const
{
	float top = _AvatarFrame().bottom + 1 + P(24);
	float height = P(48);
	float y = top + index * (height + P(4));
	if (fMinimal) {
		float x = floor((Bounds().Width() - height) / 2);
		return BRect(x, y, x + height - 1, y + height - 1);
	}
	return BRect(P(16), y, Bounds().right - P(16), y + height - 1);
}


BRect
LeftNavView::_ComposeFrame() const
{
	BRect last = _ItemFrame(NAV_COUNT - 1);
	float top = last.bottom + 1 + P(16);
	float height = P(fMinimal ? 48 : 44);
	if (fMinimal) {
		float x = floor((Bounds().Width() - height) / 2);
		return BRect(x, top, x + height - 1, top + height - 1);
	}
	float width = PillButtonWidth("New Post", kTextMd, P(20), kIconEditBig);
	return BRect(P(16) + P(12), top, P(16) + P(12) + width - 1,
		top + height - 1);
}


NavItem
LeftNavView::_ItemAt(BPoint where) const
{
	if (_AvatarFrame().Contains(where))
		return NAV_AVATAR;
	for (int i = 0; i < NAV_COUNT; i++) {
		if (_ItemFrame(i).Contains(where))
			return (NavItem)i;
	}
	if (_ComposeFrame().Contains(where))
		return NAV_COMPOSE;
	return NAV_NONE;
}


void
LeftNavView::Draw(BRect updateRect)
{
	SetHighColor(Theme::Bg());
	FillRect(updateRect);
	std::lock_guard<std::recursive_mutex> lock(ImageCache::Get().DrawLock());

	DrawAvatar(this, fSelf.avatar, _AvatarFrame(), BMessenger(this));

	BFont regular = Theme::Font(kTextXl);
	BFont bold = Theme::Font(kTextXl, WEIGHT_BOLD);
	float iconSize = P(28);
	for (int i = 0; i < NAV_COUNT; i++) {
		BRect frame = _ItemFrame(i);
		bool current = i == fCurrent;
		NavInfo info = NavInfoFor(i);
		if (fHover == i) {
			SetHighColor(Theme::C(C25));
			if (Theme::P().dark)
				SetHighColor(Theme::C(C50));
			FillRoundRect(frame, frame.Height() / 2, frame.Height() / 2);
		}
		float iconX = fMinimal ? floor(frame.left + (frame.Width() - iconSize) / 2)
			: frame.left + P(12) - P(2);
		float iconY = floor(frame.top + (frame.Height() - iconSize) / 2);
		DrawIcon(this, current ? info.iconActive : info.icon,
			BPoint(iconX, iconY), iconSize, Theme::Text());

		if (i == NAV_NOTIFICATIONS && fUnread > 0) {
			char count[16];
			if (fUnread > 30)
				strcpy(count, "30+");
			else
				snprintf(count, sizeof(count), "%d", fUnread);
			BFont badgeFont = Theme::Font(kTextXs, WEIGHT_SEMIBOLD);
			float w = std::max(P(17), badgeFont.StringWidth(count) + P(8));
			float h = P(17);
			BRect badge(iconX + iconSize - P(10), iconY - P(4),
				iconX + iconSize - P(10) + w, iconY - P(4) + h);
			SetHighColor(Theme::Bg());
			FillRoundRect(badge.InsetByCopy(-P(2), -P(2)), h / 2 + P(2),
				h / 2 + P(2));
			SetHighColor(Theme::Primary());
			FillRoundRect(badge, h / 2, h / 2);
			SetFont(&badgeFont);
			SetHighColor(255, 255, 255);
			SetDrawingMode(B_OP_OVER);
			DrawString(count, BPoint(floor(badge.left
				+ (badge.Width() - badgeFont.StringWidth(count)) / 2 + 0.5f),
				BaselineIn(badgeFont, badge.top, badge.Height())));
		}

		if (!fMinimal) {
			BFont& font = current ? bold : regular;
			SetFont(&font);
			SetHighColor(Theme::Text());
			SetDrawingMode(B_OP_OVER);
			DrawString(info.label, BPoint(iconX + iconSize + P(8) + P(2),
				BaselineIn(font, frame.top, frame.Height())));
		}
	}

	BRect compose = _ComposeFrame();
	if (fMinimal) {
		SetHighColor(fHover == NAV_COMPOSE ? Theme::P().primary600
			: Theme::Primary());
		FillEllipse(compose);
		float size = P(24);
		DrawIcon(this, kIconEditBig, BPoint(floor(compose.left
			+ (compose.Width() - size) / 2), floor(compose.top
			+ (compose.Height() - size) / 2)), size, make_color(255, 255, 255));
	} else {
		DrawPillButton(this, compose, "New Post", BUTTON_PRIMARY, kTextMd,
			fHover == NAV_COMPOSE, kIconEditBig);
	}
}


void
LeftNavView::MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
{
	NavItem item = (transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW)
		? NAV_NONE : _ItemAt(where);
	if (item != fHover) {
		fHover = item;
		Invalidate();
	}
	SetViewCursor(item != NAV_NONE ? LinkCursor() : B_CURSOR_SYSTEM_DEFAULT);
}


void
LeftNavView::MouseDown(BPoint where)
{
	NavItem item = _ItemAt(where);
	if (item != NAV_NONE && onSelect)
		onSelect(item);
}


void
LeftNavView::MessageReceived(BMessage* message)
{
	if (message->what == kMsgImageReady) {
		Invalidate();
		return;
	}
	BView::MessageReceived(message);
}


// ---- HeaderView -----------------------------------------------------------------

HeaderView::HeaderView()
	:
	BView(BRect(0, 0, 10, 10), "header", B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fHoverTab(-1),
	fHoverBack(false)
{
	SetViewColor(B_TRANSPARENT_COLOR);
	fSearch = new InputField("search", "Search for posts, users, or feeds",
		kIconSearch, new BMessage(kMsgSearchEnter));
	fSearch->SetRounded(true);
	fSearch->SetTarget(BMessenger(this));
	fSearch->Hide();
	AddChild(fSearch);
}


void
HeaderView::ApplyTheme()
{
	fSearch->ApplyTheme();
	Invalidate();
}


float
HeaderView::_TitleHeight() const
{
	if (!fPage)
		return P(52);
	if (fPage->kind == PAGE_HOME)
		return 0;
	return P(52);
}


float
HeaderView::_SearchHeight() const
{
	return fPage && fPage->kind == PAGE_SEARCH ? P(12) + P(44) + P(12) : 0;
}


float
HeaderView::_TabsHeight() const
{
	return fPage && !fPage->tabs.empty() ? P(48) : 0;
}


float
HeaderView::PreferredHeight() const
{
	return _TitleHeight() + _SearchHeight() + _TabsHeight() + 1;
}


void
HeaderView::SetPage(const PageRef& page)
{
	fPage = page;
	fHoverTab = -1;
	fHoverBack = false;
	if (page && page->kind == PAGE_SEARCH) {
		if (fSearch->IsHidden())
			fSearch->Show();
		if (fSearch->Text() != page->arg)
			fSearch->SetText(page->arg.c_str());
	} else if (!fSearch->IsHidden())
		fSearch->Hide();
	_LayoutChildren();
	Invalidate();
}


void
HeaderView::_LayoutChildren()
{
	if (!fPage || fPage->kind != PAGE_SEARCH)
		return;
	float top = _TitleHeight() + P(12);
	fSearch->MoveTo(P(16), top);
	fSearch->ResizeTo(Bounds().Width() - P(32), P(44) - 1);
}


void
HeaderView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	_LayoutChildren();
	Invalidate();
}


BRect
HeaderView::_BackFrame() const
{
	float size = P(33);
	float top = floor((P(52) - size) / 2);
	return BRect(P(16) - P(3), top, P(16) - P(3) + size - 1, top + size - 1);
}


BRect
HeaderView::_TabFrame(int index) const
{
	if (!fPage || index < 0 || index >= (int)fPage->tabs.size())
		return BRect();
	BFont font = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	float top = _TitleHeight() + _SearchHeight();
	float height = P(48);
	// Few tabs share the width evenly, as the TabBar does when it fits.
	if (fPage->tabs.size() <= 3) {
		float width = floor((Bounds().Width() + 1) / fPage->tabs.size());
		return BRect(index * width, top, (index + 1) * width - 1,
			top + height - 1);
	}
	float x = P(8);
	for (int i = 0; i < index; i++)
		x += font.StringWidth(fPage->tabs[i].c_str()) + P(24);
	float width = font.StringWidth(fPage->tabs[index].c_str()) + P(24);
	return BRect(x, top, x + width - 1, top + height - 1);
}


void
HeaderView::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	SetHighColor(Theme::Bg());
	FillRect(updateRect);
	if (!fPage)
		return;
	SetDrawingMode(B_OP_OVER);

	float titleHeight = _TitleHeight();
	if (titleHeight > 0) {
		float x = P(16);
		if (!fPage->root) {
			BRect back = _BackFrame();
			if (fHoverBack) {
				SetHighColor(Theme::Hover());
				FillEllipse(back);
			}
			float size = P(24);
			DrawIcon(this, kIconArrowLeft, BPoint(floor(back.left
				+ (back.Width() - size) / 2), floor(back.top
				+ (back.Height() - size) / 2)), size, Theme::Text());
			x = back.right + 1 + P(8);
		}
		BFont title = Theme::Font(kTextXl, WEIGHT_BOLD);
		SetFont(&title);
		SetHighColor(Theme::Text());
		if (fPage->subtitle.empty()) {
			DrawTruncated(this, fPage->title, BPoint(x,
				BaselineIn(title, 0, titleHeight)), bounds.right - x - P(16));
		} else {
			BFont small = Theme::Font(kTextSm);
			float titleH = LineHeight(kTextXl, 1.15f);
			float subH = LineHeight(kTextSm, 1.3f);
			float top = floor((titleHeight - titleH - subH) / 2);
			DrawTruncated(this, fPage->title, BPoint(x,
				BaselineIn(title, top, titleH)), bounds.right - x - P(16));
			SetFont(&small);
			SetHighColor(Theme::TextMedium());
			DrawTruncated(this, fPage->subtitle, BPoint(x,
				BaselineIn(small, top + titleH, subH)), bounds.right - x - P(16));
		}
	}

	if (!fPage->tabs.empty()) {
		BFont font = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
		SetFont(&font);
		for (size_t i = 0; i < fPage->tabs.size(); i++) {
			BRect frame = _TabFrame(i);
			if (frame.left > bounds.right)
				break;
			if ((int)i == fHoverTab) {
				SetHighColor(Theme::Hover());
				FillRect(frame);
			}
			bool active = (int)i == fPage->tab;
			float labelW = font.StringWidth(fPage->tabs[i].c_str());
			float lx = floor(frame.left + (frame.Width() - labelW) / 2);
			SetHighColor(active ? Theme::Text() : Theme::C(C500));
			DrawString(fPage->tabs[i].c_str(),
				BPoint(lx, BaselineIn(font, frame.top, frame.Height())));
			if (active) {
				SetHighColor(Theme::Primary());
				FillRoundRect(BRect(lx - P(2), frame.bottom - P(3) + 1,
					lx + labelW + P(2), frame.bottom), P(1.5f), P(1.5f));
			}
		}
	}

	SetHighColor(Theme::Border());
	StrokeLine(BPoint(0, bounds.bottom), BPoint(bounds.right, bounds.bottom));
}


void
HeaderView::MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
{
	bool outside = transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW;
	int tab = -1;
	if (!outside && fPage) {
		for (size_t i = 0; i < fPage->tabs.size(); i++) {
			if (_TabFrame(i).Contains(where))
				tab = i;
		}
	}
	bool back = !outside && fPage && !fPage->root && _TitleHeight() > 0
		&& _BackFrame().Contains(where);
	if (tab != fHoverTab || back != fHoverBack) {
		fHoverTab = tab;
		fHoverBack = back;
		Invalidate();
	}
	SetViewCursor(tab >= 0 || back ? LinkCursor() : B_CURSOR_SYSTEM_DEFAULT);
}


void
HeaderView::MouseDown(BPoint where)
{
	if (!fPage)
		return;
	if (!fPage->root && _TitleHeight() > 0 && _BackFrame().Contains(where)) {
		if (onBack)
			onBack();
		return;
	}
	for (size_t i = 0; i < fPage->tabs.size(); i++) {
		if (_TabFrame(i).Contains(where) && onTab) {
			onTab(i);
			return;
		}
	}
}


void
HeaderView::MessageReceived(BMessage* message)
{
	if (message->what == kMsgSearchEnter) {
		if (onSearch)
			onSearch(fSearch->Text());
		return;
	}
	BView::MessageReceived(message);
}


// ---- RightNavView -----------------------------------------------------------------

RightNavView::RightNavView()
	:
	BView(BRect(0, 0, 10, 10), "rightnav", B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fCurrent(0),
	fHover(-1)
{
	SetViewColor(B_TRANSPARENT_COLOR);
	fSearch = new InputField("search", "Search", kIconSearch,
		new BMessage(kMsgSearchEnter));
	fSearch->SetRounded(true);
	AddChild(fSearch);
}


void
RightNavView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fSearch->SetTarget(BMessenger(this));
}


void
RightNavView::ApplyTheme()
{
	fSearch->ApplyTheme();
	Invalidate();
}


void
RightNavView::SetFeeds(const std::vector<FeedInfo>& feeds, int current)
{
	fFeeds = feeds;
	fCurrent = current;
	_BuildLinks();
	Invalidate();
}


void
RightNavView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	fSearch->MoveTo(P(20), P(16));
	fSearch->ResizeTo(Bounds().Width() - P(20) - P(8), P(42) - 1);
	_BuildLinks();
	Invalidate();
}


void
RightNavView::_BuildLinks()
{
	fLinks.clear();
	BFont font = Theme::Font(kTextMd);
	float lineH = LineHeight(kTextMd, 1.3f);
	float x = P(20);
	float y = P(16) + P(42) + P(20);
	for (size_t i = 0; i < fFeeds.size(); i++) {
		Link link;
		link.feed = i;
		float w = Theme::Font(kTextMd, WEIGHT_SEMIBOLD).StringWidth(
			fFeeds[i].name.c_str());
		link.frame = BRect(x, y, x + w, y + lineH - 1);
		fLinks.push_back(link);
		y += lineH + P(8);
	}
	Link more;
	more.feed = -1;
	more.frame = BRect(x, y, x + font.StringWidth("More feeds"), y + lineH - 1);
	fLinks.push_back(more);
	y += lineH + P(20) + P(16) + 1;

	static const char* kFooter[][2] = {
		{ "Feedback", "https://blueskyweb.zendesk.com/hc/en-us/requests/new" },
		{ "Privacy", "https://bsky.social/about/support/privacy-policy" },
		{ "Terms", "https://bsky.social/about/support/tos" },
		{ "Help", "https://blueskyweb.zendesk.com/hc/en-us" }
	};
	float fx = x;
	float right = Bounds().right - P(8);
	for (int i = 0; i < 4; i++) {
		float w = font.StringWidth(kFooter[i][0]);
		float sep = font.StringWidth(" \xc2\xb7 ");
		if (fx + w > right) {
			fx = x;
			y += lineH;
		}
		Link link;
		link.feed = -2;
		link.url = kFooter[i][1];
		link.frame = BRect(fx, y, fx + w, y + lineH - 1);
		fLinks.push_back(link);
		fx += w + sep;
	}
}


void
RightNavView::Draw(BRect updateRect)
{
	SetHighColor(Theme::Bg());
	FillRect(updateRect);
	SetDrawingMode(B_OP_OVER);

	BFont regular = Theme::Font(kTextMd);
	BFont semibold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	float lineH = LineHeight(kTextMd, 1.3f);
	float separatorY = 0;
	for (size_t i = 0; i < fLinks.size(); i++) {
		const Link& link = fLinks[i];
		bool hover = (int)i == fHover;
		std::string label;
		BFont* font = &regular;
		rgb_color color = Theme::TextMedium();
		if (link.feed >= 0) {
			label = fFeeds[link.feed].name;
			if (link.feed == fCurrent) {
				font = &semibold;
				color = Theme::Text();
			}
		} else if (link.feed == -1) {
			label = "More feeds";
			color = Theme::Link();
			separatorY = link.frame.bottom + P(20);
		} else {
			static const char* kLabels[] = { "Feedback", "Privacy", "Terms", "Help" };
			label = kLabels[i - (fLinks.size() - 4)];
		}
		SetFont(font);
		SetHighColor(color);
		float baseline = BaselineIn(*font, link.frame.top, lineH);
		DrawString(label.c_str(), BPoint(link.frame.left, baseline));
		if (hover) {
			StrokeLine(BPoint(link.frame.left, baseline + 1),
				BPoint(link.frame.left + font->StringWidth(label.c_str()),
					baseline + 1));
		}
		if (link.feed == -2 && i + 1 < fLinks.size()) {
			SetFont(&regular);
			SetHighColor(Theme::TextMedium());
			DrawString(" \xc2\xb7 ", BPoint(link.frame.right, baseline));
		}
	}
	if (separatorY > 0) {
		SetHighColor(Theme::Border());
		StrokeLine(BPoint(P(20), separatorY), BPoint(Bounds().right - P(8),
			separatorY));
	}
}


void
RightNavView::MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
{
	int hover = -1;
	if (transit != B_EXITED_VIEW && transit != B_OUTSIDE_VIEW) {
		for (size_t i = 0; i < fLinks.size(); i++) {
			if (fLinks[i].frame.Contains(where))
				hover = i;
		}
	}
	if (hover != fHover) {
		fHover = hover;
		Invalidate();
	}
	SetViewCursor(hover >= 0 ? LinkCursor() : B_CURSOR_SYSTEM_DEFAULT);
}


void
RightNavView::MouseDown(BPoint where)
{
	for (size_t i = 0; i < fLinks.size(); i++) {
		if (!fLinks[i].frame.Contains(where))
			continue;
		if (fLinks[i].feed == -2) {
			if (onLink)
				onLink(fLinks[i].url);
		} else if (onFeed)
			onFeed(fLinks[i].feed);
		return;
	}
}


void
RightNavView::MessageReceived(BMessage* message)
{
	if (message->what == kMsgSearchEnter) {
		std::string query = fSearch->Text();
		if (!query.empty() && onSearch) {
			onSearch(query);
			fSearch->SetText("");
		}
		return;
	}
	BView::MessageReceived(message);
}
