#ifndef RBLUESKY_SHELL_VIEWS_H
#define RBLUESKY_SHELL_VIEWS_H

#include "FeedView.h"
#include "Model.h"
#include "Widgets.h"

#include <View.h>

#include <functional>
#include <string>
#include <vector>

enum NavItem {
	NAV_NONE = -1,
	NAV_HOME,
	NAV_EXPLORE,
	NAV_NOTIFICATIONS,
	NAV_CHAT,
	NAV_FEEDS,
	NAV_LISTS,
	NAV_SAVED,
	NAV_PROFILE,
	NAV_SETTINGS,
	NAV_COUNT,
	NAV_COMPOSE = 100,
	NAV_AVATAR
};

// LeftNav.tsx: profile avatar, nav items, New Post button.
class LeftNavView : public BView {
public:
						LeftNavView();

	void				SetMinimal(bool minimal);
	bool				IsMinimal() const { return fMinimal; }
	void				SetCurrent(NavItem item);
	void				SetUnread(int count);
	void				SetSelf(const Author& self);

	std::function<void(NavItem)> onSelect;

	virtual void		Draw(BRect updateRect);
	virtual void		MouseMoved(BPoint where, uint32 transit,
							const BMessage* dragMessage);
	virtual void		MouseDown(BPoint where);
	virtual void		MessageReceived(BMessage* message);

private:
	BRect				_ItemFrame(int index) const;
	BRect				_ComposeFrame() const;
	BRect				_AvatarFrame() const;
	NavItem				_ItemAt(BPoint where) const;

	bool				fMinimal;
	NavItem				fCurrent;
	NavItem				fHover;
	int					fUnread;
	Author				fSelf;
};

// Layout.Header: back button + title, or the home feed tabs, or the
// Explore search field, with optional tabs below.
class HeaderView : public BView {
public:
						HeaderView();

	void				SetPage(const PageRef& page);
	float				PreferredHeight() const;
	InputField*			SearchField() const { return fSearch; }

	std::function<void()> onBack;
	std::function<void(int)> onTab;
	std::function<void(const std::string&)> onSearch;

	virtual void		Draw(BRect updateRect);
	virtual void		FrameResized(float width, float height);
	virtual void		MouseMoved(BPoint where, uint32 transit,
							const BMessage* dragMessage);
	virtual void		MouseDown(BPoint where);
	virtual void		MessageReceived(BMessage* message);

	void				ApplyTheme();

private:
	float				_TitleHeight() const;
	float				_SearchHeight() const;
	float				_TabsHeight() const;
	BRect				_BackFrame() const;
	BRect				_TabFrame(int index) const;
	void				_LayoutChildren();

	PageRef				fPage;
	InputField*			fSearch;
	int					fHoverTab;
	bool				fHoverBack;
};

// RightNav.tsx: search, pinned feeds, footer links.
class RightNavView : public BView {
public:
						RightNavView();

	void				SetFeeds(const std::vector<FeedInfo>& feeds,
							int current);
	void				ApplyTheme();

	std::function<void(const std::string&)> onSearch;
	std::function<void(int)> onFeed;		// index in feeds, -1 = More feeds
	std::function<void(const std::string&)> onLink;

	virtual void		AttachedToWindow();
	virtual void		Draw(BRect updateRect);
	virtual void		FrameResized(float width, float height);
	virtual void		MouseMoved(BPoint where, uint32 transit,
							const BMessage* dragMessage);
	virtual void		MouseDown(BPoint where);
	virtual void		MessageReceived(BMessage* message);

private:
	struct Link {
		BRect		frame;
		int			feed;			// -2 when it is a URL
		std::string	url;
	};

	void				_BuildLinks();

	InputField*			fSearch;
	std::vector<FeedInfo> fFeeds;
	int					fCurrent;
	std::vector<Link>	fLinks;
	int					fHover;
};

#endif
