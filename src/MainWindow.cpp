#include "MainWindow.h"

#include "ComposeWindow.h"
#include "ImageCache.h"
#include "LoginView.h"
#include "Settings.h"
#include "Theme.h"
#include "Worker.h"

#include <Application.h>
#include <Clipboard.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <ScrollBar.h>
#include <TextView.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

static const uint32 kMsgPollUnread = 'unrd';
static const uint32 kMsgNewPost = 'npst';
static const uint32 kMsgRefresh = 'rfsh';
static const uint32 kMsgBack = 'back';

namespace {

float P(float css) { return Theme::Px(css); }

// Fills the window behind the columns and draws the center column's side
// borders, like the web shell's border_x on the main column.
class BackgroundView : public BView {
public:
	BackgroundView()
		:
		BView(BRect(0, 0, 10, 10), "background", B_FOLLOW_ALL, B_WILL_DRAW),
		fLeft(-1),
		fRight(-1)
	{
		SetViewColor(B_TRANSPARENT_COLOR);
	}

	void SetColumn(float left, float right)
	{
		fLeft = left;
		fRight = right;
		Invalidate();
	}

	void Draw(BRect updateRect) override
	{
		SetHighColor(Theme::Bg());
		FillRect(updateRect);
		if (fLeft < 0)
			return;
		SetHighColor(Theme::Border());
		StrokeLine(BPoint(fLeft - 1, 0), BPoint(fLeft - 1, Bounds().bottom));
		StrokeLine(BPoint(fRight + 1, 0), BPoint(fRight + 1, Bounds().bottom));
	}

private:
	float fLeft;
	float fRight;
};

} // namespace


MainWindow::MainWindow(BRect frame)
	:
	BWindow(frame, "R Bluesky", B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS
		| B_AUTO_UPDATE_SIZE_LIMITS),
	fWorker(new Worker(1)),
	fNav(NAV_HOME),
	fHomeTab(0),
	fUnreadRunner(nullptr),
	fSignedIn(false),
	fCenterLeft(0),
	fCenterWidth(0)
{
	SetSizeLimits(Theme::Px(420), 10000, Theme::Px(360), 10000);

	fBackground = new BackgroundView;
	fBackground->ResizeTo(Bounds().Width(), Bounds().Height());
	AddChild(fBackground);

	fLeftNav = new LeftNavView;
	fHeader = new HeaderView;
	fFeed = new FeedView;
	fRightNav = new RightNavView;
	fScrollBar = new BScrollBar(BRect(0, 0, B_V_SCROLL_BAR_WIDTH, 100),
		"scroll", fFeed, 0, 0, B_VERTICAL);
	fLogin = new LoginView;
	fBackground->AddChild(fLeftNav);
	fBackground->AddChild(fFeed);
	fBackground->AddChild(fHeader);
	fBackground->AddChild(fRightNav);
	fBackground->AddChild(fScrollBar);
	fBackground->AddChild(fLogin);
	fFeed->SetScrollBar(fScrollBar);

	fLeftNav->onSelect = [this](NavItem item) { _Navigate(item); };
	fHeader->onBack = [this]() { _Back(); };
	fHeader->onTab = [this](int tab) {
		PageRef page = _Current();
		if (!page)
			return;
		if (page->kind == PAGE_HOME) {
			if (tab == page->tab) {
				fFeed->ScrollTo(BPoint(0, 0));
				_Load(page, false);
				return;
			}
			fHomeTab = tab;
			PageRef next = _Root(NAV_HOME, tab);
			fStack.clear();
			fStack.push_back(next);
			_Show(next);
			return;
		}
		page->tab = tab;
		page->scroll = 0;
		_Load(page, false);
		fHeader->SetPage(page);
	};
	fHeader->onSearch = [this](const std::string& query) {
		PageRef page = _Current();
		if (!page || page->kind != PAGE_SEARCH)
			return;
		page->arg = query;
		page->tab = 0;
		page->tabs = query.empty() ? std::vector<std::string>()
			: std::vector<std::string>{ "Top", "Latest", "People" };
		page->scroll = 0;
		_Load(page, false);
		_LayoutViews();
		fHeader->SetPage(page);
	};
	fRightNav->onSearch = [this](const std::string& query) {
		_OpenSearch(query);
	};
	fRightNav->onFeed = [this](int index) {
		if (index < 0) {
			_Navigate(NAV_FEEDS);
			return;
		}
		fHomeTab = index;
		fNav = NAV_HOME;
		fLeftNav->SetCurrent(NAV_HOME);
		PageRef page = _Root(NAV_HOME, index);
		fStack.clear();
		fStack.push_back(page);
		_Show(page);
	};
	fRightNav->onLink = [this](const std::string& url) { _OpenUrl(url); };
	fFeed->onAction = [this](const Action& action, BPoint screen) {
		_HandleAction(action, screen);
	};
	fFeed->onNearEnd = [this]() {
		PageRef page = _Current();
		if (page)
			_Load(page, true);
	};
	fLogin->onLogin = [this](const std::string& service,
		const std::string& identifier, const std::string& password,
		const std::string& code) {
		_Login(service, identifier, password, code);
	};

	AddShortcut('N', B_COMMAND_KEY, new BMessage(kMsgNewPost));
	AddShortcut('R', B_COMMAND_KEY, new BMessage(kMsgRefresh));
	AddShortcut(B_LEFT_ARROW, B_COMMAND_KEY, new BMessage(kMsgBack));

	Session session;
	if (getenv("RBLUESKY_PUBLIC_VIEW") != nullptr) {
		fApi.SetGuest(true);
		_Bootstrap();
	} else if (session.Load()) {
		fApi.SetSession(session);
		_Bootstrap();
	} else
		_ShowLogin();
	_LayoutViews();
}


