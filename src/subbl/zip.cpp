#include "zip.h"

#include <zlib.h>

#include <cstdint>
#include <cstring>
#include <set>

namespace subbl {

namespace {

void Put16(std::string &out, uint32_t v) { out += char(v & 0xFF); out += char((v >> 8) & 0xFF); }
void Put32(std::string &out, uint32_t v) { Put16(out, v & 0xFFFF); Put16(out, v >> 16); }

uint32_t Get16(std::string const& s, size_t pos) { return uint8_t(s[pos]) | (uint32_t(uint8_t(s[pos + 1])) << 8); }
uint32_t Get32(std::string const& s, size_t pos) { return Get16(s, pos) | (Get16(s, pos + 2) << 16); }

bool Deflate(std::string const& in, std::string &out) {
	z_stream zs{};
	if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return false;
	out.resize(deflateBound(&zs, uLong(in.size())));
	zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.data()));
	zs.avail_in = uInt(in.size());
	zs.next_out = reinterpret_cast<Bytef *>(&out[0]);
	zs.avail_out = uInt(out.size());
	int rc = deflate(&zs, Z_FINISH);
	out.resize(zs.total_out);
	deflateEnd(&zs);
	return rc == Z_STREAM_END;
}

bool Inflate(const char *data, size_t size, size_t expected, std::string &out) {
	out.assign(expected, '\0');
	if (expected == 0 && size == 0) return true;
	z_stream zs{};
	if (inflateInit2(&zs, -15) != Z_OK) return false;
	zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data));
	zs.avail_in = uInt(size);
	zs.next_out = reinterpret_cast<Bytef *>(&out[0]);
	zs.avail_out = uInt(expected);
	int rc = inflate(&zs, Z_FINISH);
	bool ok = rc == Z_STREAM_END && zs.total_out == expected;
	inflateEnd(&zs);
	return ok;
}

bool SafeName(std::string const& name) {
	if (name.empty() || name[0] == '/' || name.find('\\') != std::string::npos) return false;
	size_t start = 0;
	while (start <= name.size()) {
		size_t end = name.find('/', start);
		if (end == std::string::npos) end = name.size();
		if (name.compare(start, end - start, "..") == 0) return false;
		start = end + 1;
	}
	return true;
}

constexpr uint32_t kDosTime = 0;
constexpr uint32_t kDosDate = (0 << 9) | (1 << 5) | 1;   // 1980-01-01

}

std::optional<std::string> WriteZip(std::vector<ZipEntry> const& entries, std::string &error) {
	if (entries.size() > 0xFFFE) { error = "too many entries"; return std::nullopt; }
	std::string out, central;
	std::set<std::string> seen;

	for (auto const& entry : entries) {
		if (!SafeName(entry.name)) { error = "bad entry name: " + entry.name; return std::nullopt; }
		if (!seen.insert(entry.name).second) { error = "duplicate entry name: " + entry.name; return std::nullopt; }
		if (entry.data.size() > 0x7FFFFFFF || out.size() > 0x7FFFFFFF) { error = "archive too large (no ZIP64)"; return std::nullopt; }

		uint32_t crc = uint32_t(crc32(0, reinterpret_cast<const Bytef *>(entry.data.data()), uInt(entry.data.size())));
		std::string packed;
		uint32_t method = 8;
		if (!Deflate(entry.data, packed) || packed.size() >= entry.data.size()) {
			packed = entry.data;
			method = 0;
		}

		uint32_t offset = uint32_t(out.size());
		Put32(out, 0x04034b50);
		Put16(out, 20); Put16(out, 0x0800);   // version needed, flags: UTF-8 names
		Put16(out, method); Put16(out, kDosTime); Put16(out, kDosDate);
		Put32(out, crc); Put32(out, uint32_t(packed.size())); Put32(out, uint32_t(entry.data.size()));
		Put16(out, uint32_t(entry.name.size())); Put16(out, 0);
		out += entry.name;
		out += packed;

		Put32(central, 0x02014b50);
		Put16(central, 20); Put16(central, 20); Put16(central, 0x0800);
		Put16(central, method); Put16(central, kDosTime); Put16(central, kDosDate);
		Put32(central, crc); Put32(central, uint32_t(packed.size())); Put32(central, uint32_t(entry.data.size()));
		Put16(central, uint32_t(entry.name.size())); Put16(central, 0); Put16(central, 0);
		Put16(central, 0); Put16(central, 0); Put32(central, 0);
		Put32(central, offset);
		central += entry.name;
	}

	uint32_t central_offset = uint32_t(out.size());
	out += central;
	Put32(out, 0x06054b50);
	Put16(out, 0); Put16(out, 0);
	Put16(out, uint32_t(entries.size())); Put16(out, uint32_t(entries.size()));
	Put32(out, uint32_t(central.size())); Put32(out, central_offset);
	Put16(out, 0);
	return out;
}

