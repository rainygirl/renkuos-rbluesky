// Notification, profile header, account, status and settings rows.
#include "Rows.h"

#include "Icons.h"
#include "SvgPath.h"
#include "Theme.h"
#include "Widgets.h"

#include <AffineTransform.h>
#include <View.h>

#include <algorithm>
#include <cmath>

namespace {

float P(float css) { return Theme::Px(css); }

float LineHeight(float cssSize, float leading)
{
	return ceil(cssSize * leading * Theme::S());
}

void Underline(BView* view, float x, float baseline, float width)
{
	view->StrokeLine(BPoint(x, baseline + 1), BPoint(x + width, baseline + 1));
}

} // namespace


// ---- NotificationRow ---------------------------------------------------------

static const size_t kMaxAuthors = 5;


NotificationRow::NotificationRow(const Notification& notification)
	:
	fNotification(notification)
{
	if (notification.post)
		fPostText.SetText(notification.post->text);
}


Action
NotificationRow::DefaultAction() const
{
	Action action;
	if (fNotification.reason == "follow") {
		action.type = ACT_OPEN_PROFILE;
		if (!fNotification.authors.empty())
			action.arg = fNotification.authors[0].did;
	} else if (fNotification.post) {
		action.type = ACT_OPEN_POST;
		action.post = fNotification.post;
	}
	return action;
}


float
NotificationRow::Layout(float width)
{
	fWidth = width;
	float contentWidth = width - P(70) - P(16);
	float y = P(10) + P(35);
	fTextTop = y + P(6);
	fLineHeight = LineHeight(kTextMd, 1.3f);
	y = fTextTop + fLineHeight;
	if (!fPostText.IsEmpty()) {
		fPostTextTop = y + P(2);
		y = fPostTextTop + fPostText.Layout(Theme::Font(kTextSm), contentWidth,
			LineHeight(kTextSm, 1.3f), 5);
	}
	fHeight = y + P(10);
	return fHeight;
}


