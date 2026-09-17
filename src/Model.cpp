#include "Model.h"

#include "Json.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>


static void
ParseFacets(const Json& facets, std::vector<Facet>& out)
{
	for (const Json& facet : facets.Items()) {
		const Json& index = facet["index"];
		const Json& features = facet["features"];
		for (const Json& feature : features.Items()) {
			Facet f;
			f.byteStart = index["byteStart"].Int();
			f.byteEnd = index["byteEnd"].Int();
			std::string type = feature["$type"].Str();
			if (type == "app.bsky.richtext.facet#link") {
				f.kind = Facet::LINK;
				f.value = feature["uri"].Str();
			} else if (type == "app.bsky.richtext.facet#mention") {
				f.kind = Facet::MENTION;
				f.value = feature["did"].Str();
			} else if (type == "app.bsky.richtext.facet#tag") {
				f.kind = Facet::TAG;
				f.value = feature["tag"].Str();
			} else
				continue;
			if (f.byteEnd > f.byteStart)
				out.push_back(f);
			break;
		}
	}
}


void
Author::Parse(const Json& json)
{
	did = json["did"].Str();
	handle = json["handle"].Str();
	displayName = json["displayName"].Str();
	avatar = json["avatar"].Str();
	followingUri = json["viewer"]["following"].Str();
}


static void
ParseImages(const Json& images, std::vector<ImageRef>& out)
{
	for (const Json& image : images.Items()) {
		ImageRef ref;
		ref.thumb = image["thumb"].Str();
		ref.fullsize = image["fullsize"].Str();
		ref.alt = image["alt"].Str();
		ref.width = image["aspectRatio"]["width"].Int();
		ref.height = image["aspectRatio"]["height"].Int();
		out.push_back(ref);
	}
}


static bool
ParseMedia(const Json& json, Embed& embed)
{
	std::string type = json["$type"].Str();
	if (type == "app.bsky.embed.images#view") {
		embed.kind = Embed::IMAGES;
		ParseImages(json["images"], embed.images);
		return true;
	}
	if (type == "app.bsky.embed.external#view") {
		embed.kind = Embed::EXTERNAL;
		const Json& external = json["external"];
		embed.external.uri = external["uri"].Str();
		embed.external.title = external["title"].Str();
		embed.external.description = external["description"].Str();
		embed.external.thumb = external["thumb"].Str();
		return true;
	}
	if (type == "app.bsky.embed.video#view") {
		embed.kind = Embed::VIDEO;
		ImageRef ref;
		ref.thumb = json["thumbnail"].Str();
		ref.alt = json["alt"].Str();
		ref.width = json["aspectRatio"]["width"].Int();
		ref.height = json["aspectRatio"]["height"].Int();
		embed.images.push_back(ref);
		return true;
	}
	return false;
}


static void
ParseRecordView(const Json& record, Embed& embed)
{
	std::string type = record["$type"].Str();
	if (type == "app.bsky.embed.record#viewRecord") {
		embed.record = std::make_shared<Post>();
		embed.record->Parse(record, true);
	} else if (type == "app.bsky.embed.record#viewNotFound") {
		embed.recordMissing = true;
		embed.recordNotice = "Deleted post";
	} else if (type == "app.bsky.embed.record#viewBlocked") {
		embed.recordMissing = true;
		embed.recordNotice = "Blocked post";
	} else if (type == "app.bsky.embed.record#viewDetached") {
		embed.recordMissing = true;
		embed.recordNotice = "Removed by author";
	} else if (type == "app.bsky.feed.defs#generatorView") {
		// A quoted feed: show it like an external card.
		embed.kind = Embed::EXTERNAL;
		embed.external.title = record["displayName"].Str();
		embed.external.description = "Feed by @"
			+ record["creator"]["handle"].Str();
		embed.external.thumb = record["avatar"].Str();
		return;
	} else if (type == "app.bsky.graph.defs#listView") {
		embed.kind = Embed::EXTERNAL;
		embed.external.title = record["name"].Str();
		embed.external.description = "List by @"
			+ record["creator"]["handle"].Str();
		embed.external.thumb = record["avatar"].Str();
		return;
	} else {
		return;
	}
	if (embed.kind == Embed::NONE)
		embed.kind = Embed::RECORD;
}


