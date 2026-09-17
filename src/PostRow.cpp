// Feed posts, the thread anchor post, and embeds (images, link cards, quotes,
// video). Measurements follow social-app's PostFeedItem, PostMeta,
// PostControls and the Embed components; every CSS pixel goes through P().
#include "Rows.h"

#include "Icons.h"
#include "SvgPath.h"
#include "Theme.h"
#include "Widgets.h"

#include <View.h>

#include <algorithm>
#include <cmath>

namespace {

float P(float css) { return Theme::Px(css); }

float LineHeight(float cssSize, float leading)
{
	return ceil(cssSize * leading * Theme::S());
}

rgb_color ThreadLineColor()
{
	return Theme::P().dark ? Theme::C(C200) : Theme::C(C100);
}

std::string DomainOf(const std::string& url)
{
	size_t start = url.find("://");
	start = start == std::string::npos ? 0 : start + 3;
	size_t end = url.find_first_of("/?#", start);
	std::string host = url.substr(start, end == std::string::npos
		? std::string::npos : end - start);
	if (host.compare(0, 4, "www.") == 0)
		host.erase(0, 4);
	return host;
}

// A single image: 1:1 bounding box with the aspect clamped to 1:2 in feeds
// (AutoSizedImage "constrained"); 1:4 for the thread anchor ("none").
BRect SingleImageRect(int width, int height, float boxWidth, bool anchor)
{
	float aspect = (width > 0 && height > 0) ? (float)width / height : 0;
	if (aspect == 0)
		return BRect(0, 0, boxWidth - 1, floor(boxWidth * 9 / 16) - 1);
	if (anchor) {
		float h = boxWidth / std::max(aspect, 0.25f);
		return BRect(0, 0, boxWidth - 1, floor(h) - 1);
	}
	if (aspect >= 1)
		return BRect(0, 0, boxWidth - 1, floor(boxWidth / aspect) - 1);
	float constrained = std::max(aspect, 0.5f);
	return BRect(0, 0, floor(boxWidth * constrained) - 1, boxWidth - 1);
}

bool HasExternal(const Embed& embed)
{
	return embed.kind == Embed::EXTERNAL
		|| (embed.kind == Embed::RECORD_WITH_MEDIA && embed.images.empty()
			&& !embed.external.uri.empty());
}

float LayoutMedia(const Embed& embed, float width, EmbedLayout& layout,
	bool anchor)
{
	layout.images.clear();
	layout.media = BRect();
	float gap = P(4);

	if (embed.kind == Embed::VIDEO
		|| (embed.kind == Embed::RECORD_WITH_MEDIA && embed.images.size() == 1
			&& embed.images[0].fullsize.empty())) {
		if (embed.images.empty())
			return 0;
		const ImageRef& ref = embed.images[0];
		float aspect = (ref.width > 0 && ref.height > 0)
			? (float)ref.width / ref.height : 16.0f / 9;
		if (aspect >= 1)
			layout.media = BRect(0, 0, width - 1, floor(width / aspect) - 1);
		else {
			layout.media = BRect(0, 0,
				floor(width * std::max(aspect, 0.5f)) - 1, width - 1);
		}
		return layout.media.Height() + 1;
	}

	if (!embed.images.empty()) {
		size_t n = embed.images.size();
		if (n == 1) {
			const ImageRef& ref = embed.images[0];
			layout.images.push_back(SingleImageRect(ref.width, ref.height,
				width, anchor));
		} else if (n == 2) {
			float tile = floor((width - gap) / 2);
			layout.images.push_back(BRect(0, 0, tile - 1, tile - 1));
			layout.images.push_back(BRect(width - tile, 0, width - 1, tile - 1));
		} else if (n == 3) {
			float tile = floor((width - gap) / 2);
			float half = floor((tile - gap) / 2);
			layout.images.push_back(BRect(0, 0, tile - 1, tile - 1));
			layout.images.push_back(BRect(width - tile, 0, width - 1, half - 1));
			layout.images.push_back(BRect(width - tile, tile - half, width - 1,
				tile - 1));
		} else {
			float tileW = floor((width - gap) / 2);
			float tileH = floor(tileW / 1.5f);
			for (int i = 0; i < 4; i++) {
				float x = (i % 2) == 0 ? 0 : width - tileW;
				float y = (i / 2) == 0 ? 0 : tileH + gap;
				layout.images.push_back(BRect(x, y, x + tileW - 1, y + tileH - 1));
			}
		}
		float bottom = 0;
		for (const BRect& rect : layout.images)
			bottom = std::max(bottom, rect.bottom + 1);
		return bottom;
	}

	if (HasExternal(embed)) {
		const ExternalRef& ext = embed.external;
		float y = 0;
		if (!ext.thumb.empty()) {
			layout.media = BRect(0, 0, width - 1, floor(width / 1.91f) - 1);
			y = layout.media.bottom + 1;
		}
		y += P(8);
		float inner = width - P(12) * 2;
		layout.textTop = y;
		layout.title.SetText(ext.title.empty() ? ext.uri : ext.title);
		y += layout.title.Layout(Theme::Font(kTextMd, WEIGHT_SEMIBOLD), inner,
			LineHeight(kTextMd, 1.3f), 3);
		layout.description.SetText(ext.description);
		if (!ext.description.empty()) {
			y += P(3);
			y += layout.description.Layout(Theme::Font(kTextSm), inner,
				LineHeight(kTextSm, 1.3f), ext.thumb.empty() ? 4 : 2);
		}
		y += P(4);
		layout.domainTop = y;
		y += LineHeight(kTextXs, 1.3f) + P(8);
		return y;
	}
	return 0;
}

float LayoutQuote(const Embed& embed, float width, EmbedLayout& layout,
	float top)
{
	float pad = P(12);
	if (embed.recordMissing || !embed.record) {
		float h = pad * 2 + LineHeight(kTextMd, 1.3f);
		layout.quoteBox = BRect(0, top, width - 1, top + h - 1);
		return h;
	}
	const Post& quoted = *embed.record;
	float y = pad + LineHeight(kTextMd, 1.15f) + P(4);
	layout.quoteText.SetText(quoted.text, quoted.facets);
	layout.quoteTextTop = y;
	y += layout.quoteText.Layout(Theme::Font(kTextMd), width - pad * 2,
		LineHeight(kTextMd, 1.3f), 12);
	layout.quoteMedia.reset();
	const Embed& inner = quoted.embed;
	if (inner.kind == Embed::IMAGES || inner.kind == Embed::VIDEO
		|| inner.kind == Embed::EXTERNAL
		|| (inner.kind == Embed::RECORD_WITH_MEDIA
			&& (!inner.images.empty() || !inner.external.uri.empty()))) {
		layout.quoteMedia.reset(new EmbedLayout);
		y += P(8);
		layout.quoteMediaTop = y;
		EmbedLayout& media = *layout.quoteMedia;
		media.width = width - pad * 2;
		media.mediaHeight = LayoutMedia(inner, media.width, media, false);
		media.height = media.mediaHeight;
		y += media.height;
	}
	y += pad;
	layout.quoteBox = BRect(0, top, width - 1, top + y - 1);
	return y;
}

void DrawExternal(BView* view, const ExternalRef& ext, EmbedLayout& layout,
	BPoint origin, float height, const DrawContext& context,
	std::vector<Hit>& hits)
{
	float width = layout.width;
	BRect box(origin.x, origin.y, origin.x + width - 1, origin.y + height - 1);
	float radius = P(12);
	if (context.Hover(box)) {
		view->SetHighColor(Theme::Hover());
		view->FillRoundRect(box, radius, radius);
	}
	if (layout.media.IsValid() && !ext.thumb.empty()) {
		BRect media = layout.media.OffsetByCopy(origin);
		DrawImage(view, ext.thumb, media, -radius, context.listener);
		view->SetHighColor(Theme::C(C100));
		view->StrokeLine(BPoint(media.left, media.bottom + 1),
			BPoint(media.right, media.bottom + 1));
	}
	float inner = origin.x + P(12);
	layout.title.Draw(view, BPoint(inner, origin.y + layout.textTop),
		Theme::Text(), Theme::Text());
	if (!layout.description.IsEmpty()) {
		layout.description.Draw(view, BPoint(inner,
			origin.y + layout.textTop + layout.title.Height() + P(3)),
			Theme::Text(), Theme::Text());
	}
	float iconSize = P(12);
	float lineH = LineHeight(kTextXs, 1.3f);
	float top = origin.y + layout.domainTop;
	DrawIcon(view, kIconGlobe, BPoint(inner, top + floor((lineH - iconSize) / 2)),
		iconSize, Theme::TextMedium());
	BFont font = Theme::Font(kTextXs);
	view->SetFont(&font);
	view->SetHighColor(Theme::TextMedium());
	view->SetDrawingMode(B_OP_OVER);
	DrawTruncated(view, DomainOf(ext.uri), BPoint(inner + iconSize + P(2),
		BaselineIn(font, top, lineH)), width - P(12) * 2 - iconSize - P(2));

	view->SetHighColor(Theme::C(C100));
	view->StrokeRoundRect(box, radius, radius);

	if (!ext.uri.empty()) {
		Hit hit;
		hit.rect = box;
		hit.action.type = ACT_OPEN_URL;
		hit.action.arg = ext.uri;
		hits.push_back(hit);
	}
}

void DrawMedia(BView* view, const Embed& embed, EmbedLayout& layout,
	BPoint origin, const DrawContext& context, std::vector<Hit>& hits,
	const Post* post)
{
	if (layout.media.IsValid() && !HasExternal(embed)) {
		// Video.
		BRect frame = layout.media.OffsetByCopy(origin);
		float radius = P(12);
		if (embed.images.empty() || embed.images[0].thumb.empty()) {
			view->SetHighColor(0, 0, 0);
			view->FillRoundRect(frame, radius, radius);
		} else
			DrawImage(view, embed.images[0].thumb, frame, radius,
				context.listener);
		float size = P(48);
		BPoint center(floor((frame.left + frame.right) / 2),
			floor((frame.top + frame.bottom) / 2));
		view->PushState();
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
		view->SetHighColor(0, 0, 0, context.Hover(frame) ? 170 : 128);
		view->FillEllipse(center, size / 2, size / 2);
		view->PopState();
		float icon = P(24);
		DrawIcon(view, kIconPlay, BPoint(center.x - icon / 2 + P(1),
			center.y - icon / 2), icon, make_color(255, 255, 255));
		Hit hit;
		hit.rect = frame;
		hit.action.type = ACT_OPEN_URL;
		if (post != nullptr)
			hit.action.arg = WebUrlOf(post->uri, post->author.handle);
		hits.push_back(hit);
		return;
	}
	if (!layout.images.empty()) {
		float radius = layout.images.size() == 1 ? P(12) : P(8);
		for (size_t i = 0; i < layout.images.size() && i < embed.images.size();
				i++) {
			BRect frame = layout.images[i].OffsetByCopy(origin);
			DrawImage(view, embed.images[i].thumb, frame, radius,
				context.listener);
			Hit hit;
			hit.rect = frame;
			hit.action.type = ACT_OPEN_IMAGE;
			hit.action.arg = embed.images[i].fullsize;
			hit.action.index = i;
			hits.push_back(hit);
		}
		return;
	}
	if (HasExternal(embed))
		DrawExternal(view, embed.external, layout, origin, layout.mediaHeight,
			context, hits);
}

void DrawQuote(BView* view, const Embed& embed, EmbedLayout& layout,
	BPoint origin, const DrawContext& context, std::vector<Hit>& hits)
{
	BRect box = layout.quoteBox.OffsetByCopy(origin);
	float radius = P(12);
	float pad = P(12);
	if (embed.recordMissing || !embed.record) {
		view->SetHighColor(Theme::C(C25));
		view->FillRoundRect(box, radius, radius);
		float icon = P(16);
		float lineH = LineHeight(kTextMd, 1.3f);
		DrawIcon(view, kIconInfo, BPoint(box.left + pad,
			box.top + pad + floor((lineH - icon) / 2)), icon, Theme::C(C500));
		BFont font = Theme::Font(kTextMd);
		view->SetFont(&font);
		view->SetHighColor(Theme::TextMedium());
		view->SetDrawingMode(B_OP_OVER);
		view->DrawString(embed.recordNotice.c_str(), BPoint(box.left + pad
			+ icon + P(8), BaselineIn(font, box.top + pad, lineH)));
		return;
	}

	const Post& quoted = *embed.record;
	if (context.Hover(box)) {
		view->SetHighColor(Theme::Hover());
		view->FillRoundRect(box, radius, radius);
	}

	// Header: 16px avatar, name, handle, time.
	float headerH = LineHeight(kTextMd, 1.15f);
	float x = box.left + pad;
	float avatar = P(16);
	DrawAvatar(view, quoted.author.avatar, BRect(x, box.top + pad
		+ floor((headerH - avatar) / 2), x + avatar - 1, box.top + pad
		+ floor((headerH - avatar) / 2) + avatar - 1), context.listener);
	x += avatar + P(4);
	float right = box.right - pad;
	BFont bold = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
	BFont regular = Theme::Font(kTextMd);
	float baseline = BaselineIn(regular, box.top + pad, headerH);
	std::string time = std::string(" \xc2\xb7 ") + FormatAgo(quoted.indexedAt
		? quoted.indexedAt : quoted.createdAt);
	float timeW = regular.StringWidth(time.c_str());
	std::string name = Truncate(bold, quoted.author.Name(),
		std::max(0.0f, right - x - timeW));
	view->SetDrawingMode(B_OP_OVER);
	view->SetFont(&bold);
	view->SetHighColor(Theme::Text());
	view->DrawString(name.c_str(), BPoint(x, baseline));
	x += bold.StringWidth(name.c_str());
	view->SetFont(&regular);
	view->SetHighColor(Theme::TextMedium());
	std::string handle = std::string("\xc2\xa0@") + quoted.author.handle;
	float handleSpace = right - x - timeW;
	if (handleSpace > P(24)) {
		std::string shown = Truncate(regular, handle, handleSpace);
		view->DrawString(shown.c_str(), BPoint(x, baseline));
		x += regular.StringWidth(shown.c_str());
	}
	view->DrawString(time.c_str(), BPoint(x, baseline));

	layout.quoteText.Draw(view, BPoint(box.left + pad,
		box.top + layout.quoteTextTop), Theme::Text(), Theme::Link());

	if (layout.quoteMedia) {
		std::vector<Hit> ignored;
		DrawMedia(view, quoted.embed, *layout.quoteMedia,
			BPoint(box.left + pad, box.top + layout.quoteMediaTop), context,
			ignored, &quoted);
	}

	view->SetHighColor(Theme::C(C100));
	view->StrokeRoundRect(box, radius, radius);

	Hit hit;
	hit.rect = box;
	hit.action.type = ACT_OPEN_POST;
	hit.action.post = embed.record;
	hits.push_back(hit);
}

void DrawThreadLine(BView* view, float centerX, float top, float bottom)
{
	if (bottom <= top)
		return;
	view->SetHighColor(ThreadLineColor());
	view->FillRect(BRect(centerX - P(1), top, centerX + P(1) - 1, bottom));
}

// One PostControlButton: icon, optional count. Returns its frame.
BRect DrawControl(BView* view, const char* icon, int count, float x, float top,
	bool big, rgb_color color, bool active, const DrawContext& context)
{
	float pad = P(5);
	float iconSize = P(big ? 22 : 18);
	float height = P(big ? 32 : 28);
	BFont font = Theme::Font(big ? kTextMd : kTextSm,
		active ? WEIGHT_SEMIBOLD : WEIGHT_NORMAL);
	std::string label = count > 0 ? FormatCount(count) : std::string();
	float labelW = label.empty() ? 0 : font.StringWidth(label.c_str()) + P(4);
	BRect frame(x, top, x + pad * 2 + iconSize + labelW - 1, top + height - 1);
	if (context.Hover(frame)) {
		view->SetHighColor(Theme::Hover());
		view->FillRoundRect(frame, height / 2, height / 2);
	}
	DrawIcon(view, icon, BPoint(x + pad, top + floor((height - iconSize) / 2)),
		iconSize, color);
	if (!label.empty()) {
		view->SetFont(&font);
		view->SetHighColor(color);
		view->SetDrawingMode(B_OP_OVER);
		view->DrawString(label.c_str(), BPoint(x + pad + iconSize + P(4),
			BaselineIn(font, top, height)));
	}
	return frame;
}

} // namespace