void
NotificationRow::Draw(BView* view, const DrawContext& context)
{
	fHits.clear();
	BRect bounds(0, 0, fWidth - 1, fHeight - 1);
	const Palette& palette = Theme::P();
	if (!fNotification.isRead) {
		view->SetHighColor(palette.dark ? Theme::C(C25)
			: make_color(0xF5, 0xF9, 0xFF));
		view->FillRect(bounds);
	}
	float authorsRight = P(70) + std::min(fNotification.authors.size(),
		kMaxAuthors) * (P(35) + P(4));
	BRect authorsRect(P(70), P(10), authorsRight, P(10) + P(35));
	if (context.Hover(bounds) && !context.Hover(authorsRect)) {
		view->SetHighColor(Theme::Hover());
		view->FillRect(bounds);
	}
	view->SetHighColor(Theme::Border());
	view->StrokeLine(BPoint(0, 0), BPoint(fWidth - 1, 0));

	const std::string& reason = fNotification.reason;
	const char* icon = kIconHeartFilled;
	rgb_color iconColor = palette.like;
	std::string verb = "liked your post";
	if (reason == "repost" || reason == "repost-via-repost") {
		icon = kIconRepost;
		iconColor = palette.positive500;
		verb = reason == "repost" ? "reposted your post"
			: "reposted your repost";
	} else if (reason == "follow") {
		icon = kIconPersonPlus;
		iconColor = palette.primary500;
		verb = "followed you";
	} else if (reason == "like-via-repost") {
		verb = "liked your repost";
	} else if (reason == "starterpack-joined") {
		icon = kIconPersonPlus;
		iconColor = palette.primary500;
		verb = "signed up with your starter pack";
	} else if (reason == "subscribed-post") {
		icon = kIconBellFilled;
		iconColor = palette.primary500;
		verb = "posted";
	}

	float iconSize = P(28);
	DrawIcon(view, icon, BPoint(P(10) + P(60) - P(8) - iconSize, P(10) + P(2)),
		iconSize, iconColor);

	float x = P(70);
	for (size_t i = 0; i < fNotification.authors.size() && i < kMaxAuthors; i++) {
		const Author& author = fNotification.authors[i];
		BRect frame(x, P(10), x + P(35) - 1, P(10) + P(35) - 1);
		DrawAvatar(view, author.avatar, frame, context.listener);
		Action action;
		action.type = ACT_OPEN_PROFILE;
		action.arg = author.did;
		AddHit(frame, action);
		x += P(35) + P(4);
	}
	if (fNotification.authors.size() > kMaxAuthors) {
		BFont font = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
		view->SetFont(&font);
		view->SetHighColor(Theme::TextMedium());
		view->SetDrawingMode(B_OP_OVER);
		char more[16];
		snprintf(more, sizeof(more), "+%d",
			(int)(fNotification.authors.size() - kMaxAuthors));
		view->DrawString(more, BPoint(x + P(2), BaselineIn(font, P(10), P(35))));
	}

	// "Name and N others liked your post · 2h"
	BFont bold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	BFont regular = Theme::Font(kTextMd);
	float right = fWidth - P(16);
	float baseline = BaselineIn(regular, fTextTop, fLineHeight);
	std::string rest;
	size_t others = fNotification.authors.size() > 0
		? fNotification.authors.size() - 1 : 0;
	if (others == 1)
		rest = " and ";
	else if (others > 1) {
		char buffer[48];
		snprintf(buffer, sizeof(buffer), " and %d others ", (int)others);
		rest = buffer;
	} else
		rest = " ";
	std::string secondName = others == 1 ? fNotification.authors[1].Name() : "";
	std::string tail = (others == 1 ? " " : "") + verb;
	std::string time = std::string(" \xc2\xb7 ") + FormatAgo(fNotification.indexedAt);

	x = P(70);
	view->SetDrawingMode(B_OP_OVER);
	float timeW = regular.StringWidth(time.c_str());
	float available = right - x - timeW;
	std::string first = fNotification.authors.empty() ? std::string()
		: fNotification.authors[0].Name();
	std::string shownFirst = Truncate(bold, first, std::max(P(40),
		available - regular.StringWidth((rest + tail).c_str())
			- bold.StringWidth(secondName.c_str())));
	view->SetFont(&bold);
	view->SetHighColor(Theme::Text());
	view->DrawString(shownFirst.c_str(), BPoint(x, baseline));
	float firstW = bold.StringWidth(shownFirst.c_str());
	if (!fNotification.authors.empty()) {
		BRect nameRect(x, fTextTop, x + firstW, fTextTop + fLineHeight);
		if (context.Hover(nameRect))
			Underline(view, x, baseline, firstW);
		Action action;
		action.type = ACT_OPEN_PROFILE;
		action.arg = fNotification.authors[0].did;
		AddHit(nameRect, action);
	}
	x += firstW;
	view->SetFont(&regular);
	std::string line = rest;
	view->DrawString(line.c_str(), BPoint(x, baseline));
	x += regular.StringWidth(line.c_str());
	if (!secondName.empty()) {
		view->SetFont(&bold);
		std::string shown = Truncate(bold, secondName,
			std::max(P(20), right - x - timeW - regular.StringWidth(tail.c_str())));
		view->DrawString(shown.c_str(), BPoint(x, baseline));
		x += bold.StringWidth(shown.c_str());
		view->SetFont(&regular);
	}
	std::string shownTail = Truncate(regular, tail, std::max(0.0f, right - x - timeW));
	view->DrawString(shownTail.c_str(), BPoint(x, baseline));
	x += regular.StringWidth(shownTail.c_str());
	view->SetHighColor(Theme::TextMedium());
	view->DrawString(time.c_str(), BPoint(x, baseline));

	if (!fPostText.IsEmpty()) {
		fPostText.Draw(view, BPoint(P(70), fPostTextTop), Theme::TextMedium(),
			Theme::TextMedium());
	}
}


