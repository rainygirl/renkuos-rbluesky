#ifndef RBLUESKY_IMAGE_CACHE_H
#define RBLUESKY_IMAGE_CACHE_H

#include <Messenger.h>

#include <list>
#include <map>
#include <mutex>
#include <set>
#include <string>

class BBitmap;
class Worker;

static const uint32 kMsgImageReady = 'imgR';

// Downloads images from cdn.bsky.app on two background threads, scales them
// to the exact size they are drawn at (cover crop), and masks the corners --
// a circle for avatars, `radius` for everything else -- into B_RGBA32 so a
// plain DrawBitmap with B_OP_ALPHA gives the web client's rounded look.
class ImageCache {
public:
	static ImageCache&	Get();

	// Returns the bitmap if ready (owned by the cache, valid until the next
	// call on the UI thread that evicts), else queues it and returns NULL.
	// `listener` receives kMsgImageReady when it arrives.
	BBitmap*			Lookup(const std::string& url, int width, int height,
							float radius, bool circle,
							const BMessenger& listener);

	void				Shutdown();

	// Hold for the duration of a Draw() that uses bitmaps from Lookup(), so a
	// background store cannot evict one mid-draw.
	std::recursive_mutex& DrawLock() { return fLock; }

private:
						ImageCache();

	struct Entry {
		BBitmap*		bitmap;
		std::list<std::string>::iterator lru;
	};

	void				_Load(const std::string& key, const std::string& url,
							int width, int height, float radius, bool circle);
	void				_Store(const std::string& key, BBitmap* bitmap);

	std::recursive_mutex fLock;
	std::map<std::string, Entry> fEntries;
	std::list<std::string> fLru;
	std::set<std::string> fPending;
	std::set<std::string> fFailed;
	std::set<BMessenger> fListeners;
	Worker*				fWorker;
	std::map<std::string, std::string>* fRawCache;
	std::list<std::string> fRawLru;
	size_t				fRawBytes;
};

#endif