// ---- Row --------------------------------------------------------------------

bool
Row::ActionAt(BPoint point, Action& action) const
{
	for (size_t i = fHits.size(); i-- > 0;) {
		if (fHits[i].rect.Contains(point)) {
			action = fHits[i].action;
			return true;
		}
	}
	action = DefaultAction();
	return action.type != ACT_NONE;
}


int
Row::HitIndexAt(BPoint point) const
{
	for (size_t i = fHits.size(); i-- > 0;) {
		if (fHits[i].rect.Contains(point))
			return i;
	}
	return -1;
}


void
Row::AddHit(const BRect& rect, const Action& action) const
{
	Hit hit;
	hit.rect = rect;
	hit.action = action;
	fHits.push_back(hit);
}


// ---- embeds ---------------------------------------------------------------

float
LayoutEmbed(const Embed& embed, float width, EmbedLayout& layout, bool inQuote,
	bool anchor)
{
	(void)inQuote;
	layout.width = width;
	layout.height = 0;
	layout.mediaHeight = 0;
	layout.quoteBox = BRect();
	switch (embed.kind) {
		case Embed::IMAGES:
		case Embed::VIDEO:
		case Embed::EXTERNAL:
			layout.mediaHeight = LayoutMedia(embed, width, layout, anchor);
			layout.height = layout.mediaHeight;
			break;
		case Embed::RECORD:
			layout.height = LayoutQuote(embed, width, layout, 0);
			break;
		case Embed::RECORD_WITH_MEDIA:
		{
			layout.mediaHeight = LayoutMedia(embed, width, layout, anchor);
			float top = layout.mediaHeight > 0 ? layout.mediaHeight + P(8) : 0;
			layout.height = top + LayoutQuote(embed, width, layout, top);
			break;
		}
		default:
			break;
	}
	return layout.height;
}