// ---- ProfileHeaderRow --------------------------------------------------------

ProfileHeaderRow::ProfileHeaderRow(const Profile& profile, bool self)
	:
	fProfile(profile),
	fSelf(self)
{
	fDescription.SetText(profile.description);
	// Link bare URLs and mentions in the bio, as the web client does.
	std::vector<Facet> facets;
	const std::string& text = profile.description;
	size_t pos = 0;
	while (pos < text.size()) {
		size_t start = std::string::npos;
		Facet::Kind kind = Facet::LINK;
		size_t http = text.find("http", pos);
		size_t at = text.find('@', pos);
		if (http != std::string::npos
			&& (text.compare(http, 7, "http://") == 0
				|| text.compare(http, 8, "https://") == 0)
			&& (at == std::string::npos || http < at)) {
			start = http;
		} else if (at != std::string::npos
			&& (at == 0 || text[at - 1] == ' ' || text[at - 1] == '\n')) {
			start = at;
			kind = Facet::MENTION;
		} else if (at != std::string::npos) {
			pos = at + 1;
			continue;
		}
		if (start == std::string::npos)
			break;
		size_t end = text.find_first_of(" \n\t", start);
		if (end == std::string::npos)
			end = text.size();
		while (end > start && std::string(".,;:!?)").find(text[end - 1])
				!= std::string::npos)
			end--;
		if (end > start + 1) {
			Facet facet;
			facet.byteStart = start;
			facet.byteEnd = end;
			facet.kind = kind;
			facet.value = kind == Facet::MENTION
				? text.substr(start + 1, end - start - 1)
				: text.substr(start, end - start);
			if (kind == Facet::LINK || facet.value.find('.') != std::string::npos)
				facets.push_back(facet);
		}
		pos = end + 1;
	}
	fDescription.SetText(profile.description, facets);
}


float
ProfileHeaderRow::Layout(float width)
{
	fWidth = width;
	float y = P(150) + P(12) + P(33) + P(8);
	fNameTop = y;
	y += LineHeight(kText4xl, 1.15f) + P(4) + LineHeight(kTextMd, 1.3f) + P(12);
	fMetricsTop = y;
	y += LineHeight(kTextMd, 1.3f) + P(12);
	fDescriptionTop = y;
	if (!fDescription.IsEmpty()) {
		y += fDescription.Layout(Theme::Font(kTextMd), width - P(32),
			LineHeight(kTextMd, 1.3f)) + P(12);
	}
	fTabsTop = y;
	y += P(48);
	fHeight = y;
	return fHeight;
}


int
ProfileHeaderRow::FacetAt(BPoint point) const
{
	return fDescription.HitTest(BPoint(point.x - P(16),
		point.y - fDescriptionTop));
}


bool
ProfileHeaderRow::ActionAt(BPoint point, Action& action) const
{
	int facet = FacetAt(point);
	if (facet >= 0) {
		const Facet* f = fDescription.FacetAt(facet);
		action.type = f->kind == Facet::LINK ? ACT_OPEN_URL : ACT_OPEN_PROFILE;
		action.arg = f->value;
		return true;
	}
	return Row::ActionAt(point, action);
}


