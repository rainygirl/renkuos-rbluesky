#include "Loaders.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>

static const char* kDiscoverFeed
	= "at://did:plc:z72i7hdynmk6r22z27h6tvur/app.bsky.feed.generator/whats-hot";


static void
AppendFeedItems(const Json& feed, RowList& rows)
{
	for (const Json& item : feed.Items()) {
		FeedItem feedItem;
		feedItem.Parse(item);
		if (feedItem.parent) {
			std::unique_ptr<PostRow> parent(new PostRow(feedItem.parent));
			parent->fThreadParent = true;
			rows.push_back(std::move(parent));
			std::unique_ptr<PostRow> child(new PostRow(feedItem.post));
			child->fThreadChild = true;
			rows.push_back(std::move(child));
			continue;
		}
		std::unique_ptr<PostRow> row(new PostRow(feedItem.post));
		row->fRepostedBy = feedItem.repostedBy;
		row->fRepostedByDid = feedItem.repostedByDid;
		row->fPinned = feedItem.pinned;
		row->fReplyToName = feedItem.parentAuthorName;
		rows.push_back(std::move(row));
	}
}


LoadResult
LoadTimeline(Api& api, const std::string& feedUri, const std::string& cursor)
{
	LoadResult result;
	Json json;
	if (feedUri.empty()) {
		json = api.Get("app.bsky.feed.getTimeline",
			{ { "limit", "30" }, { "cursor", cursor } }, result.error);
	} else {
		json = api.Get("app.bsky.feed.getFeed",
			{ { "feed", feedUri }, { "limit", "30" }, { "cursor", cursor } },
			result.error);
	}
	if (!result.error.Empty())
		return result;
	AppendFeedItems(json["feed"], result.rows);
	result.cursor = json["cursor"].Str();
	return result;
}


LoadResult
LoadAuthorFeed(Api& api, const std::string& actor, int tab,
	const std::string& cursor, const std::string& selfDid)
{
	LoadResult result;
	if (cursor.empty()) {
		Json profile = api.Get("app.bsky.actor.getProfile", { { "actor", actor } },
			result.error);
		if (!result.error.Empty())
			return result;
		result.profile = std::make_shared<Profile>();
		result.profile->Parse(profile);
		std::unique_ptr<ProfileHeaderRow> header(new ProfileHeaderRow(
			*result.profile, result.profile->author.did == selfDid));
		header->fTab = tab;
		result.rows.push_back(std::move(header));
	}
	static const char* kFilters[] = { "posts_and_author_threads",
		"posts_with_replies", "posts_with_media" };
	Json json = api.Get("app.bsky.feed.getAuthorFeed",
		{ { "actor", actor }, { "limit", "30" },
			{ "filter", kFilters[std::max(0, std::min(tab, 2))] },
			{ "includePins", cursor.empty() && tab == 0 ? "true" : "" },
			{ "cursor", cursor } }, result.error);
	if (!result.error.Empty())
		return result;
	AppendFeedItems(json["feed"], result.rows);
	result.cursor = json["cursor"].Str();
	return result;
}


static void
FetchPosts(Api& api, const std::vector<std::string>& uris,
	std::map<std::string, PostRef>& posts)
{
	for (size_t start = 0; start < uris.size(); start += 25) {
		Params params;
		for (size_t i = start; i < uris.size() && i < start + 25; i++)
			params.push_back(std::make_pair("uris", uris[i]));
		ApiError error;
		Json json = api.Get("app.bsky.feed.getPosts", params, error);
		for (const Json& item : json["posts"].Items()) {
			PostRef post = std::make_shared<Post>();
			post->Parse(item);
			posts[post->uri] = post;
		}
	}
}


