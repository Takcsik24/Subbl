#include "json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace subbl::json {

std::string const& Value::empty_string() { static const std::string s; return s; }
Value::Array const& Value::empty_array() { static const Array a; return a; }
Value::Object const& Value::empty_object() { static const Object o; return o; }

int64_t Value::AsInt(int64_t fallback) const {
	if (type_ == Type::Int) return int_;
	if (type_ == Type::Double) return int64_t(double_);
	return fallback;
}
double Value::AsDouble(double fallback) const {
	if (type_ == Type::Double) return double_;
	if (type_ == Type::Int) return double(int_);
	return fallback;
}

Value const* Value::Find(std::string const& key) const {
	if (type_ != Type::Object) return nullptr;
	for (auto const& member : object_)
		if (member.first == key) return &member.second;
	return nullptr;
}

void Value::Set(std::string const& key, Value value) {
	if (type_ == Type::Null) type_ = Type::Object;
	if (type_ != Type::Object) return;
	for (auto& member : object_)
		if (member.first == key) { member.second = std::move(value); return; }
	object_.emplace_back(key, std::move(value));
}

void Value::Push(Value value) {
	if (type_ == Type::Null) type_ = Type::Array;
	if (type_ != Type::Array) return;
	array_.push_back(std::move(value));
}

bool Value::operator==(Value const& o) const {
	if (type_ != o.type_) return false;
	switch (type_) {
	case Type::Null: return true;
	case Type::Bool: case Type::Int: return int_ == o.int_;
	case Type::Double: return double_ == o.double_;
	case Type::String: return string_ == o.string_;
	case Type::Array: return array_ == o.array_;
	case Type::Object: return object_ == o.object_;
	}
	return false;
}

namespace {

struct Parser {
	std::string const& s;
	size_t pos = 0;
	std::string error;
	int depth = 0;

	explicit Parser(std::string const& text) : s(text) { }

	bool Fail(const char *message) {
		if (error.empty()) error = std::string(message) + " at byte " + std::to_string(pos);
		return false;
	}
	void SkipSpace() {
		while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) ++pos;
	}
	bool Literal(const char *word) {
		size_t n = std::char_traits<char>::length(word);
		if (s.compare(pos, n, word) != 0) return Fail("invalid literal");
		pos += n;
		return true;
	}
	static void AppendUtf8(std::string &out, uint32_t cp) {
		if (cp < 0x80) out += char(cp);
		else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 0x3F)); }
		else if (cp < 0x10000) { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
		else { out += char(0xF0 | (cp >> 18)); out += char(0x80 | ((cp >> 12) & 0x3F)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
	}
	bool Hex4(uint32_t &out) {
		if (pos + 4 > s.size()) return Fail("truncated \\u escape");
		out = 0;
		for (int i = 0; i < 4; ++i) {
			char c = s[pos++];
			out <<= 4;
			if (c >= '0' && c <= '9') out |= c - '0';
			else if (c >= 'a' && c <= 'f') out |= c - 'a' + 10;
			else if (c >= 'A' && c <= 'F') out |= c - 'A' + 10;
			else return Fail("bad hex digit");
		}
		return true;
	}
	bool String(std::string &out) {
		++pos; // opening quote
		while (true) {
			if (pos >= s.size()) return Fail("unterminated string");
			unsigned char c = s[pos++];
			if (c == '"') return true;
			if (c < 0x20) return Fail("control character in string");
			if (c != '\\') { out += char(c); continue; }
			if (pos >= s.size()) return Fail("unterminated escape");
			char e = s[pos++];
			switch (e) {
			case '"': out += '"'; break;
			case '\\': out += '\\'; break;
			case '/': out += '/'; break;
			case 'b': out += '\b'; break;
			case 'f': out += '\f'; break;
			case 'n': out += '\n'; break;
			case 'r': out += '\r'; break;
			case 't': out += '\t'; break;
			case 'u': {
				uint32_t cp;
				if (!Hex4(cp)) return false;
				if (cp >= 0xD800 && cp < 0xDC00) {
					uint32_t low;
					if (s.compare(pos, 2, "\\u") != 0) return Fail("lone high surrogate");
					pos += 2;
					if (!Hex4(low)) return false;
					if (low < 0xDC00 || low > 0xDFFF) return Fail("bad low surrogate");
					cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
				}
				else if (cp >= 0xDC00 && cp <= 0xDFFF) return Fail("lone low surrogate");
				AppendUtf8(out, cp);
				break;
			}
			default: return Fail("bad escape");
			}
		}
	}
	bool Number(Value &out) {
		size_t start = pos;
		if (s[pos] == '-') ++pos;
		if (pos >= s.size() || !(s[pos] >= '0' && s[pos] <= '9')) return Fail("bad number");
		if (s[pos] == '0') ++pos;
		else while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
		bool is_int = true;
		if (pos < s.size() && s[pos] == '.') {
			is_int = false;
			++pos;
			if (pos >= s.size() || !(s[pos] >= '0' && s[pos] <= '9')) return Fail("bad fraction");
			while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
		}
		if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
			is_int = false;
			++pos;
			if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) ++pos;
			if (pos >= s.size() || !(s[pos] >= '0' && s[pos] <= '9')) return Fail("bad exponent");
			while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
		}
		std::string token = s.substr(start, pos - start);
		if (is_int && token.size() <= 18) out = Value(int64_t(std::strtoll(token.c_str(), nullptr, 10)));
		else out = Value(std::strtod(token.c_str(), nullptr));
		return true;
	}
	bool ParseValue(Value &out) {
		SkipSpace();
		if (pos >= s.size()) return Fail("unexpected end");
		if (++depth > 200) return Fail("nesting too deep");
		bool ok = ParseInner(out);
		--depth;
		return ok;
	}
	bool ParseInner(Value &out) {
		char c = s[pos];
		if (c == '{') {
			++pos;
			Value::Object members;
			SkipSpace();
			if (pos < s.size() && s[pos] == '}') { ++pos; out = Value(std::move(members)); return true; }
			while (true) {
				SkipSpace();
				if (pos >= s.size() || s[pos] != '"') return Fail("expected object key");
				std::string key;
				if (!String(key)) return false;
				SkipSpace();
				if (pos >= s.size() || s[pos] != ':') return Fail("expected ':'");
				++pos;
				Value v;
				if (!ParseValue(v)) return false;
				members.emplace_back(std::move(key), std::move(v));
				SkipSpace();
				if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
				if (pos < s.size() && s[pos] == '}') { ++pos; break; }
				return Fail("expected ',' or '}'");
			}
			out = Value(std::move(members));
			return true;
		}
		if (c == '[') {
			++pos;
			Value::Array items;
			SkipSpace();
			if (pos < s.size() && s[pos] == ']') { ++pos; out = Value(std::move(items)); return true; }
			while (true) {
				Value v;
				if (!ParseValue(v)) return false;
				items.push_back(std::move(v));
				SkipSpace();
				if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
				if (pos < s.size() && s[pos] == ']') { ++pos; break; }
				return Fail("expected ',' or ']'");
			}
			out = Value(std::move(items));
			return true;
		}
		if (c == '"') { std::string str; if (!String(str)) return false; out = Value(std::move(str)); return true; }
		if (c == 't') { if (!Literal("true")) return false; out = Value(true); return true; }
		if (c == 'f') { if (!Literal("false")) return false; out = Value(false); return true; }
		if (c == 'n') { if (!Literal("null")) return false; out = Value(); return true; }
		if (c == '-' || (c >= '0' && c <= '9')) return Number(out);
		return Fail("unexpected character");
	}
};