void
DrawEmbed(BView* view, const Embed& embed, EmbedLayout& layout, BPoint origin,
	const DrawContext& context, const Row* row, std::vector<Hit>& hits)
{
	const PostRow* postRow = dynamic_cast<const PostRow*>(row);
	const Post* post = postRow != nullptr ? postRow->fPost.get() : nullptr;
	switch (embed.kind) {
		case Embed::IMAGES:
		case Embed::VIDEO:
		case Embed::EXTERNAL:
			DrawMedia(view, embed, layout, origin, context, hits, post);
			break;
		case Embed::RECORD:
			DrawQuote(view, embed, layout, origin, context, hits);
			break;
		case Embed::RECORD_WITH_MEDIA:
			DrawMedia(view, embed, layout, origin, context, hits, post);
			DrawQuote(view, embed, layout, origin, context, hits);
			break;
		default:
			break;
	}
}


// ---- PostRow ----------------------------------------------------------------

PostRow::PostRow(PostRef post, Mode mode)
	:
	fPost(post),
	fMode(mode)
{
	fText.SetText(post->text, post->facets);
}


Action
PostRow::DefaultAction() const
{
	Action action;
	if (fMode == FEED) {
		action.type = ACT_OPEN_POST;
		action.post = fPost;
	}
	return action;
}


