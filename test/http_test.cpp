#include "../src/Http.h"
#include "../src/Json.h"
#include <OS.h>
#include <cstdio>

int main(int argc, char** argv)
{
	HttpClient client;
	for (int i = 0; i < 3; i++) {
		bigtime_t t0 = system_time();
		HttpResponse r = client.Request("GET",
			"https://public.api.bsky.app/xrpc/app.bsky.actor.getProfile?actor=bsky.app");
		bool ok;
		Json j = Json::Parse(r.body, &ok);
		printf("status=%d err='%s' bytes=%zu json=%d handle=%s followers=%d (%lld ms)\n",
			r.status, r.error.c_str(), r.body.size(), ok, j["handle"].Str().c_str(),
			j["followersCount"].Int(), (long long)(system_time() - t0) / 1000);
	}
	HttpResponse r = client.Request("GET",
		"https://public.api.bsky.app/xrpc/app.bsky.feed.getAuthorFeed?actor=bsky.app&limit=30");
	bool ok;
	Json j = Json::Parse(r.body, &ok);
	printf("feed status=%d bytes=%zu ok=%d items=%zu first=%s\n", r.status, r.body.size(), ok,
		j["feed"].Size(), j["feed"][0]["post"]["record"]["text"].Str().substr(0, 60).c_str());
	printf("roundtrip=%s\n", Json::Parse("{\"a\":[1,2.5,\"\\u00e9\\ud83d\\ude00\",true,null]}").Serialize().c_str());
	return 0;
}
