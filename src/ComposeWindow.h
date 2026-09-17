#ifndef RBLUESKY_COMPOSE_WINDOW_H
#define RBLUESKY_COMPOSE_WINDOW_H

#include "Model.h"

#include <Window.h>

#include <functional>
#include <string>

class ComposeView;

// The post composer dialog (view/shell/Composer.web.tsx): Cancel / Post,
// the post being replied to, avatar + text, the 300 character counter.
class ComposeWindow : public BWindow {
public:
						ComposeWindow(BWindow* parent, const Author& self,
							PostRef replyTo, PostRef quote);

	// Called with the text; the callback must eventually call Finished().
	std::function<void(const std::string& text)> onSubmit;

	void				Finished(bool ok, const std::string& error);

	virtual void		MessageReceived(BMessage* message);
	virtual bool		QuitRequested();

private:
	ComposeView*		fView;
};

// Grapheme count as the web client shows it (code points, with ZWJ
// sequences and variation selectors folded in).
int GraphemeLength(const std::string& text);

#endif