float
PostRow::Layout(float width)
{
	fWidth = width;
	if (fMode == ANCHOR) {
		float pad = P(16);
		fContentX = pad;
		fContentWidth = width - pad * 2;
		float y = P(12);
		fAvatarTop = y;
		fMetaTop = y;
		y += P(42) + P(12);
		fTextTop = y;
		if (!fText.IsEmpty()) {
			y += fText.Layout(Theme::Font(kTextLg), fContentWidth,
				LineHeight(kTextLg, 1.3f));
			y += P(4);
		}
		if (fPost->embed.kind != Embed::NONE) {
			fEmbedTop = y + P(8);
			y = fEmbedTop + LayoutEmbed(fPost->embed, fContentWidth, fEmbed,
				false, true) + P(4);
		}
		fTimeTop = y + P(12);
		y = fTimeTop + LineHeight(kTextSm, 1.3f) + P(12);
		fStatsTop = y;
		if (fPost->repostCount + fPost->quoteCount + fPost->likeCount > 0)
			y += P(48);
		fControlsTop = y + P(4);
		y = fControlsTop + P(32) + P(8);
		fHeight = y;
		return fHeight;
	}

	fContentX = P(70);
	fContentWidth = width - fContentX - P(15);
	float y = P(8);
	if (!fRepostedBy.empty() || fPinned)
		y += LineHeight(kTextSm, 1.15f) + P(4);
	y += P(1);
	fAvatarTop = y;
	fMetaTop = y;
	y += LineHeight(kTextMd, 1.15f) + P(4);
	if (!fReplyToName.empty()) {
		fReplyToTop = y;
		y += LineHeight(kTextSm, 1.3f) + P(4);
	}
	fTextTop = y;
	if (!fText.IsEmpty()) {
		y += fText.Layout(Theme::Font(kTextMd), fContentWidth,
			LineHeight(kTextMd, 1.3f));
		y += P(2);
	}
	if (fPost->embed.kind != Embed::NONE) {
		fEmbedTop = y + P(8);
		y = fEmbedTop + LayoutEmbed(fPost->embed, fContentWidth, fEmbed, false,
			false) + P(4);
	}
	fControlsTop = y + P(2);
	y = fControlsTop + P(28);
	if (!fThreadParent)
		y += P(8);
	fHeight = std::max(y, fAvatarTop + P(42) + P(8));
	return fHeight;
}


