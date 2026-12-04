// Subbl core: minimal JSON value, parser and writer (wx-free, no external dependency)
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace subbl::json {

class Value {
public:
	enum class Type { Null, Bool, Int, Double, String, Array, Object };
	using Array = std::vector<Value>;
	using Object = std::vector<std::pair<std::string, Value>>;   // keeps insertion order

	Value() = default;
	Value(std::nullptr_t) { }
	Value(bool b) : type_(Type::Bool), int_(b) { }
	Value(int i) : type_(Type::Int), int_(i) { }
	Value(int64_t i) : type_(Type::Int), int_(i) { }
	Value(double d) : type_(Type::Double), double_(d) { }
	Value(const char *s) : type_(Type::String), string_(s) { }
	Value(std::string s) : type_(Type::String), string_(std::move(s)) { }
	Value(Array a) : type_(Type::Array), array_(std::move(a)) { }
	Value(Object o) : type_(Type::Object), object_(std::move(o)) { }

	Type type() const { return type_; }
	bool IsNull() const { return type_ == Type::Null; }
	bool IsNumber() const { return type_ == Type::Int || type_ == Type::Double; }

	bool AsBool(bool fallback = false) const { return type_ == Type::Bool ? int_ != 0 : fallback; }
	int64_t AsInt(int64_t fallback = 0) const;
	double AsDouble(double fallback = 0) const;
	std::string const& AsString() const { return type_ == Type::String ? string_ : empty_string(); }
	Array const& AsArray() const { return type_ == Type::Array ? array_ : empty_array(); }
	Object const& AsObject() const { return type_ == Type::Object ? object_ : empty_object(); }

	/// Object member or nullptr.
	Value const* Find(std::string const& key) const;
	/// Set or replace an object member (turns a null value into an object).
	void Set(std::string const& key, Value value);
	/// Append to an array (turns a null value into an array).
	void Push(Value value);

	bool operator==(Value const& o) const;

private:
	static std::string const& empty_string();
	static Array const& empty_array();
	static Object const& empty_object();

	Type type_ = Type::Null;
	int64_t int_ = 0;
	double double_ = 0;
	std::string string_;
	Array array_;
	Object object_;
};

/// Parse UTF-8 JSON. On failure returns nullopt and sets `error` (with the byte offset).
std::optional<Value> Parse(std::string const& text, std::string &error);

/// Serialise. indent < 0 gives compact output; otherwise pretty-printed with that many spaces.
std::string Dump(Value const& value, int indent = 2);

}