void DumpString(std::string const& s, std::string &out) {
	out += '"';
	for (unsigned char c : s) {
		switch (c) {
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		case '\b': out += "\\b"; break;
		case '\f': out += "\\f"; break;
		default:
			if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); out += buf; }
			else out += char(c);
		}
	}
	out += '"';
}

void DumpValue(Value const& v, int indent, int level, std::string &out) {
	auto newline = [&](int lvl) {
		if (indent < 0) return;
		out += '\n';
		out.append(size_t(indent) * lvl, ' ');
	};
	switch (v.type()) {
	case Value::Type::Null: out += "null"; break;
	case Value::Type::Bool: out += v.AsBool() ? "true" : "false"; break;
	case Value::Type::Int: out += std::to_string(v.AsInt()); break;
	case Value::Type::Double: {
		double d = v.AsDouble();
		if (!std::isfinite(d)) { out += "null"; break; }
		char buf[40];
		std::snprintf(buf, sizeof buf, "%.17g", d);
		std::string text = buf;
		if (text.find_first_of(".eE") == std::string::npos) text += ".0";
		out += text;
		break;
	}
	case Value::Type::String: DumpString(v.AsString(), out); break;
	case Value::Type::Array: {
		auto const& items = v.AsArray();
		if (items.empty()) { out += "[]"; break; }
		out += '[';
		for (size_t i = 0; i < items.size(); ++i) {
			if (i) out += ',';
			newline(level + 1);
			DumpValue(items[i], indent, level + 1, out);
		}
		newline(level);
		out += ']';
		break;
	}
	case Value::Type::Object: {
		auto const& members = v.AsObject();
		if (members.empty()) { out += "{}"; break; }
		out += '{';
		for (size_t i = 0; i < members.size(); ++i) {
			if (i) out += ',';
			newline(level + 1);
			DumpString(members[i].first, out);
			out += indent < 0 ? ":" : ": ";
			DumpValue(members[i].second, indent, level + 1, out);
		}
		newline(level);
		out += '}';
		break;
	}
	}
}

}

std::optional<Value> Parse(std::string const& text, std::string &error) {
	Parser p(text);
	size_t start = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;   // tolerate a BOM
	p.pos = start;
	Value v;
	if (!p.ParseValue(v)) { error = p.error; return std::nullopt; }
	p.SkipSpace();
	if (p.pos != text.size()) { p.Fail("trailing data"); error = p.error; return std::nullopt; }
	return v;
}

std::string Dump(Value const& value, int indent) {
	std::string out;
	DumpValue(value, indent, 0, out);
	if (indent >= 0) out += '\n';
	return out;
}

}
