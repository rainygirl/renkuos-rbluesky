#include "FeedView.h"

#include "ImageCache.h"
#include "Theme.h"

#include <Cursor.h>
#include <MessageRunner.h>
#include <ScrollBar.h>
#include <Window.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static const uint32 kMsgSpinner = 'spin';


FeedView::FeedView()
	:
	BView(BRect(0, 0, 100, 100), "feed", B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fScrollBar(nullptr),
	fContentHeight(0),
	fLayoutWidth(-1),
	fMouse(-10000, -10000),
	fHoverRow(-1),
	fHoverKey(-1),
	fPressRow(-1),
	fSpinnerRunner(nullptr)
{
	SetViewColor(B_TRANSPARENT_COLOR);
}


FeedView::~FeedView()
{
	delete fSpinnerRunner;
}


void
FeedView::SetScrollBar(BScrollBar* scrollBar)
{
	fScrollBar = scrollBar;
	_UpdateScrollBar();
}


void
FeedView::AttachedToWindow()
{
	BView::AttachedToWindow();
	SetEventMask(0, 0);
}


void
FeedView::DetachedFromWindow()
{
	delete fSpinnerRunner;
	fSpinnerRunner = nullptr;
}


void
FeedView::SetPage(const PageRef& page)
{
	if (fPage)
		fPage->scroll = Bounds().top;
	fPage = page;
	fLayoutWidth = -1;
	fHoverRow = -1;
	fHoverKey = -1;
	fPressRow = -1;
	_Layout();
	float target = page ? page->scroll : 0;
	target = std::max(0.0f, std::min(target,
		fContentHeight - Bounds().Height() - 1));
	BView::ScrollTo(BPoint(0, target));
	_UpdateScrollBar();
	_UpdateSpinner();
	Invalidate();
}


void
FeedView::RowsChanged(bool keepScroll)
{
	fLayoutWidth = -1;
	_Layout();
	if (!keepScroll)
		BView::ScrollTo(BPoint(0, 0));
	else if (Bounds().top > std::max(0.0f, fContentHeight - Bounds().Height() - 1))
		BView::ScrollTo(BPoint(0, std::max(0.0f,
			fContentHeight - Bounds().Height() - 1)));
	_UpdateScrollBar();
	_UpdateSpinner();
	fHoverKey = -1;
	Invalidate();
}


void
FeedView::_Layout()
{
	float width = Bounds().Width() + 1;
	if (!fPage) {
		fContentHeight = 0;
		return;
	}
	bool relayoutAll = width != fLayoutWidth;
	float y = 0;
	for (auto& row : fPage->rows) {
		if (relayoutAll || row->fWidth != width)
			row->fHeight = row->Layout(width);
		row->fTop = y;
		y += row->fHeight;
	}
	fLayoutWidth = width;
	fContentHeight = y;
}


void
FeedView::_UpdateScrollBar()
{
	if (fScrollBar == nullptr)
		return;
	float visible = Bounds().Height() + 1;
	float max = std::max(0.0f, fContentHeight - visible);
	fScrollBar->SetRange(0, max);
	fScrollBar->SetProportion(fContentHeight > 0
		? std::min(1.0f, visible / fContentHeight) : 1.0f);
	fScrollBar->SetSteps(Theme::Px(48), std::max(Theme::Px(48), visible - Theme::Px(64)));
	if (fScrollBar->Value() != Bounds().top)
		fScrollBar->SetValue(Bounds().top);
	if (getenv("RBLUESKY_DEBUG") != nullptr) {
		float min, max2;
		fScrollBar->GetRange(&min, &max2);
		fprintf(stderr, "scrollbar content=%g visible=%g range=%g..%g value=%g "
			"top=%g proportion=%g\n", fContentHeight, visible, min, max2,
			fScrollBar->Value(), Bounds().top, fScrollBar->Proportion());
	}
}


void
FeedView::InvalidateRow(const Row* row)
{
	if (row == nullptr)
		return;
	Invalidate(BRect(0, row->fTop, Bounds().right, row->fTop + row->fHeight));
}


void
FeedView::ScrollToRow(const Row* row)
{
	if (row == nullptr)
		return;
	float target = std::max(0.0f, std::min(row->fTop,
		fContentHeight - Bounds().Height() - 1));
	ScrollTo(BPoint(0, target));
}


int
FeedView::_RowAt(float y) const
{
	if (!fPage)
		return -1;
	const RowList& rows = fPage->rows;
	// Binary search on row tops.
	int low = 0, high = (int)rows.size() - 1;
	while (low <= high) {
		int mid = (low + high) / 2;
		const Row* row = rows[mid].get();
		if (y < row->fTop)
			high = mid - 1;
		else if (y >= row->fTop + row->fHeight)
			low = mid + 1;
		else
			return mid;
	}
	return -1;
}


void
FeedView::Draw(BRect updateRect)
{
	SetHighColor(Theme::Bg());
	FillRect(updateRect);
	if (!fPage)
		return;

	std::lock_guard<std::recursive_mutex> lock(ImageCache::Get().DrawLock());
	int first = _RowAt(std::max(0.0f, updateRect.top));
	if (first < 0)
		first = 0;
	const RowList& rows = fPage->rows;
	DrawContext context;
	context.listener = BMessenger(this);
	for (size_t i = first; i < rows.size(); i++) {
		Row* row = rows[i].get();
		if (row->fTop > updateRect.bottom)
			break;
		if (row->fTop + row->fHeight < updateRect.top)
			continue;
		context.mouse = (int)i == fHoverRow
			? BPoint(fMouse.x, fMouse.y - row->fTop) : BPoint(-10000, -10000);
		PushState();
		SetOrigin(0, row->fTop);
		row->Draw(this, context);
		PopState();
	}
}


void
FeedView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	float anchorTop = -1;
	float offset = 0;
	int anchor = _RowAt(Bounds().top);
	if (anchor >= 0) {
		anchorTop = fPage->rows[anchor]->fTop;
		offset = Bounds().top - anchorTop;
	}
	if (width + 1 != fLayoutWidth) {
		_Layout();
		if (anchor >= 0)
			BView::ScrollTo(BPoint(0, std::max(0.0f,
				fPage->rows[anchor]->fTop + offset)));
		Invalidate();
	}
	_UpdateScrollBar();
	_CheckNearEnd();
}