void
Embed::Parse(const Json& json)
{
	if (json.IsNull())
		return;
	std::string type = json["$type"].Str();
	if (ParseMedia(json, *this))
		return;
	if (type == "app.bsky.embed.record#view") {
		ParseRecordView(json["record"], *this);
	} else if (type == "app.bsky.embed.recordWithMedia#view") {
		ParseMedia(json["media"], *this);
		Kind mediaKind = kind;
		kind = NONE;
		ParseRecordView(json["record"]["record"], *this);
		if (kind == RECORD || recordMissing)
			kind = RECORD_WITH_MEDIA;
		else
			kind = mediaKind;
	}
}


void
Post::ParseRecord(const Json& record)
{
	text = record["text"].Str();
	ParseFacets(record["facets"], facets);
	createdAt = ParseIsoTime(record["createdAt"].Str());
	const Json& reply = record["reply"];
	replyParentUri = reply["parent"]["uri"].Str();
	replyParentCid = reply["parent"]["cid"].Str();
	replyRootUri = reply["root"]["uri"].Str();
	replyRootCid = reply["root"]["cid"].Str();
}


void
Post::Parse(const Json& json, bool isEmbedRecord)
{
	uri = json["uri"].Str();
	cid = json["cid"].Str();
	author.Parse(json["author"]);
	ParseRecord(isEmbedRecord ? json["value"] : json["record"]);
	indexedAt = ParseIsoTime(json["indexedAt"].Str());
	if (isEmbedRecord)
		embed.Parse(json["embeds"][0]);
	else
		embed.Parse(json["embed"]);
	replyCount = json["replyCount"].Int();
	repostCount = json["repostCount"].Int();
	likeCount = json["likeCount"].Int();
	quoteCount = json["quoteCount"].Int();
	viewerLike = json["viewer"]["like"].Str();
	viewerRepost = json["viewer"]["repost"].Str();
}


void
FeedItem::Parse(const Json& json)
{
	post = std::make_shared<Post>();
	post->Parse(json["post"]);

	const Json& reason = json["reason"];
	std::string reasonType = reason["$type"].Str();
	if (reasonType == "app.bsky.feed.defs#reasonRepost") {
		repostedBy = reason["by"]["displayName"].Str();
		if (repostedBy.empty())
			repostedBy = reason["by"]["handle"].Str();
		repostedByDid = reason["by"]["did"].Str();
	} else if (reasonType == "app.bsky.feed.defs#reasonPin") {
		pinned = true;
	}

	const Json& parentJson = json["reply"]["parent"];
	if (parentJson["$type"].Str() == "app.bsky.feed.defs#postView") {
		if (repostedBy.empty()) {
			parent = std::make_shared<Post>();
			parent->Parse(parentJson);
		} else {
			const Json& author = parentJson["author"];
			parentAuthorName = author["displayName"].Str();
			if (parentAuthorName.empty())
				parentAuthorName = author["handle"].Str();
		}
	}
}


void
Profile::Parse(const Json& json)
{
	author.Parse(json);
	description = json["description"].Str();
	banner = json["banner"].Str();
	followers = json["followersCount"].Int();
	follows = json["followsCount"].Int();
	posts = json["postsCount"].Int();
	followedBy = !json["viewer"]["followedBy"].Str().empty();
}


static long long
DaysFromCivil(int y, unsigned m, unsigned d)
{
	y -= m <= 2;
	const long long era = (y >= 0 ? y : y - 399) / 400;
	const unsigned yoe = (unsigned)(y - era * 400);
	const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (long long)doe - 719468;
}


