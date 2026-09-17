#include "LoginView.h"

#include "Icons.h"
#include "SvgPath.h"
#include "Theme.h"

#include <Cursor.h>
#include <Shape.h>

#include <algorithm>
#include <cmath>

static const uint32 kMsgLoginSubmit = 'lgin';

namespace {

float P(float css) { return Theme::Px(css); }

float LineHeight(float cssSize, float leading)
{
	return ceil(cssSize * leading * Theme::S());
}

enum { HOVER_NONE, HOVER_PROVIDER, HOVER_NEXT };

}


LoginView::LoginView()
	:
	BView(BRect(0, 0, 10, 10), "login", B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fEditingService(false),
	fTwoFactor(false),
	fBusy(false),
	fHover(HOVER_NONE),
	fProviderTop(0),
	fAccountLabelTop(0),
	fErrorTop(0),
	fButtonsTop(0)
{
	SetViewColor(B_TRANSPARENT_COLOR);
	fService = new InputField("service", "https://bsky.social", kIconGlobe,
		new BMessage(kMsgLoginSubmit));
	fService->SetText("https://bsky.social");
	fService->Hide();
	fIdentifier = new InputField("identifier", "Username or email address",
		kIconAt, new BMessage(kMsgLoginSubmit));
	fPassword = new InputField("password", "Password", kIconLock,
		new BMessage(kMsgLoginSubmit), true);
	fCode = new InputField("code", "Confirmation code", kIconTicket,
		new BMessage(kMsgLoginSubmit));
	fCode->Hide();
	AddChild(fService);
	AddChild(fIdentifier);
	AddChild(fPassword);
	AddChild(fCode);
}


void
LoginView::AttachedToWindow()
{
	BView::AttachedToWindow();
	BMessenger self(this);
	fService->SetTarget(self);
	fIdentifier->SetTarget(self);
	fPassword->SetTarget(self);
	fCode->SetTarget(self);
	_Layout();
}


void
LoginView::ApplyTheme()
{
	fService->ApplyTheme();
	fIdentifier->ApplyTheme();
	fPassword->ApplyTheme();
	fCode->ApplyTheme();
	Invalidate();
}


void
LoginView::FocusFirst()
{
	fIdentifier->MakeFocus(true);
}


void
LoginView::SetBusy(bool busy)
{
	fBusy = busy;
	Invalidate();
}


void
LoginView::SetError(const std::string& error)
{
	fError = error;
	_Layout();
	Invalidate();
}


void
LoginView::ShowTwoFactor()
{
	fTwoFactor = true;
	if (fCode->IsHidden())
		fCode->Show();
	_Layout();
	fCode->MakeFocus(true);
	Invalidate();
}


BRect
LoginView::_Column() const
{
	float width = std::min(P(400), Bounds().Width() - P(32));
	float left = floor((Bounds().Width() - width) / 2);
	return BRect(left, 0, left + width - 1, Bounds().bottom);
}


void
LoginView::_Layout()
{
	BRect column = _Column();
	float fieldH = P(44);
	// Logo, title and subtitle take the top of the column.
	float y = std::max(P(32), floor(Bounds().Height() * 0.12f));
	y += P(48) + P(24) + LineHeight(kText3xl, 1.15f) + P(8)
		+ LineHeight(kTextMd, 1.3f) + P(32);

	fProviderTop = y;
	y += LineHeight(kTextSm, 1.3f) + P(4);
	fProviderFrame = BRect(column.left, y, column.right, y + fieldH - 1);
	if (fEditingService) {
		fService->MoveTo(fProviderFrame.LeftTop());
		fService->ResizeTo(fProviderFrame.Width(), fieldH - 1);
	}
	y += fieldH + P(20);

	fAccountLabelTop = y;
	y += LineHeight(kTextSm, 1.3f) + P(4);
	fIdentifier->MoveTo(column.left, y);
	fIdentifier->ResizeTo(column.Width(), fieldH - 1);
	y += fieldH + P(8);
	fPassword->MoveTo(column.left, y);
	fPassword->ResizeTo(column.Width(), fieldH - 1);
	y += fieldH;
	if (fTwoFactor) {
		y += P(20) + LineHeight(kTextSm, 1.3f) + P(4);
		fCode->MoveTo(column.left, y);
		fCode->ResizeTo(column.Width(), fieldH - 1);
		y += fieldH;
	}
	y += P(20);
	fErrorTop = y;
	if (!fError.empty())
		y += P(12) * 2 + LineHeight(kTextMd, 1.3f) + P(20);
	fButtonsTop = y;
	float nextW = PillButtonWidth("Next", kTextMd, P(20));
	fNextFrame = BRect(column.right - nextW + 1, y, column.right, y + P(40) - 1);
}


void
LoginView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	_Layout();
	Invalidate();
}