LoadResult
LoadNotifications(Api& api, const std::string& cursor)
{
	LoadResult result;
	Json json = api.Get("app.bsky.notification.listNotifications",
		{ { "limit", "40" }, { "cursor", cursor } }, result.error);
	if (!result.error.Empty())
		return result;

	std::vector<Notification> notifications;
	std::map<std::string, size_t> groups;
	std::vector<std::string> uris;
	std::set<std::string> wanted;

	for (const Json& item : json["notifications"].Items()) {
		std::string reason = item["reason"].Str();
		Author author;
		author.Parse(item["author"]);
		time_t indexedAt = ParseIsoTime(item["indexedAt"].Str());
		std::string subject = item["reasonSubject"].Str();
		std::string uri = item["uri"].Str();
		bool groupable = reason == "like" || reason == "repost"
			|| reason == "follow" || reason == "like-via-repost"
			|| reason == "repost-via-repost";
		if (groupable) {
			std::string key = reason + "|" + subject;
			auto found = groups.find(key);
			if (found != groups.end()) {
				Notification& group = notifications[found->second];
				if (labs((long)(group.indexedAt - indexedAt)) < 48 * 3600) {
					bool known = false;
					for (const Author& a : group.authors)
						known = known || a.did == author.did;
					if (!known)
						group.authors.push_back(author);
					if (!item["isRead"].Boolean(true))
						group.isRead = false;
					continue;
				}
			}
			groups[key] = notifications.size();
		}
		Notification notification;
		notification.reason = reason;
		notification.authors.push_back(author);
		notification.subjectUri = subject;
		notification.uri = uri;
		notification.indexedAt = indexedAt;
		notification.isRead = item["isRead"].Boolean(true);
		notifications.push_back(notification);

		std::string postUri = groupable ? subject : uri;
		if (reason != "follow" && !postUri.empty()
			&& postUri.find("/app.bsky.feed.post/") != std::string::npos
			&& wanted.insert(postUri).second)
			uris.push_back(postUri);
	}

	std::map<std::string, PostRef> posts;
	FetchPosts(api, uris, posts);

	for (Notification& notification : notifications) {
		const std::string& reason = notification.reason;
		bool isPost = reason == "reply" || reason == "mention"
			|| reason == "quote";
		std::string postUri = isPost ? notification.uri : notification.subjectUri;
		auto found = posts.find(postUri);
		if (found != posts.end())
			notification.post = found->second;
		if (isPost) {
			if (!notification.post)
				continue;
			std::unique_ptr<PostRow> row(new PostRow(notification.post));
			row->fUnread = !notification.isRead;
			result.rows.push_back(std::move(row));
			continue;
		}
		if (reason == "starterpack-joined" || reason == "verified"
			|| reason == "unverified")
			continue;
		result.rows.push_back(std::unique_ptr<Row>(
			new NotificationRow(notification)));
	}
	result.cursor = json["cursor"].Str();

	if (cursor.empty()) {
		Json body = Json::MakeObject();
		body.Set("seenAt", NowIso());
		ApiError ignored;
		api.Post("app.bsky.notification.updateSeen", body, ignored);
	}
	return result;
}


LoadResult
LoadThread(Api& api, const std::string& uri)
{
	LoadResult result;
	Json json = api.Get("app.bsky.feed.getPostThread",
		{ { "uri", uri }, { "depth", "6" }, { "parentHeight", "80" } },
		result.error);
	if (!result.error.Empty())
		return result;
	const Json& thread = json["thread"];
	if (thread["$type"].Str() != "app.bsky.feed.defs#threadViewPost") {
		result.error.code = "NotFound";
		result.error.message = "Post not found";
		return result;
	}

	std::vector<PostRef> parents;
	const Json* parent = &thread["parent"];
	while (parent->IsObject()
		&& (*parent)["$type"].Str() == "app.bsky.feed.defs#threadViewPost") {
		PostRef post = std::make_shared<Post>();
		post->Parse((*parent)["post"]);
		parents.push_back(post);
		parent = &(*parent)["parent"];
	}
	std::reverse(parents.begin(), parents.end());
	for (size_t i = 0; i < parents.size(); i++) {
		std::unique_ptr<PostRow> row(new PostRow(parents[i]));
		row->fThreadParent = true;
		row->fThreadChild = i > 0;
		result.rows.push_back(std::move(row));
	}

	PostRef anchor = std::make_shared<Post>();
	anchor->Parse(thread["post"]);
	std::unique_ptr<PostRow> anchorRow(new PostRow(anchor, PostRow::ANCHOR));
	anchorRow->fThreadChild = !parents.empty();
	result.anchorIndex = result.rows.size();
	result.rows.push_back(std::move(anchorRow));

	// Replies: the author's own first, then by likes, as the app sorts them.
	std::vector<const Json*> replies;
	for (const Json& reply : thread["replies"].Items()) {
		if (reply["$type"].Str() == "app.bsky.feed.defs#threadViewPost")
			replies.push_back(&reply);
	}
	std::string authorDid = anchor->author.did;
	std::stable_sort(replies.begin(), replies.end(),
		[&](const Json* a, const Json* b) {
			bool ownA = (*a)["post"]["author"]["did"].Str() == authorDid;
			bool ownB = (*b)["post"]["author"]["did"].Str() == authorDid;
			if (ownA != ownB)
				return ownA;
			return (*a)["post"]["likeCount"].Int() > (*b)["post"]["likeCount"].Int();
		});

	for (const Json* reply : replies) {
		const Json* current = reply;
		for (int depth = 0; current != nullptr && depth < 4; depth++) {
			PostRef post = std::make_shared<Post>();
			post->Parse((*current)["post"]);
			std::unique_ptr<PostRow> row(new PostRow(post));
			row->fThreadChild = depth > 0;
			const Json& next = (*current)["replies"][0];
			bool hasNext = depth < 3
				&& next["$type"].Str() == "app.bsky.feed.defs#threadViewPost";
			row->fThreadParent = hasNext;
			result.rows.push_back(std::move(row));
			current = hasNext ? &next : nullptr;
		}
	}
	return result;
}


