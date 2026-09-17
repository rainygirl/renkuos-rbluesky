#ifndef RBLUESKY_LOADERS_H
#define RBLUESKY_LOADERS_H

#include "Api.h"
#include "Rows.h"

#include <memory>
#include <string>
#include <vector>

// Everything here blocks on the network: call from the API worker only.
// Rows are built here too (their layout happens later on the UI thread).

struct LoadResult {
	RowList					rows;
	std::string				cursor;
	ApiError				error;
	std::shared_ptr<Profile> profile;
	int						anchorIndex = -1;
};

LoadResult LoadTimeline(Api& api, const std::string& feedUri,
	const std::string& cursor);
LoadResult LoadAuthorFeed(Api& api, const std::string& actor, int tab,
	const std::string& cursor, const std::string& selfDid);
LoadResult LoadNotifications(Api& api, const std::string& cursor);
LoadResult LoadThread(Api& api, const std::string& uri);
LoadResult LoadSearch(Api& api, const std::string& query, int tab,
	const std::string& cursor, const std::string& selfDid);
LoadResult LoadFeedsList(Api& api);
LoadResult LoadBookmarks(Api& api, const std::string& cursor);

std::vector<FeedInfo> LoadPinnedFeeds(Api& api, ApiError& error);
int LoadUnreadCount(Api& api);

// Builds an app.bsky.feed.post record with link, mention and tag facets.
Json BuildPostRecord(Api& api, const std::string& text, const PostRef& replyTo,
	const PostRef& quote);

#endif
