#include "Widgets.h"

#include "ImageCache.h"
#include "Icons.h"
#include "SvgPath.h"

#include <Bitmap.h>
#include <Looper.h>
#include <Messenger.h>
#include <TextView.h>
#include <Window.h>

#include <cmath>


void
DrawAvatar(BView* view, const std::string& url, BRect frame,
	const BMessenger& listener)
{
	int size = (int)roundf(frame.Width()) + 1;
	BBitmap* bitmap = url.empty() ? nullptr : ImageCache::Get().Lookup(url,
		size, size, 0, true, listener);
	if (bitmap != nullptr) {
		view->PushState();
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		view->DrawBitmap(bitmap, frame.LeftTop());
		view->PopState();
		return;
	}
	view->PushState();
	if (url.empty()) {
		// DefaultAvatar: #0070FF disc with a white person.
		view->SetHighColor(0x00, 0x70, 0xFF);
		view->FillEllipse(frame);
		float inset = frame.Width() * 0.2f;
		DrawIcon(view, kIconPersonFilled,
			BPoint(frame.left + inset, frame.top + inset * 1.1f),
			frame.Width() - inset * 2, make_color(255, 255, 255));
	} else {
		view->SetHighColor(Theme::C(C100));
		view->FillEllipse(frame);
	}
	view->PopState();
}


void
DrawImage(BView* view, const std::string& url, BRect frame, float radius,
	const BMessenger& listener)
{
	int width = (int)roundf(frame.Width()) + 1;
	int height = (int)roundf(frame.Height()) + 1;
	BBitmap* bitmap = ImageCache::Get().Lookup(url, width, height, radius,
		false, listener);
	view->PushState();
	if (bitmap != nullptr) {
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		view->DrawBitmap(bitmap, frame.LeftTop());
	} else {
		view->SetHighColor(Theme::C(C25));
		view->FillRoundRect(frame, fabs(radius), fabs(radius));
	}
	view->PopState();
}


std::string
Truncate(const BFont& font, const std::string& text, float maxWidth)
{
	if (font.StringWidth(text.c_str()) <= maxWidth)
		return text;
	BString truncated(text.c_str());
	font.TruncateString(&truncated, B_TRUNCATE_END, maxWidth);
	return truncated.String();
}


float
DrawTruncated(BView* view, const std::string& text, BPoint baseline,
	float maxWidth)
{
	BFont font;
	view->GetFont(&font);
	std::string shown = Truncate(font, text, maxWidth);
	view->DrawString(shown.c_str(), baseline);
	return font.StringWidth(shown.c_str());
}


float
BaselineIn(const BFont& font, float top, float height)
{
	font_height fh;
	font.GetHeight(&fh);
	return floor(top + (height - (fh.ascent + fh.descent)) / 2 + fh.ascent + 0.5f);
}


float
PillButtonWidth(const std::string& label, float textSize, float padX,
	const char* icon)
{
	BFont font = Theme::Font(textSize, WEIGHT_SEMIBOLD);
	float width = font.StringWidth(label.c_str()) + padX * 2;
	if (icon != nullptr)
		width += Theme::Px(16 + 6);
	return ceil(width);
}