void
FeedView::ScrollTo(BPoint where)
{
	float max = std::max(0.0f, fContentHeight - Bounds().Height() - 1);
	where.x = 0;
	where.y = std::max(0.0f, std::min(where.y, max));
	BView::ScrollTo(where);
	if (fScrollBar != nullptr && fScrollBar->Value() != where.y)
		fScrollBar->SetValue(where.y);
	if (fPage)
		fPage->scroll = where.y;
	_CheckNearEnd();
}


void
FeedView::_CheckNearEnd()
{
	if (!fPage || fPage->loading || fPage->end || fPage->cursor.empty())
		return;
	if (Bounds().bottom > fContentHeight - Bounds().Height() * 1.5f && onNearEnd)
		onNearEnd();
}


void
FeedView::_UpdateHover(BPoint where)
{
	fMouse = where;
	if (!fPage)
		return;
	int rowIndex = _RowAt(where.y);
	bool link = false;
	// What is hovered inside the row -- which hit rect, which text facet --
	// changes how it looks, so the row is redrawn when that changes.
	int hitKey = -1;
	if (rowIndex >= 0) {
		Row* row = fPage->rows[rowIndex].get();
		BPoint local(where.x, where.y - row->fTop);
		Action action;
		link = row->ActionAt(local, action);
		hitKey = (row->HitIndexAt(local) + 1) * 1024 + row->FacetAt(local) + 1;
	}
	if (rowIndex != fHoverRow || hitKey != fHoverKey) {
		if (fHoverRow >= 0 && fHoverRow < (int)fPage->rows.size())
			InvalidateRow(fPage->rows[fHoverRow].get());
		if (rowIndex >= 0)
			InvalidateRow(fPage->rows[rowIndex].get());
		fHoverRow = rowIndex;
		fHoverKey = hitKey;
	}
	static BCursor sLink(B_CURSOR_ID_FOLLOW_LINK);
	SetViewCursor(link ? &sLink : B_CURSOR_SYSTEM_DEFAULT);
}