MainWindow::~MainWindow()
{
	delete fUnreadRunner;
	delete fWorker;
}


bool
MainWindow::QuitRequested()
{
	Settings& settings = Settings::Get();
	settings.windowFrame = Frame();
	settings.Save();
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


PageRef
MainWindow::_Current() const
{
	return fStack.empty() ? PageRef() : fStack.back();
}


// ---- layout ---------------------------------------------------------------------

void
MainWindow::_LayoutViews()
{
	BRect bounds = Bounds();
	fBackground->ResizeTo(bounds.Width(), bounds.Height());

	if (!fSignedIn) {
		for (BView* view : std::vector<BView*>{ fLeftNav, fHeader, fFeed,
				fRightNav, fScrollBar }) {
			if (!view->IsHidden())
				view->Hide();
		}
		if (fLogin->IsHidden())
			fLogin->Show();
		fLogin->MoveTo(0, 0);
		fLogin->ResizeTo(bounds.Width(), bounds.Height());
		static_cast<BackgroundView*>(fBackground)->SetColumn(-1, -1);
		return;
	}
	if (!fLogin->IsHidden())
		fLogin->Hide();

	float scrollWidth = B_V_SCROLL_BAR_WIDTH;
	float available = bounds.Width() + 1 - scrollWidth;
	float center = P(600);
	float leftWidth = P(240);
	float rightWidth = P(328);
	bool minimal = false;
	bool showRight = true;
	if (available < leftWidth + center + rightWidth) {
		minimal = true;
		leftWidth = P(80);
		rightWidth = P(280);
		if (available < leftWidth + center + rightWidth)
			showRight = false;
	}
	if (!showRight)
		rightWidth = 0;
	if (available < leftWidth + center)
		center = std::max(P(300), available - leftWidth);
	float total = leftWidth + center + rightWidth;
	float start = std::max(0.0f, floor((available - total) / 2));

	fLeftNav->SetMinimal(minimal);
	fLeftNav->MoveTo(start, 0);
	// One pixel short, so the center column's left border stays visible.
	fLeftNav->ResizeTo(leftWidth - 2, bounds.Height());

	fCenterLeft = start + leftWidth;
	fCenterWidth = center;
	float headerHeight = fHeader->PreferredHeight();
	fHeader->MoveTo(fCenterLeft, 0);
	fHeader->ResizeTo(center - 1, headerHeight - 1);
	fFeed->MoveTo(fCenterLeft, headerHeight);
	fFeed->ResizeTo(center - 1, std::max(0.0f, bounds.Height() - headerHeight));

	if (showRight) {
		fRightNav->MoveTo(fCenterLeft + center + 1, 0);
		fRightNav->ResizeTo(rightWidth - 1, bounds.Height());
	}
	fScrollBar->MoveTo(bounds.right - scrollWidth + 1, 0);
	fScrollBar->ResizeTo(scrollWidth - 1, bounds.Height());

	for (BView* view : std::vector<BView*>{ fLeftNav, fHeader, fFeed,
			fScrollBar }) {
		if (view->IsHidden())
			view->Show();
	}
	if (showRight && fRightNav->IsHidden())
		fRightNav->Show();
	else if (!showRight && !fRightNav->IsHidden())
		fRightNav->Hide();

	static_cast<BackgroundView*>(fBackground)->SetColumn(fCenterLeft,
		fCenterLeft + center - 1);
}


void
MainWindow::FrameResized(float width, float height)
{
	BWindow::FrameResized(width, height);
	_LayoutViews();
}


void
MainWindow::_ApplyTheme()
{
	fHeader->ApplyTheme();
	fRightNav->ApplyTheme();
	fLogin->ApplyTheme();
	for (auto& root : fRoots) {
		for (auto& row : root.second->rows)
			row->fWidth = -1;
	}
	for (auto& page : fStack) {
		for (auto& row : page->rows)
			row->fWidth = -1;
	}
	fBackground->Invalidate();
	fLeftNav->Invalidate();
	fRightNav->Invalidate();
	fHeader->Invalidate();
	fFeed->RowsChanged(true);
}


// ---- session ------------------------------------------------------------------

void
MainWindow::_ShowLogin(const std::string& error)
{
	fSignedIn = false;
	fLogin->SetBusy(false);
	fLogin->SetError(error);
	_LayoutViews();
	fLogin->FocusFirst();
}


void
MainWindow::_Login(const std::string& service, const std::string& identifier,
	const std::string& password, const std::string& code)
{
	fLogin->SetBusy(true);
	fLogin->SetError("");
	BMessenger self(this);
	fWorker->Post([this, self, service, identifier, password, code]() {
		ApiError error;
		bool ok = fApi.Login(service, identifier, password, code, error);
		RunOnUi(self, [this, ok, error]() {
			fLogin->SetBusy(false);
			if (ok) {
				_Bootstrap();
				_LayoutViews();
				return;
			}
			if (error.code == "AuthFactorTokenRequired") {
				fLogin->ShowTwoFactor();
				fLogin->SetError("Check your email for a sign in code and enter it here.");
				return;
			}
			std::string message = error.Text();
			if (error.code == "AuthenticationRequired")
				message = "Incorrect username or password";
			fLogin->SetError(message);
		});
	});
}


void
MainWindow::_Bootstrap()
{
	fSignedIn = true;
	Session session = fApi.GetSession();
	fSelf = Author();
	fSelf.did = session.did;
	fSelf.handle = session.handle;
	fLeftNav->SetSelf(fSelf);

	fFeeds.clear();
	FeedInfo following;
	following.name = "Following";
	if (fApi.IsGuest()) {
		following.name = "Discover";
		following.uri = "at://did:plc:z72i7hdynmk6r22z27h6tvur/"
			"app.bsky.feed.generator/whats-hot";
		fSelf.handle = "bsky.app";
		fSelf.did = "did:plc:z72i7hdynmk6r22z27h6tvur";
	}
	fFeeds.push_back(following);
	fRightNav->SetFeeds(fFeeds, 0);

	fRoots.clear();
	fStack.clear();
	fHomeTab = 0;
	_Navigate(NAV_HOME);
	if (fApi.IsGuest()) {
		// Test hooks for the public view: RBLUESKY_OPEN=<bsky.app URL>,
		// "compose" or "settings".
		const char* open = getenv("RBLUESKY_OPEN");
		if (open != nullptr) {
			std::string target = open;
			if (target == "compose")
				PostMessage(kMsgNewPost);
			else if (target == "settings")
				_Navigate(NAV_SETTINGS);
			else
				_OpenUrl(target);
		}
		return;
	}

	BMessenger self(this);
	std::string did = session.did;
	fWorker->Post([this, self, did]() {
		ApiError error;
		Json json = fApi.Get("app.bsky.actor.getProfile", { { "actor", did } },
			error);
		Author author;
		author.Parse(json);
		std::vector<FeedInfo> feeds = LoadPinnedFeeds(fApi, error);
		int unread = LoadUnreadCount(fApi);
		RunOnUi(self, [this, author, feeds, unread, error]() {
			if (!author.did.empty()) {
				fSelf = author;
				fLeftNav->SetSelf(fSelf);
			}
			if (error.code == "SessionExpired") {
				_SignOut(error.Text());
				return;
			}
			fFeeds = feeds;
			_UpdateHomeTabs();
			if (unread >= 0)
				fLeftNav->SetUnread(unread);
		});
	});

	delete fUnreadRunner;
	BMessage poll(kMsgPollUnread);
	fUnreadRunner = new BMessageRunner(BMessenger(this), &poll, 60000000);
}


void
MainWindow::_UpdateHomeTabs()
{
	std::vector<std::string> names;
	for (const FeedInfo& feed : fFeeds)
		names.push_back(feed.name);
	for (auto& root : fRoots) {
		if (root.second->kind != PAGE_HOME)
			continue;
		root.second->tabs = names;
		root.second->feeds = fFeeds;
	}
	if (fHomeTab >= (int)fFeeds.size())
		fHomeTab = 0;
	fRightNav->SetFeeds(fFeeds, fNav == NAV_HOME ? fHomeTab : -1);
	PageRef current = _Current();
	if (current && current->kind == PAGE_HOME) {
		fHeader->SetPage(current);
		_LayoutViews();
	}
}


void
MainWindow::_SignOut(const std::string& error)
{
	fApi.SignOut();
	delete fUnreadRunner;
	fUnreadRunner = nullptr;
	fRoots.clear();
	fStack.clear();
	fFeed->SetPage(PageRef());
	fHeader->SetPage(PageRef());
	_ShowLogin(error);
}


void
MainWindow::_ApiFailed(const ApiError& error)
{
	if (error.code == "SessionExpired" || error.code == "AuthRequired")
		_SignOut(error.Text());
}


// ---- navigation --------------------------------------------------------------------

PageRef
MainWindow::_Root(NavItem item, int tab)
{
	int key = item * 1000 + (item == NAV_HOME ? tab : 0);
	auto found = fRoots.find(key);
	if (found != fRoots.end())
		return found->second;

	PageRef page = std::make_shared<Page>();
	page->root = true;
	switch (item) {
		case NAV_HOME:
			page->kind = PAGE_HOME;
			page->tab = tab;
			page->feeds = fFeeds;
			for (const FeedInfo& feed : fFeeds)
				page->tabs.push_back(feed.name);
			if (tab < (int)fFeeds.size())
				page->arg = fFeeds[tab].uri;
			page->title = "Home";
			break;
		case NAV_EXPLORE:
			page->kind = PAGE_SEARCH;
			page->title = "Explore";
			break;
		case NAV_NOTIFICATIONS:
			page->kind = PAGE_NOTIFICATIONS;
			page->title = "Notifications";
			break;
		case NAV_FEEDS:
			page->kind = PAGE_FEEDS;
			page->title = "Feeds";
			break;
		case NAV_SAVED:
			page->kind = PAGE_SAVED;
			page->title = "Saved Posts";
			break;
		case NAV_PROFILE:
			page->kind = PAGE_PROFILE;
			page->arg = fSelf.did;
			page->title = fSelf.Name();
			break;
		default:
			page->kind = PAGE_SETTINGS;
			page->title = "Settings";
			break;
	}
	fRoots[key] = page;
	return page;
}


void
MainWindow::_Navigate(NavItem item)
{
	switch (item) {
		case NAV_COMPOSE:
			_Compose(PostRef(), PostRef());
			return;
		case NAV_AVATAR:
			item = NAV_PROFILE;
			break;
		case NAV_CHAT:
			_OpenUrl("https://bsky.app/messages");
			return;
		case NAV_LISTS:
			_OpenUrl("https://bsky.app/lists");
			return;
		default:
			break;
	}

	PageRef page = _Root(item, item == NAV_HOME ? fHomeTab : 0);
	PageRef current = _Current();
	if (current == page) {
		// Pressing the current item again scrolls up and refreshes.
		fFeed->ScrollTo(BPoint(0, 0));
		_Load(page, false);
		return;
	}
	fNav = item;
	fLeftNav->SetCurrent(item);
	fStack.clear();
	fStack.push_back(page);
	if (item == NAV_NOTIFICATIONS && page->loaded) {
		page->scroll = 0;
		_Load(page, false);
	}
	_Show(page);
}


void
MainWindow::_Push(const PageRef& page)
{
	PageRef current = _Current();
	if (current)
		current->scroll = fFeed->Bounds().top;
	fStack.push_back(page);
	_Show(page);
}


void
MainWindow::_Back()
{
	if (fStack.size() <= 1)
		return;
	fStack.pop_back();
	_Show(fStack.back());
}


void
MainWindow::_Show(const PageRef& page)
{
	fHeader->SetPage(page);
	_LayoutViews();
	fFeed->SetPage(page);
	fRightNav->SetFeeds(fFeeds, page->kind == PAGE_HOME ? page->tab : -1);
	if (page->kind == PAGE_SETTINGS)
		_BuildSettingsRows(page);
	else if (!page->loaded && !page->loading)
		_Load(page, false);
	fFeed->MakeFocus(true);
}


void
MainWindow::_OpenProfile(const std::string& actor)
{
	if (actor.empty())
		return;
	PageRef current = _Current();
	if (current && current->kind == PAGE_PROFILE && (current->arg == actor
			|| (current->profile && current->profile->author.handle == actor)))
		return;
	PageRef page = std::make_shared<Page>();
	page->kind = PAGE_PROFILE;
	page->arg = actor;
	page->title = actor.compare(0, 4, "did:") == 0 ? "Profile" : "@" + actor;
	_Push(page);
}


void
MainWindow::_OpenThread(const std::string& uri)
{
	PageRef page = std::make_shared<Page>();
	page->kind = PAGE_THREAD;
	page->arg = uri;
	page->title = "Post";
	page->scrollToAnchor = true;
	_Push(page);
}


void
MainWindow::_OpenSearch(const std::string& query)
{
	fNav = NAV_EXPLORE;
	fLeftNav->SetCurrent(NAV_EXPLORE);
	PageRef page = _Root(NAV_EXPLORE);
	page->arg = query;
	page->tab = 0;
	page->tabs = query.empty() ? std::vector<std::string>()
		: std::vector<std::string>{ "Top", "Latest", "People" };
	page->scroll = 0;
	page->loaded = false;
	fStack.clear();
	fStack.push_back(page);
	_Show(page);
}


// ---- loading ----------------------------------------------------------------------

void
MainWindow::_Load(const PageRef& page, bool append)
{
	if (!page || page->kind == PAGE_SETTINGS)
		return;
	if (append && (page->loading || page->end || page->cursor.empty()))
		return;
	if (!append) {
		page->generation++;
		page->cursor.clear();
		page->end = false;
		page->rows.clear();
	}
	page->loading = true;
	page->rows.push_back(std::unique_ptr<Row>(new StatusRow(StatusRow::LOADING)));
	if (page == _Current())
		fFeed->RowsChanged(append);

	int generation = page->generation;
	std::string cursor = append ? page->cursor : std::string();
	std::weak_ptr<Page> weak = page;
	PageKind kind = page->kind;
	std::string arg = page->arg;
	int tab = page->tab;
	std::string selfDid = fSelf.did;
	BMessenger self(this);

	fWorker->Post([this, self, weak, generation, append, cursor, kind, arg, tab,
			selfDid]() {
		if (weak.expired())
			return;
		std::shared_ptr<LoadResult> result = std::make_shared<LoadResult>();
		switch (kind) {
			case PAGE_HOME:
			case PAGE_FEED:
				*result = LoadTimeline(fApi, arg, cursor);
				break;
			case PAGE_PROFILE:
				*result = LoadAuthorFeed(fApi, arg, tab, cursor, selfDid);
				break;
			case PAGE_NOTIFICATIONS:
				*result = LoadNotifications(fApi, cursor);
				break;
			case PAGE_THREAD:
				*result = LoadThread(fApi, arg);
				break;
			case PAGE_SEARCH:
				*result = LoadSearch(fApi, arg, tab, cursor, selfDid);
				break;
			case PAGE_FEEDS:
				*result = LoadFeedsList(fApi);
				break;
			case PAGE_SAVED:
				*result = LoadBookmarks(fApi, cursor);
				break;
			default:
				break;
		}
		RunOnUi(self, [this, weak, generation, append, result]() {
			PageRef page = weak.lock();
			if (page)
				_FinishLoad(page, generation, append, *result);
		});
	});
}


void
MainWindow::_FinishLoad(const PageRef& page, int generation, bool append,
	LoadResult& result)
{
	if (page->generation != generation)
		return;
	page->loading = false;
	page->loaded = true;
	if (!page->rows.empty()) {
		StatusRow* last = dynamic_cast<StatusRow*>(page->rows.back().get());
		if (last != nullptr && last->fKind == StatusRow::LOADING)
			page->rows.pop_back();
	}

	if (!result.error.Empty()) {
		_ApiFailed(result.error);
		if (!fSignedIn)
			return;
		page->rows.push_back(std::unique_ptr<Row>(new StatusRow(StatusRow::ERROR,
			result.error.Text())));
		page->end = true;
	} else {
		size_t firstNew = page->rows.size();
		// Feeds page through results that can overlap; drop posts already
		// shown, as the web client's feed tuner does.
		std::set<std::string> shown;
		if (append) {
			for (auto& row : page->rows) {
				if (PostRow* postRow = dynamic_cast<PostRow*>(row.get()))
					shown.insert(postRow->fPost->uri);
			}
		}
		for (size_t i = 0; i < result.rows.size(); i++) {
			PostRow* postRow = dynamic_cast<PostRow*>(result.rows[i].get());
			if (append && postRow != nullptr && !postRow->fThreadChild
				&& shown.count(postRow->fPost->uri) != 0) {
				// A parent/child pair is skipped together.
				if (postRow->fThreadParent && i + 1 < result.rows.size())
					i++;
				continue;
			}
			page->rows.push_back(std::move(result.rows[i]));
		}
		page->cursor = result.cursor;
		page->end = result.cursor.empty();
		if (page->rows.empty() || (page->kind == PAGE_PROFILE
				&& page->rows.size() == 1)) {
			page->rows.push_back(std::unique_ptr<Row>(
				new StatusRow(StatusRow::EMPTY)));
		} else if (page->end && firstNew < page->rows.size()
			&& (page->kind == PAGE_HOME || page->kind == PAGE_FEED)) {
			page->rows.push_back(std::unique_ptr<Row>(
				new StatusRow(StatusRow::END)));
		}
		if (result.profile) {
			page->profile = result.profile;
			page->title = result.profile->author.Name();
			page->subtitle = FormatCount(result.profile->posts)
				+ (result.profile->posts == 1 ? " post" : " posts");
		}
		if (page->kind == PAGE_NOTIFICATIONS && !append)
			fLeftNav->SetUnread(0);
	}

	if (page != _Current())
		return;
	fHeader->SetPage(page);
	fFeed->RowsChanged(true);
	if (fApi.IsGuest() && getenv("RBLUESKY_SCROLL") != nullptr && !append)
		fFeed->ScrollTo(BPoint(0, atof(getenv("RBLUESKY_SCROLL"))));
	if (page->kind == PAGE_THREAD && page->scrollToAnchor
		&& result.anchorIndex > 0
		&& result.anchorIndex < (int)page->rows.size()) {
		page->scrollToAnchor = false;
		fFeed->ScrollToRow(page->rows[result.anchorIndex].get());
	}
}


void
MainWindow::_BuildSettingsRows(const PageRef& page)
{
	page->rows.clear();
	std::unique_ptr<SettingsRow> mode(new SettingsRow("Color mode"));
	ColorMode current = Theme::Mode();
	mode->fOptions = {
		{ "System", "mode:0", current == MODE_SYSTEM },
		{ "Light", "mode:1", current == MODE_LIGHT },
		{ "Dark", "mode:2", current == MODE_DARK }
	};
	page->rows.push_back(std::move(mode));

	std::unique_ptr<SettingsRow> dark(new SettingsRow("Dark theme"));
	dark->fOptions = {
		{ "Dim", "dark:1", Theme::DarkTheme() == THEME_DIM },
		{ "Dark", "dark:2", Theme::DarkTheme() == THEME_DARK }
	};
	page->rows.push_back(std::move(dark));

	std::unique_ptr<SettingsRow> account(new SettingsRow("Account"));
	account->fDescription = "Signed in as @" + fSelf.handle;
	account->fButtonLabel = "Sign out";
	account->fButtonKey = "signout";
	page->rows.push_back(std::move(account));
	page->loaded = true;
	if (page == _Current())
		fFeed->RowsChanged(true);
}


void
MainWindow::_PollUnread()
{
	if (!fSignedIn)
		return;
	BMessenger self(this);
	fWorker->Post([this, self]() {
		int unread = LoadUnreadCount(fApi);
		RunOnUi(self, [this, unread]() {
			if (unread >= 0)
				fLeftNav->SetUnread(unread);
		});
	});
}


// ---- actions ------------------------------------------------------------------------

void
MainWindow::_HandleAction(const Action& action, BPoint screen)
{
	switch (action.type) {
		case ACT_OPEN_POST:
			if (action.post)
				_OpenThread(action.post->uri);
			break;
		case ACT_OPEN_PROFILE:
			_OpenProfile(action.arg);
			break;
		case ACT_LIKE:
			_ToggleLike(action.post);
			break;
		case ACT_REPOST:
			_ToggleRepost(action.post, screen);
			break;
		case ACT_REPLY:
			_Compose(action.post, PostRef());
			break;
		case ACT_MORE:
			_ShowPostMenu(action.post, screen);
			break;
		case ACT_OPEN_URL:
		case ACT_OPEN_IMAGE:
		case ACT_EDIT_PROFILE:
			if (action.type == ACT_EDIT_PROFILE)
				_OpenUrl("https://bsky.app/profile/" + fSelf.handle);
			else
				_OpenUrl(action.arg);
			break;
		case ACT_SEARCH_TAG:
			_OpenSearch("#" + action.arg);
			break;
		case ACT_FOLLOW:
			_ToggleFollow(action.arg);
			break;
		case ACT_TAB:
		{
			PageRef page = _Current();
			if (!page || page->kind != PAGE_PROFILE || page->tab == action.index)
				break;
			page->tab = action.index;
			_Load(page, false);
			break;
		}
		case ACT_RETRY:
			_Load(_Current(), false);
			break;
		case ACT_SETTING:
			_SetSetting(action.arg);
			break;
		default:
			break;
	}
}


void
MainWindow::_ToggleLike(const PostRef& post)
{
	if (!post || post->viewerLike == "pending")
		return;
	BMessenger self(this);
	if (post->viewerLike.empty()) {
		post->viewerLike = "pending";
		post->likeCount++;
		fFeed->Invalidate();
		fWorker->Post([this, self, post]() {
			Json subject = Json::MakeObject();
			subject.Set("uri", post->uri);
			subject.Set("cid", post->cid);
			Json record = Json::MakeObject();
			record.Set("$type", "app.bsky.feed.like");
			record.Set("subject", subject);
			record.Set("createdAt", NowIso());
			ApiError error;
			std::string uri = fApi.CreateRecord("app.bsky.feed.like", record,
				error);
			RunOnUi(self, [this, post, uri, error]() {
				if (uri.empty()) {
					post->viewerLike.clear();
					post->likeCount--;
					_ApiFailed(error);
				} else
					post->viewerLike = uri;
				fFeed->Invalidate();
			});
		});
		return;
	}
	std::string old = post->viewerLike;
	post->viewerLike.clear();
	post->likeCount = std::max(0, post->likeCount - 1);
	fFeed->Invalidate();
	fWorker->Post([this, self, post, old]() {
		ApiError error;
		bool ok = fApi.DeleteRecord("app.bsky.feed.like", RkeyOf(old), error);
		RunOnUi(self, [this, post, old, ok, error]() {
			if (!ok) {
				post->viewerLike = old;
				post->likeCount++;
				_ApiFailed(error);
			}
			fFeed->Invalidate();
		});
	});
}


void
MainWindow::_ToggleRepost(const PostRef& post, BPoint screen)
{
	if (!post)
		return;
	BPopUpMenu menu("repost", false, false);
	bool reposted = !post->viewerRepost.empty();
	BMenuItem* repost = new BMenuItem(reposted ? "Remove repost" : "Repost",
		nullptr);
	BMenuItem* quote = new BMenuItem("Quote post", nullptr);
	menu.AddItem(repost);
	menu.AddItem(quote);
	BMenuItem* chosen = menu.Go(screen, false, true);
	if (chosen == quote) {
		_Compose(PostRef(), post);
		return;
	}
	if (chosen != repost || post->viewerRepost == "pending")
		return;

	BMessenger self(this);
	if (!reposted) {
		post->viewerRepost = "pending";
		post->repostCount++;
		fFeed->Invalidate();
		fWorker->Post([this, self, post]() {
			Json subject = Json::MakeObject();
			subject.Set("uri", post->uri);
			subject.Set("cid", post->cid);
			Json record = Json::MakeObject();
			record.Set("$type", "app.bsky.feed.repost");
			record.Set("subject", subject);
			record.Set("createdAt", NowIso());
			ApiError error;
			std::string uri = fApi.CreateRecord("app.bsky.feed.repost", record,
				error);
			RunOnUi(self, [this, post, uri, error]() {
				if (uri.empty()) {
					post->viewerRepost.clear();
					post->repostCount--;
					_ApiFailed(error);
				} else
					post->viewerRepost = uri;
				fFeed->Invalidate();
			});
		});
		return;
	}
	std::string old = post->viewerRepost;
	post->viewerRepost.clear();
	post->repostCount = std::max(0, post->repostCount - 1);
	fFeed->Invalidate();
	fWorker->Post([this, self, post, old]() {
		ApiError error;
		bool ok = fApi.DeleteRecord("app.bsky.feed.repost", RkeyOf(old), error);
		RunOnUi(self, [this, post, old, ok, error]() {
			if (!ok) {
				post->viewerRepost = old;
				post->repostCount++;
				_ApiFailed(error);
			}
			fFeed->Invalidate();
		});
	});
}


static void
CopyToClipboard(const std::string& text)
{
	if (!be_clipboard->Lock())
		return;
	be_clipboard->Clear();
	be_clipboard->Data()->AddData("text/plain", B_MIME_TYPE, text.c_str(),
		text.size());
	be_clipboard->Commit();
	be_clipboard->Unlock();
}


void
MainWindow::_ShowPostMenu(const PostRef& post, BPoint screen)
{
	if (!post)
		return;
	BPopUpMenu menu("more", false, false);
	BMenuItem* open = new BMenuItem("Open in browser", nullptr);
	BMenuItem* copyLink = new BMenuItem("Copy link to post", nullptr);
	BMenuItem* copyText = new BMenuItem("Copy post text", nullptr);
	menu.AddItem(open);
	menu.AddItem(copyLink);
	menu.AddItem(copyText);
	BMenuItem* remove = nullptr;
	if (post->author.did == fSelf.did) {
		menu.AddSeparatorItem();
		remove = new BMenuItem("Delete post", nullptr);
		menu.AddItem(remove);
	}
	BMenuItem* chosen = menu.Go(screen, false, true);
	std::string url = WebUrlOf(post->uri, post->author.handle);
	if (chosen == open)
		_OpenUrl(url);
	else if (chosen == copyLink)
		CopyToClipboard(url);
	else if (chosen == copyText)
		CopyToClipboard(post->text);
	else if (chosen != nullptr && chosen == remove)
		_DeletePost(post);
}


void
MainWindow::_DeletePost(const PostRef& post)
{
	BMessenger self(this);
	fWorker->Post([this, self, post]() {
		ApiError error;
		bool ok = fApi.DeleteRecord("app.bsky.feed.post", RkeyOf(post->uri),
			error);
		RunOnUi(self, [this, post, ok, error]() {
			if (!ok) {
				_ApiFailed(error);
				return;
			}
			auto strip = [&](const PageRef& page) {
				RowList& rows = page->rows;
				rows.erase(std::remove_if(rows.begin(), rows.end(),
					[&](const std::unique_ptr<Row>& row) {
						PostRow* postRow = dynamic_cast<PostRow*>(row.get());
						return postRow != nullptr
							&& postRow->fPost->uri == post->uri;
					}), rows.end());
			};
			for (auto& root : fRoots)
				strip(root.second);
			for (auto& page : fStack)
				strip(page);
			fFeed->RowsChanged(true);
		});
	});
}


void
MainWindow::_ToggleFollow(const std::string& did)
{
	PageRef page = _Current();
	if (!page || did.empty() || did == fSelf.did)
		return;
	std::vector<Author*> authors;
	for (auto& row : page->rows) {
		if (ActorRow* actor = dynamic_cast<ActorRow*>(row.get())) {
			if (actor->fAuthor.did == did)
				authors.push_back(&actor->fAuthor);
		} else if (ProfileHeaderRow* header
				= dynamic_cast<ProfileHeaderRow*>(row.get())) {
			if (header->fProfile.author.did == did)
				authors.push_back(&header->fProfile.author);
		}
	}
	if (authors.empty() || authors[0]->followingUri == "pending")
		return;
	std::string old = authors[0]->followingUri;
	for (Author* author : authors)
		author->followingUri = old.empty() ? "pending" : "";
	fFeed->Invalidate();

	BMessenger self(this);
	std::weak_ptr<Page> weak = page;
	fWorker->Post([this, self, weak, did, old]() {
		ApiError error;
		std::string uri;
		if (old.empty()) {
			Json record = Json::MakeObject();
			record.Set("$type", "app.bsky.graph.follow");
			record.Set("subject", did);
			record.Set("createdAt", NowIso());
			uri = fApi.CreateRecord("app.bsky.graph.follow", record, error);
		} else
			fApi.DeleteRecord("app.bsky.graph.follow", RkeyOf(old), error);
		RunOnUi(self, [this, weak, did, old, uri, error]() {
			PageRef page = weak.lock();
			if (!page)
				return;
			bool ok = error.Empty();
			std::string value = ok ? (old.empty() ? uri : "") : old;
			for (auto& row : page->rows) {
				if (ActorRow* actor = dynamic_cast<ActorRow*>(row.get())) {
					if (actor->fAuthor.did == did)
						actor->fAuthor.followingUri = value;
				} else if (ProfileHeaderRow* header
						= dynamic_cast<ProfileHeaderRow*>(row.get())) {
					if (header->fProfile.author.did == did) {
						header->fProfile.author.followingUri = value;
						if (ok)
							header->fProfile.followers += old.empty() ? 1 : -1;
					}
				}
			}
			if (!ok)
				_ApiFailed(error);
			fFeed->Invalidate();
		});
	});
}


void
MainWindow::_Compose(const PostRef& replyTo, const PostRef& quote)
{
	ComposeWindow* window = new ComposeWindow(this, fSelf, replyTo, quote);
	BMessenger self(this);
	BMessenger composer(window);
	window->onSubmit = [this, self, composer, replyTo, quote](
		const std::string& text) {
		fWorker->Post([this, self, composer, text, replyTo, quote]() {
			Json record = BuildPostRecord(fApi, text, replyTo, quote);
			ApiError error;
			std::string uri = fApi.CreateRecord("app.bsky.feed.post", record,
				error);
			bool ok = !uri.empty();
			RunOnUi(composer, [composer, ok, error]() {
				BLooper* looper;
				ComposeWindow* window = dynamic_cast<ComposeWindow*>(
					composer.Target(&looper));
				if (window != nullptr)
					window->Finished(ok, error.Text());
			});
			if (ok) {
				RunOnUi(self, [this, replyTo]() {
					PageRef page = _Current();
					if (!page)
						return;
					if ((replyTo && page->kind == PAGE_THREAD)
						|| (page->kind == PAGE_HOME && page->tab == 0)
						|| (page->kind == PAGE_PROFILE && page->arg == fSelf.did))
						_Load(page, false);
				});
			}
		});
	};
	window->Show();
}


void
MainWindow::_OpenUrl(const std::string& url)
{
	if (url.compare(0, 5, "feed:") == 0) {
		size_t newline = url.find('\n');
		PageRef page = std::make_shared<Page>();
		page->kind = PAGE_FEED;
		page->arg = url.substr(5, newline == std::string::npos
			? std::string::npos : newline - 5);
		page->title = newline == std::string::npos ? "Feed"
			: url.substr(newline + 1);
		_Push(page);
		return;
	}
	// bsky.app links stay in the app.
	static const std::string kProfile = "https://bsky.app/profile/";
	if (url.compare(0, kProfile.size(), kProfile) == 0) {
		std::string rest = url.substr(kProfile.size());
		size_t slash = rest.find('/');
		std::string actor = rest.substr(0, slash);
		if (slash == std::string::npos || slash == rest.size() - 1) {
			_OpenProfile(actor);
			return;
		}
		std::string tail = rest.substr(slash + 1);
		if (tail.compare(0, 5, "post/") == 0) {
			std::string rkey = tail.substr(5);
			size_t end = rkey.find_first_of("/?#");
			if (end != std::string::npos)
				rkey.resize(end);
			_OpenThread("at://" + actor + "/app.bsky.feed.post/" + rkey);
			return;
		}
	}
	if (url.compare(0, 4, "did:") == 0) {
		_OpenProfile(url);
		return;
	}
	const char* mime = url.compare(0, 7, "http://") == 0
		? "application/x-vnd.Be.URL.http" : "application/x-vnd.Be.URL.https";
	const char* argv[] = { url.c_str(), nullptr };
	be_roster->Launch(mime, 1, (char**)argv);
}


void
MainWindow::_SetSetting(const std::string& key)
{
	if (key == "signout") {
		_SignOut();
		return;
	}
	Settings& settings = Settings::Get();
	if (key.compare(0, 5, "mode:") == 0)
		settings.colorMode = atoi(key.c_str() + 5);
	else if (key.compare(0, 5, "dark:") == 0)
		settings.darkTheme = atoi(key.c_str() + 5);
	settings.Save();
	Theme::SetMode((ColorMode)settings.colorMode, (ThemeName)settings.darkTheme);
	PageRef page = _Current();
	if (page && page->kind == PAGE_SETTINGS)
		_BuildSettingsRows(page);
	_ApplyTheme();
}


// ---- messages ----------------------------------------------------------------------

void
MainWindow::DispatchMessage(BMessage* message, BHandler* handler)
{
	// The whole window scrolls the feed, as the page does in a browser.
	if (message->what == B_MOUSE_WHEEL_CHANGED && fSignedIn) {
		BView* view = dynamic_cast<BView*>(handler);
		if (view != fFeed && dynamic_cast<BTextView*>(view) == nullptr) {
			BWindow::DispatchMessage(message, fFeed);
			return;
		}
	}
	BWindow::DispatchMessage(message, handler);
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgRunOnUi:
			HandleRunOnUi(message);
			break;
		case kMsgPollUnread:
			_PollUnread();
			break;
		case kMsgNewPost:
			if (fSignedIn)
				_Compose(PostRef(), PostRef());
			break;
		case kMsgRefresh:
			if (fSignedIn)
				_Load(_Current(), false);
			break;
		case kMsgBack:
			_Back();
			break;
		case B_COLORS_UPDATED:
			if (Theme::Mode() == MODE_SYSTEM) {
				Theme::SetMode(MODE_SYSTEM, Theme::DarkTheme());
				_ApplyTheme();
			}
			break;
		default:
			BWindow::MessageReceived(message);
	}
}
