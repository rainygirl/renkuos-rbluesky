#ifndef RBLUESKY_ROWS_H
#define RBLUESKY_ROWS_H

#include "Model.h"
#include "RichText.h"

#include <Messenger.h>
#include <Rect.h>

#include <memory>
#include <string>
#include <vector>

class BView;

enum ActionType {
	ACT_NONE,
	ACT_OPEN_POST,		// post
	ACT_OPEN_PROFILE,	// arg = did or handle
	ACT_LIKE,			// post
	ACT_REPOST,			// post
	ACT_REPLY,			// post
	ACT_MORE,			// post
	ACT_OPEN_URL,		// arg = url
	ACT_SEARCH_TAG,		// arg = tag
	ACT_FOLLOW,			// arg = did, index = row index
	ACT_TAB,			// index
	ACT_RETRY,
	ACT_SETTING,		// arg = key
	ACT_OPEN_IMAGE,		// arg = fullsize url
	ACT_EDIT_PROFILE
};

struct Action {
	ActionType	type = ACT_NONE;
	PostRef		post;
	std::string	arg;
	int			index = 0;
};

struct Hit {
	BRect		rect;
	Action		action;
};

struct DrawContext {
	BMessenger	listener;
	BPoint		mouse;			// row-relative; far away when elsewhere
	bool		pressed = false;

	bool		Hover(const BRect& rect) const { return rect.Contains(mouse); }
};

class Row {
public:
						Row() : fTop(0), fHeight(0), fWidth(-1) {}
	virtual				~Row() {}

	// Lays out for `width` and returns the height.
	virtual float		Layout(float width) = 0;
	// Draws at row-relative coordinates (the view origin is moved to the row).
	virtual void		Draw(BView* view, const DrawContext& context) = 0;
	// The row's own click action (opening the post, ...), if any.
	virtual Action		DefaultAction() const { return Action(); }
	// Whether hovering anywhere paints SubtleHover.
	virtual bool		HoverBackground() const { return false; }
	virtual bool		ActionAt(BPoint point, Action& action) const;
	// Index of the topmost hit rect under point, or -1.
	int					HitIndexAt(BPoint point) const;
	// Text facet under point, for the underline on hover.
	virtual int			FacetAt(BPoint point) const { return -1; }

	float				fTop;
	float				fHeight;
	float				fWidth;

protected:
	void				AddHit(const BRect& rect, const Action& action) const;

	mutable std::vector<Hit> fHits;
};

typedef std::vector<std::unique_ptr<Row> > RowList;

// Layout of an embed at a given width, reused by feed posts, the thread
// anchor and quotes.
struct EmbedLayout {
	float					width = 0;
	float					height = 0;
	float					mediaHeight = 0;
	std::vector<BRect>		images;			// relative to the embed origin
	BRect					media;			// external thumb or video frame
	RichText				title;
	RichText				description;
	float					textTop = 0;
	float					domainTop = 0;
	// Quote
	BRect					quoteBox;
	RichText				quoteText;
	float					quoteTextTop = 0;
	std::unique_ptr<EmbedLayout> quoteMedia;
	float					quoteMediaTop = 0;
	BRect					mediaBox;		// recordWithMedia: media part
};

float LayoutEmbed(const Embed& embed, float width, EmbedLayout& layout,
	bool inQuote, bool anchor);
void DrawEmbed(BView* view, const Embed& embed, EmbedLayout& layout,
	BPoint origin, const DrawContext& context, const Row* row,
	std::vector<Hit>& hits);

class PostRow : public Row {
public:
	enum Mode { FEED, ANCHOR };

						PostRow(PostRef post, Mode mode = FEED);

	float				Layout(float width) override;
	void				Draw(BView* view, const DrawContext& context) override;
	Action				DefaultAction() const override;
	bool				HoverBackground() const override { return fMode == FEED; }
	bool				ActionAt(BPoint point, Action& action) const override;
	int					FacetAt(BPoint point) const override;

	PostRef				fPost;
	Mode				fMode;
	bool				fThreadParent = false;	// line below the avatar
	bool				fThreadChild = false;	// line above, no top border
	bool				fUnread = false;
	bool				fHideTopBorder = false;
	std::string			fRepostedBy;
	std::string			fRepostedByDid;
	bool				fPinned = false;
	std::string			fReplyToName;

private:
	RichText			fText;
	EmbedLayout			fEmbed;
	float				fAvatarTop = 0;
	float				fMetaTop = 0;
	float				fReplyToTop = 0;
	float				fTextTop = 0;
	float				fEmbedTop = 0;
	float				fTimeTop = 0;
	float				fStatsTop = 0;
	float				fControlsTop = 0;
	float				fContentX = 0;
	float				fContentWidth = 0;
};

class NotificationRow : public Row {
public:
						NotificationRow(const Notification& notification);

	float				Layout(float width) override;
	void				Draw(BView* view, const DrawContext& context) override;
	Action				DefaultAction() const override;
	bool				HoverBackground() const override { return true; }

	Notification		fNotification;

private:
	RichText			fPostText;
	float				fTextTop = 0;
	float				fPostTextTop = 0;
	float				fLineHeight = 0;
};

class ProfileHeaderRow : public Row {
public:
						ProfileHeaderRow(const Profile& profile, bool self);

	float				Layout(float width) override;
	void				Draw(BView* view, const DrawContext& context) override;
	bool				ActionAt(BPoint point, Action& action) const override;
	int					FacetAt(BPoint point) const override;

	Profile				fProfile;
	bool				fSelf;
	int					fTab = 0;
	bool				fFollowBusy = false;

private:
	RichText			fDescription;
	float				fNameTop = 0;
	float				fDescriptionTop = 0;
	float				fMetricsTop = 0;
	float				fTabsTop = 0;
};

class ActorRow : public Row {
public:
						ActorRow(const Author& author,
							const std::string& description);

	float				Layout(float width) override;
	void				Draw(BView* view, const DrawContext& context) override;
	Action				DefaultAction() const override;
	bool				HoverBackground() const override { return true; }

	Author				fAuthor;
	bool				fSelf = false;		// hides the Follow button
	Action				fAction;			// overrides opening the profile
	std::string			fSubtitle;			// replaces "@handle"

private:
	RichText			fDescription;
};

class StatusRow : public Row {
public:
	enum Kind { LOADING, ERROR, END, EMPTY, TITLE };

						StatusRow(Kind kind, const std::string& text = "");

	float				Layout(float width) override;
	void				Draw(BView* view, const DrawContext& context) override;

	Kind				fKind;
	std::string			fText;
	int					fSpinnerPhase = 0;
};

// Settings: a titled group of radio options or a single button.
class SettingsRow : public Row {
public:
	struct Option {
		std::string	label;
		std::string	key;
		bool		selected;
	};

						SettingsRow(const std::string& title);

	float				Layout(float width) override;
	void				Draw(BView* view, const DrawContext& context) override;

	std::string			fTitle;
	std::string			fDescription;
	std::vector<Option>	fOptions;
	std::string			fButtonLabel;	// destructive button instead of options
	std::string			fButtonKey;
};

#endif