time_t
ParseIsoTime(const std::string& value)
{
	int year, month, day, hour = 0, minute = 0, second = 0;
	if (sscanf(value.c_str(), "%d-%d-%dT%d:%d:%d", &year, &month, &day, &hour,
			&minute, &second) < 3)
		return 0;
	long long t = DaysFromCivil(year, month, day) * 86400 + hour * 3600
		+ minute * 60 + second;

	// Offset suffix: Z, +hh:mm or -hh:mm after the seconds.
	size_t tpos = value.find('T');
	if (tpos != std::string::npos) {
		size_t sign = value.find_first_of("+-", tpos);
		if (sign != std::string::npos) {
			int oh = 0, om = 0;
			sscanf(value.c_str() + sign + 1, "%d:%d", &oh, &om);
			long long offset = oh * 3600 + om * 60;
			t += value[sign] == '+' ? -offset : offset;
		}
	}
	return (time_t)t;
}


static const char* kMonths[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
	"Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };


std::string
FormatAgo(time_t when)
{
	time_t now = time(nullptr);
	long diff = (long)(now - when);
	if (diff < 0)
		diff = 0;
	char buffer[32];
	if (diff < 60)
		return "now";
	if (diff < 3600)
		snprintf(buffer, sizeof(buffer), "%ldm", diff / 60);
	else if (diff < 86400)
		snprintf(buffer, sizeof(buffer), "%ldh", diff / 3600);
	else if (diff < 86400 * 30)
		snprintf(buffer, sizeof(buffer), "%ldd", diff / 86400);
	else {
		struct tm local;
		struct tm today;
		localtime_r(&when, &local);
		localtime_r(&now, &today);
		if (local.tm_year == today.tm_year)
			snprintf(buffer, sizeof(buffer), "%s %d", kMonths[local.tm_mon],
				local.tm_mday);
		else
			snprintf(buffer, sizeof(buffer), "%s %d, %d", kMonths[local.tm_mon],
				local.tm_mday, local.tm_year + 1900);
	}
	return buffer;
}


std::string
FormatFullTime(time_t when)
{
	struct tm local;
	localtime_r(&when, &local);
	int hour = local.tm_hour % 12;
	if (hour == 0)
		hour = 12;
	char buffer[64];
	snprintf(buffer, sizeof(buffer), "%d:%02d %s \xc2\xb7 %s %d, %d", hour,
		local.tm_min, local.tm_hour < 12 ? "AM" : "PM", kMonths[local.tm_mon],
		local.tm_mday, local.tm_year + 1900);
	return buffer;
}


std::string
FormatCount(int count)
{
	char buffer[32];
	if (count < 1000)
		snprintf(buffer, sizeof(buffer), "%d", count);
	else if (count < 1000000) {
		double value = count / 1000.0;
		if (value < 10)
			snprintf(buffer, sizeof(buffer), "%.1fK", (int)(value * 10) / 10.0);
		else
			snprintf(buffer, sizeof(buffer), "%dK", (int)value);
	} else {
		double value = count / 1000000.0;
		if (value < 10)
			snprintf(buffer, sizeof(buffer), "%.1fM", (int)(value * 10) / 10.0);
		else
			snprintf(buffer, sizeof(buffer), "%dM", (int)value);
	}
	std::string out = buffer;
	size_t dot = out.find(".0");
	if (dot != std::string::npos)
		out.erase(dot, 2);
	return out;
}


std::string
RkeyOf(const std::string& atUri)
{
	size_t slash = atUri.rfind('/');
	return slash == std::string::npos ? atUri : atUri.substr(slash + 1);
}


std::string
WebUrlOf(const std::string& atUri, const std::string& handle)
{
	// at://did:plc:xyz/app.bsky.feed.post/rkey
	std::string rest = atUri.compare(0, 5, "at://") == 0 ? atUri.substr(5)
		: atUri;
	size_t slash = rest.find('/');
	std::string who = handle.empty() ? rest.substr(0, slash) : handle;
	return "https://bsky.app/profile/" + who + "/post/" + RkeyOf(atUri);
}
