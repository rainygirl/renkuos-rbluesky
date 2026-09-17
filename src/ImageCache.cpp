#include "ImageCache.h"

#include "Http.h"
#include "StbImage.h"
#include "Worker.h"

#include <Bitmap.h>
#include <DataIO.h>
#include <TranslationUtils.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static const size_t kMaxBitmaps = 600;
static const size_t kMaxRawBytes = 24 * 1024 * 1024;

// One HTTP connection per image thread, kept alive between images.
static thread_local HttpClient* tHttp = nullptr;


ImageCache&
ImageCache::Get()
{
	static ImageCache sInstance;
	return sInstance;
}


ImageCache::ImageCache()
	:
	fWorker(new Worker(2)),
	fRawCache(new std::map<std::string, std::string>),
	fRawBytes(0)
{
}


void
ImageCache::Shutdown()
{
	delete fWorker;
	fWorker = nullptr;
	std::lock_guard<std::recursive_mutex> lock(fLock);
	for (auto& entry : fEntries)
		delete entry.second.bitmap;
	fEntries.clear();
}


BBitmap*
ImageCache::Lookup(const std::string& url, int width, int height, float radius,
	bool circle, const BMessenger& listener)
{
	if (url.empty() || width <= 0 || height <= 0 || fWorker == nullptr)
		return nullptr;

	char suffix[64];
	snprintf(suffix, sizeof(suffix), "#%dx%d/%g/%d", width, height, radius,
		circle ? 1 : 0);
	std::string key = url + suffix;

	std::lock_guard<std::recursive_mutex> lock(fLock);
	auto found = fEntries.find(key);
	if (found != fEntries.end()) {
		fLru.erase(found->second.lru);
		fLru.push_front(key);
		found->second.lru = fLru.begin();
		return found->second.bitmap;
	}
	fListeners.insert(listener);
	if (fPending.count(key) != 0 || fFailed.count(key) != 0)
		return nullptr;
	fPending.insert(key);
	// Newest requests first: what was just scrolled into view matters more
	// than what scrolled past while it was loading.
	fWorker->Post([this, key, url, width, height, radius, circle]() {
		_Load(key, url, width, height, radius, circle);
	}, true);
	return nullptr;
}


// Area-averaging scale of the `src` region into a width x height RGBA buffer.
static void
ScaleInto(const uint8* src, int srcBpr, int srcW, int srcH, float cropX,
	float cropY, float cropW, float cropH, uint8* dst, int dstBpr, int width,
	int height)
{
	float stepX = cropW / width;
	float stepY = cropH / height;
	for (int y = 0; y < height; y++) {
		float sy0 = cropY + y * stepY;
		float sy1 = sy0 + stepY;
		int iy0 = std::max(0, (int)floor(sy0));
		int iy1 = std::min(srcH, std::max(iy0 + 1, (int)ceil(sy1)));
		uint8* out = dst + y * dstBpr;
		for (int x = 0; x < width; x++) {
			float sx0 = cropX + x * stepX;
			float sx1 = sx0 + stepX;
			int ix0 = std::max(0, (int)floor(sx0));
			int ix1 = std::min(srcW, std::max(ix0 + 1, (int)ceil(sx1)));
			unsigned b = 0, g = 0, r = 0, count = 0;
			// Sample at most a 6x6 grid inside big footprints; plenty for
			// thumbnails and much cheaper on the Atom.
			int stepSx = std::max(1, (ix1 - ix0) / 6);
			int stepSy = std::max(1, (iy1 - iy0) / 6);
			for (int sy = iy0; sy < iy1; sy += stepSy) {
				const uint8* row = src + sy * srcBpr;
				for (int sx = ix0; sx < ix1; sx += stepSx) {
					const uint8* p = row + sx * 4;
					b += p[0];
					g += p[1];
					r += p[2];
					count++;
				}
			}
			if (count == 0)
				count = 1;
			out[x * 4] = b / count;
			out[x * 4 + 1] = g / count;
			out[x * 4 + 2] = r / count;
			out[x * 4 + 3] = 255;
		}
	}
}


// Coverage (0..1) of pixel (x, y) inside a rounded rect with the given radius,
// sampled 4x4 for smooth edges.
static float
Coverage(int x, int y, int width, int height, float radius, bool topOnly)
{
	if (radius <= 0)
		return 1;
	float cx, cy;
	bool corner = true;
	if (x < radius && y < radius) {
		cx = radius;
		cy = radius;
	} else if (x >= width - radius && y < radius) {
		cx = width - radius;
		cy = radius;
	} else if (topOnly) {
		corner = false;
	} else if (x < radius && y >= height - radius) {
		cx = radius;
		cy = height - radius;
	} else if (x >= width - radius && y >= height - radius) {
		cx = width - radius;
		cy = height - radius;
	} else
		corner = false;
	if (!corner)
		return 1;
	int inside = 0;
	for (int sy = 0; sy < 4; sy++) {
		for (int sx = 0; sx < 4; sx++) {
			float px = x + (sx + 0.5f) / 4;
			float py = y + (sy + 0.5f) / 4;
			float dx = px - cx, dy = py - cy;
			bool inCornerBox = (px < radius || px > width - radius)
				&& (py < radius || (!topOnly && py > height - radius));
			if (!inCornerBox || dx * dx + dy * dy <= radius * radius)
				inside++;
		}
	}
	return inside / 16.0f;
}


