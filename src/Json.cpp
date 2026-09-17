#include "Json.h"

#include <cstdio>
#include <cstdlib>

namespace {

const Json kNull;

class Parser {
public:
	Parser(const std::string& text) : fText(text), fPos(0), fOk(true) {}

	Json ParseDocument()
	{
		Json value = ParseValue(0);
		SkipSpace();
		if (fPos != fText.size())
			fOk = false;
		return fOk ? value : Json();
	}

	bool Ok() const { return fOk; }

private:
	void SkipSpace()
	{
		while (fPos < fText.size()) {
			char c = fText[fPos];
			if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
				break;
			fPos++;
		}
	}

	Json ParseValue(int depth)
	{
		if (depth > 128) {
			fOk = false;
			return Json();
		}
		SkipSpace();
		if (fPos >= fText.size()) {
			fOk = false;
			return Json();
		}
		char c = fText[fPos];
		if (c == '{')
			return ParseObject(depth);
		if (c == '[')
			return ParseArray(depth);
		if (c == '"')
			return Json(ParseString());
		if (fText.compare(fPos, 4, "true") == 0) {
			fPos += 4;
			return Json(true);
		}
		if (fText.compare(fPos, 5, "false") == 0) {
			fPos += 5;
			return Json(false);
		}
		if (fText.compare(fPos, 4, "null") == 0) {
			fPos += 4;
			return Json();
		}
		const char* start = fText.c_str() + fPos;
		char* end = nullptr;
		double number = strtod(start, &end);
		if (end == start) {
			fOk = false;
			return Json();
		}
		fPos += end - start;
		return Json(number);
	}

	Json ParseObject(int depth)
	{
		Json object = Json::MakeObject();
		fPos++;
		SkipSpace();
		if (fPos < fText.size() && fText[fPos] == '}') {
			fPos++;
			return object;
		}
		while (fOk) {
			SkipSpace();
			if (fPos >= fText.size() || fText[fPos] != '"') {
				fOk = false;
				break;
			}
			std::string key = ParseString();
			SkipSpace();
			if (fPos >= fText.size() || fText[fPos] != ':') {
				fOk = false;
				break;
			}
			fPos++;
			object.Set(key, ParseValue(depth + 1));
			SkipSpace();
			if (fPos < fText.size() && fText[fPos] == ',') {
				fPos++;
				continue;
			}
			if (fPos < fText.size() && fText[fPos] == '}') {
				fPos++;
				break;
			}
			fOk = false;
		}
		return object;
	}

	Json ParseArray(int depth)
	{
		Json array = Json::MakeArray();
		fPos++;
		SkipSpace();
		if (fPos < fText.size() && fText[fPos] == ']') {
			fPos++;
			return array;
		}
		while (fOk) {
			array.Push(ParseValue(depth + 1));
			SkipSpace();
			if (fPos < fText.size() && fText[fPos] == ',') {
				fPos++;
				continue;
			}
			if (fPos < fText.size() && fText[fPos] == ']') {
				fPos++;
				break;
			}
			fOk = false;
		}
		return array;
	}

	static void AppendUtf8(std::string& out, unsigned long cp)
	{
		if (cp < 0x80) {
			out += (char)cp;
		} else if (cp < 0x800) {
			out += (char)(0xC0 | (cp >> 6));
			out += (char)(0x80 | (cp & 0x3F));
		} else if (cp < 0x10000) {
			out += (char)(0xE0 | (cp >> 12));
			out += (char)(0x80 | ((cp >> 6) & 0x3F));
			out += (char)(0x80 | (cp & 0x3F));
		} else {
			out += (char)(0xF0 | (cp >> 18));
			out += (char)(0x80 | ((cp >> 12) & 0x3F));
			out += (char)(0x80 | ((cp >> 6) & 0x3F));
			out += (char)(0x80 | (cp & 0x3F));
		}
	}

	bool ReadHex4(unsigned long* value)
	{
		if (fPos + 4 > fText.size())
			return false;
		char buffer[5] = {0};
		for (int i = 0; i < 4; i++)
			buffer[i] = fText[fPos + i];
		char* end = nullptr;
		*value = strtoul(buffer, &end, 16);
		if (end != buffer + 4)
			return false;
		fPos += 4;
		return true;
	}