void
LoginView::Draw(BRect updateRect)
{
	SetHighColor(Theme::Bg());
	FillRect(updateRect);
	SetDrawingMode(B_OP_OVER);
	BRect column = _Column();

	float y = std::max(P(32), floor(Bounds().Height() * 0.12f));
	float logoH = P(48);
	float logoW = floor(logoH * 61 / 54);
	BShape* logo = SvgPathToShape(kLogomark, 61, 54,
		BPoint(column.left, y), logoW, logoH);
	SetHighColor(Theme::Primary());
	MovePenTo(B_ORIGIN);
	FillShape(logo);
	delete logo;
	y += logoH + P(24);

	BFont title = Theme::Font(kText3xl, WEIGHT_BOLD);
	SetFont(&title);
	SetHighColor(Theme::Text());
	float titleH = LineHeight(kText3xl, 1.15f);
	DrawString("Sign in", BPoint(column.left, BaselineIn(title, y, titleH)));
	y += titleH + P(8);
	BFont regular = Theme::Font(kTextMd);
	SetFont(&regular);
	SetHighColor(Theme::TextMedium());
	float lineH = LineHeight(kTextMd, 1.3f);
	DrawString("Enter your username and password",
		BPoint(column.left, BaselineIn(regular, y, lineH)));

	BFont label = Theme::Font(kTextSm, WEIGHT_SEMIBOLD);
	float labelH = LineHeight(kTextSm, 1.3f);
	SetFont(&label);
	SetHighColor(Theme::TextMedium());
	DrawString("Hosting provider", BPoint(column.left,
		BaselineIn(label, fProviderTop, labelH)));
	DrawString("Account", BPoint(column.left,
		BaselineIn(label, fAccountLabelTop, labelH)));
	if (fTwoFactor) {
		DrawString("2FA Confirmation", BPoint(column.left,
			BaselineIn(label, fCode->Frame().top - P(4) - labelH, labelH)));
	}

	if (!fEditingService) {
		// The provider button: globe, "Bluesky Social", pencil.
		BRect frame = fProviderFrame;
		float radius = P(8);
		SetHighColor(fHover == HOVER_PROVIDER ? Theme::C(C50) : Theme::C(C25));
		FillRoundRect(frame, radius, radius);
		SetHighColor(Theme::C(C50));
		StrokeRoundRect(frame, radius, radius);
		float icon = P(20);
		DrawIcon(this, kIconGlobe, BPoint(frame.left + P(14),
			floor(frame.top + (frame.Height() - icon) / 2)), icon, Theme::C(C500));
		std::string service = fService->Text();
		std::string name = service == "https://bsky.social"
			|| service.empty() ? "Bluesky Social" : service;
		SetFont(&regular);
		SetHighColor(Theme::Text());
		DrawTruncated(this, name, BPoint(frame.left + P(14) + icon + P(8),
			BaselineIn(regular, frame.top, frame.Height())),
			frame.Width() - P(14) * 2 - icon * 2 - P(16));
		float pencil = P(16);
		DrawIcon(this, kIconPencil, BPoint(frame.right - P(14) - pencil,
			floor(frame.top + (frame.Height() - pencil) / 2)), pencil,
			Theme::C(C500));
	}

	if (!fError.empty()) {
		BRect box(column.left, fErrorTop, column.right,
			fErrorTop + P(12) * 2 + lineH - 1);
		const Palette& palette = Theme::P();
		rgb_color fill = palette.dark ? Theme::C(C50)
			: make_color(0xFE, 0xE7, 0xEC);
		SetHighColor(fill);
		FillRoundRect(box, P(8), P(8));
		float icon = P(20);
		DrawIcon(this, kIconInfo, BPoint(box.left + P(12),
			floor(box.top + (box.Height() - icon) / 2)), icon,
			palette.negative500);
		SetFont(&regular);
		SetHighColor(Theme::Text());
		DrawTruncated(this, fError, BPoint(box.left + P(12) + icon + P(8),
			BaselineIn(regular, box.top, box.Height())),
			box.Width() - P(12) * 2 - icon - P(8));
	}

	if (fBusy) {
		SetFont(&regular);
		SetHighColor(Theme::TextMedium());
		DrawString("Signing in\xe2\x80\xa6", BPoint(column.left,
			BaselineIn(regular, fNextFrame.top, fNextFrame.Height())));
	}
	DrawPillButton(this, fNextFrame, "Next", BUTTON_PRIMARY, kTextMd,
		fHover == HOVER_NEXT && !fBusy);
}


void
LoginView::MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
{
	int hover = HOVER_NONE;
	if (transit != B_EXITED_VIEW && transit != B_OUTSIDE_VIEW) {
		if (!fEditingService && fProviderFrame.Contains(where))
			hover = HOVER_PROVIDER;
		else if (fNextFrame.Contains(where))
			hover = HOVER_NEXT;
	}
	if (hover != fHover) {
		fHover = hover;
		Invalidate();
	}
	static BCursor sLink(B_CURSOR_ID_FOLLOW_LINK);
	SetViewCursor(hover != HOVER_NONE ? &sLink : B_CURSOR_SYSTEM_DEFAULT);
}


void
LoginView::MouseDown(BPoint where)
{
	if (!fEditingService && fProviderFrame.Contains(where)) {
		fEditingService = true;
		fService->Show();
		_Layout();
		fService->MakeFocus(true);
		Invalidate();
	} else if (fNextFrame.Contains(where))
		_Submit();
}


void
LoginView::_Submit()
{
	if (fBusy || !onLogin)
		return;
	std::string identifier = fIdentifier->Text();
	std::string password = fPassword->Text();
	// Handles are typed with or without the leading @.
	if (!identifier.empty() && identifier[0] == '@')
		identifier.erase(0, 1);
	if (identifier.empty() || password.empty()) {
		SetError(identifier.empty() ? "Please enter your username"
			: "Please enter your password");
		return;
	}
	std::string service = fService->Text();
	if (service.empty())
		service = "https://bsky.social";
	if (service.find("://") == std::string::npos)
		service = "https://" + service;
	onLogin(service, identifier, password, fTwoFactor ? fCode->Text() : "");
}


void
LoginView::MessageReceived(BMessage* message)
{
	if (message->what == kMsgLoginSubmit) {
		_Submit();
		return;
	}
	BView::MessageReceived(message);
}
