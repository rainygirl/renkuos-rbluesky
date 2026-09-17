#ifndef RBLUESKY_WIDGETS_H
#define RBLUESKY_WIDGETS_H

#include "Theme.h"

#include <Messenger.h>
#include <Rect.h>
#include <View.h>

#include <string>

class BTextView;

// Draws an avatar (circle) from the image cache, or Bluesky's default avatar
// (a blue disc with a white person) while it loads or when there is none.
void DrawAvatar(BView* view, const std::string& url, BRect frame,
	const BMessenger& listener);

// Draws an image with rounded corners, or a placeholder tile until loaded.
void DrawImage(BView* view, const std::string& url, BRect frame, float radius,
	const BMessenger& listener);

// Single line text, truncated with an ellipsis to maxWidth. Returns the width
// drawn.
float DrawTruncated(BView* view, const std::string& text, BPoint baseline,
	float maxWidth);

std::string Truncate(const BFont& font, const std::string& text, float maxWidth);

// Baseline for text of `font` vertically centered in a box of `height`.
float BaselineIn(const BFont& font, float top, float height);

enum ButtonStyle { BUTTON_PRIMARY, BUTTON_SECONDARY, BUTTON_OUTLINE };

// Bluesky's pill button. Returns its frame (width from the label when
// frame.Width() <= 0).
BRect DrawPillButton(BView* view, BRect frame, const std::string& label,
	ButtonStyle style, float textSize, bool hover, const char* icon = nullptr);
float PillButtonWidth(const std::string& label, float textSize, float padX,
	const char* icon = nullptr);

// A rounded text input like the web client's TextField: contrast_25 fill,
// contrast_50 border that turns primary on focus, optional leading icon.
class InputField : public BView {
public:
						InputField(const char* name, const char* placeholder,
							const char* icon, BMessage* enterMessage,
							bool password = false, bool multiline = false);

	virtual void		AttachedToWindow();
	virtual void		Draw(BRect updateRect);
	virtual void		FrameResized(float width, float height);
	virtual void		MouseDown(BPoint where);
	virtual void		MessageReceived(BMessage* message);

	const char*			Text() const;
	void				SetText(const char* text);
	void				MakeFocus(bool focus = true);
	void				SetTarget(const BMessenger& target) { fTarget = target; }
	BTextView*			TextView() const { return fTextView; }
	void				SetRounded(bool pill) { fPill = pill; }
	void				SetBorderless(bool borderless) { fBorderless = borderless; }
	void				SetFontSize(float cssSize);
	void				ApplyTheme();
	void				SetModificationMessage(BMessage* message);

private:
	friend class InputTextView;
	void				_Layout();
	void				_Enter();
	void				_Changed();

	BTextView*			fTextView;
	std::string			fPlaceholder;
	const char*			fIcon;
	BMessage*			fEnterMessage;
	BMessage*			fModificationMessage;
	BMessenger			fTarget;
	bool				fMultiline;
	bool				fPill;
	bool				fBorderless;
	float				fFontSize;
};

#endif
