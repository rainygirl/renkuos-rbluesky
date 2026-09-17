#ifndef RBLUESKY_JSON_H
#define RBLUESKY_JSON_H

#include <map>
#include <memory>
#include <string>
#include <vector>

// A small JSON value: enough for XRPC request and response bodies. Objects
// keep insertion order so the bodies we send read the way they were built.
class Json {
public:
	enum Type { Null, Bool, Number, String, Array, Object };

						Json() : fType(Null), fBool(false), fNumber(0) {}
						Json(bool value) : fType(Bool), fBool(value), fNumber(0) {}
						Json(int value) : fType(Number), fBool(false), fNumber(value) {}
						Json(double value) : fType(Number), fBool(false), fNumber(value) {}
						Json(const char* value)
							: fType(String), fBool(false), fNumber(0), fString(value) {}
						Json(const std::string& value)
							: fType(String), fBool(false), fNumber(0), fString(value) {}

	static Json			MakeArray();
	static Json			MakeObject();

	// Returns a Null value and sets *ok = false on malformed input.
	static Json			Parse(const std::string& text, bool* ok = nullptr);
	std::string			Serialize() const;

	Type				GetType() const { return fType; }
	bool				IsNull() const { return fType == Null; }
	bool				IsObject() const { return fType == Object; }
	bool				IsArray() const { return fType == Array; }
	bool				IsString() const { return fType == String; }

	// Lookups never fail: a missing member is a shared Null value.
	const Json&			operator[](const char* key) const;
	const Json&			operator[](int index) const;
	size_t				Size() const;

	std::string			Str(const std::string& fallback = "") const;
	double				Num(double fallback = 0) const;
	int					Int(int fallback = 0) const;
	bool				Boolean(bool fallback = false) const;

	const std::vector<Json>& Items() const { return fArray; }
	const std::vector<std::pair<std::string, Json> >& Members() const
							{ return fObject; }

	Json&				Set(const std::string& key, const Json& value);
	Json&				Push(const Json& value);

private:
	void				_Serialize(std::string& out) const;

	Type				fType;
	bool				fBool;
	double				fNumber;
	std::string			fString;
	std::vector<Json>	fArray;
	std::vector<std::pair<std::string, Json> > fObject;
};

// Percent-encodes a query parameter value (UTF-8 bytes).
std::string UrlEncode(const std::string& value);

#endif