BRect
DrawPillButton(BView* view, BRect frame, const std::string& label,
	ButtonStyle style, float textSize, bool hover, const char* icon)
{
	const Palette& p = Theme::P();
	rgb_color fill, text;
	switch (style) {
		case BUTTON_PRIMARY:
			fill = hover ? p.primary600 : p.primary500;
			text = make_color(255, 255, 255);
			break;
		case BUTTON_SECONDARY:
			fill = hover ? Theme::C(C100) : Theme::C(C50);
			text = Theme::C(C700);
			if (p.dark) {
				fill = hover ? Theme::C(C100) : Theme::C(C50);
				text = Theme::C(C1000);
			}
			break;
		default:
			fill = hover ? Theme::C(C25) : Theme::Bg();
			text = Theme::C(C700);
			break;
	}
	view->PushState();
	view->SetHighColor(fill);
	float r = frame.Height() / 2;
	view->FillRoundRect(frame, r, r);
	if (style == BUTTON_OUTLINE) {
		view->SetHighColor(Theme::C(C100));
		view->StrokeRoundRect(frame, r, r);
	}
	BFont font = Theme::Font(textSize, WEIGHT_SEMIBOLD);
	view->SetFont(&font);
	view->SetHighColor(text);
	view->SetLowColor(fill);
	view->SetDrawingMode(B_OP_OVER);
	float labelWidth = font.StringWidth(label.c_str());
	float iconSize = Theme::Px(16);
	float contentWidth = labelWidth + (icon != nullptr ? iconSize + Theme::Px(6) : 0);
	float x = floor(frame.left + (frame.Width() - contentWidth) / 2);
	if (icon != nullptr) {
		DrawIcon(view, icon, BPoint(x, floor(frame.top
			+ (frame.Height() - iconSize) / 2)), iconSize, text);
		x += iconSize + Theme::Px(6);
	}
	view->DrawString(label.c_str(),
		BPoint(x, BaselineIn(font, frame.top, frame.Height())));
	view->PopState();
	return frame;
}


// ---- InputField ------------------------------------------------------------

static const uint32 kMsgInputFocus = 'infc';

class InputTextView : public BTextView {
public:
	InputTextView(InputField* owner, bool multiline)
		:
		BTextView("text"),
		fOwner(owner),
		fMultiline(multiline)
	{
		// Tab moves between B_NAVIGABLE views; the text view itself has to be
		// one, or focus jumps past the field and typing goes nowhere.
		SetFlags(Flags() | B_NAVIGABLE);
	}

	virtual void KeyDown(const char* bytes, int32 count)
	{
		if (!fMultiline && count == 1 && bytes[0] == B_ENTER) {
			fOwner->_Enter();
			return;
		}
		if (count == 1 && bytes[0] == B_TAB) {
			// Let the window move focus instead of inserting a tab.
			BView::KeyDown(bytes, count);
			return;
		}
		BTextView::KeyDown(bytes, count);
	}

	virtual void MakeFocus(bool focus)
	{
		BTextView::MakeFocus(focus);
		fOwner->Invalidate();
	}

	virtual void Draw(BRect updateRect)
	{
		BTextView::Draw(updateRect);
		if (TextLength() != 0 || fOwner->fPlaceholder.empty())
			return;
		// The placeholder sits where the first line of text would start.
		BFont font = Theme::Font(fOwner->fFontSize);
		SetFont(&font);
		SetHighColor(Theme::C(C500));
		SetDrawingMode(B_OP_OVER);
		font_height fh;
		font.GetHeight(&fh);
		BRect textRect = TextRect();
		DrawString(fOwner->fPlaceholder.c_str(),
			BPoint(textRect.left, textRect.top + ceil(fh.ascent)));
		SetDrawingMode(B_OP_COPY);
		SetHighColor(Theme::Text());
	}

	virtual void InsertText(const char* text, int32 length, int32 offset,
		const text_run_array* runs)
	{
		BTextView::InsertText(text, length, offset, runs);
		fOwner->_Changed();
	}

	virtual void DeleteText(int32 fromOffset, int32 toOffset)
	{
		BTextView::DeleteText(fromOffset, toOffset);
		fOwner->_Changed();
	}

private:
	InputField*	fOwner;
	bool		fMultiline;
};