std::optional<std::vector<ZipEntry>> ReadZip(std::string const& bytes, std::string &error) {
	if (bytes.size() < 22) { error = "not a ZIP archive (too short)"; return std::nullopt; }

	// Find the end-of-central-directory record
	size_t eocd = std::string::npos;
	size_t lowest = bytes.size() > 22 + 0xFFFF ? bytes.size() - 22 - 0xFFFF : 0;
	for (size_t pos = bytes.size() - 22 + 1; pos-- > lowest;) {
		if (Get32(bytes, pos) == 0x06054b50) { eocd = pos; break; }
	}
	if (eocd == std::string::npos) { error = "not a ZIP archive (no end record)"; return std::nullopt; }

	size_t count = Get16(bytes, eocd + 10);
	size_t central_size = Get32(bytes, eocd + 12);
	size_t central_offset = Get32(bytes, eocd + 16);
	if (central_offset > eocd || central_size > eocd - central_offset) { error = "corrupt ZIP directory"; return std::nullopt; }

	std::vector<ZipEntry> entries;
	std::set<std::string> seen;
	size_t pos = central_offset;
	for (size_t i = 0; i < count; ++i) {
		if (pos + 46 > eocd || Get32(bytes, pos) != 0x02014b50) { error = "corrupt ZIP directory entry"; return std::nullopt; }
		uint32_t flags = Get16(bytes, pos + 8);
		uint32_t method = Get16(bytes, pos + 10);
		uint32_t crc = Get32(bytes, pos + 16);
		size_t packed_size = Get32(bytes, pos + 20);
		size_t size = Get32(bytes, pos + 24);
		size_t name_len = Get16(bytes, pos + 28), extra_len = Get16(bytes, pos + 30), comment_len = Get16(bytes, pos + 32);
		size_t local = Get32(bytes, pos + 42);
		if (pos + 46 + name_len + extra_len + comment_len > eocd) { error = "corrupt ZIP directory entry"; return std::nullopt; }
		std::string name = bytes.substr(pos + 46, name_len);
		pos += 46 + name_len + extra_len + comment_len;

		if (flags & 1) { error = "encrypted entries are not supported"; return std::nullopt; }
		if (method != 0 && method != 8) { error = "unsupported compression method in " + name; return std::nullopt; }
		if (size == 0xFFFFFFFF || packed_size == 0xFFFFFFFF || local == 0xFFFFFFFF) { error = "ZIP64 is not supported"; return std::nullopt; }
		if (name.empty() || name.back() == '/') continue;   // directory entry
		if (!SafeName(name)) { error = "unsafe entry name: " + name; return std::nullopt; }
		if (!seen.insert(name).second) { error = "duplicate entry name: " + name; return std::nullopt; }

		if (local + 30 > bytes.size() || Get32(bytes, local) != 0x04034b50) { error = "corrupt local header for " + name; return std::nullopt; }
		size_t data_start = local + 30 + Get16(bytes, local + 26) + Get16(bytes, local + 28);
		if (data_start > bytes.size() || packed_size > bytes.size() - data_start) { error = "truncated data for " + name; return std::nullopt; }

		ZipEntry entry{name, {}};
		if (method == 0) {
			if (packed_size != size) { error = "size mismatch for " + name; return std::nullopt; }
			entry.data.assign(bytes, data_start, size);
		}
		else if (size > (size_t(1) << 30) || !Inflate(bytes.data() + data_start, packed_size, size, entry.data)) {
			error = "cannot decompress " + name;
			return std::nullopt;
		}
		if (uint32_t(crc32(0, reinterpret_cast<const Bytef *>(entry.data.data()), uInt(entry.data.size()))) != crc) {
			error = "checksum mismatch in " + name;
			return std::nullopt;
		}
		entries.push_back(std::move(entry));
	}
	return entries;
}

}
