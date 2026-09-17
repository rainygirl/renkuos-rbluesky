#ifndef RBLUESKY_MAIN_WINDOW_H
#define RBLUESKY_MAIN_WINDOW_H

#include "Api.h"
#include "FeedView.h"
#include "Loaders.h"
#include "ShellViews.h"

#include <Window.h>

#include <map>
#include <memory>
#include <vector>

class BMessageRunner;
class BScrollBar;
class LoginView;
class Worker;

class MainWindow : public BWindow {
public:
						MainWindow(BRect frame);
	virtual				~MainWindow();

	virtual void		MessageReceived(BMessage* message);
	virtual void		DispatchMessage(BMessage* message, BHandler* handler);
	virtual void		FrameResized(float width, float height);
	virtual bool		QuitRequested();

private:
	void				_LayoutViews();
	void				_ApplyTheme();

	void				_ShowLogin(const std::string& error = "");
	void				_Login(const std::string& service,
							const std::string& identifier,
							const std::string& password,
							const std::string& code);
	void				_Bootstrap();
	void				_SignOut(const std::string& error = "");

	PageRef				_Root(NavItem item, int tab = 0);
	void				_Navigate(NavItem item);
	void				_Push(const PageRef& page);
	void				_Back();
	void				_Show(const PageRef& page);
	PageRef				_Current() const;
	void				_OpenProfile(const std::string& actor);
	void				_OpenThread(const std::string& uri);
	void				_OpenSearch(const std::string& query);

	void				_Load(const PageRef& page, bool append);
	void				_FinishLoad(const PageRef& page, int generation,
							bool append, LoadResult& result);
	void				_UpdateHomeTabs();

	void				_HandleAction(const Action& action, BPoint screen);
	void				_ToggleLike(const PostRef& post);
	void				_ToggleRepost(const PostRef& post, BPoint screen);
	void				_ShowPostMenu(const PostRef& post, BPoint screen);
	void				_ToggleFollow(const std::string& did);
	void				_Compose(const PostRef& replyTo, const PostRef& quote);
	void				_DeletePost(const PostRef& post);
	void				_OpenUrl(const std::string& url);
	void				_SetSetting(const std::string& key);
	void				_BuildSettingsRows(const PageRef& page);
	void				_PollUnread();
	void				_ApiFailed(const ApiError& error);

	Api					fApi;
	Worker*				fWorker;

	BView*				fBackground;
	LeftNavView*		fLeftNav;
	HeaderView*			fHeader;
	FeedView*			fFeed;
	BScrollBar*			fScrollBar;
	RightNavView*		fRightNav;
	LoginView*			fLogin;

	std::map<int, PageRef> fRoots;
	std::vector<PageRef> fStack;
	NavItem				fNav;
	Author				fSelf;
	std::vector<FeedInfo> fFeeds;
	int					fHomeTab;
	BMessageRunner*		fUnreadRunner;
	bool				fSignedIn;
	float				fCenterLeft;
	float				fCenterWidth;
};

#endif