InputField::InputField(const char* name, const char* placeholder,
	const char* icon, BMessage* enterMessage, bool password, bool multiline)
	:
	BView(BRect(0, 0, 100, 40), name, B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fPlaceholder(placeholder != nullptr ? placeholder : ""),
	fIcon(icon),
	fEnterMessage(enterMessage),
	fModificationMessage(nullptr),
	fMultiline(multiline),
	fPill(false),
	fBorderless(false),
	fFontSize(kTextMd)
{
	fTextView = new InputTextView(this, multiline);
	fTextView->HideTyping(password);
	fTextView->SetWordWrap(multiline);
	fTextView->SetStylable(false);
	AddChild(fTextView);
	ApplyTheme();
}


void
InputField::SetModificationMessage(BMessage* message)
{
	delete fModificationMessage;
	fModificationMessage = message;
}


void
InputField::AttachedToWindow()
{
	BView::AttachedToWindow();
	if (!fTarget.IsValid())
		fTarget = BMessenger(Window());
	_Layout();
}


void
InputField::SetFontSize(float cssSize)
{
	fFontSize = cssSize;
	ApplyTheme();
}


void
InputField::ApplyTheme()
{
	SetViewColor(B_TRANSPARENT_COLOR);
	rgb_color fill = fBorderless ? Theme::Bg() : Theme::C(C25);
	SetLowColor(fill);
	fTextView->SetViewColor(fill);
	fTextView->SetLowColor(fill);
	BFont font = Theme::Font(fFontSize);
	rgb_color text = Theme::Text();
	fTextView->SetFontAndColor(&font, B_FONT_ALL, &text);
	Invalidate();
	fTextView->Invalidate();
}


void
InputField::_Layout()
{
	BRect bounds = Bounds();
	float padX = fBorderless ? 0 : Theme::Px(fPill ? 16 : 14);
	float left = padX;
	if (fIcon != nullptr)
		left += Theme::Px(20 + 8);
	font_height fh;
	Theme::Font(fFontSize).GetHeight(&fh);
	float lineHeight = ceil(fh.ascent + fh.descent + fh.leading);
	BRect frame;
	if (fMultiline) {
		frame = BRect(left, fBorderless ? 0 : Theme::Px(10),
			bounds.right - padX, bounds.bottom - (fBorderless ? 0 : Theme::Px(10)));
	} else {
		float top = floor((bounds.Height() - lineHeight) / 2);
		frame = BRect(left, top, bounds.right - padX, top + lineHeight);
	}
	fTextView->MoveTo(frame.LeftTop());
	fTextView->ResizeTo(frame.Width(), frame.Height());
	BRect textRect = fTextView->Bounds();
	fTextView->SetTextRect(textRect);
}


void
InputField::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	_Layout();
	Invalidate();
}


void
InputField::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	bool focused = fTextView->IsFocus();
	if (!fBorderless) {
		SetHighColor(Theme::Bg());
		FillRect(bounds);
		float radius = fPill ? bounds.Height() / 2 : Theme::Px(8);
		SetHighColor(Theme::C(C25));
		FillRoundRect(bounds, radius, radius);
		SetHighColor(focused ? Theme::Primary() : Theme::C(C50));
		SetPenSize(focused ? 2 : 1);
		BRect border = bounds;
		if (focused)
			border.InsetBy(0.5f, 0.5f);
		StrokeRoundRect(border, radius, radius);
		SetPenSize(1);
	} else {
		SetHighColor(Theme::Bg());
		FillRect(bounds);
	}

	if (fIcon != nullptr) {
		float size = Theme::Px(20);
		float x = fBorderless ? 0 : Theme::Px(fPill ? 16 : 14);
		DrawIcon(this, fIcon, BPoint(x, floor((bounds.Height() - size) / 2)),
			size, focused ? Theme::Primary() : Theme::C(C500));
	}

}


void
InputField::MouseDown(BPoint where)
{
	fTextView->MakeFocus(true);
}


void
InputField::MessageReceived(BMessage* message)
{
	BView::MessageReceived(message);
}


const char*
InputField::Text() const
{
	return fTextView->Text();
}


void
InputField::SetText(const char* text)
{
	fTextView->SetText(text);
	Invalidate();
}


void
InputField::MakeFocus(bool focus)
{
	fTextView->MakeFocus(focus);
}


void
InputField::_Enter()
{
	if (fEnterMessage != nullptr) {
		BMessage copy(*fEnterMessage);
		fTarget.SendMessage(&copy);
	}
}


void
InputField::_Changed()
{
	Invalidate();
	fTextView->Invalidate();
	if (fModificationMessage != nullptr) {
		BMessage copy(*fModificationMessage);
		fTarget.SendMessage(&copy);
	}
}