	std::string ParseString()
	{
		std::string out;
		fPos++;
		while (fPos < fText.size()) {
			char c = fText[fPos++];
			if (c == '"')
				return out;
			if (c != '\\') {
				out += c;
				continue;
			}
			if (fPos >= fText.size())
				break;
			char e = fText[fPos++];
			switch (e) {
				case 'b': out += '\b'; break;
				case 'f': out += '\f'; break;
				case 'n': out += '\n'; break;
				case 'r': out += '\r'; break;
				case 't': out += '\t'; break;
				case 'u':
				{
					unsigned long cp;
					if (!ReadHex4(&cp)) {
						fOk = false;
						return out;
					}
					if (cp >= 0xD800 && cp < 0xDC00 && fPos + 6 <= fText.size()
						&& fText[fPos] == '\\' && fText[fPos + 1] == 'u') {
						fPos += 2;
						unsigned long low;
						if (ReadHex4(&low) && low >= 0xDC00 && low < 0xE000)
							cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
					}
					AppendUtf8(out, cp);
					break;
				}
				default:
					out += e;
			}
		}
		fOk = false;
		return out;
	}

	const std::string&	fText;
	size_t				fPos;
	bool				fOk;
};

} // namespace


Json
Json::MakeArray()
{
	Json value;
	value.fType = Array;
	return value;
}


Json
Json::MakeObject()
{
	Json value;
	value.fType = Object;
	return value;
}


Json
Json::Parse(const std::string& text, bool* ok)
{
	Parser parser(text);
	Json value = parser.ParseDocument();
	if (ok != nullptr)
		*ok = parser.Ok();
	return value;
}


const Json&
Json::operator[](const char* key) const
{
	if (fType != Object)
		return kNull;
	for (size_t i = 0; i < fObject.size(); i++) {
		if (fObject[i].first == key)
			return fObject[i].second;
	}
	return kNull;
}


const Json&
Json::operator[](int index) const
{
	if (fType != Array || index < 0 || (size_t)index >= fArray.size())
		return kNull;
	return fArray[index];
}


size_t
Json::Size() const
{
	if (fType == Array)
		return fArray.size();
	if (fType == Object)
		return fObject.size();
	return 0;
}


std::string
Json::Str(const std::string& fallback) const
{
	return fType == String ? fString : fallback;
}


double
Json::Num(double fallback) const
{
	return fType == Number ? fNumber : fallback;
}


int
Json::Int(int fallback) const
{
	return fType == Number ? (int)fNumber : fallback;
}


bool
Json::Boolean(bool fallback) const
{
	return fType == Bool ? fBool : fallback;
}


Json&
Json::Set(const std::string& key, const Json& value)
{
	if (fType != Object) {
		fType = Object;
		fObject.clear();
	}
	for (size_t i = 0; i < fObject.size(); i++) {
		if (fObject[i].first == key) {
			fObject[i].second = value;
			return *this;
		}
	}
	fObject.push_back(std::make_pair(key, value));
	return *this;
}


Json&
Json::Push(const Json& value)
{
	if (fType != Array) {
		fType = Array;
		fArray.clear();
	}
	fArray.push_back(value);
	return *this;
}


static void
SerializeString(const std::string& value, std::string& out)
{
	out += '"';
	for (size_t i = 0; i < value.size(); i++) {
		unsigned char c = value[i];
		switch (c) {
			case '"': out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (c < 0x20) {
					char buffer[8];
					snprintf(buffer, sizeof(buffer), "\\u%04x", c);
					out += buffer;
				} else
					out += (char)c;
		}
	}
	out += '"';
}


void
Json::_Serialize(std::string& out) const
{
	switch (fType) {
		case Null:
			out += "null";
			break;
		case Bool:
			out += fBool ? "true" : "false";
			break;
		case Number:
		{
			char buffer[32];
			if (fNumber == (double)(long long)fNumber)
				snprintf(buffer, sizeof(buffer), "%lld", (long long)fNumber);
			else
				snprintf(buffer, sizeof(buffer), "%.17g", fNumber);
			out += buffer;
			break;
		}
		case String:
			SerializeString(fString, out);
			break;
		case Array:
			out += '[';
			for (size_t i = 0; i < fArray.size(); i++) {
				if (i > 0)
					out += ',';
				fArray[i]._Serialize(out);
			}
			out += ']';
			break;
		case Object:
			out += '{';
			for (size_t i = 0; i < fObject.size(); i++) {
				if (i > 0)
					out += ',';
				SerializeString(fObject[i].first, out);
				out += ':';
				fObject[i].second._Serialize(out);
			}
			out += '}';
			break;
	}
}


std::string
Json::Serialize() const
{
	std::string out;
	_Serialize(out);
	return out;
}


std::string
UrlEncode(const std::string& value)
{
	static const char kHex[] = "0123456789ABCDEF";
	std::string out;
	for (size_t i = 0; i < value.size(); i++) {
		unsigned char c = value[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
			|| (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'
			|| c == '~') {
			out += (char)c;
		} else {
			out += '%';
			out += kHex[c >> 4];
			out += kHex[c & 15];
		}
	}
	return out;
}