LoadResult
LoadSearch(Api& api, const std::string& query, int tab,
	const std::string& cursor, const std::string& selfDid)
{
	LoadResult result;
	if (query.empty()) {
		if (cursor.empty())
			result.rows.push_back(std::unique_ptr<Row>(
				new StatusRow(StatusRow::TITLE, "Suggested accounts")));
		Json json = api.Get("app.bsky.actor.getSuggestions",
			{ { "limit", "25" }, { "cursor", cursor } }, result.error);
		for (const Json& actor : json["actors"].Items()) {
			Author author;
			author.Parse(actor);
			std::unique_ptr<ActorRow> row(new ActorRow(author,
				actor["description"].Str()));
			row->fSelf = author.did == selfDid;
			result.rows.push_back(std::move(row));
		}
		result.cursor = json["cursor"].Str();
		return result;
	}
	if (tab == 2) {
		Json json = api.Get("app.bsky.actor.searchActors",
			{ { "q", query }, { "limit", "25" }, { "cursor", cursor } },
			result.error);
		for (const Json& actor : json["actors"].Items()) {
			Author author;
			author.Parse(actor);
			std::unique_ptr<ActorRow> row(new ActorRow(author,
				actor["description"].Str()));
			row->fSelf = author.did == selfDid;
			result.rows.push_back(std::move(row));
		}
		result.cursor = json["cursor"].Str();
		return result;
	}
	Json json = api.Get("app.bsky.feed.searchPosts",
		{ { "q", query }, { "sort", tab == 0 ? "top" : "latest" },
			{ "limit", "25" }, { "cursor", cursor } }, result.error);
	for (const Json& item : json["posts"].Items()) {
		PostRef post = std::make_shared<Post>();
		post->Parse(item);
		result.rows.push_back(std::unique_ptr<Row>(new PostRow(post)));
	}
	result.cursor = json["cursor"].Str();
	return result;
}


// Saved feeds from preferences, in order: (type, value, pinned).
struct SavedFeed {
	std::string	type;
	std::string	value;
	bool		pinned;
};


static std::vector<SavedFeed>
SavedFeeds(Api& api, ApiError& error)
{
	std::vector<SavedFeed> saved;
	Json json = api.Get("app.bsky.actor.getPreferences", {}, error);
	for (const Json& preference : json["preferences"].Items()) {
		if (preference["$type"].Str() != "app.bsky.actor.defs#savedFeedsPrefV2")
			continue;
		for (const Json& item : preference["items"].Items()) {
			SavedFeed feed;
			feed.type = item["type"].Str();
			feed.value = item["value"].Str();
			feed.pinned = item["pinned"].Boolean();
			saved.push_back(feed);
		}
	}
	return saved;
}