void
ProfileHeaderRow::Draw(BView* view, const DrawContext& context)
{
	fHits.clear();
	const Author& author = fProfile.author;
	BRect banner(0, 0, fWidth - 1, P(150) - 1);
	if (fProfile.banner.empty()) {
		view->SetHighColor(Theme::Primary());
		view->FillRect(banner);
	} else
		DrawImage(view, fProfile.banner, banner, 0, context.listener);

	// Avatar: 90px inside a 94px ring of the background color.
	float ringSize = P(94);
	BRect ring(P(16), P(150) - P(47), P(16) + ringSize - 1,
		P(150) - P(47) + ringSize - 1);
	view->SetHighColor(Theme::Bg());
	view->FillEllipse(ring);
	BRect avatar = ring.InsetByCopy(P(2), P(2));
	DrawAvatar(view, author.avatar, avatar, context.listener);
	Action open;
	open.type = ACT_OPEN_URL;
	open.arg = author.avatar;
	if (!author.avatar.empty())
		AddHit(avatar, open);

	// Buttons.
	float buttonH = P(33);
	float top = P(150) + P(12);
	float right = fWidth - P(16);
	BRect dots(right - buttonH + 1, top, right, top + buttonH - 1);
	bool hoverDots = context.Hover(dots);
	view->SetHighColor(hoverDots ? Theme::C(C100) : Theme::C(C50));
	view->FillEllipse(dots);
	float icon = P(16);
	DrawIcon(view, kIconDots, BPoint(dots.left + floor((buttonH - icon) / 2),
		dots.top + floor((buttonH - icon) / 2)), icon, Theme::C(C700));
	Action more;
	more.type = ACT_OPEN_URL;
	more.arg = "https://bsky.app/profile/" + author.handle;
	AddHit(dots, more);

	std::string label;
	ButtonStyle style = BUTTON_SECONDARY;
	const char* buttonIcon = nullptr;
	if (fSelf) {
		label = "Edit Profile";
	} else if (!author.followingUri.empty()) {
		label = "Following";
	} else {
		label = fProfile.followedBy ? "Follow Back" : "Follow";
		style = BUTTON_PRIMARY;
		buttonIcon = kIconPlus;
	}
	float buttonW = PillButtonWidth(label, kTextSm, P(12), buttonIcon);
	BRect button(dots.left - P(8) - buttonW, top, dots.left - P(8) - 1,
		top + buttonH - 1);
	DrawPillButton(view, button, label, style, kTextSm, context.Hover(button)
		&& !fFollowBusy, buttonIcon);
	Action follow;
	follow.type = fSelf ? ACT_EDIT_PROFILE : ACT_FOLLOW;
	follow.arg = author.did;
	AddHit(button, follow);

	// Name, handle.
	float x = P(16);
	float width = fWidth - P(32);
	BFont nameFont = Theme::Font(kText4xl, WEIGHT_BOLD);
	view->SetFont(&nameFont);
	view->SetHighColor(Theme::Text());
	view->SetDrawingMode(B_OP_OVER);
	float nameH = LineHeight(kText4xl, 1.15f);
	DrawTruncated(view, author.Name(), BPoint(x,
		BaselineIn(nameFont, fNameTop, nameH)), width);
	float handleTop = fNameTop + nameH + P(4);
	float handleH = LineHeight(kTextMd, 1.3f);
	float hx = x;
	if (fProfile.followedBy && !fSelf) {
		BFont badge = Theme::Font(kTextXs, WEIGHT_SEMIBOLD);
		std::string text = "Follows you";
		float w = badge.StringWidth(text.c_str()) + P(12);
		BRect pill(hx, handleTop + P(1), hx + w, handleTop + handleH - P(1));
		view->SetHighColor(Theme::C(C50));
		view->FillRoundRect(pill, P(4), P(4));
		view->SetFont(&badge);
		view->SetHighColor(Theme::C(C700));
		view->DrawString(text.c_str(), BPoint(hx + P(6),
			BaselineIn(badge, pill.top, pill.Height())));
		hx += w + P(6);
	}
	BFont regular = Theme::Font(kTextMd);
	view->SetFont(&regular);
	view->SetHighColor(Theme::TextMedium());
	DrawTruncated(view, "@" + author.handle, BPoint(hx,
		BaselineIn(regular, handleTop, handleH)), width - (hx - x));

	// Metrics.
	BFont semibold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	float baseline = BaselineIn(regular, fMetricsTop, handleH);
	float mx = x;
	auto metric = [&](int count, const char* one, const char* many) {
		std::string value = FormatCount(count) + " ";
		view->SetFont(&semibold);
		view->SetHighColor(Theme::Text());
		view->DrawString(value.c_str(), BPoint(mx, baseline));
		mx += semibold.StringWidth(value.c_str());
		const char* label = count == 1 ? one : many;
		view->SetFont(&regular);
		view->SetHighColor(Theme::TextMedium());
		view->DrawString(label, BPoint(mx, baseline));
		mx += regular.StringWidth(label) + P(8);
	};
	metric(fProfile.followers, "follower", "followers");
	metric(fProfile.follows, "following", "following");
	metric(fProfile.posts, "post", "posts");

	if (!fDescription.IsEmpty()) {
		fDescription.Draw(view, BPoint(x, fDescriptionTop), Theme::Text(),
			Theme::Link(), FacetAt(context.mouse));
	}

	// Tabs.
	static const char* kTabs[] = { "Posts", "Replies", "Media" };
	BFont tabFont = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	float tabH = P(48);
	float tx = P(0);
	float tabWidth = floor(fWidth / 3);
	for (int i = 0; i < 3; i++) {
		BRect tab(tx, fTabsTop, tx + tabWidth - 1, fTabsTop + tabH - 1);
		if (context.Hover(tab)) {
			view->SetHighColor(Theme::Hover());
			view->FillRect(tab);
		}
		float labelW = tabFont.StringWidth(kTabs[i]);
		float lx = floor(tab.left + (tabWidth - labelW) / 2);
		view->SetFont(&tabFont);
		view->SetHighColor(i == fTab ? Theme::Text() : Theme::C(C500));
		view->SetDrawingMode(B_OP_OVER);
		view->DrawString(kTabs[i], BPoint(lx, BaselineIn(tabFont, tab.top, tabH)));
		if (i == fTab) {
			view->SetHighColor(Theme::Primary());
			view->FillRoundRect(BRect(lx - P(2), tab.bottom - P(3) + 1,
				lx + labelW + P(2), tab.bottom), P(1.5f), P(1.5f));
		}
		Action action;
		action.type = ACT_TAB;
		action.index = i;
		AddHit(tab, action);
		tx += tabWidth;
	}
	view->SetHighColor(Theme::Border());
	view->StrokeLine(BPoint(0, fHeight - 1), BPoint(fWidth - 1, fHeight - 1));
}