void
FeedView::MouseMoved(BPoint where, uint32 transit, const BMessage* dragMessage)
{
	if (transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW) {
		if (fHoverRow >= 0 && fPage && fHoverRow < (int)fPage->rows.size())
			InvalidateRow(fPage->rows[fHoverRow].get());
		fHoverRow = -1;
		fHoverKey = -1;
		fMouse = BPoint(-10000, -10000);
		return;
	}
	_UpdateHover(where);
}


void
FeedView::MouseDown(BPoint where)
{
	MakeFocus(true);
	SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
	fPressRow = _RowAt(where.y);
	fPressPoint = where;
}


void
FeedView::MouseUp(BPoint where)
{
	int rowIndex = _RowAt(where.y);
	if (rowIndex < 0 || rowIndex != fPressRow || !fPage) {
		fPressRow = -1;
		return;
	}
	fPressRow = -1;
	if (fabs(where.x - fPressPoint.x) > 6 || fabs(where.y - fPressPoint.y) > 6)
		return;
	Row* row = fPage->rows[rowIndex].get();
	Action action;
	if (row->ActionAt(BPoint(where.x, where.y - row->fTop), action)
		&& onAction) {
		// The page may be replaced by the action; copy what we need first.
		BPoint screen = ConvertToScreen(where);
		onAction(action, screen);
	}
}


void
FeedView::KeyDown(const char* bytes, int32 numBytes)
{
	if (numBytes != 1) {
		BView::KeyDown(bytes, numBytes);
		return;
	}
	float page = Bounds().Height() - Theme::Px(64);
	float top = Bounds().top;
	switch (bytes[0]) {
		case B_UP_ARROW: ScrollTo(BPoint(0, top - Theme::Px(48))); break;
		case B_DOWN_ARROW: ScrollTo(BPoint(0, top + Theme::Px(48))); break;
		case B_PAGE_UP: ScrollTo(BPoint(0, top - page)); break;
		case B_PAGE_DOWN:
		case B_SPACE: ScrollTo(BPoint(0, top + page)); break;
		case B_HOME: ScrollTo(BPoint(0, 0)); break;
		case B_END: ScrollTo(BPoint(0, fContentHeight)); break;
		default: BView::KeyDown(bytes, numBytes);
	}
}


void
FeedView::_UpdateSpinner()
{
	bool spinning = false;
	if (fPage) {
		for (auto& row : fPage->rows) {
			StatusRow* status = dynamic_cast<StatusRow*>(row.get());
			if (status != nullptr && status->fKind == StatusRow::LOADING) {
				spinning = true;
				break;
			}
		}
	}
	if (spinning && fSpinnerRunner == nullptr && Window() != nullptr) {
		BMessage tick(kMsgSpinner);
		fSpinnerRunner = new BMessageRunner(BMessenger(this), &tick, 100000);
	} else if (!spinning) {
		delete fSpinnerRunner;
		fSpinnerRunner = nullptr;
	}
}


void
FeedView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgImageReady:
			Invalidate();
			break;
		case kMsgSpinner:
			if (fPage) {
				bool any = false;
				for (auto& row : fPage->rows) {
					StatusRow* status = dynamic_cast<StatusRow*>(row.get());
					if (status != nullptr && status->fKind == StatusRow::LOADING) {
						status->fSpinnerPhase = (status->fSpinnerPhase + 1) % 12;
						InvalidateRow(status);
						any = true;
					}
				}
				if (!any)
					_UpdateSpinner();
			}
			break;
		case B_MOUSE_WHEEL_CHANGED:
		{
			float delta;
			if (message->FindFloat("be:wheel_delta_y", &delta) == B_OK)
				ScrollTo(BPoint(0, Bounds().top + delta * Theme::Px(64)));
			break;
		}
		default:
			BView::MessageReceived(message);
	}
}