int
PostRow::FacetAt(BPoint point) const
{
	return fText.HitTest(BPoint(point.x - fContentX, point.y - fTextTop));
}


bool
PostRow::ActionAt(BPoint point, Action& action) const
{
	int facet = FacetAt(point);
	if (facet >= 0) {
		const Facet* f = fText.FacetAt(facet);
		if (f != nullptr) {
			switch (f->kind) {
				case Facet::LINK: action.type = ACT_OPEN_URL; break;
				case Facet::MENTION: action.type = ACT_OPEN_PROFILE; break;
				case Facet::TAG: action.type = ACT_SEARCH_TAG; break;
			}
			action.arg = f->value;
			return true;
		}
	}
	return Row::ActionAt(point, action);
}


void
PostRow::Draw(BView* view, const DrawContext& context)
{
	fHits.clear();
	const Post& post = *fPost;
	BRect bounds(0, 0, fWidth - 1, fHeight - 1);
	float avatarX = fMode == ANCHOR ? P(16) : P(18);
	float avatarSize = P(42);
	float centerX = avatarX + avatarSize / 2;

	if (fUnread) {
		view->SetHighColor(Theme::P().dark ? Theme::C(C25)
			: make_color(0xF5, 0xF9, 0xFF));
		view->FillRect(bounds);
	}
	if (fMode == FEED && context.Hover(bounds)) {
		view->SetHighColor(Theme::Hover());
		view->FillRect(bounds);
	}
	if (!fThreadChild && !fHideTopBorder) {
		view->SetHighColor(Theme::Border());
		view->StrokeLine(BPoint(0, 0), BPoint(fWidth - 1, 0));
	}
	if (fThreadChild)
		DrawThreadLine(view, centerX, 0, fAvatarTop - P(4));
	if (fThreadParent && fMode == FEED)
		DrawThreadLine(view, centerX, fAvatarTop + avatarSize + P(4), fHeight);

	view->SetDrawingMode(B_OP_OVER);

	// Reason: "Reposted by ..." / "Pinned".
	if (fMode == FEED && (!fRepostedBy.empty() || fPinned)) {
		float lineH = LineHeight(kTextSm, 1.15f);
		float top = P(8);
		float icon = P(13);
		DrawIcon(view, fPinned ? kIconPin : kIconRepostSmall,
			BPoint(fContentX, top + floor((lineH - icon) / 2)), icon,
			Theme::TextMedium());
		BFont font = Theme::Font(kTextSm, WEIGHT_MEDIUM);
		view->SetFont(&font);
		std::string label = fPinned ? std::string("Pinned")
			: "Reposted by " + fRepostedBy;
		float x = fContentX + icon + P(4);
		BRect textRect(x, top, x + std::min(font.StringWidth(label.c_str()),
			fContentWidth - icon - P(4)), top + lineH);
		bool hover = !fPinned && context.Hover(textRect);
		view->SetHighColor(Theme::TextMedium());
		float w = DrawTruncated(view, label, BPoint(x,
			BaselineIn(font, top, lineH)), fContentWidth - icon - P(4));
		if (hover) {
			float baseline = BaselineIn(font, top, lineH);
			view->StrokeLine(BPoint(x, baseline + 1), BPoint(x + w, baseline + 1));
		}
		if (!fPinned) {
			Action action;
			action.type = ACT_OPEN_PROFILE;
			action.arg = fRepostedByDid;
			AddHit(textRect, action);
		}
	}

	// Avatar.
	BRect avatarRect(avatarX, fAvatarTop, avatarX + avatarSize - 1,
		fAvatarTop + avatarSize - 1);
	DrawAvatar(view, post.author.avatar, avatarRect, context.listener);
	Action profile;
	profile.type = ACT_OPEN_PROFILE;
	profile.arg = post.author.did;
	AddHit(avatarRect, profile);

	BFont bold = Theme::Font(fMode == ANCHOR ? kTextLg : kTextMd, WEIGHT_SEMIBOLD);
	BFont regular = Theme::Font(kTextMd);
	view->SetDrawingMode(B_OP_OVER);

	if (fMode == ANCHOR) {
		float x = avatarX + avatarSize + P(10);
		float available = fWidth - x - P(16);
		float nameH = LineHeight(kTextLg, 1.3f);
		float handleH = LineHeight(kTextMd, 1.3f);
		float top = fAvatarTop + floor((avatarSize - nameH - handleH) / 2);
		view->SetFont(&bold);
		view->SetHighColor(Theme::Text());
		BRect nameRect(x, top, x + std::min(bold.StringWidth(
			post.author.Name().c_str()), available), top + nameH + handleH);
		float w = DrawTruncated(view, post.author.Name(),
			BPoint(x, BaselineIn(bold, top, nameH)), available);
		if (context.Hover(nameRect)) {
			float baseline = BaselineIn(bold, top, nameH);
			view->StrokeLine(BPoint(x, baseline + 1), BPoint(x + w, baseline + 1));
		}
		view->SetFont(&regular);
		view->SetHighColor(Theme::TextMedium());
		DrawTruncated(view, "@" + post.author.handle,
			BPoint(x, BaselineIn(regular, top + nameH, handleH)), available);
		AddHit(nameRect, profile);
	} else {
		float lineH = LineHeight(kTextMd, 1.15f);
		float baseline = BaselineIn(regular, fMetaTop, lineH);
		std::string time = std::string(" \xc2\xb7 ") + FormatAgo(post.indexedAt
			? post.indexedAt : post.createdAt);
		float timeW = regular.StringWidth(time.c_str());
		float x = fContentX;
		float right = fContentX + fContentWidth;
		std::string name = Truncate(bold, post.author.Name(),
			std::max(0.0f, right - x - timeW));
		float nameW = bold.StringWidth(name.c_str());
		BRect nameRect(x, fMetaTop, x + nameW, fMetaTop + lineH);
		view->SetFont(&bold);
		view->SetHighColor(Theme::Text());
		view->DrawString(name.c_str(), BPoint(x, baseline));
		if (context.Hover(nameRect))
			view->StrokeLine(BPoint(x, baseline + 1), BPoint(x + nameW, baseline + 1));
		x += nameW;
		view->SetFont(&regular);
		view->SetHighColor(Theme::TextMedium());
		std::string handle = std::string("\xc2\xa0@") + post.author.handle;
		float handleSpace = right - x - timeW;
		if (handleSpace > P(24)) {
			std::string shown = Truncate(regular, handle, handleSpace);
			view->DrawString(shown.c_str(), BPoint(x, baseline));
			nameRect.right = x + regular.StringWidth(shown.c_str());
			x = nameRect.right;
		}
		view->DrawString(time.c_str(), BPoint(x, baseline));
		AddHit(nameRect, profile);

		if (!fReplyToName.empty()) {
			float replyH = LineHeight(kTextSm, 1.3f);
			float icon = P(12);
			DrawIcon(view, kIconReplyTo, BPoint(fContentX,
				fReplyToTop + floor((replyH - icon) / 2)), icon,
				Theme::C(C500));
			BFont small = Theme::Font(kTextSm);
			view->SetFont(&small);
			view->SetHighColor(Theme::TextMedium());
			view->SetDrawingMode(B_OP_OVER);
			DrawTruncated(view, "Reply to " + fReplyToName,
				BPoint(fContentX + icon + P(4), BaselineIn(small, fReplyToTop,
					replyH)), fContentWidth - icon - P(4));
		}
	}

	// Text.
	if (!fText.IsEmpty()) {
		int hoverFacet = FacetAt(context.mouse);
		fText.Draw(view, BPoint(fContentX, fTextTop), Theme::Text(),
			Theme::Link(), hoverFacet);
	}

	// Embed.
	if (post.embed.kind != Embed::NONE) {
		DrawEmbed(view, post.embed, fEmbed, BPoint(fContentX, fEmbedTop),
			context, this, fHits);
	}

	const Palette& palette = Theme::P();
	bool big = fMode == ANCHOR;

	if (fMode == ANCHOR) {
		BFont small = Theme::Font(kTextSm);
		view->SetFont(&small);
		view->SetHighColor(Theme::TextMedium());
		view->SetDrawingMode(B_OP_OVER);
		view->DrawString(FormatFullTime(post.createdAt ? post.createdAt
			: post.indexedAt).c_str(), BPoint(fContentX,
			BaselineIn(small, fTimeTop, LineHeight(kTextSm, 1.3f))));

		if (post.repostCount + post.quoteCount + post.likeCount > 0) {
			view->SetHighColor(Theme::Border());
			view->StrokeLine(BPoint(fContentX, fStatsTop),
				BPoint(fContentX + fContentWidth, fStatsTop));
			view->StrokeLine(BPoint(fContentX, fStatsTop + P(48) - 1),
				BPoint(fContentX + fContentWidth, fStatsTop + P(48) - 1));
			float x = fContentX;
			BFont number = Theme::Font(kTextMd, WEIGHT_SEMIBOLD);
			float baseline = BaselineIn(regular, fStatsTop, P(48));
			auto stat = [&](int count, const char* one, const char* many) {
				if (count <= 0)
					return;
				std::string value = FormatCount(count);
				view->SetFont(&number);
				view->SetHighColor(Theme::Text());
				view->DrawString(value.c_str(), BPoint(x, baseline));
				x += number.StringWidth(value.c_str());
				std::string label = std::string(" ") + (count == 1 ? one : many);
				view->SetFont(&regular);
				view->SetHighColor(Theme::TextMedium());
				view->DrawString(label.c_str(), BPoint(x, baseline));
				x += regular.StringWidth(label.c_str()) + P(16);
			};
			stat(post.repostCount, "repost", "reposts");
			stat(post.quoteCount, "quote", "quotes");
			stat(post.likeCount, "like", "likes");
		}
	}

	// Controls.
	float groupWidth = std::min(P(320), fContentWidth - P(40));
	float slot = floor(groupWidth / 3);
	float left = fContentX - P(big ? 2 : 6);
	float top = fControlsTop;
	rgb_color idle = Theme::C(C500);

	Action action;
	action.post = fPost;

	action.type = ACT_REPLY;
	AddHit(DrawControl(view, kIconReply, post.replyCount, left, top, big, idle,
		false, context), action);

	bool reposted = !post.viewerRepost.empty();
	action.type = ACT_REPOST;
	AddHit(DrawControl(view, kIconRepost, post.repostCount, left + slot, top,
		big, reposted ? palette.positive500 : idle, reposted, context), action);

	bool liked = !post.viewerLike.empty();
	action.type = ACT_LIKE;
	AddHit(DrawControl(view, liked ? kIconHeartFilled : kIconHeart,
		post.likeCount, left + slot * 2, top, big,
		liked ? palette.like : idle, liked, context), action);

	float dotsWidth = P(5) * 2 + P(big ? 22 : 18);
	action.type = ACT_MORE;
	AddHit(DrawControl(view, kIconDots, 0, fContentX + fContentWidth - dotsWidth
		+ P(big ? 2 : 6), top, big, idle, false, context), action);
}