// ---- ActorRow ----------------------------------------------------------------

ActorRow::ActorRow(const Author& author, const std::string& description)
	:
	fAuthor(author)
{
	fDescription.SetText(description);
}


Action
ActorRow::DefaultAction() const
{
	if (fAction.type != ACT_NONE)
		return fAction;
	Action action;
	action.type = ACT_OPEN_PROFILE;
	action.arg = fAuthor.did;
	return action;
}


float
ActorRow::Layout(float width)
{
	fWidth = width;
	float y = P(12) + P(42);
	if (!fDescription.IsEmpty()) {
		y += P(4);
		y += fDescription.Layout(Theme::Font(kTextSm), width - P(16) - P(54)
			- P(16), LineHeight(kTextSm, 1.3f), 3);
	}
	fHeight = y + P(12);
	return fHeight;
}


void
ActorRow::Draw(BView* view, const DrawContext& context)
{
	fHits.clear();
	BRect bounds(0, 0, fWidth - 1, fHeight - 1);
	if (context.Hover(bounds)) {
		view->SetHighColor(Theme::Hover());
		view->FillRect(bounds);
	}
	view->SetHighColor(Theme::Border());
	view->StrokeLine(BPoint(0, 0), BPoint(fWidth - 1, 0));

	BRect avatar(P(16), P(12), P(16) + P(42) - 1, P(12) + P(42) - 1);
	DrawAvatar(view, fAuthor.avatar, avatar, context.listener);

	float x = P(16) + P(42) + P(12);
	float buttonH = P(33);
	std::string label = fAuthor.followingUri.empty() ? "Follow" : "Following";
	float buttonW = PillButtonWidth(label, kTextSm, P(12));
	BRect button(fWidth - P(16) - buttonW, P(12) + floor((P(42) - buttonH) / 2),
		fWidth - P(16) - 1, P(12) + floor((P(42) - buttonH) / 2) + buttonH - 1);
	if (!fSelf) {
		DrawPillButton(view, button, label, fAuthor.followingUri.empty()
			? BUTTON_PRIMARY : BUTTON_SECONDARY, kTextSm, context.Hover(button));
		Action follow;
		follow.type = ACT_FOLLOW;
		follow.arg = fAuthor.did;
		AddHit(button, follow);
	}

	float textWidth = (fSelf ? fWidth - P(16) : button.left - P(12)) - x;
	BFont bold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	BFont regular = Theme::Font(kTextMd);
	float lineH = LineHeight(kTextMd, 1.3f);
	float top = P(12) + floor((P(42) - lineH * 2) / 2);
	view->SetDrawingMode(B_OP_OVER);
	view->SetFont(&bold);
	view->SetHighColor(Theme::Text());
	DrawTruncated(view, fAuthor.Name(), BPoint(x, BaselineIn(bold, top, lineH)),
		textWidth);
	view->SetFont(&regular);
	view->SetHighColor(Theme::TextMedium());
	DrawTruncated(view, fSubtitle.empty() ? "@" + fAuthor.handle : fSubtitle,
		BPoint(x, BaselineIn(regular, top + lineH, lineH)), textWidth);

	if (!fDescription.IsEmpty())
		fDescription.Draw(view, BPoint(x, P(12) + P(42) + P(4)), Theme::Text(),
			Theme::Text());
}


