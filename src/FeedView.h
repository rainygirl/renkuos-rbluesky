#ifndef RBLUESKY_FEED_VIEW_H
#define RBLUESKY_FEED_VIEW_H

#include "Rows.h"

#include <View.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

class BMessageRunner;
class BScrollBar;

enum PageKind {
	PAGE_HOME,
	PAGE_SEARCH,
	PAGE_NOTIFICATIONS,
	PAGE_PROFILE,
	PAGE_THREAD,
	PAGE_SETTINGS,
	PAGE_FEEDS,
	PAGE_SAVED,
	PAGE_FEED,		// a single custom feed opened from the Feeds page
	PAGE_LIKES
};

struct Page {
	PageKind				kind = PAGE_HOME;
	std::string				title;
	std::string				subtitle;
	std::string				arg;		// did, at-uri, query, feed uri
	std::vector<std::string> tabs;
	int						tab = 0;
	RowList					rows;
	std::string				cursor;
	bool					loading = false;
	bool					loaded = false;
	bool					end = false;
	int						generation = 0;
	float					scroll = 0;
	bool					scrollToAnchor = false;
	std::vector<FeedInfo>	feeds;		// home tabs
	std::shared_ptr<Profile> profile;
	bool					root = false;
};

typedef std::shared_ptr<Page> PageRef;

// The center column: a virtual list of rows scrolled by the window's
// scroll bar, with hover, clicks and the loading spinner.
class FeedView : public BView {
public:
						FeedView();
	virtual				~FeedView();

	void				SetScrollBar(BScrollBar* scrollBar);
	void				SetPage(const PageRef& page);
	const PageRef&		CurrentPage() const { return fPage; }

	// Call after rows were added or replaced.
	void				RowsChanged(bool keepScroll = true);
	void				InvalidateRow(const Row* row);
	void				ScrollToRow(const Row* row);

	std::function<void(const Action&, BPoint screenWhere)> onAction;
	std::function<void()> onNearEnd;

	virtual void		AttachedToWindow();
	virtual void		DetachedFromWindow();
	virtual void		Draw(BRect updateRect);
	virtual void		FrameResized(float width, float height);
	virtual void		MouseDown(BPoint where);
	virtual void		MouseUp(BPoint where);
	virtual void		MouseMoved(BPoint where, uint32 transit,
							const BMessage* dragMessage);
	virtual void		MessageReceived(BMessage* message);
	virtual void		ScrollTo(BPoint where);
	virtual void		KeyDown(const char* bytes, int32 numBytes);

private:
	void				_Layout();
	void				_UpdateScrollBar();
	int					_RowAt(float y) const;
	void				_UpdateHover(BPoint where);
	void				_CheckNearEnd();
	void				_UpdateSpinner();

	PageRef				fPage;
	BScrollBar*			fScrollBar;
	float				fContentHeight;
	float				fLayoutWidth;
	BPoint				fMouse;
	int					fHoverRow;
	int					fHoverKey;
	int					fPressRow;
	BPoint				fPressPoint;
	BMessageRunner*		fSpinnerRunner;
};

#endif
