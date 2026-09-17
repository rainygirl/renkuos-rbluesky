#ifndef RBLUESKY_MODEL_H
#define RBLUESKY_MODEL_H

#include <ctime>
#include <memory>
#include <string>
#include <vector>

class Json;

struct Facet {
	enum Kind { LINK, MENTION, TAG };
	int			byteStart = 0;
	int			byteEnd = 0;
	Kind		kind = LINK;
	std::string	value;			// uri, did or tag
};

struct Author {
	std::string	did;
	std::string	handle;
	std::string	displayName;
	std::string	avatar;
	std::string	followingUri;	// viewer.following

	std::string	Name() const
					{ return displayName.empty() ? handle : displayName; }
	void		Parse(const Json& json);
};

struct ImageRef {
	std::string	thumb;
	std::string	fullsize;
	std::string	alt;
	int			width = 0;		// aspectRatio, 0 when unknown
	int			height = 0;
};

struct ExternalRef {
	std::string	uri;
	std::string	title;
	std::string	description;
	std::string	thumb;
};

struct Post;

struct Embed {
	enum Kind { NONE, IMAGES, EXTERNAL, RECORD, RECORD_WITH_MEDIA, VIDEO };
	Kind					kind = NONE;
	std::vector<ImageRef>	images;		// IMAGES, or VIDEO thumbnail as [0]
	ExternalRef				external;
	std::shared_ptr<Post>	record;		// quoted post
	bool					recordMissing = false;	// not found / blocked / detached
	std::string				recordNotice;

	void		Parse(const Json& json);
};

struct Post {
	std::string				uri;
	std::string				cid;
	Author					author;
	std::string				text;
	std::vector<Facet>		facets;
	time_t					createdAt = 0;
	time_t					indexedAt = 0;
	std::string				replyParentUri;
	std::string				replyParentCid;
	std::string				replyRootUri;
	std::string				replyRootCid;
	Embed					embed;
	int						replyCount = 0;
	int						repostCount = 0;
	int						likeCount = 0;
	int						quoteCount = 0;
	std::string				viewerLike;
	std::string				viewerRepost;

	// A PostView (app.bsky.feed.defs#postView), or an embed's viewRecord
	// when `isEmbedRecord` (text lives in `value`, embeds in `embeds`).
	void		Parse(const Json& json, bool isEmbedRecord = false);
	void		ParseRecord(const Json& record);
};

typedef std::shared_ptr<Post> PostRef;

struct FeedItem {
	PostRef		post;
	PostRef		parent;			// shown above the post in the feed slice
	std::string	parentAuthorName;	// "Reply to ..." when parent isn't shown
	std::string	repostedBy;		// reason repost display name
	std::string	repostedByDid;
	bool		pinned = false;

	void		Parse(const Json& json);
};

struct Profile {
	Author		author;
	std::string	description;
	std::string	banner;
	int			followers = 0;
	int			follows = 0;
	int			posts = 0;
	bool		followedBy = false;
	std::vector<Facet> descriptionFacets;

	void		Parse(const Json& json);
};

struct Notification {
	std::string	reason;			// like, repost, follow, reply, mention, quote...
	std::vector<Author> authors;	// grouped
	std::string	subjectUri;
	std::string	uri;
	time_t		indexedAt = 0;
	bool		isRead = true;
	PostRef		post;			// reply/mention/quote: the notification post;
								// like/repost: the subject post
};

struct FeedInfo {
	std::string	uri;			// empty for the Following timeline
	std::string	name;
};

time_t ParseIsoTime(const std::string& value);
// "now", "12m", "3h", "5d", "Sep 17", "Sep 17, 2025" -- Bluesky's short ago().
std::string FormatAgo(time_t when);
// "3:42 PM · Sep 17, 2026" for the thread anchor post.
std::string FormatFullTime(time_t when);
// 1234 -> "1.2K", like Bluesky's formatCount().
std::string FormatCount(int count);
std::string RkeyOf(const std::string& atUri);
// at://did/app.bsky.feed.post/rkey -> https://bsky.app/profile/did/post/rkey
std::string WebUrlOf(const std::string& atUri, const std::string& handle);

#endif