static std::map<std::string, Json>
FeedGenerators(Api& api, const std::vector<std::string>& uris)
{
	std::map<std::string, Json> generators;
	for (size_t start = 0; start < uris.size(); start += 20) {
		Params params;
		for (size_t i = start; i < uris.size() && i < start + 20; i++)
			params.push_back(std::make_pair("feeds", uris[i]));
		ApiError error;
		Json json = api.Get("app.bsky.feed.getFeedGenerators", params, error);
		for (const Json& view : json["feeds"].Items())
			generators[view["uri"].Str()] = view;
	}
	return generators;
}


std::vector<FeedInfo>
LoadPinnedFeeds(Api& api, ApiError& error)
{
	std::vector<SavedFeed> saved = SavedFeeds(api, error);
	std::vector<FeedInfo> feeds;
	std::vector<std::string> uris;
	for (const SavedFeed& feed : saved) {
		if (feed.pinned && feed.type == "feed")
			uris.push_back(feed.value);
	}
	std::map<std::string, Json> generators = FeedGenerators(api, uris);
	for (const SavedFeed& feed : saved) {
		if (!feed.pinned)
			continue;
		FeedInfo info;
		if (feed.type == "timeline") {
			info.name = "Following";
		} else if (feed.type == "feed") {
			auto found = generators.find(feed.value);
			if (found == generators.end())
				continue;
			info.uri = feed.value;
			info.name = found->second["displayName"].Str();
		} else
			continue;
		feeds.push_back(info);
	}
	if (feeds.empty()) {
		FeedInfo following;
		following.name = "Following";
		feeds.push_back(following);
		FeedInfo discover;
		discover.name = "Discover";
		discover.uri = kDiscoverFeed;
		feeds.push_back(discover);
	}
	return feeds;
}


LoadResult
LoadFeedsList(Api& api)
{
	LoadResult result;
	std::vector<SavedFeed> saved = SavedFeeds(api, result.error);
	if (!result.error.Empty())
		return result;
	std::vector<std::string> uris;
	for (const SavedFeed& feed : saved) {
		if (feed.type == "feed")
			uris.push_back(feed.value);
	}
	std::map<std::string, Json> generators = FeedGenerators(api, uris);
	result.rows.push_back(std::unique_ptr<Row>(
		new StatusRow(StatusRow::TITLE, "My Feeds")));
	for (const std::string& uri : uris) {
		auto found = generators.find(uri);
		if (found == generators.end())
			continue;
		const Json& view = found->second;
		Author author;
		author.did = view["creator"]["did"].Str();
		author.handle = view["creator"]["handle"].Str();
		author.displayName = view["displayName"].Str();
		author.avatar = view["avatar"].Str();
		std::unique_ptr<ActorRow> row(new ActorRow(author,
			view["description"].Str()));
		row->fSelf = true;
		row->fSubtitle = "Feed by @" + author.handle;
		row->fAction.type = ACT_OPEN_URL;
		// "feed:<uri>\n<name>", opened as a feed page by the window.
		row->fAction.arg = "feed:" + uri + "\n" + author.displayName;
		result.rows.push_back(std::move(row));
	}
	return result;
}


LoadResult
LoadBookmarks(Api& api, const std::string& cursor)
{
	LoadResult result;
	Json json = api.Get("app.bsky.bookmark.getBookmarks",
		{ { "limit", "30" }, { "cursor", cursor } }, result.error);
	if (!result.error.Empty())
		return result;
	for (const Json& bookmark : json["bookmarks"].Items()) {
		const Json& item = bookmark["item"];
		if (item["$type"].Str() != "app.bsky.feed.defs#postView")
			continue;
		PostRef post = std::make_shared<Post>();
		post->Parse(item);
		result.rows.push_back(std::unique_ptr<Row>(new PostRow(post)));
	}
	result.cursor = json["cursor"].Str();
	return result;
}


int
LoadUnreadCount(Api& api)
{
	ApiError error;
	Json json = api.Get("app.bsky.notification.getUnreadCount", {}, error);
	return error.Empty() ? json["count"].Int() : -1;
}


// ---- composing ------------------------------------------------------------------

static bool
IsBoundary(const std::string& text, size_t pos)
{
	if (pos == 0)
		return true;
	unsigned char c = text[pos - 1];
	return isspace(c) || c == '(' || c == '[';
}


