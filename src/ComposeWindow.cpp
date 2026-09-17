#include "ComposeWindow.h"

#include "Icons.h"
#include "ImageCache.h"
#include "RichText.h"
#include "SvgPath.h"
#include "Theme.h"
#include "Widgets.h"
#include "Worker.h"

#include <Cursor.h>
#include <Screen.h>
#include <TextView.h>

#include <algorithm>
#include <cmath>

static const int kMaxGraphemes = 300;
static const uint32 kMsgTextChanged = 'txch';

namespace {

float P(float css) { return Theme::Px(css); }

float LineHeight(float cssSize, float leading)
{
	return ceil(cssSize * leading * Theme::S());
}

} // namespace


int
GraphemeLength(const std::string& text)
{
	int count = 0;
	bool joinNext = false;
	for (size_t i = 0; i < text.size();) {
		unsigned char c = text[i];
		size_t len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2
			: (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
		unsigned long cp = c;
		if (len > 1 && i + len <= text.size()) {
			cp = c & (0xFF >> (len + 1));
			for (size_t k = 1; k < len; k++)
				cp = (cp << 6) | (text[i + k] & 0x3F);
		}
		i += len;
		bool combining = (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0x200D
			|| (cp >= 0x1F3FB && cp <= 0x1F3FF) || (cp >= 0x0300 && cp <= 0x036F)
			|| (cp >= 0xE0020 && cp <= 0xE007F);
		if (cp == 0x200D) {
			joinNext = true;
			continue;
		}
		if (combining || joinNext) {
			joinNext = false;
			continue;
		}
		count++;
	}
	return count;
}


class ComposeView : public BView {
public:
	ComposeView(const Author& self, PostRef replyTo, PostRef quote)
		:
		BView(BRect(0, 0, 10, 10), "compose", B_FOLLOW_ALL,
			B_WILL_DRAW | B_FRAME_EVENTS),
		fSelf(self),
		fReplyTo(replyTo),
		fQuote(quote),
		fBusy(false),
		fHover(0)
	{
		SetViewColor(B_TRANSPARENT_COLOR);
		fText = new InputField("text", replyTo ? "Write your reply"
			: "What's up?", nullptr, nullptr, false, true);
		fText->SetBorderless(true);
		fText->SetFontSize(kTextXl);
		fText->SetModificationMessage(new BMessage(kMsgTextChanged));
		AddChild(fText);
		if (replyTo)
			fReplyText.SetText(replyTo->text);
		if (quote)
			fQuoteText.SetText(quote->text);
	}

	void AttachedToWindow() override
	{
		BView::AttachedToWindow();
		fText->SetTarget(BMessenger(this));
		_Layout();
		fText->MakeFocus(true);
	}

	float PreferredHeight()
	{
		return _ContentTop() + P(150) + _QuoteHeight() + P(52);
	}

	std::string Text() const { return fText->Text(); }

	void SetBusy(bool busy, const std::string& error)
	{
		fBusy = busy;
		fError = error;
		fText->TextView()->MakeEditable(!busy);
		Invalidate();
	}

	void FrameResized(float width, float height) override
	{
		BView::FrameResized(width, height);
		_Layout();
		Invalidate();
	}

	void Draw(BRect updateRect) override
	{
		std::lock_guard<std::recursive_mutex> lock(ImageCache::Get().DrawLock());
		BRect bounds = Bounds();
		SetHighColor(Theme::Bg());
		FillRect(updateRect);
		SetHighColor(Theme::Border());
		StrokeRect(bounds);
		SetDrawingMode(B_OP_OVER);

		// Top bar.
		BRect cancel = _CancelFrame();
		BFont button = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
		if (fHover == 1) {
			SetHighColor(Theme::Hover());
			FillRoundRect(cancel, cancel.Height() / 2, cancel.Height() / 2);
		}
		SetFont(&button);
		SetHighColor(Theme::Link());
		DrawString("Cancel", BPoint(cancel.left + P(12),
			BaselineIn(button, cancel.top, cancel.Height())));

		int length = GraphemeLength(fText->Text());
		bool canPost = !fBusy && (length > 0 || fQuote) && length <= kMaxGraphemes;
		BRect post = _PostFrame();
		if (canPost)
			DrawPillButton(this, post, _PostLabel(), BUTTON_PRIMARY, kTextMd,
				fHover == 2);
		else {
			SetHighColor(Theme::P().dark ? Theme::C(C100)
				: make_color(0xA8, 0xCC, 0xFF));
			FillRoundRect(post, post.Height() / 2, post.Height() / 2);
			SetHighColor(255, 255, 255);
			SetFont(&button);
			float w = button.StringWidth(_PostLabel().c_str());
			DrawString(_PostLabel().c_str(), BPoint(floor(post.left
				+ (post.Width() - w) / 2), BaselineIn(button, post.top,
				post.Height())));
		}

		// Reply context.
		if (fReplyTo) {
			float top = P(52);
			BRect avatar(P(16), top + P(8), P(16) + P(42) - 1, top + P(8) + P(42) - 1);
			DrawAvatar(this, fReplyTo->author.avatar, avatar, BMessenger(this));
			BFont bold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
			SetFont(&bold);
			SetHighColor(Theme::Text());
			float x = avatar.right + 1 + P(12);
			float lineH = LineHeight(kTextMd, 1.3f);
			DrawTruncated(this, fReplyTo->author.Name(), BPoint(x,
				BaselineIn(bold, top + P(8), lineH)), bounds.right - x - P(16));
			fReplyText.Draw(this, BPoint(x, top + P(8) + lineH), Theme::C(C900),
				Theme::C(C900));
			SetHighColor(Theme::Border());
			StrokeLine(BPoint(0, _ContentTop() - P(8)),
				BPoint(bounds.right, _ContentTop() - P(8)));
		}

		// Author avatar beside the text.
		float top = _ContentTop();
		DrawAvatar(this, fSelf.avatar, BRect(P(16), top, P(16) + P(42) - 1,
			top + P(42) - 1), BMessenger(this));

		// Quote preview.
		if (fQuote) {
			BRect box = _QuoteFrame();
			float pad = P(12);
			SetHighColor(Theme::C(C100));
			StrokeRoundRect(box, P(12), P(12));
			BFont bold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
			float lineH = LineHeight(kTextMd, 1.15f);
			float avatarSize = P(16);
			DrawAvatar(this, fQuote->author.avatar, BRect(box.left + pad,
				box.top + pad, box.left + pad + avatarSize - 1,
				box.top + pad + avatarSize - 1), BMessenger(this));
			SetFont(&bold);
			SetHighColor(Theme::Text());
			DrawTruncated(this, fQuote->author.Name(), BPoint(box.left + pad
				+ avatarSize + P(4), BaselineIn(bold, box.top + pad, lineH)),
				box.Width() - pad * 2 - avatarSize);
			fQuoteText.Draw(this, BPoint(box.left + pad, box.top + pad + lineH
				+ P(4)), Theme::Text(), Theme::Link());
		}

		// Bottom bar: image button (not wired), error, character counter.
		float barTop = bounds.bottom - P(52) + 1;
		SetHighColor(Theme::Border());
		StrokeLine(BPoint(0, barTop), BPoint(bounds.right, barTop));
		float icon = P(24);
		DrawIcon(this, kIconImage, BPoint(P(16), floor(barTop
			+ (P(52) - icon) / 2)), icon, Theme::C(C300));

		BFont regular = Theme::Font(kTextMd);
		if (!fError.empty()) {
			SetFont(&regular);
			SetHighColor(Theme::P().negative500);
			DrawTruncated(this, fError, BPoint(P(16) + icon + P(16),
				BaselineIn(regular, barTop, P(52))), bounds.Width() - P(200));
		} else if (fBusy) {
			SetFont(&regular);
			SetHighColor(Theme::TextMedium());
			DrawString("Posting\xe2\x80\xa6", BPoint(P(16) + icon + P(16),
				BaselineIn(regular, barTop, P(52))));
		}

		int remaining = kMaxGraphemes - length;
		char count[16];
		snprintf(count, sizeof(count), "%d", remaining);
		float ring = P(20);
		BPoint center(bounds.right - P(16) - ring / 2,
			floor(barTop + P(52) / 2));
		SetFont(&regular);
		SetHighColor(remaining < 0 ? Theme::P().negative500 : Theme::TextMedium());
		DrawString(count, BPoint(center.x - ring / 2 - P(8)
			- regular.StringWidth(count), BaselineIn(regular, barTop, P(52))));
		SetPenSize(P(3));
		SetHighColor(Theme::C(C100));
		StrokeEllipse(center, ring / 2 - P(1.5f), ring / 2 - P(1.5f));
		float progress = std::min(1.0f, (float)length / kMaxGraphemes);
		if (progress > 0) {
			SetHighColor(remaining < 0 ? Theme::P().negative500 : Theme::Primary());
			StrokeArc(center, ring / 2 - P(1.5f), ring / 2 - P(1.5f), 90,
				-360 * progress);
		}
		SetPenSize(1);
	}

	void MouseMoved(BPoint where, uint32 transit, const BMessage* drag) override
	{
		int hover = 0;
		if (transit != B_EXITED_VIEW && transit != B_OUTSIDE_VIEW) {
			if (_CancelFrame().Contains(where))
				hover = 1;
			else if (_PostFrame().Contains(where))
				hover = 2;
		}
		if (hover != fHover) {
			fHover = hover;
			Invalidate(BRect(0, 0, Bounds().right, P(52)));
		}
		static BCursor sLink(B_CURSOR_ID_FOLLOW_LINK);
		SetViewCursor(hover != 0 ? &sLink : B_CURSOR_SYSTEM_DEFAULT);
	}

	void MouseDown(BPoint where) override
	{
		if (_CancelFrame().Contains(where))
			Window()->PostMessage(B_QUIT_REQUESTED);
		else if (_PostFrame().Contains(where))
			Window()->PostMessage('post');
	}

	void MessageReceived(BMessage* message) override
	{
		switch (message->what) {
			case kMsgTextChanged:
				Invalidate(BRect(0, 0, Bounds().right, P(52)));
				Invalidate(BRect(0, Bounds().bottom - P(52), Bounds().right,
					Bounds().bottom));
				break;
			case kMsgImageReady:
				Invalidate();
				break;
			default:
				BView::MessageReceived(message);
		}
	}

	bool CanPost()
	{
		int length = GraphemeLength(fText->Text());
		return !fBusy && (length > 0 || fQuote) && length <= kMaxGraphemes;
	}

private:
	std::string _PostLabel() const { return fReplyTo ? "Reply" : "Post"; }

	BRect _CancelFrame() const
	{
		BFont font = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
		float w = font.StringWidth("Cancel") + P(24);
		return BRect(P(8), P(10), P(8) + w - 1, P(10) + P(33) - 1);
	}

	BRect _PostFrame() const
	{
		float w = PillButtonWidth(_PostLabel(), kTextMd, P(16));
		return BRect(Bounds().right - P(12) - w + 1, P(10), Bounds().right - P(12),
			P(10) + P(33) - 1);
	}

	float _ContentTop()
	{
		float top = P(52) + P(8);
		if (fReplyTo) {
			float width = Theme::Px(600) - P(16) - P(42) - P(12) - P(16);
			float h = fReplyText.Layout(Theme::Font(kTextMd), width,
				LineHeight(kTextMd, 1.3f), 6);
			top += std::max(P(42), LineHeight(kTextMd, 1.3f) + h) + P(8 + 16);
		}
		return top;
	}

	float _QuoteHeight()
	{
		if (!fQuote)
			return 0;
		float width = Theme::Px(600) - P(16) - P(42) - P(12) - P(16) - P(24);
		return P(12) * 2 + LineHeight(kTextMd, 1.15f) + P(4)
			+ fQuoteText.Layout(Theme::Font(kTextMd), width,
				LineHeight(kTextMd, 1.3f), 4) + P(16);
	}

	BRect _QuoteFrame()
	{
		float h = _QuoteHeight() - P(16);
		float bottom = Bounds().bottom - P(52) - P(12);
		float left = P(16) + P(42) + P(12);
		return BRect(left, bottom - h, Bounds().right - P(16), bottom);
	}

	void _Layout()
	{
		float top = _ContentTop();
		float left = P(16) + P(42) + P(12);
		float bottom = Bounds().bottom - P(52) - P(8) - _QuoteHeight();
		fText->MoveTo(left, top + P(8));
		fText->ResizeTo(Bounds().right - P(16) - left, std::max(P(40),
			bottom - top - P(8)));
	}

	Author		fSelf;
	PostRef		fReplyTo;
	PostRef		fQuote;
	InputField*	fText;
	RichText	fReplyText;
	RichText	fQuoteText;
	bool		fBusy;
	int			fHover;
	std::string	fError;
};


ComposeWindow::ComposeWindow(BWindow* parent, const Author& self,
	PostRef replyTo, PostRef quote)
	:
	BWindow(BRect(0, 0, 10, 10), replyTo ? "Reply" : "New Post",
		B_NO_BORDER_WINDOW_LOOK, B_MODAL_SUBSET_WINDOW_FEEL,
		B_ASYNCHRONOUS_CONTROLS | B_NOT_RESIZABLE)
{
	AddToSubset(parent);
	fView = new ComposeView(self, replyTo, quote);
	float width = Theme::Px(600);
	float height = std::min(fView->PreferredHeight(),
		BScreen(parent).Frame().Height() - Theme::Px(80));
	ResizeTo(width, height);
	fView->ResizeTo(width, height);
	AddChild(fView);

	BRect parentFrame = parent->Frame();
	MoveTo(floor(parentFrame.left + (parentFrame.Width() - width) / 2),
		parentFrame.top + std::min(Theme::Px(64), parentFrame.Height() / 10));
}


void
ComposeWindow::Finished(bool ok, const std::string& error)
{
	if (ok) {
		Quit();
		return;
	}
	fView->SetBusy(false, error);
}


void
ComposeWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case 'post':
			if (fView->CanPost() && onSubmit) {
				fView->SetBusy(true, "");
				onSubmit(fView->Text());
			}
			break;
		case kMsgRunOnUi:
			HandleRunOnUi(message);
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


bool
ComposeWindow::QuitRequested()
{
	return true;
}