// ---- StatusRow ----------------------------------------------------------------

StatusRow::StatusRow(Kind kind, const std::string& text)
	:
	fKind(kind),
	fText(text)
{
}


float
StatusRow::Layout(float width)
{
	fWidth = width;
	switch (fKind) {
		case LOADING: fHeight = P(96); break;
		case ERROR: fHeight = P(140); break;
		case TITLE: fHeight = P(52); break;
		default: fHeight = P(96); break;
	}
	return fHeight;
}


void
StatusRow::Draw(BView* view, const DrawContext& context)
{
	fHits.clear();
	view->SetDrawingMode(B_OP_OVER);
	if (fKind == LOADING) {
		float size = P(32);
		BPoint center(floor(fWidth / 2), floor(fHeight / 2));
		view->PushState();
		BAffineTransform transform;
		transform.RotateBy(center, fSpinnerPhase * M_PI / 6);
		view->SetTransform(transform);
		DrawIcon(view, kIconLoader, BPoint(center.x - size / 2,
			center.y - size / 2), size, Theme::C(C500));
		view->PopState();
		return;
	}
	if (fKind == TITLE) {
		view->SetHighColor(Theme::Border());
		view->StrokeLine(BPoint(0, 0), BPoint(fWidth - 1, 0));
		BFont font = Theme::Font(kTextLg, WEIGHT_BOLD);
		view->SetFont(&font);
		view->SetHighColor(Theme::Text());
		view->DrawString(fText.c_str(), BPoint(P(16),
			BaselineIn(font, 0, fHeight)));
		return;
	}
	BFont font = Theme::Font(kTextMd);
	view->SetFont(&font);
	view->SetHighColor(Theme::TextMedium());
	std::string text = fText;
	if (text.empty())
		text = fKind == END ? "End of feed" : "Nothing here yet";
	float lineH = LineHeight(kTextMd, 1.3f);
	float top = fKind == ERROR ? P(32) : floor((fHeight - lineH) / 2);
	std::string shown = Truncate(font, text, fWidth - P(32));
	view->DrawString(shown.c_str(), BPoint(floor((fWidth
		- font.StringWidth(shown.c_str())) / 2), BaselineIn(font, top, lineH)));
	if (fKind == ERROR) {
		std::string label = "Try again";
		float w = PillButtonWidth(label, kTextMd, P(16));
		BRect button(floor((fWidth - w) / 2), top + lineH + P(16),
			floor((fWidth - w) / 2) + w - 1, top + lineH + P(16) + P(36) - 1);
		DrawPillButton(view, button, label, BUTTON_SECONDARY, kTextMd,
			context.Hover(button));
		Action retry;
		retry.type = ACT_RETRY;
		AddHit(button, retry);
	}
}