static void
TrimTrailingPunctuation(const std::string& text, size_t start, size_t& end)
{
	while (end > start && std::string(".,;:!?\"')]").find(text[end - 1])
			!= std::string::npos)
		end--;
}


static Json
MakeFacet(size_t start, size_t end, const char* type, const char* key,
	const std::string& value)
{
	Json index = Json::MakeObject();
	index.Set("byteStart", (int)start);
	index.Set("byteEnd", (int)end);
	Json feature = Json::MakeObject();
	feature.Set("$type", type);
	feature.Set(key, value);
	Json features = Json::MakeArray();
	features.Push(feature);
	Json facet = Json::MakeObject();
	facet.Set("index", index);
	facet.Set("features", features);
	return facet;
}


Json
BuildPostRecord(Api& api, const std::string& text, const PostRef& replyTo,
	const PostRef& quote)
{
	Json facets = Json::MakeArray();
	size_t pos = 0;
	while (pos < text.size()) {
		unsigned char c = text[pos];
		if (!IsBoundary(text, pos)) {
			pos++;
			continue;
		}
		if (text.compare(pos, 8, "https://") == 0
			|| text.compare(pos, 7, "http://") == 0) {
			size_t end = pos;
			while (end < text.size() && !isspace((unsigned char)text[end]))
				end++;
			TrimTrailingPunctuation(text, pos, end);
			facets.Push(MakeFacet(pos, end, "app.bsky.richtext.facet#link",
				"uri", text.substr(pos, end - pos)));
			pos = end;
			continue;
		}
		if (c == '@') {
			size_t end = pos + 1;
			while (end < text.size() && (isalnum((unsigned char)text[end])
					|| text[end] == '.' || text[end] == '-'))
				end++;
			while (end > pos + 1 && text[end - 1] == '.')
				end--;
			std::string handle = text.substr(pos + 1, end - pos - 1);
			if (handle.find('.') != std::string::npos) {
				ApiError error;
				Json resolved = api.Get("com.atproto.identity.resolveHandle",
					{ { "handle", handle } }, error);
				std::string did = resolved["did"].Str();
				if (!did.empty())
					facets.Push(MakeFacet(pos, end,
						"app.bsky.richtext.facet#mention", "did", did));
			}
			pos = end;
			continue;
		}
		if (c == '#') {
			size_t end = pos + 1;
			while (end < text.size() && !isspace((unsigned char)text[end]))
				end++;
			TrimTrailingPunctuation(text, pos + 1, end);
			std::string tag = text.substr(pos + 1, end - pos - 1);
			bool digits = !tag.empty() && std::all_of(tag.begin(), tag.end(),
				[](char ch) { return isdigit((unsigned char)ch); });
			if (!tag.empty() && !digits && tag.size() <= 64)
				facets.Push(MakeFacet(pos, end, "app.bsky.richtext.facet#tag",
					"tag", tag));
			pos = end;
			continue;
		}
		pos++;
	}

	Json record = Json::MakeObject();
	record.Set("$type", "app.bsky.feed.post");
	record.Set("text", text);
	record.Set("createdAt", NowIso());
	if (facets.Size() > 0)
		record.Set("facets", facets);
	if (replyTo) {
		auto ref = [](const std::string& uri, const std::string& cid) {
			Json object = Json::MakeObject();
			object.Set("uri", uri);
			object.Set("cid", cid);
			return object;
		};
		Json reply = Json::MakeObject();
		if (!replyTo->replyRootUri.empty())
			reply.Set("root", ref(replyTo->replyRootUri, replyTo->replyRootCid));
		else
			reply.Set("root", ref(replyTo->uri, replyTo->cid));
		reply.Set("parent", ref(replyTo->uri, replyTo->cid));
		record.Set("reply", reply);
	}
	if (quote) {
		Json strongRef = Json::MakeObject();
		strongRef.Set("uri", quote->uri);
		strongRef.Set("cid", quote->cid);
		Json embed = Json::MakeObject();
		embed.Set("$type", "app.bsky.embed.record");
		embed.Set("record", strongRef);
		record.Set("embed", embed);
	}
	return record;
}
