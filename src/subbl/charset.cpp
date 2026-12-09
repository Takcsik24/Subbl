#include "charset.h"

#include <libaegisub/charset_conv.h>
#include <libaegisub/exception.h>

namespace subbl {

std::vector<std::string> Encodings() {
	return agi::charset::GetEncodingsList<std::vector<std::string>>();
}

bool ToUtf8(std::string const& bytes, std::string const& encoding, std::string &out, std::string &error) {
	try {
		// IconvWrapper takes Aegisub's pretty names as well as the real ones
		agi::charset::IconvWrapper conv(encoding.c_str(), "utf-8", true);
		out = conv.Convert(bytes);
		return true;
	}
	catch (agi::Exception const& e) {
		error = e.GetMessage();
		return false;
	}
	catch (std::exception const& e) {
		error = e.what();
		return false;
	}
}

}