// ---- SettingsRow ----------------------------------------------------------------

SettingsRow::SettingsRow(const std::string& title)
	:
	fTitle(title)
{
}


float
SettingsRow::Layout(float width)
{
	fWidth = width;
	float y = P(16) + LineHeight(kTextMd, 1.3f) + P(8);
	if (!fDescription.empty())
		y += LineHeight(kTextSm, 1.3f) + P(8);
	y += P(40) + P(16);
	fHeight = y;
	return fHeight;
}


void
SettingsRow::Draw(BView* view, const DrawContext& context)
{
	fHits.clear();
	view->SetHighColor(Theme::Border());
	view->StrokeLine(BPoint(0, 0), BPoint(fWidth - 1, 0));
	view->SetDrawingMode(B_OP_OVER);

	float x = P(16);
	float y = P(16);
	BFont title = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	float lineH = LineHeight(kTextMd, 1.3f);
	view->SetFont(&title);
	view->SetHighColor(Theme::Text());
	view->DrawString(fTitle.c_str(), BPoint(x, BaselineIn(title, y, lineH)));
	y += lineH + P(8);
	if (!fDescription.empty()) {
		BFont small = Theme::Font(kTextSm);
		float smallH = LineHeight(kTextSm, 1.3f);
		view->SetFont(&small);
		view->SetHighColor(Theme::TextMedium());
		DrawTruncated(view, fDescription, BPoint(x, BaselineIn(small, y, smallH)),
			fWidth - P(32));
		y += smallH + P(8);
	}

	float height = P(40);
	if (!fButtonLabel.empty()) {
		float w = PillButtonWidth(fButtonLabel, kTextMd, P(20));
		BRect button(x, y, x + w - 1, y + height - 1);
		bool hover = context.Hover(button);
		view->SetHighColor(hover ? Theme::C(C100) : Theme::C(C50));
		view->FillRoundRect(button, height / 2, height / 2);
		BFont font = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
		view->SetFont(&font);
		view->SetHighColor(Theme::P().negative500);
		view->DrawString(fButtonLabel.c_str(), BPoint(button.left + P(20),
			BaselineIn(font, button.top, height)));
		Action action;
		action.type = ACT_SETTING;
		action.arg = fButtonKey;
		AddHit(button, action);
		return;
	}

	// Segmented control, like ToggleButton.Group.
	BRect group(x, y, fWidth - P(16), y + height - 1);
	view->SetHighColor(Theme::C(C50));
	view->FillRoundRect(group, P(10), P(10));
	float segment = floor((group.Width() - P(4)) / std::max<size_t>(1,
		fOptions.size()));
	BFont font = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	view->SetFont(&font);
	for (size_t i = 0; i < fOptions.size(); i++) {
		BRect frame(group.left + P(2) + i * segment, group.top + P(2),
			group.left + P(2) + (i + 1) * segment - 1, group.bottom - P(2));
		if (fOptions[i].selected) {
			view->SetHighColor(Theme::Bg());
			view->FillRoundRect(frame, P(8), P(8));
		} else if (context.Hover(frame)) {
			view->SetHighColor(Theme::C(C100));
			view->FillRoundRect(frame, P(8), P(8));
		}
		view->SetHighColor(fOptions[i].selected ? Theme::Text() : Theme::C(C700));
		float w = font.StringWidth(fOptions[i].label.c_str());
		view->DrawString(fOptions[i].label.c_str(), BPoint(floor(frame.left
			+ (frame.Width() - w) / 2), BaselineIn(font, frame.top, frame.Height())));
		Action action;
		action.type = ACT_SETTING;
		action.arg = fOptions[i].key;
		AddHit(frame, action);
	}
}