void
ImageCache::_Load(const std::string& key, const std::string& url, int width,
	int height, float radius, bool circle)
{
	std::string data;
	{
		std::lock_guard<std::recursive_mutex> lock(fLock);
		auto found = fRawCache->find(url);
		if (found != fRawCache->end())
			data = found->second;
	}
	if (data.empty()) {
		if (tHttp == nullptr)
			tHttp = new HttpClient;
		// Without a format suffix the CDN may answer WebP, which needs a
		// translator many systems lack; "@jpeg" asks for JPEG explicitly.
		std::string fetchUrl = url;
		if (fetchUrl.compare(0, 24, "https://cdn.bsky.app/img") == 0
			&& fetchUrl.find('@', fetchUrl.rfind('/')) == std::string::npos)
			fetchUrl += "@jpeg";
		HttpResponse response = tHttp->Request("GET", fetchUrl);
		if (getenv("RBLUESKY_DEBUG") != nullptr) {
			fprintf(stderr, "image %s: status %d, %zu bytes, error '%s'\n",
				url.c_str(), response.status, response.body.size(),
				response.error.c_str());
		}
		if (response.status != 200 || response.body.empty()) {
			std::lock_guard<std::recursive_mutex> lock(fLock);
			fPending.erase(key);
			fFailed.insert(key);
			return;
		}
		data.swap(response.body);
		std::lock_guard<std::recursive_mutex> lock(fLock);
		if (fRawCache->find(url) == fRawCache->end()) {
			(*fRawCache)[url] = data;
			fRawLru.push_front(url);
			fRawBytes += data.size();
			while (fRawBytes > kMaxRawBytes && !fRawLru.empty()) {
				auto old = fRawCache->find(fRawLru.back());
				if (old != fRawCache->end()) {
					fRawBytes -= old->second.size();
					fRawCache->erase(old);
				}
				fRawLru.pop_back();
			}
		}
	}

	BBitmap* decoded = nullptr;
	if (getenv("RBLUESKY_NO_TRANSLATORS") == nullptr) {
		BMemoryIO io(data.data(), data.size());
		decoded = BTranslationUtils::GetBitmap(&io);
	}
	// Systems without the JPEG/PNG translators still get their images.
	if (decoded == nullptr)
		decoded = DecodeWithStb(data);
	if (getenv("RBLUESKY_DEBUG") != nullptr)
		fprintf(stderr, "image %s: decoded %s\n", url.c_str(),
			decoded != nullptr ? "yes" : "no");
	if (decoded == nullptr) {
		std::lock_guard<std::recursive_mutex> lock(fLock);
		fPending.erase(key);
		fFailed.insert(key);
		return;
	}

	BBitmap* source = decoded;
	if (decoded->ColorSpace() != B_RGBA32 && decoded->ColorSpace() != B_RGB32) {
		source = new BBitmap(decoded->Bounds(), B_RGBA32);
		source->ImportBits(decoded);
		delete decoded;
	}

	int srcW = source->Bounds().IntegerWidth() + 1;
	int srcH = source->Bounds().IntegerHeight() + 1;
	// Cover: crop the source to the target aspect ratio, centered.
	float targetAspect = (float)width / height;
	float cropW = srcW, cropH = srcH;
	if ((float)srcW / srcH > targetAspect)
		cropW = srcH * targetAspect;
	else
		cropH = srcW / targetAspect;
	float cropX = (srcW - cropW) / 2;
	float cropY = (srcH - cropH) / 2;

	BBitmap* result = new BBitmap(BRect(0, 0, width - 1, height - 1), B_RGBA32);
	ScaleInto((const uint8*)source->Bits(), source->BytesPerRow(), srcW, srcH,
		cropX, cropY, cropW, cropH, (uint8*)result->Bits(),
		result->BytesPerRow(), width, height);
	delete source;

	// A negative radius rounds only the top corners (link card thumbnails).
	bool topOnly = !circle && radius < 0;
	float r = circle ? std::min(width, height) / 2.0f : fabs(radius);
	if (r > 0) {
		uint8* bits = (uint8*)result->Bits();
		int bpr = result->BytesPerRow();
		int span = (int)ceil(r) + 1;
		for (int y = 0; y < height; y++) {
			bool edgeRow = y < span || y >= height - span;
			for (int x = 0; x < width; x++) {
				if (!edgeRow && x >= span && x < width - span)
					continue;
				float coverage = Coverage(x, y, width, height, r, topOnly);
				bits[y * bpr + x * 4 + 3] = (uint8)(255 * coverage);
			}
		}
	}

	_Store(key, result);
}


void
ImageCache::_Store(const std::string& key, BBitmap* bitmap)
{
	std::set<BMessenger> listeners;
	{
		std::lock_guard<std::recursive_mutex> lock(fLock);
		fPending.erase(key);
		fLru.push_front(key);
		Entry entry;
		entry.bitmap = bitmap;
		entry.lru = fLru.begin();
		fEntries[key] = entry;
		// Views hold DrawLock() while drawing, so nothing on screen is
		// mid-draw when the least recently looked-up bitmaps go.
		while (fEntries.size() > kMaxBitmaps) {
			auto old = fEntries.find(fLru.back());
			fLru.pop_back();
			if (old != fEntries.end()) {
				delete old->second.bitmap;
				fEntries.erase(old);
			}
		}
		listeners = fListeners;
	}
	BMessage message(kMsgImageReady);
	for (const BMessenger& listener : listeners)
		listener.SendMessage(&message);
}
