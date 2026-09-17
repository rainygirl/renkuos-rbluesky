#ifndef RBLUESKY_LOGIN_VIEW_H
#define RBLUESKY_LOGIN_VIEW_H

#include "Widgets.h"

#include <View.h>

#include <functional>
#include <string>

// screens/Login/LoginForm.tsx: hosting provider, account fields, Next.
class LoginView : public BView {
public:
						LoginView();

	void				SetBusy(bool busy);
	void				SetError(const std::string& error);
	void				ShowTwoFactor();
	void				ApplyTheme();
	void				FocusFirst();

	std::function<void(const std::string& service, const std::string& identifier,
		const std::string& password, const std::string& code)> onLogin;

	virtual void		AttachedToWindow();
	virtual void		Draw(BRect updateRect);
	virtual void		FrameResized(float width, float height);
	virtual void		MouseMoved(BPoint where, uint32 transit,
							const BMessage* dragMessage);
	virtual void		MouseDown(BPoint where);
	virtual void		MessageReceived(BMessage* message);

private:
	void				_Layout();
	void				_Submit();
	BRect				_Column() const;

	InputField*			fService;
	InputField*			fIdentifier;
	InputField*			fPassword;
	InputField*			fCode;
	bool				fEditingService;
	bool				fTwoFactor;
	bool				fBusy;
	std::string			fError;
	int					fHover;

	float				fProviderTop;
	float				fAccountLabelTop;
	float				fErrorTop;
	float				fButtonsTop;
	BRect				fProviderFrame;
	BRect				fNextFrame;
};

#endif
